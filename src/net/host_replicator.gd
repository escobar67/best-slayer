extends RefCounted
## Réplication côté HÔTE (plan multijoueur E12, E13, E15) : suit les entités de l'arène (ennemis et boss de la liste
## blanche, orbes ennemies, gemmes, butin) sans toucher à leur code, leur donne un identifiant réseau, et fabrique à
## chaque envoi l'instantané (état) et le lot d'événements fiables (apparitions, disparitions, morts, coups, actions des
## héros, état des boss, état de la partie). Les entités sont repérées à leur entrée dans l'arbre (`node_added`) et
## annoncées à l'envoi suivant (leur `_ready` a tourné : PV max calculés). Rien ici ne tire de hasard ni ne modifie le
## jeu : l'hôte reste l'autorité, ce code ne fait que lire.

const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const PvpStateCodec := preload("res://src/net/pvp_state_codec.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const NetIds := preload("res://src/net/net_ids.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const LootScript := preload("res://src/gameplay/economy/loot_pickup.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")
const EggScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const MarkerScript := preload("res://src/gameplay/match/revive_marker.gd")
const WorldProps := preload("res://src/net/world_props.gd")
const EventPoiScript := preload("res://src/gameplay/events/event_poi.gd")
## Genre d'un point d'intérêt d'après la méthode d'invite que son directeur lui a donnée.
const POI_BY_PROMPT := {"altar_prompt": "altar", "merchant_prompt": "merchant", "rift_prompt": "rift"}

## Coups au plus par lot par défaut (net.json > hits_per_batch_max ; au-delà : chiffres de dégâts perdus, jamais l'état).
const MAX_HITS := 48
## Une empreinte d'état toutes les `HASH_EVERY` ticks (1 s).
const HASH_EVERY := 60
## État de la partie renvoyé au moins toutes les `STATUS_EVERY` ticks.
const STATUS_EVERY := 30
## Priorité de physique donnée aux boss chez l'hôte : ils passent APRÈS le reste du tick, entre deux portes (priorités
## voisines) ; un nœud posé dans l'arène pendant ce créneau vient d'un boss (marque, accessoire) et est répliqué
## sans toucher au code des boss. Seul effet de jeu : dans un tick, le boss agit après les héros (hôte réseau seulement).
const BOSS_PRIORITY := 1000


## Porte du créneau des boss : appelle `on_tick` à chaque tick physique, à sa priorité.
class Gate extends Node:
	var on_tick: Callable

	func _physics_process(_delta: float) -> void:
		on_tick.call()

var bounds := {}
var server: Node
var root: Node
var ids := NetIds.new()
## Mesures : entités suivies, coups coupés, entités coupées de l'instantané.
var dropped_hits := 0
## Coups au plus par lot, tous frappeurs confondus (net.json > hits_per_batch_max).
var max_hits := MAX_HITS
var cut_entities := 0

## instance_id → {"id", "node", "kind": "enemy"|"shot"|"gem"|"loot", "scene": int, "announced", "boss", "last"}
var _entries := {}
var _order: Array[int] = []
var _events: Array = []
## Coups en attente du prochain lot, par frappeur (emplacement du héros, 0 : ennemis et pièges) → octets serrés.
var _hits := {}
var _status := []
var _last_status_tick := -1000
var _hero_links: Array = []
## Vrai pendant la physique des boss (entre les deux portes).
var _boss_window := false
## Parents des boss suivis (le directeur de vagues) : un boss pose ses marques chez son parent.
var _boss_parents := {}
var _downs_key := []
var _downs_tick := -1000
## Dernière liste « équipe » envoyée (E_TEAM : niveau et offres en attente de chaque héros).
var _team_key := []
var _gates: Array[Node] = []
var _xf := PackedByteArray()
## Décor de boss non reproductible (maillage inconnu) : compté, pas envoyé.
var skipped_decor := 0
## Nœuds posés près d'un boss HORS de sa physique (call_deferred, tween, minuteur) : non répliqués, comptés (E17).
var decor_outside := 0
var _hero_slots := {}
## Trames appliquées à chaque héros depuis l'envoi précédent : emplacement → Array d'InputFrame (copies, renumérotées à
## l'envoi). Envoyées en E_FRAMES : les invités rejouent les gestes des autres héros (retour du test coop du 2026-12-03).
var _frames := {}
## Dernière trame lue sur chaque héros (identifiant d'instance → trame) : un héros qui attend (pas de pas ce tick) garde
## la même, qui n'est pas renvoyée.
var _last_frames := {}
## Débordement (lot 10) : directeur du mode suivi, ticks entre deux états (net.json > pvp_state_hz), dernier état envoyé
## et sa clé de changement, tick du dernier examen.
var _pvp_director: Node
var _pvp_period := 12
## Brèches datées : avance de l'annonce (ticks), dernière paire [ouverte, annonce] envoyée et son tick d'effet.
var _breach_notice := 60
var _breach_sent: Array = []
var _breach_due := 0
## Un changement arrivé plus de BREACH_EARLY_TICKS avant son tick annoncé est renvoyé avec le tick courant.
const BREACH_EARLY_TICKS := 2
## Ticks relus au plus par passage (un passage par instantané : 3 ticks à 20 /s, 4 au repli) ; dernier tick relu.
const BREACH_SCAN_TICKS := 6
var _breach_seen := -1
var _pvp_bytes := PackedByteArray()
var _pvp_key := PackedByteArray()
var _pvp_tick := -1000
## États du Débordement envoyés (mesure).
var pvp_states_sent := 0


## Commence à suivre l'arène `arena_root` de la partie `match_server` (appelé au départ de la partie de l'hôte).
func attach(tree: SceneTree, match_server: Node, arena_root: Node, cfg: Dictionary) -> void:
	server = match_server
	root = arena_root
	bounds = SnapshotCodec.bounds_from(cfg)
	max_hits = maxi(int(cfg.get("hits_per_batch_max", MAX_HITS)), 1)
	_pvp_period = maxi(60 / maxi(int(cfg.get("pvp_state_hz", 5)), 1), 1)
	_breach_notice = clampi(int(cfg.get("pvp_breach_notice_ticks", 60)), BREACH_SCAN_TICKS, 600)
	for pair: Array in [[BOSS_PRIORITY - 1, true], [BOSS_PRIORITY + 1, false]]:
		var gate := Gate.new()
		gate.name = "NetBossGate%d" % int(pair[0])
		gate.process_physics_priority = int(pair[0])
		var open: bool = pair[1]
		gate.on_tick = func() -> void:
			_boss_window = open
			if open:
				capture_frames()   # les héros ont joué leur tick (priorité 0) : leurs trames sont notées
		root.add_child(gate)
		_gates.append(gate)
	tree.node_added.connect(_on_node_added)
	Combat.events().damage_taken.connect(_on_damage_taken)
	Combat.events().killed.connect(_on_killed)
	for n in _walk(root):
		_on_node_added(n)
	for h: Node in server.call("heroes"):
		_link_hero(h)
		_hero_slots[int(h.get("slot"))] = true   # héros du départ : un départ avant le premier envoi se voit aussi
	_link_events()
	_find_pvp()   # Débordement : signaux du mode branchés dès le départ (aucun envoi manqué avant le premier état)


func detach(tree: SceneTree) -> void:
	if tree != null and tree.node_added.is_connected(_on_node_added):
		tree.node_added.disconnect(_on_node_added)
	if Combat.events().damage_taken.is_connected(_on_damage_taken):
		Combat.events().damage_taken.disconnect(_on_damage_taken)
	if Combat.events().killed.is_connected(_on_killed):
		Combat.events().killed.disconnect(_on_killed)
	for link: Array in _hero_links:
		if is_instance_valid(link[0]) and (link[0] as Object).is_connected(link[1], link[2]):
			(link[0] as Object).disconnect(link[1], link[2])
	_hero_links.clear()
	_pvp_director = null
	for g in _gates:
		if is_instance_valid(g):
			g.queue_free()
	_gates.clear()
	_boss_parents.clear()
	_entries.clear()
	_order.clear()
	_frames.clear()
	_last_frames.clear()


## Note la trame que chaque héros vient d'appliquer (une fois par tick, après les héros). Lecture seule.
func capture_frames() -> void:
	if server == null or not is_instance_valid(server):
		return
	for h: Node in server.call("heroes"):
		if not is_instance_valid(h):
			continue
		var f: Variant = h.get("last_frame")
		var key := h.get_instance_id()
		if not (f is RefCounted) or _last_frames.get(key) == f:
			continue   # aucune trame, ou héros qui attend sa trame (même trame qu'au tick précédent)
		_last_frames[key] = f
		var list: Array = _frames.get_or_add(int(h.get("slot")), [])
		list.append(copy_frame(f))
		if list.size() > InputChannel.MAX_FRAMES:
			list.pop_front()


## Copie d'une trame (le héros garde la sienne). Pure.
static func copy_frame(f: RefCounted) -> RefCounted:
	return InputFrame.make(int(f.get("tick")), f.get("move"), float(f.get("yaw")), int(f.get("buttons")),
		int(f.get("held"))).call("with_aim", float(f.get("aim_yaw")), float(f.get("aim_pitch")))


## Événements E_FRAMES des trames notées depuis l'envoi précédent, la dernière datée du tick `tick` ; vide les listes.
func _frames_events(tick: int) -> void:
	for slot: int in _frames:
		var list: Array = _frames[slot]
		if list.is_empty() or slot < 1 or slot > 8:
			continue
		for i in list.size():
			(list[i] as RefCounted).set("tick", tick - (list.size() - 1 - i))   # suite continue : le paquet garde tout
		_events.append([EventBatch.E_FRAMES, slot, tick, InputChannel.encode(list)])
		list.clear()


static func _walk(n: Node) -> Array[Node]:
	var out: Array[Node] = []
	for c in n.get_children():
		out.append(c)
		out.append_array(_walk(c))
	return out


func _on_node_added(n: Node) -> void:
	if root == null or not is_instance_valid(root) or not root.is_ancestor_of(n) or _entries.has(n.get_instance_id()):
		return
	if n.is_in_group(&"fx"):
		# Effet visuel local (ADR-0005) : jamais un nœud répliqué. Un anneau posé par un boss est rejoué chez l'invité
		# par ses seuls paramètres (Fx.ring), sans identifiant
		if _boss_window and n.has_meta(&"fx_ring"):
			var r: Array = n.get_meta(&"fx_ring")
			_events.append([EventBatch.E_FX, "ring", r[0], float(r[1]), r[2], float(r[3])])
		# Impacts et ondes de choc des boss (BossImpactFx, ShockwaveFx ; audit des ondes 2026-12-13 P0-4) : rejoués chez
		# l'invité par leurs paramètres, secousse comprise
		elif _boss_window and n.has_meta(&"fx_event"):
			var e: Array = n.get_meta(&"fx_event")
			_events.append([EventBatch.E_FX, str(e[0]), (e[1] as Array).duplicate()])
		return
	var kind := ""
	var scene := EventBatch.SCENES.find(n.scene_file_path) if n.scene_file_path != "" else -1
	var script: Variant = n.get_script()
	if scene > 0:
		kind = "enemy"
	elif script == ProjectileScript:
		kind = "shot"
	elif script == XpGemScript:
		kind = "gem"
	elif script == LootScript:
		kind = "loot"
	elif script == HazardScript:
		kind = "hazard"   # flaques et explosions, des boss comme des Élites
	elif script == EggScript:
		kind = "egg"
	elif script == MarkerScript:
		kind = "marker"
	elif script == EventPoiScript:
		kind = "poi"   # autel, marchand, portail de la Faille
	elif _boss_parents.has(n.get_parent()) and n is Node3D and (script == null or n.scene_file_path != ""):
		if not _boss_window:
			# Visuel posé hors de la physique d'un boss vivant (différé, tween, minuteur) : compté, pas répliqué. Les chiffres
			# de dégâts (Label3D) et les effets (groupe fx) n'en sont pas
			if (n is MeshInstance3D or (n.get_class() == "Node3D" and n.get_child_count() > 0)) and _boss_alive():
				decor_outside += 1
			return
		kind = "deco"   # posé par un boss pendant sa physique : marque au sol ou accessoire d'attaque
	if kind == "":
		return
	if scene > 0 and n.scene_file_path.contains("/bosses/"):
		n.process_physics_priority = BOSS_PRIORITY
		_boss_parents[n.get_parent()] = true
	# Le décor ne prend son identifiant qu'à l'annonce, s'il est reproductible (pas d'identifiant gâché)
	var id := 0 if kind == "deco" else ids.take()
	if id == 0 and kind != "deco":
		return
	var e := {"id": id, "node": n, "kind": kind, "scene": scene, "announced": false, "boss": n.is_in_group("boss")
		or n.scene_file_path.contains("/bosses/"), "last": [], "died": false, "kill_sent": false}
	_entries[n.get_instance_id()] = e
	_order.append(n.get_instance_id())
	n.tree_exiting.connect(_on_exiting.bind(n.get_instance_id()), CONNECT_ONE_SHOT)
	if kind == "enemy" and n.has_signal("died"):
		# Morts sans coup mortel (mèche du Pétard, chute hors de l'arène) : annoncées aussi (E_KILL au prochain envoi)
		n.connect("died", func(_x: Variant = null) -> void: e["died"] = true, CONNECT_ONE_SHOT)


func _on_exiting(key: int) -> void:
	var e: Dictionary = _entries.get(key, {})
	if e.is_empty():
		return
	_entries.erase(key)
	_order.erase(key)
	if bool(e["announced"]) and e["kind"] != "skipped":
		_flush_death(e)
		_events.append([EventBatch.E_GONE, int(e["id"])])
	if int(e["id"]) > 0:
		ids.release(int(e["id"]))


## Nœud suivi dont l'identifiant d'entité annoncé est `id` (signal de coop d'un invité), ou null.
func node_of(id: int) -> Node:
	for e: Dictionary in _entries.values():
		if int(e["id"]) == id and bool(e["announced"]) and is_instance_valid(e["node"]):
			return e["node"] as Node
	return null


## Référence réseau d'un nœud : identifiant d'entité, −emplacement d'un héros, 0 sinon.
func ref_of(n: Variant) -> int:
	if n == null or not is_instance_valid(n) or not (n is Node):
		return 0
	var e: Dictionary = _entries.get((n as Node).get_instance_id(), {})
	if not e.is_empty() and bool(e["announced"]):
		return int(e["id"])
	if (n as Node).is_in_group("player"):
		var slot: Variant = (n as Node).get("slot")
		return -int(slot) if slot != null and int(slot) > 0 else 0
	return 0


func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	var ref := ref_of(target)
	if ref == 0:
		return
	var attacker := Feedback.attacker_slot(packet)
	var bucket: PackedByteArray = _hits.get(attacker, PackedByteArray())
	if bucket.size() >= max_hits * EventBatch.HIT_BYTES:
		dropped_hits += 1   # ce frappeur a déjà de quoi remplir tout le lot
		return
	var flags := (EventBatch.HIT_CRIT if bool(packet.is_crit) else 0) | (EventBatch.HIT_AREA if bool(packet.area) else 0) \
		| (EventBatch.HIT_SOFT if bool(packet.soft) else 0) | (EventBatch.HIT_HERO_TEAM if str(packet.team) == "hero" else 0)
	flags = EventBatch.with_attacker(flags, attacker)
	EventBatch.pack_hit(bucket, ref, int(packet.final_damage), str(packet.type), flags, packet.origin, bounds)
	_hits[attacker] = bucket


## Coups du lot à envoyer (audit point 50), puis file vidée. Au plus `max_hits` en tout, partagés à parts égales entre
## les frappeurs (emplacements croissants) ; la part qu'un frappeur n'use pas revient aux autres. Les coups au-delà de
## sa part sont comptés dans `dropped_hits` (chiffres perdus, jamais l'état). Déterministe : aucun hasard.
func drain_hit_batch() -> PackedByteArray:
	var slots: Array = _hits.keys()
	slots.sort()
	var counts := {}
	var granted := {}
	for slot: int in slots:
		counts[slot] = (_hits[slot] as PackedByteArray).size() / EventBatch.HIT_BYTES
		granted[slot] = 0
	# Partage max-min : à chaque tour, chaque frappeur encore servi reçoit une part égale du reste (au moins un coup)
	var left := max_hits
	var hungry: Array = slots.filter(func(sl: int) -> bool: return int(counts[sl]) > 0)
	while left > 0 and not hungry.is_empty():
		var share := maxi(left / hungry.size(), 1)
		for slot: int in hungry.duplicate():
			var give := mini(mini(share, int(counts[slot]) - int(granted[slot])), left)
			granted[slot] = int(granted[slot]) + give
			left -= give
			if int(granted[slot]) >= int(counts[slot]):
				hungry.erase(slot)
			if left <= 0:
				break
	var out := PackedByteArray()
	for slot: int in slots:
		var bytes: PackedByteArray = _hits[slot]
		out.append_array(bytes.slice(0, int(granted[slot]) * EventBatch.HIT_BYTES))
		dropped_hits += int(counts[slot]) - int(granted[slot])
	_hits = {}
	return out


func _on_killed(victim: Object, killer: Object) -> void:
	var ref := ref_of(victim)
	if ref > 0:
		_events.append([EventBatch.E_KILL, ref, ref_of(killer), EventBatch.KILL_HIT])
		var e: Dictionary = _entries.get((victim as Node).get_instance_id(), {})
		if not e.is_empty():
			e["kill_sent"] = true


## Vrai si un boss suivi est encore en vie.
func _boss_alive() -> bool:
	for key: int in _order:
		var e: Dictionary = _entries[key]
		if bool(e["boss"]) and e["kind"] == "enemy" and is_instance_valid(e["node"]) and not bool((e["node"] as Node).get("is_dead")):
			return true
	return false


## Mort d'un ennemi annoncé sans coup mortel (mèche, chute) : E_KILL sans tueur, avec la manière de mourir.
func _flush_death(e: Dictionary) -> void:
	if e["kind"] != "enemy" or not bool(e["died"]) or bool(e["kill_sent"]) or not bool(e["announced"]):
		return
	e["kill_sent"] = true
	var n: Variant = e["node"]
	var fuse: Variant = (n as Object).get("_fuse_lit") if is_instance_valid(n) else null
	_events.append([EventBatch.E_KILL, int(e["id"]), 0, EventBatch.KILL_FUSE if fuse != null and bool(fuse)
		else EventBatch.KILL_FALL])


func _link_hero(h: Node) -> void:
	var slot := int(h.get("slot"))
	for pair in [["attacked", EventBatch.HERO_ATTACK], ["dashed", EventBatch.HERO_DASH], ["jumped", EventBatch.HERO_JUMP],
			["skill_used", EventBatch.HERO_SKILL], ["ultimate_used", EventBatch.HERO_ULTIMATE],
			["special_attack", EventBatch.HERO_SPECIAL]]:
		if not h.has_signal(pair[0]):
			continue
		var code: int = pair[1]
		var cb := func(arg: Variant = null) -> void:
			_events.append([EventBatch.E_HERO, slot, code, arg if (arg is int or arg is String or arg is Vector3) else 0])
		h.connect(pair[0], cb)
		_hero_links.append([h, pair[0], cb])
	if h.has_signal("transformation_gained"):
		var tcb := func(t: Dictionary) -> void:
			_events.append([EventBatch.E_HERO, slot, EventBatch.HERO_TRANSFORM, str(t.get("id", ""))])
		h.connect("transformation_gained", tcb)
		_hero_links.append([h, "transformation_gained", tcb])


## Lot d'événements et instantané du tick `tick`. Renvoie {"events": Array, "hits": PackedByteArray, "snapshot":
## PackedByteArray, "hash": int (−1 : pas d'empreinte à ce tick)}. Vide les événements en attente.
func build(tick: int) -> Dictionary:
	_announce()
	_watch_changes(tick)
	_frames_events(tick)
	var heroes: Array = []
	var slots := {}
	for h: Node in server.call("heroes"):
		if is_instance_valid(h):
			var st := hero_state(h)
			heroes.append(st)
			slots[int(st["slot"])] = true
	for slot: int in _hero_slots:
		if not slots.has(slot):
			_events.append([EventBatch.E_HERO, slot, EventBatch.HERO_LEFT, 0])   # parti : sa réplique disparaît chez tous
	_hero_slots = slots
	var bosses: Array = []
	var others: Array = []
	var pairs: Array = []
	for key: int in _order:
		var e: Dictionary = _entries[key]
		if e["kind"] != "enemy" or not bool(e["announced"]):
			continue
		var n: Node3D = e["node"]
		if not is_instance_valid(n) or bool(n.get("is_dead")):
			continue
		var st := entity_state(int(e["id"]), n, bool(e["boss"]))
		(bosses if bool(e["boss"]) else others).append(st)
		pairs.append([int(e["id"]), SnapshotCodec.hp_q(float(st["hp_ratio"]))])
	var entities := bosses + others
	cut_entities += maxi(entities.size() - SnapshotCodec.max_entities(heroes.size()), 0)
	var fp := SnapshotCodec.fingerprint(pairs) if tick % HASH_EVERY == 0 else -1
	var out := {"events": _events, "hits": drain_hit_batch(), "snapshot": SnapshotCodec.encode(tick, heroes, entities, fp, bounds),
		"hash": fp, "count": pairs.size(), "heroes": heroes}
	_events = []
	return out


## État d'un héros pour l'instantané.
static func hero_state(h: Node) -> Dictionary:
	var body := h.get("body") as Node3D
	var flags := 0
	for pair in [["_dead", SnapshotCodec.HERO_DEAD], ["is_dashing", SnapshotCodec.HERO_DASHING],
			["is_attacking", SnapshotCodec.HERO_ATTACKING], ["net_absent", SnapshotCodec.HERO_ABSENT]]:
		var v: Variant = h.get(pair[0])
		if v != null and bool(v):
			flags |= int(pair[1])
	# Débordement : les adversaires doivent voir ce qui vaut face aux héros, pas face aux monstres (lot 9, P6)
	var pvp: bool = h.get("pvp_team") != null and str(h.get("pvp_team")) != "" and h.has_method("is_invulnerable_to_heroes")
	if h.has_method("is_invulnerable") and bool(h.call("is_invulnerable_to_heroes" if pvp else "is_invulnerable")):
		flags |= SnapshotCodec.HERO_INVULN
	var hurt: Variant = h.call("blink_ticks") if h.has_method("blink_ticks") else h.get("_hurt_ticks")
	if hurt != null and int(hurt) > 0:
		flags |= SnapshotCodec.HERO_BLINK
	var ult := float(h.get("ult_charge")) / maxf(float(h.call("ult_max")), 0.001) if h.has_method("ult_max") else 0.0
	return {"slot": int(h.get("slot")), "pos": (h as Node3D).global_position, "yaw": body.rotation.y if body != null else 0.0,
		"hp": float(h.get("health")), "hp_max": float(h.get("max_health")), "flags": flags, "ult": ult,
		"dash_cd": float(h.call("get_dash_cooldown_ratio")) if h.has_method("get_dash_cooldown_ratio") else 0.0,
		"skill_cd": float(h.call("get_skill_cooldown_ratio")) if h.has_method("get_skill_cooldown_ratio") else 0.0}


## État d'un ennemi ou d'un boss pour l'instantané (état = phase d'IA, ou état du boss).
static func entity_state(id: int, n: Node3D, boss: bool) -> Dictionary:
	var body := n.get("body") as Node3D
	var mx := maxf(float(n.get("max_health")), 0.001)
	return {"id": id, "pos": n.global_position, "yaw": body.rotation.y if body != null else n.rotation.y,
		"hp_ratio": clampf(float(n.get("health")) / mx, 0.0, 1.0), "state": int(n.get("state")) if boss else int(n.get("ai_phase"))}


func _announce() -> void:
	for key: int in _order:
		var e: Dictionary = _entries[key]
		if bool(e["announced"]):
			continue
		var n: Node = e["node"]
		if not is_instance_valid(n) or not n.is_inside_tree() or not n.is_node_ready():
			continue
		if e["kind"] == "enemy" and bool(n.get("is_dead")):
			e["kind"] = "skipped"   # mort avant son annonce (< 1 envoi) : jamais montré vivant chez l'invité
			e["announced"] = true
			continue
		if e["kind"] == "deco":
			e["id"] = ids.take()
		var ev := _creation_event(e, n)
		if ev.is_empty():
			if e["kind"] == "deco":
				if int(e["id"]) > 0:
					ids.release(int(e["id"]))
					e["id"] = 0
				skipped_decor += 1   # jamais annoncé : ni mise à jour ni retrait
			e["kind"] = "skipped"
		else:
			_events.append(ev)
			match str(e["kind"]):
				"shot":
					e["last"] = [bool(n.get("reflected"))]
				"marker":
					e["last"] = marker_state(n)
				"deco":
					e["last"] = WorldProps.state_of(n as Node3D)
		e["announced"] = true


## Événement de création de l'entité `e` (nœud `n`) avec son état ACTUEL ; [] si elle ne se décrit pas (décor non
## reproductible, point d'intérêt inconnu). Sert à l'annonce et à l'image complète d'une reconnexion (E26).
func _creation_event(e: Dictionary, n: Node) -> Array:
	var id := int(e["id"])
	var pos := (n as Node3D).global_position
	match str(e["kind"]):
		"enemy":
			var ev := [EventBatch.E_ENEMY, id, int(e["scene"]), pos, float(n.get("max_health")), bool(n.get("is_elite")),
				str(n.get("affix")), str(n.get("affix2")), float(n.get("health_multiplier"))]
			var pvp := EventBatch.enemy_pvp_flags(n)
			if pvp != 0:   # Débordement : barre sans rouge à la couleur de l'envoyeur, taille du mini-boss
				ev.append_array([pvp, clampf(float(n.get_meta("visual_scale_mult", 1.0)), 0.1, EventBatch.ENEMY_SCALE_MAX)])
			return ev
		"shot":
			return shot_event(id, n)
		"gem":
			return [EventBatch.E_GEM, id, pos, int(n.get("value"))]
		"loot":
			return [EventBatch.E_LOOT, id, pos, str(n.get("resource")), int(n.get("value")), int(n.get("slot"))]
		"hazard":
			return [EventBatch.E_HAZARD, id, pos, float(n.get("radius")), float(n.get("warn_time")),
				float(n.get("duration")), float(n.get("burst_damage")) > 0.0, n.get("color"), float(n.get("active_alpha")),
				float(n.get("_t")), str(n.get("sound"))]
		"egg":
			var visual: Variant = n.get("_visual")
			var vdesc := WorldProps.describe(visual) if visual is Node else {}
			return [EventBatch.E_EGG, id, pos, float(n.get("box_size")), float(n.get("radius")), float(n.get("hatch_time")),
				float(n.get("_age")), vdesc if not vdesc.is_empty() else {"m": ["none"]}]
		"poi":
			var pk := str(POI_BY_PROMPT.get(str(n.get("prompt_method")), ""))
			if pk == "":
				return []
			return [EventBatch.E_POI, id, pos, str(n.get("title")).left(64), pk, n.get("accent"), bool(n.get("pedestal"))]
		"marker":
			var ms := marker_state(n)
			return [EventBatch.E_MARKER, id, pos, n.get("color"), float(n.get("radius")), ms[0], ms[1]]
		"deco":
			var desc := WorldProps.describe(n) if id > 0 else {}
			if desc.is_empty():
				return []
			return [EventBatch.E_DECO, id, desc, (n as Node3D).global_transform, (n as Node3D).visible]
	return []


## Image complète pour un invité qui se reconnecte (plan multijoueur E26) : une création par entité déjà annoncée, avec
## son état actuel (boss : état d'attaque), puis l'état de la partie, les héros à terre et l'équipe. Ne change rien
## aux envois des autres invités.
func full_image(tick: int) -> Array:
	var out: Array = []
	for key: int in _order:
		var e: Dictionary = _entries[key]
		var n: Node = e["node"]
		if not bool(e["announced"]) or e["kind"] == "skipped" or int(e["id"]) <= 0 or not is_instance_valid(n) \
				or not n.is_inside_tree():
			continue
		if e["kind"] == "enemy" and bool(n.get("is_dead")):
			continue   # mort : son retrait suit, rien à montrer
		var ev := _creation_event(e, n)
		if ev.is_empty():
			continue
		out.append(ev)
		if e["kind"] == "enemy" and bool(e["boss"]) and (e["last"] as Array).size() == 2:
			out.append([EventBatch.E_BOSS, int(e["id"]), int(e["last"][0]), str(e["last"][1]), float(n.get("_windup"))])
	if _status.size() == 8:
		out.append([EventBatch.E_STATUS, tick, _status[0], _status[1], _status[2], _status[3], _status[4], _status[5],
			_status[6], _status[7]])
	if server != null and server.has_method("downed"):
		out.append([EventBatch.E_DOWNS, server.call("downed")])
	if not _team_key.is_empty():
		out.append([EventBatch.E_TEAM, _team_key])
	if not _pvp_bytes.is_empty():
		out.append([EventBatch.E_PVP, _pvp_bytes])
	return out


static func shot_event(id: int, n: Node) -> Array:
	return [EventBatch.E_SHOT, id, (n as Node3D).global_position, n.get("direction"), float(n.get("speed")),
		float(n.get("size")), str(n.get("damage_type")), float(n.get("lifetime")), bool(n.get("reflected"))]


## Changements à annoncer : orbe renvoyée (nouvelle trajectoire), état ou attaque d'un boss, état de la partie.
func _watch_changes(tick: int) -> void:
	for key: int in _order:
		var e: Dictionary = _entries[key]
		var n: Node = e["node"]
		if not bool(e["announced"]) or not is_instance_valid(n):
			continue
		if e["kind"] == "shot" and bool(n.get("reflected")) != bool((e["last"] as Array)[0]):
			e["last"] = [bool(n.get("reflected"))]
			_events.append(shot_event(int(e["id"]), n))
		elif e["kind"] == "enemy" and bool(e["boss"]):
			var now := [int(n.get("state")), str(n.get("_attack"))]
			if now != e["last"]:
				e["last"] = now
				_events.append([EventBatch.E_BOSS, int(e["id"]), now[0], now[1], float(n.get("_windup"))])
		elif e["kind"] == "enemy":
			_flush_death(e)
		elif e["kind"] == "deco":
			var st := WorldProps.state_of(n as Node3D)
			if not _same_state(st, e["last"]):
				e["last"] = st
				WorldProps.pack_update(_xf, int(e["id"]), st, bounds)
		elif e["kind"] == "marker":
			var ms := marker_state(n)
			if ms != e["last"]:
				e["last"] = ms
				_events.append([EventBatch.E_MARKER, int(e["id"]), (n as Node3D).global_position, n.get("color"),
					float(n.get("radius")), ms[0], ms[1]])
	if not _xf.is_empty():
		_events.append([EventBatch.E_XF, _xf])
		_xf = PackedByteArray()
	if server.has_method("downed"):
		var downs: Array = server.call("downed")
		var key := []
		for d: Dictionary in downs:
			key.append([int(d["slot"]), snappedf(float(d["revive"]), 0.02)])
		if key != _downs_key or (not downs.is_empty() and tick - _downs_tick >= STATUS_EVERY):
			_downs_key = key
			_downs_tick = tick
			_events.append([EventBatch.E_DOWNS, downs])
	if server.has_method("team_info"):
		var team: Dictionary = server.call("team_info")
		var slots: Array = team.keys()
		slots.sort()
		var list := []
		for slot: int in slots:
			list.append([slot, int(team[slot]["level"]), int(team[slot]["offers"])])
		if list != _team_key:
			_team_key = list
			_events.append([EventBatch.E_TEAM, list])
	_watch_pvp(tick)
	var wm := root.get_node_or_null("WaveManager") if is_instance_valid(root) else null
	var streak: Variant = server.get("streak")
	var pause: Array = wm.call("break_status") if wm != null and wm.has_method("break_status") else [-1, 0]
	var flags := int(pause[1])
	if wm != null and "_boss_is_final" in wm and bool(wm.get("_boss_is_final")):
		flags |= EventBatch.STATUS_FINAL_BOSS
	if wm != null and wm.has_method("gate_status"):
		flags |= int(wm.call("gate_status")) << EventBatch.STATUS_GATES_SHIFT   # portes des vagues (R9b)
	var status := [int(server.get("phase")), int(wm.get("current_wave")) if wm != null else 0,
		int(wm.call("total_waves")) if wm != null else 0, int(server.get("kills")), int(streak) if streak != null else 0,
		int(pause[0]), flags, int(server.get("break_bonus_ticks")) / 60 if "break_bonus_ticks" in server else 0]
	if status != _status or tick - _last_status_tick >= STATUS_EVERY:
		_status = status
		_last_status_tick = tick
		_events.append([EventBatch.E_STATUS, tick, status[0], status[1], status[2], status[3], status[4], status[5],
			status[6], status[7]])


## Débordement (lot 10) : état du mode `pvp_state_hz` fois par seconde, envoyé seulement s'il a changé
## (`PvpStateCodec.change_key`) ; envois, malédictions, cadeaux et boss commun partent en événements ponctuels dès
## qu'ils arrivent (signaux du directeur, branchés une fois).
func _watch_pvp(tick: int) -> void:
	if not _find_pvp():
		return
	_watch_breach(tick)
	if tick - _pvp_tick < _pvp_period and not bool(_pvp_director.get("finished")):
		return
	_pvp_tick = tick
	var bytes := PvpStateCodec.encode(_pvp_director.call("net_state"))
	var key := PvpStateCodec.change_key(bytes)
	if key == _pvp_key:
		return
	_pvp_key = key
	_pvp_bytes = bytes
	pvp_states_sent += 1
	_events.append([EventBatch.E_PVP, bytes])


## Brèches datées (lot 10, juge P0-2) : la collision des portails doit basculer chez l'invité au MÊME tick de simulation
## que chez l'hôte, or son héros prédit est en avance sur l'hôte. L'horaire étant connu, chaque changement (ouverte,
## annonce) est donc envoyé `pvp_breach_notice_ticks` ticks AVANT son effet, avec son tick d'effet ; l'invité le
## garde et bascule quand sa prédiction atteint ce tick (`debordement_mirror.gd > tick_breaches`). Tick d'effet = premier
## tick dont le pas des héros voit la nouvelle collision : le directeur passe APRÈS les héros, donc son tick + 1.
## `_on_breach_now` couvre un changement non annoncé (horloge décalée par un essai) : envoyé avec le tick courant.
func _watch_breach(tick: int) -> void:
	if not _pvp_director.has_method("breach_ahead"):
		return
	# `build` ne passe qu'aux ticks d'instantané : chaque tick écoulé depuis le dernier passage est relu, pour que le
	# tick d'effet annoncé soit exact (et non en retard d'un ou deux ticks)
	if _breach_seen < 0:
		# premier passage : l'état présent d'abord, daté de maintenant (invité aligné dès le départ)
		var now: Dictionary = _pvp_director.call("breach_ahead", 0)
		_breach_sent = [bool(now.get("open", false)), bool(now.get("warn", false))]
		_breach_due = tick
		_events.append([EventBatch.E_PVP_EVT, "breach", [_breach_sent[0], _breach_sent[1], tick]])
	for j in range(maxi(_breach_seen + 1, tick - BREACH_SCAN_TICKS), tick + 1):
		var ahead: Dictionary = _pvp_director.call("breach_ahead", _breach_notice - (tick - j))
		var pair := [bool(ahead.get("open", false)), bool(ahead.get("warn", false))]
		if pair != _breach_sent:
			_breach_sent = pair
			_breach_due = j + _breach_notice + 1
			_events.append([EventBatch.E_PVP_EVT, "breach", [pair[0], pair[1], _breach_due]])
	_breach_seen = tick


func _on_breach_now(open: bool, warn: bool) -> void:
	var tick := int(server.get("tick")) if is_instance_valid(server) else 0
	if [open, warn] == _breach_sent and tick >= _breach_due - BREACH_EARLY_TICKS:
		return   # annoncé, et arrivé à son tick
	_breach_sent = [open, warn]
	_breach_due = tick + 1
	_events.append([EventBatch.E_PVP_EVT, "breach", [open, warn, _breach_due]])


## Vrai si la partie a un directeur de Débordement ; ses signaux sont branchés à la première rencontre.
func _find_pvp() -> bool:
	if is_instance_valid(_pvp_director):
		return true
	_pvp_director = root.get_node_or_null("DebordementDirector") if is_instance_valid(root) else null
	if _pvp_director == null or not _pvp_director.has_method("net_state"):
		_pvp_director = null
		return false
	_link_pvp(_pvp_director)
	return true


func _link_pvp(d: Node) -> void:
	var push := func(kind: String, args: Array) -> void:
		_events.append([EventBatch.E_PVP_EVT, kind, args])
	_hook(d, "send_launched", func(team: String, kind: String, units: int) -> void:
		push.call("send_launched", [team, kind, units]))
	_hook(d, "send_resolved", func(team: String, kind: String, ok: bool, reason: String) -> void:
		if not ok:   # un envoi accepté s'annonce par `send_launched` ; seul le refus doit revenir au demandeur
			push.call("send_resolved", [team, kind, ok, reason]))
	_hook(d, "curse_changed", func(team: String, kind: String, active: bool, sender: String) -> void:
		push.call("curse_changed", [team, kind, active, sender]))
	# reste du lot 8 chez l'invité : demande d'accord d'un allié, affixe d'un Champion, annonce du mini-boss
	if d.has_signal("send_pending_changed"):
		_hook(d, "send_pending_changed", func(team: String, p: Dictionary) -> void:
			push.call("send_pending", [team, str(p.get("kind", "")), str(p.get("affix", "")), int(p.get("by", 0)),
				float(p.get("price", 0.0)), float(p.get("asked_at", 0.0)), float(p.get("until", 0.0))]))
	if d.has_signal("send_affix_announced"):
		_hook(d, "send_affix_announced", func(team: String, kind: String, affix: String) -> void:
			push.call("send_affix", [team, kind, affix]))
	if d.has_signal("miniboss_incoming"):
		_hook(d, "miniboss_incoming", func(sender: String, target: String, pos: Vector3, delay_s: float) -> void:
			push.call("miniboss_incoming", [sender, target, pos.x, pos.z, delay_s]))
	_hook(d, "gift_resolved", func(team: String, outcome: Dictionary, exploded: bool) -> void:
		var key := "gold" if outcome.has("gold") else ("petards" if outcome.has("petards") else "")
		push.call("gift_resolved", [team, key, int(outcome.get(key, 0)), exploded]))
	if d.has_signal("breaches_changed"):
		_hook(d, "breaches_changed", _on_breach_now)
	var cb: Variant = d.get("centre_boss")
	if cb is Node:
		_hook(cb as Node, "appeared", func(boss: Node, slot: int) -> void:
			var data: Variant = boss.get("boss") if is_instance_valid(boss) else null
			push.call("boss_appeared", [str((data as Dictionary).get("name", "hud.boss")) if data is Dictionary else "hud.boss", slot]))
		_hook(cb as Node, "defeated", func(winner: String, _damage: Dictionary, reward: Dictionary) -> void:
			push.call("boss_defeated", [winner, float(reward.get("rancune", 0.0)), float(reward.get("repair", 0.0))]))
		_hook(cb as Node, "withdrew", func() -> void: push.call("boss_withdrew", []))


## Branche `cb` sur le signal `sig` de `source` et le note pour le débrancher à la fin (`detach`).
func _hook(source: Node, sig: String, cb: Callable) -> void:
	source.connect(sig, cb)
	_hero_links.append([source, sig, cb])


## Progression d'une stèle (pas de 1/50) et présence d'un sauveteur (lueur de progression au-dessus du repos).
static func marker_state(n: Node) -> Array:
	var fill: Variant = n.get("_fill_mat")
	var active := fill is ShaderMaterial \
			and float((fill as ShaderMaterial).get_shader_parameter("energy")) > MarkerScript.FILL_ENERGY_IDLE + 0.01
	return [snappedf(float(n.get("progress")), 0.02), active]


## Deux états de décor sont les mêmes à 1 cm, 1 % d'échelle ou de rotation près (pas de mise à jour pour du bruit).
static func _same_state(a: Array, b: Variant) -> bool:
	if not (b is Array) or (b as Array).size() != 3 or a[1] != b[1] or a[2] != b[2]:
		return false
	var x: Transform3D = a[0]
	var y: Transform3D = b[0]
	return x.origin.distance_to(y.origin) < 0.01 and (x.basis.x - y.basis.x).length() < 0.01 \
		and (x.basis.y - y.basis.y).length() < 0.01 and (x.basis.z - y.basis.z).length() < 0.01


## Événements aléatoires et Faille de l'hôte : annonces relayées à l'invité (EventMirror), dans le lot du tick.
func _link_events() -> void:
	var wm := root.get_node_or_null("WaveManager") if is_instance_valid(root) else null
	if wm == null:
		return
	var director: Variant = wm.get("events")
	if director is Node and (director as Node).has_signal("event_announced"):
		var d := director as Node
		_connect_event(d, "event_announced", func(id: String, label: String, sub: String) -> void:
			_events.append([EventBatch.E_EVT, "announced", [id, label, sub, str(d.get("active_kind")),
				float(d.get("time_left"))]]))
		_connect_event(d, "event_ended", func(id: String, why: String) -> void:
			_events.append([EventBatch.E_EVT, "ended", [id, why]]))
	var rift: Variant = wm.get("rift")
	if rift is Node and (rift as Node).has_signal("rift_announced"):
		var r := rift as Node
		_connect_event(r, "rift_announced", func(label: String, sub: String) -> void:
			_events.append([EventBatch.E_EVT, "rift_announced", [label, sub]]))
		_connect_event(r, "rift_accepted", func(slot: int) -> void:
			_events.append([EventBatch.E_EVT, "rift_accepted", [slot]]))
		_connect_event(r, "rift_wave_started", func(label: String, sub: String) -> void:
			_events.append([EventBatch.E_EVT, "rift_wave", [label, sub]]))
		_connect_event(r, "rift_rewarded", func(slot: int, gains: Dictionary, rarity: String) -> void:
			_events.append([EventBatch.E_EVT, "rift_reward", [slot, gains, rarity]]))


func _connect_event(source: Node, sig: String, cb: Callable) -> void:
	source.connect(sig, cb)
	_hero_links.append([source, sig, cb])   # déconnecté avec les héros (detach)


## Entités suivies (mesure).
func tracked() -> int:
	return _entries.size()
