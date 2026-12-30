extends RefCounted
## Répliques chez l'INVITÉ (plan multijoueur E13, E15, E16) : crée, place et retire les ennemis, boss, orbes, gemmes et
## butin d'après les événements et instantanés de l'hôte. Une réplique est la VRAIE scène du jeu (même modèle, mêmes
## animations), qui ne décide rien : ennemis et boss testent déjà `Rng.is_authority()` (IA, boss, dégâts, butin coupés
## chez l'invité) ; ici on pose leur position (interpolée `interp_delay_ms` en arrière), leurs PV, leur phase d'IA ou
## l'état du boss, et on déclenche LOCALEMENT chiffres de dégâts, étincelles, morts et sons en réémettant les signaux de
## `Combat.events()` que les écouteurs de présentation (Feedback, Audio, animateurs) suivent déjà (ADR-0005).
## Tient aussi le HUD de l'invité à jour (vague, chrono, éliminations), compare l'empreinte d'état de l'hôte à la sienne
## (E13e) et montre l'écran de fin.

const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const PvpStateCodec := preload("res://src/net/pvp_state_codec.gd")
const PvpRewind := preload("res://src/net/pvp_rewind.gd")
const InterpolationBuffer := preload("res://src/net/interpolation_buffer.gd")
const NetClock := preload("res://src/net/net_clock.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const LootScript := preload("res://src/gameplay/economy/loot_pickup.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const EggScript := preload("res://src/gameplay/bosses/boss_egg.gd")
const MarkerScript := preload("res://src/gameplay/match/revive_marker.gd")
const WorldProps := preload("res://src/net/world_props.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const BossImpactFx := preload("res://src/vfx/boss_impact_fx.gd")
const FxScript := preload("res://src/core/fx.gd")
const EventPoiScript := preload("res://src/gameplay/events/event_poi.gd")
const FxPortalScript := preload("res://src/vfx/aaa/fx_portal.gd")
const EventMirrorScript := preload("res://src/net/event_mirror.gd")
const RustMarksScript := preload("res://src/gameplay/player/rust_marks.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")

const TICK_MS := 1000.0 / 60.0

var root: Node
var wave_manager: Node
var server: Node
var clock := NetClock.new()
var bounds := {}
var delay_ticks := 6.0
## Débordement : délai d'interpolation demandé (ms, 0 hors PvP) et derniers écarts entre instantanés (ticks).
var _pvp_delay_ms := 0.0
var _gaps: Array[int] = []
const PERIOD_WINDOW := 8
## Au-delà de ce saut d'un tick à l'autre (m), une réplique est posée sans vitesse (net.json > replica_snap_m).
var snap_m := 3.0
## Audit point 51 : empreintes différentes de suite avant de demander une image complète (net.json >
## hash_resync_after ; 0 : jamais).
var resync_after := 0
## Mesures : instantanés appliqués, anciens jetés, illisibles ; événements invalides ; empreintes égales / différentes.
var counters := {"snapshots": 0, "old": 0, "bad": 0, "bad_events": 0, "hash_ok": 0, "hash_diff": 0, "hash_skipped": 0,
	"replicas_max": 0, "decor": 0, "resync_requests": 0, "images": 0}
var last_tick := -1
## Dernier instantané appliqué, décodé une seule fois (lu par NetSession pour ses signaux).
var last_snapshot := {}
## Miroir des événements de l'hôte (EventMirror) : directeur des points d'intérêt répliqués.
var events_mirror: Node
## Durée du préchauffage (ms, mesure E17).
var prewarm_ms := 0
## Emplacement du héros local PRÉDIT (E19 ; −1 : aucun) : il n'est pas placé d'après les instantanés (il simule son
## mouvement, l'accusé de l'hôte le corrige) et ses gestes prédits (attaque, dash, saut, attaque spéciale, compétence,
## ultime) ne sont pas rejoués une seconde fois.
var predicted_slot := -1
## Gestes que le héros prédit joue déjà lui-même (EventBatch.HERO_*), compétence et ultime compris (lancés chez lui,
## effets décidés par l'hôte).
const PREDICTED_GESTURES := [EventBatch.HERO_ATTACK, EventBatch.HERO_DASH, EventBatch.HERO_JUMP, EventBatch.HERO_SPECIAL,
	EventBatch.HERO_SKILL, EventBatch.HERO_ULTIMATE]

## Trames des AUTRES héros reçues de l'hôte (E_FRAMES), en attente de leur tick d'affichage : emplacement →
## [[tick, trame]…]. Un héros qui en reçoit passe en marionnette (`player.gd > puppet`) : il rejoue ses gestes ici,
## en présentation seulement, au même retard que sa position (retour du test coop du 2026-12-03).
var _puppet_frames := {}
## Trames au plus en attente par héros marionnette (au-delà, les plus anciennes sont jetées : affichage en retard).
const PUPPET_QUEUE_MAX := 32

## id → {"node", "kind", "boss", "buf", "hp_q", "phase"}
var _entities := {}
## emplacement → {"node", "buf"}
var _heroes := {}
var _scenes := {}
var _last_event_tick := -1
var _pending_hash := {}


## Prépare le monde de l'arène `arena_root` (directeur de vagues `wm`, serveur local `match_server`, héros `heroes`).
## Audit point 51 : `resync_after` empreintes différentes de suite ; NetSession demande une image complète à l'hôte.
signal resync_needed

## Empreintes différentes de suite depuis la dernière égale ou la dernière demande d'image.
var _diff_streak := 0


func attach(arena_root: Node, wm: Node, match_server: Node, heroes: Array, cfg: Dictionary) -> void:
	root = arena_root
	wave_manager = wm
	server = match_server
	bounds = SnapshotCodec.bounds_from(cfg)
	delay_ticks = float(cfg.get("interp_delay_ms", 100.0)) / TICK_MS
	if is_instance_valid(match_server) and str(match_server.get("team_mode")) == "pvp":
		# Débordement (lot 10) : `pvp_interp_delay_ms`, jamais sous 2 périodes d'instantané (règle du projet) ; la
		# période est ensuite MESURÉE (`_note_period`) : au repli à 15 /s le délai remonte tout seul à 133 ms
		_pvp_delay_ms = float(cfg.get("pvp_interp_delay_ms", cfg.get("interp_delay_ms", 100.0)))
		delay_ticks = PvpRewind.interp_ms(cfg) / TICK_MS
	snap_m = float(cfg.get("replica_snap_m", snap_m))
	resync_after = maxi(int(cfg.get("hash_resync_after", 0)), 0)
	for h: Variant in heroes:
		if is_instance_valid(h):
			_heroes[int((h as Node).get("slot"))] = {"node": h, "buf": InterpolationBuffer.new()}
	if is_instance_valid(server):
		server.set_meta(&"online_match", true)


## Retire les héros absents de la liste finale `slots`.
func keep_heroes(slots: Array) -> void:
	for slot: int in _heroes.keys():
		if not slots.has(slot):
			var h: Node = _heroes[slot]["node"]
			_heroes.erase(slot)
			if is_instance_valid(h):
				h.queue_free()


## Joueur parti de la partie chez l'hôte : sa réplique disparaît (plus de héros fantôme chez les autres invités).
func hero_left(slot: int) -> void:
	var e: Dictionary = _heroes.get(slot, {})
	_heroes.erase(slot)
	_puppet_frames.erase(slot)
	if not e.is_empty() and is_instance_valid(e["node"]):
		var h: Node = e["node"]
		if h.is_in_group("player"):
			h.remove_from_group("player")
		h.queue_free()


func hero(slot: int) -> Node3D:
	var e: Dictionary = _heroes.get(slot, {})
	return e.get("node") as Node3D if not e.is_empty() and is_instance_valid(e.get("node")) else null


func entity(id: int) -> Node:
	var e: Dictionary = _entities.get(id, {})
	return e.get("node") as Node if not e.is_empty() and is_instance_valid(e.get("node")) else null


func replica_count() -> int:
	return _entities.size()


## Marques de Rouille du Fantassin de ce poste (emplacement `owner`), reçues de l'hôte : `entries` =
## [[id réseau, posées, plafond, seuil d'éclat], ...] (`MarkMirror.decode`). Posées sur la réplique de chaque ennemi
## (nœud « RustMarks », affiché) ; 0 marque les cache. Une réplique inconnue (déjà retirée) est ignorée.
func show_marks(entries: Array, owner: int, mark_duration: float) -> void:
	for entry: Array in entries:
		var n := entity(int(entry[0]))
		if not (n is Node3D) or _dead(n):
			continue
		var label := n.get_node_or_null(^"RustMarks")
		if label == null:
			if int(entry[1]) <= 0:
				continue
			label = RustMarksScript.attach(n as Node3D, "RustMarks", owner, true, mark_duration)
		label.call("mirror", int(entry[1]), int(entry[2]), int(entry[3]))


## Vrai si `n` est un ennemi mort (animation de mort en cours) ; faux pour tout nœud sans `is_dead` (héros, orbes).
static func _dead(n: Variant) -> bool:
	if not is_instance_valid(n):
		return true
	var v: Variant = (n as Object).get("is_dead")
	return v != null and bool(v)


## Nœud désigné par une référence réseau (id > 0 entité, −emplacement héros).
func node_of(ref: int) -> Node:
	return entity(ref) if ref > 0 else (hero(-ref) if ref < 0 else null)


# --- Préchauffage ---------------------------------------------------------------------------------

## Pendant le chargement de l'invité : charge les scènes répliquées (ennemis, boss, accessoires des boss) et montre
## chacune une fois devant la caméra, hors groupes et sans collision, pour que modèles et matières soient prêts avant
## la première apparition (un PC lent se figeait au premier ennemi d'un genre). Renvoie la durée en ms.
func prewarm(frames := 2) -> int:
	var started := Time.get_ticks_msec()
	if not is_instance_valid(root) or not root.is_inside_tree():
		return 0
	var tree := root.get_tree()
	var cam := root.get_viewport().get_camera_3d()
	var at := cam.global_position - cam.global_basis.z * 8.0 if cam != null else Vector3(0.0, -50.0, 0.0)
	var shown: Array[Node] = []
	var paths: Array[String] = []
	for path in EventBatch.SCENES:
		if path != "":
			paths.append(path)
	paths.append_array(WorldProps.prop_scenes())
	for path in paths:
		if not _scenes.has(path):
			_scenes[path] = load(path) if ResourceLoader.exists(path) else null
		var ps := _scenes[path] as PackedScene
		if ps == null:
			continue
		var n := ps.instantiate() as Node3D
		n.position = at
		root.add_child(n)
		for g in [&"enemy", &"boss", &"xp_gem", &"hazard"]:
			if n.is_in_group(g):
				n.remove_from_group(g)   # personne ne doit les compter (HUD, musique, cibles)
		if n is CollisionObject3D:
			(n as CollisionObject3D).collision_layer = 0
			(n as CollisionObject3D).collision_mask = 0
		n.process_mode = Node.PROCESS_MODE_DISABLED
		shown.append(n)
	# Modèles 3D des boss (chargés par le `_ready` du boss) : gardés pour toute la partie. Sans référence, ils partaient
	# avec l'instance de préchauffage et le premier boss les rechargeait : 320 à 480 ms figées (mesure du 2026-12-06).
	for path in BossPreload.model_paths(GameData.get_domain("bosses")):
		if not _scenes.has(path):
			_scenes[path] = load(path) if ResourceLoader.exists(path) else null
	for i in frames:
		await tree.process_frame
	for n in shown:
		if is_instance_valid(n):
			n.queue_free()
	prewarm_ms = Time.get_ticks_msec() - started
	return prewarm_ms


# --- Instantanés ----------------------------------------------------------------------------------

## Applique un instantané (jeté s'il est plus ancien que le dernier appliqué). Renvoie vrai s'il est appliqué.
func on_snapshot(bytes: PackedByteArray, now_ms: int) -> bool:
	var snap := SnapshotCodec.decode(bytes, bounds)
	if snap.is_empty():
		counters["bad"] = int(counters["bad"]) + 1
		return false
	var tick := int(snap["tick"])
	if not SnapshotCodec.is_newer(tick, last_tick):
		counters["old"] = int(counters["old"]) + 1
		return false
	if _pvp_delay_ms > 0.0 and last_tick >= 0:
		_note_period(tick - last_tick)
	last_tick = tick
	last_snapshot = snap
	counters["snapshots"] = int(counters["snapshots"]) + 1
	clock.on_snapshot(tick, now_ms)
	for h: Dictionary in snap["heroes"]:
		var e: Dictionary = _heroes.get(int(h["slot"]), {})
		if e.is_empty() or not is_instance_valid(e["node"]):
			continue
		(e["buf"] as RefCounted).call("push", tick, h["pos"], h["yaw"])
		var node: Node = e["node"]
		if node.has_method("apply_replica_state"):
			node.call("apply_replica_state", float(h["hp"]), float(h["hp_max"]), int(h["flags"]) & SnapshotCodec.HERO_DEAD != 0)
		if node.has_method("apply_replica_status"):   # invulnérabilité, clignotement, jauge d'ultime, recharges (E13d)
			node.call("apply_replica_status", int(h["flags"]), float(h["ult"]), float(h["dash_cd"]), float(h["skill_cd"]))
	for s: Dictionary in snap["entities"]:
		var e: Dictionary = _entities.get(int(s["id"]), {})
		if e.is_empty() or not is_instance_valid(e["node"]):
			continue
		(e["buf"] as RefCounted).call("push", tick, s["pos"], s["yaw"])
		_apply_entity(e, int(s["hp_q"]), int(s["state"]))
	if int(snap["hash"]) >= 0:
		_pending_hash = {"tick": tick, "hash": int(snap["hash"])}
		_compare_hash()
	return true


func _apply_entity(e: Dictionary, hp_q: int, state: int) -> void:
	var n: Node = e["node"]
	if _dead(n):
		return
	if hp_q != int(e["hp_q"]):
		e["hp_q"] = hp_q
		var mx := float(n.get("max_health"))
		n.set("health", mx * float(hp_q) / 65535.0)
		var bar: Variant = n.get("health_bar")
		if bar != null and is_instance_valid(bar) and (bar as Node).has_method("set_ratio"):
			(bar as Node).call("set_ratio", float(hp_q) / 65535.0)
		if bool(e["boss"]) and n.has_signal("boss_health_changed"):
			n.emit_signal("boss_health_changed", float(n.get("health")), mx)
	if bool(e["boss"]):
		if int(n.get("state")) != state:
			n.set("state", state)
			n.set("_state_time", 0.0)
	elif int(n.get("ai_phase")) != state:
		n.set("ai_phase", state)
		n.set("phase_time", 0.0)
		if n.has_method("_on_phase_entered"):
			n.call("_on_phase_entered", state)
		n.emit_signal("ai_phase_changed", state, Engine.get_physics_frames())


## Empreinte (E13e) : comparée quand les événements du même tick sont appliqués (canaux séparés : l'ordre d'arrivée
## n'est pas garanti).
func _compare_hash() -> void:
	if _pending_hash.is_empty() or _last_event_tick < int(_pending_hash["tick"]):
		return
	if _last_event_tick > int(_pending_hash["tick"]):
		# Les événements d'un tick plus récent sont déjà appliqués : l'état de CE tick n'est plus là, rien à comparer
		counters["hash_skipped"] = int(counters["hash_skipped"]) + 1
		_pending_hash = {}
		return
	var pairs: Array = []
	for id: int in _entities:
		var e: Dictionary = _entities[id]
		var n: Variant = e["node"]
		if e["kind"] == "enemy" and is_instance_valid(n) and not _dead(n):
			pairs.append([id, int(e["hp_q"])])
	var key := "hash_ok" if SnapshotCodec.fingerprint(pairs) == int(_pending_hash["hash"]) else "hash_diff"
	counters[key] = int(counters[key]) + 1
	_pending_hash = {}
	_diff_streak = _diff_streak + 1 if key == "hash_diff" else 0
	if resync_after > 0 and _diff_streak >= resync_after:
		_diff_streak = 0   # une demande par série ; l'hôte borne aussi leur fréquence
		counters["resync_requests"] = int(counters["resync_requests"]) + 1
		resync_needed.emit()


## Débordement : période d'instantané mesurée = plus petit écart (ticks) des PERIOD_WINDOW derniers instantanés (une
## perte allonge un écart, jamais le plus petit) ; le délai d'interpolation vaut au moins 2 périodes.
func _note_period(gap: int) -> void:
	if gap <= 0 or gap > 60:
		return
	_gaps.append(gap)
	if _gaps.size() > PERIOD_WINDOW:
		_gaps.pop_front()
	delay_ticks = maxf(_pvp_delay_ms / TICK_MS, 2.0 * float(_gaps.min()))


## Arrêt d'interpolation d'une réplique de héros : le tick d'affichage `t` a dépassé son dernier état reçu, elle est
## tenue sur place jusqu'au prochain instantané (pas d'extrapolation). Compte les arrêts (`interp_stalls`) et leurs
## ticks (`interp_stall_ticks`) ; mesure seulement.
func _note_stall(e: Dictionary, t: float) -> void:
	var buf := e["buf"] as InterpolationBuffer
	var starved := not buf.is_empty() and t > float(buf.latest_tick())
	if starved:
		counters["interp_stall_ticks"] = int(counters.get("interp_stall_ticks", 0)) + 1
		if not bool(e.get("starved", false)):
			counters["interp_stalls"] = int(counters.get("interp_stalls", 0)) + 1
	e["starved"] = starved


## Place les répliques au tick d'affichage (`interp_delay_ms` en arrière de l'hôte). À appeler à chaque tick.
func process(delta: float, now_ms: int) -> void:
	if not clock.is_synced():
		return
	var t := clock.render_tick(now_ms, delay_ticks)
	for slot: int in _heroes:
		if slot == predicted_slot:
			continue   # héros prédit : il se déplace lui-même (E19)
		var e: Dictionary = _heroes[slot]
		_note_stall(e, t)
		_place(e["node"], e["buf"], t, delta)
		_release_frames(slot, e["node"], t)
	for id: int in _entities:
		var e: Dictionary = _entities[id]
		if e["kind"] == "enemy":
			_place(e["node"], e["buf"], t, delta)
			if bool(e["boss"]) and is_instance_valid(e["node"]):
				(e["node"] as Node).set("_state_time", float((e["node"] as Node).get("_state_time")) + delta)


## Marionnette : donne au héros `node` les trames de l'emplacement `slot` arrivées au tick d'affichage `t` (son pas de
## physique, juste après, les joue).
func _release_frames(slot: int, node: Variant, t: float) -> void:
	var q: Array = _puppet_frames.get(slot, [])
	if q.is_empty() or not is_instance_valid(node):
		return
	while not q.is_empty() and float(q[0][0]) <= t:
		(node as Node).call("submit_puppet_frame", q.pop_front()[1])


## Trames E_FRAMES de l'emplacement `slot`, la dernière datée du tick `last_tick` de l'hôte. Ignorées pour le héros
## prédit de ce poste (il joue les siennes) ou un héros inconnu.
func _queue_frames(slot: int, last_tick: int, bytes: PackedByteArray) -> void:
	var h := hero(slot)
	if slot == predicted_slot or h == null or not h.has_method("submit_puppet_frame"):
		return
	var frames: Array = InputChannel.decode(bytes)
	if frames.is_empty():
		return
	h.set("puppet", true)
	var q: Array = _puppet_frames.get_or_add(slot, [])
	var newest := int(q[q.size() - 1][0]) if not q.is_empty() else -1
	for i in frames.size():
		var at := last_tick - (frames.size() - 1 - i)
		if at > newest:
			q.append([at, frames[i]])
	while q.size() > PUPPET_QUEUE_MAX:
		q.pop_front()


## Vrai si le héros de `slot` rejoue lui-même ses gestes (marionnette).
func is_puppet(slot: int) -> bool:
	var h := hero(slot)
	return h != null and bool(h.get("puppet"))


func _place(n: Variant, buf: InterpolationBuffer, t: float, delta: float) -> void:
	if not is_instance_valid(n) or _dead(n) or not buf.sample_at(t):
		return
	var node := n as Node3D
	var before := node.global_position
	node.global_position = buf.pos
	# Saut (téléportation, réapparition) : posé sans vitesse, pas de course d'animation
	node.set("velocity", (buf.pos - before) / maxf(delta, 0.0001) if before.distance_to(buf.pos) < snap_m else Vector3.ZERO)
	var body := node.get("body") as Node3D
	if body != null:
		body.rotation.y = buf.yaw


# --- Événements -----------------------------------------------------------------------------------

## Applique le lot d'événements du tick `tick` : coups (`hits`) et événements (`events`).
func on_events(tick: int, hits: PackedByteArray, events: Array, live := true) -> void:
	for ev: Variant in events:
		if not EventBatch.valid(ev):
			counters["bad_events"] = int(counters["bad_events"]) + 1
			continue
		_apply_event(ev, live)
	for h: Dictionary in EventBatch.unpack_hits(hits, bounds):
		_apply_hit(h)
	_last_event_tick = maxi(_last_event_tick, tick)
	counters["replicas_max"] = maxi(int(counters["replicas_max"]), _entities.size())
	_compare_hash()


func _apply_event(a: Array, live := true) -> void:
	match int(a[0]):
		EventBatch.E_ENEMY:
			_spawn_enemy(int(a[1]), int(a[2]), a[3], float(a[4]), bool(a[5]), str(a[6]), str(a[7]), float(a[8]),
				int(a[9]) if a.size() > 10 else 0, float(a[10]) if a.size() > 10 else 1.0)
		EventBatch.E_GONE:
			_gone(int(a[1]))
		EventBatch.E_KILL:
			var victim := entity(int(a[1]))
			if victim != null and not _dead(victim):
				match int(a[3]):
					EventBatch.KILL_HIT:
						Combat.events().killed.emit(victim, node_of(int(a[2])))   # gerbe de mort, son (écouteurs locaux)
						if victim.has_method("_die"):
							victim.call("_die", true)
					EventBatch.KILL_FUSE:   # mèche du Pétard : il explose ici aussi (effet, son ; les dégâts restent à l'hôte)
						if victim.has_method("_explode"):
							victim.call("_explode", (victim as Node3D).global_position, false)
						if victim.has_method("_die"):
							victim.call("_die", false)
					_:
						if victim.has_method("_die"):
							victim.call("_die", false)
		EventBatch.E_FRAMES:
			_queue_frames(int(a[1]), int(a[2]), a[3])
		EventBatch.E_SHOT:
			_shot(int(a[1]), a[2], a[3], float(a[4]), float(a[5]), str(a[6]), float(a[7]), bool(a[8]))
		EventBatch.E_GEM:
			var gem := XpGemScript.new() as Node3D
			gem.set("value", int(a[3]))
			gem.position = a[2]
			_add(int(a[1]), gem, "gem")
		EventBatch.E_LOOT:
			var loot := LootScript.new() as Node3D
			loot.set("resource", str(a[3]))
			loot.set("value", int(a[4]))
			loot.set("slot", int(a[5]))
			loot.position = a[2]
			_add(int(a[1]), loot, "loot")
		EventBatch.E_HERO:
			var h := hero(int(a[1]))
			var sig: String = EventBatch.HERO_SIGNALS[int(a[2])]
			if int(a[2]) == EventBatch.HERO_LEFT:
				hero_left(int(a[1]))
			elif int(a[2]) == EventBatch.HERO_TRANSFORM:
				if h != null and h.has_method("apply_replica_transformation") and a[3] is String:
					h.call("apply_replica_transformation", str(a[3]))   # aura, taille, bannière (E13d)
			elif (int(a[1]) == predicted_slot or is_puppet(int(a[1]))) and PREDICTED_GESTURES.has(int(a[2])):
				pass   # déjà joué ici : au tick de l'entrée (E19), ou rejoué par la marionnette d'après ses trames
			elif h != null and h.has_signal(sig):
				match sig:
					"attacked":
						h.emit_signal(sig, int(a[3]) if a[3] is int else 0)
					"dashed":
						h.emit_signal(sig, a[3] if a[3] is Vector3 else Vector3.FORWARD)
					"special_attack":
						h.emit_signal(sig, str(a[3]) if a[3] is String else "")
					_:
						h.emit_signal(sig)
		EventBatch.E_BOSS:
			var b := entity(int(a[1]))
			if b != null:
				# L'état vient de l'instantané (affiché au même retard que la position) ; l'événement, arrivé plus tôt, ne
				# pose que l'attaque et sa préparation (un E_BOSS ancien ne remet jamais l'état en arrière)
				b.set("_attack", str(a[3]))
				b.set("_windup", float(a[4]))
		EventBatch.E_STATUS:
			apply_status(int(a[1]), int(a[2]), int(a[3]), int(a[4]), int(a[5]), int(a[6]), int(a[7]), int(a[8]),
				int(a[9]), live)
		EventBatch.E_EVT:
			if is_instance_valid(events_mirror):
				events_mirror.call("apply", str(a[1]), a[2])
		EventBatch.E_POI:
			if not _entities.has(int(a[1])) and is_instance_valid(events_mirror):
				var poi := EventPoiScript.new() as Area3D
				var pk := str(a[4])
				poi.name = {"altar": "EventAltar", "merchant": "EventMerchant", "rift": "RiftPortal"}[pk]
				poi.set("director", events_mirror)
				poi.set("title", str(a[3]))
				poi.set("prompt_method", pk + "_prompt")
				poi.set("interact_method", "noop")   # Interagir part dans la trame du héros : l'hôte décide
				poi.set("accent", a[5])
				poi.set("pedestal", bool(a[6]))
				poi.position = a[2]
				_add(int(a[1]), poi, "poi")
				if pk == "rift":
					poi.add_child(EventMirrorScript.portal_visual())
					Audio.play("rift_open", poi.global_position)
					preload("res://src/gameplay/events/rift_director.gd").play_portal_hum(poi)
				events_mirror.call("attach_poi", poi, pk)
		EventBatch.E_FX:
			if is_instance_valid(root) and a.size() == 3:
				BossImpactFx.replay(root, str(a[1]), a[2])   # impact ou onde d'un boss, rejoué ici (secousse locale)
			elif is_instance_valid(root):
				FxScript.ring(root, a[2], float(a[3]), a[4], float(a[5]))   # rejoué ici, jamais un nœud réseau
		EventBatch.E_DECO:
			if not _entities.has(int(a[1])):
				var deco := WorldProps.build(a[2])
				_add(int(a[1]), deco, "deco")
				deco.global_transform = a[3]
				deco.visible = bool(a[4])
		EventBatch.E_XF:
			for u: Dictionary in WorldProps.unpack_updates(a[1], bounds):
				var d := entity(int(u["id"])) as Node3D
				if d == null or _entities[int(u["id"])]["kind"] != "deco":
					continue
				d.global_transform = u["xf"]
				d.visible = bool(u["visible"])
				if float(u["alpha"]) >= 0.0:
					WorldProps.set_alpha(d, float(u["alpha"]))
		EventBatch.E_HAZARD:
			if not _entities.has(int(a[1])):
				var hz := HazardScript.new() as Node3D
				hz.set("radius", float(a[3]))
				hz.set("warn_time", float(a[4]))
				hz.set("duration", float(a[5]))
				hz.set("burst_damage", 1.0 if bool(a[6]) else 0.0)   # forme seulement : Combat ne touche que chez l'hôte
				hz.set("dps", 0.0)
				hz.set("color", a[7])
				hz.set("active_alpha", float(a[8]))
				hz.set("_t", float(a[9]))
				hz.set("sound", str(a[10]))
				hz.position = a[2]
				_add(int(a[1]), hz, "hazard")
		EventBatch.E_EGG:
			if not _entities.has(int(a[1])):
				var egg := EggScript.new() as Node3D
				egg.call("setup", {"size": float(a[3]), "egg_radius": float(a[4]), "hatch_time": float(a[5])},
					WorldProps.build(a[7]))
				egg.set("_age", float(a[6]))
				egg.position = a[2]
				_add(int(a[1]), egg, "egg")
				(egg as CollisionObject3D).collision_layer = 0   # rien à toucher ni à contourner chez l'invité
				(egg as CollisionObject3D).collision_mask = 0
		EventBatch.E_DOWNS:
			if is_instance_valid(server) and server.has_method("apply_remote_downs"):
				server.call("apply_remote_downs", a[1])
		EventBatch.E_PVP, EventBatch.E_PVP_EVT:
			# Débordement (lot 10) : état et événements du mode, rangés dans le miroir du directeur de l'invité
			var pvp: Variant = wave_manager.get("versus_mirror") if is_instance_valid(wave_manager) else null
			if pvp is Node and int(a[0]) == EventBatch.E_PVP:
				(pvp as Node).call("apply_state", PvpStateCodec.decode(a[1]))
			elif pvp is Node:
				(pvp as Node).call("apply_event", str(a[1]), a[2])
		EventBatch.E_TEAM:
			if is_instance_valid(server) and server.has_method("apply_remote_team"):
				server.call("apply_remote_team", a[1])
		EventBatch.E_MARKER:
			var mk := entity(int(a[1]))
			if mk == null:
				mk = MarkerScript.new() as Node3D
				mk.call("setup", a[3], float(a[4]))
				(mk as Node3D).position = a[2]
				_add(int(a[1]), mk as Node3D, "marker")
			mk.call("set_progress", float(a[5]), bool(a[6]))


func _spawn_enemy(id: int, kind: int, pos: Vector3, max_hp: float, elite: bool, affix: String, affix2: String,
		mult: float, pvp := 0, scale := 1.0) -> void:
	if _entities.has(id) or not is_instance_valid(root):
		return
	var path: String = EventBatch.SCENES[kind]
	if not _scenes.has(path):
		_scenes[path] = load(path) if ResourceLoader.exists(path) else null
	var ps := _scenes[path] as PackedScene
	if ps == null:
		return
	var n := ps.instantiate() as Node3D
	n.set("health_multiplier", mult)
	n.set("is_elite", elite)
	n.set("affix", affix)
	n.set("affix2", affix2)
	n.position = pos
	if pvp != 0:
		_tag_pvp_enemy(n, pvp, scale)
	var boss := path.contains("/bosses/")
	_add(id, n, "enemy", boss)
	if pvp != 0:
		_color_pvp_bar(n, EventBatch.enemy_pvp_sender(pvp))
	n.set("max_health", max_hp)
	n.set("health", max_hp)
	if n is CollisionObject3D:
		(n as CollisionObject3D).collision_layer = 0   # une réplique ne bouscule rien chez l'invité
		(n as CollisionObject3D).collision_mask = 0
	if boss and is_instance_valid(wave_manager) and wave_manager.has_signal("boss_spawned"):
		wave_manager.emit_signal("boss_spawned", n)   # barre de boss du HUD
		n.emit_signal("boss_health_changed", max_hp, max_hp)


## Monstre du Débordement vu de l'invité : mêmes métas que chez l'hôte (`wave_manager.gd > _tag_versus_enemy`), posées
## AVANT l'entrée dans l'arbre (la taille du mini-boss est lue au `_ready`).
func _tag_pvp_enemy(n: Node3D, pvp: int, scale: float) -> void:
	var sender := EventBatch.enemy_pvp_sender(pvp)
	if sender != "":
		n.set_meta("pvp_sent_by", sender)
	if pvp & EventBatch.ENEMY_PVP_MINIBOSS:
		n.set_meta("pvp_miniboss", true)
	if not is_equal_approx(scale, 1.0):
		n.set_meta("visual_scale_mult", scale)


## Barre de vie sans le rouge du corps à corps, à la couleur de l'envoyeur (`pvp.json > enemy_bar`) : la lit le miroir
## du mode, comme le directeur la donne chez l'hôte.
func _color_pvp_bar(n: Node3D, sender: String) -> void:
	var bar := n.get_node_or_null(^"HealthBar3D")
	var mirror: Node = wave_manager.get("versus_mirror") if is_instance_valid(wave_manager) else null
	if bar != null and bar.has_method("set_colors") and mirror != null and mirror.has_method("enemy_bar_colors"):
		bar.call("set_colors", mirror.call("enemy_bar_colors", sender))


func _shot(id: int, pos: Vector3, dir: Vector3, speed: float, size: float, type: String, life: float, reflected: bool) -> void:
	var p := entity(id) as Node3D
	# Le monde est montré `interp_delay_ms` en arrière : l'orbe part d'autant plus loin derrière (sinon ~1 m devant
	# le Tireur), puis vole seule
	pos -= dir * speed * delay_ticks / 60.0
	if p == null:
		p = ProjectileScript.new() as Node3D
		p.set("size", size)
		p.set("damage_type", type)
		p.position = pos
		_add(id, p, "shot")
	else:
		p.global_position = pos
	p.set("direction", dir)
	p.set("speed", speed)
	p.set("lifetime", life)
	p.set("reflected", reflected)


## Reconnexion (plan multijoueur E26) : retire toutes les répliques d'entités ; l'image complète de l'hôte suit. Les
## héros restent (leurs nœuds sont ceux de l'arène).
func reset_entities() -> void:
	for id: int in _entities.keys():
		var n: Variant = (_entities[id] as Dictionary)["node"]
		if is_instance_valid(n):
			(n as Node).queue_free()
	_entities.clear()
	_pending_hash = {}
	_last_event_tick = -1


## Image complète de l'hôte (reconnexion E26, écarts d'empreinte audit point 51) : toutes les répliques d'entités sont
## reconstruites d'après l'état de l'hôte au tick `tick` ; leurs PV suivent au prochain instantané.
func apply_image(tick: int, image: Array) -> void:
	reset_entities()
	_diff_streak = 0
	counters["images"] = int(counters["images"]) + 1
	on_events(tick, PackedByteArray(), image, false)


func _add(id: int, n: Node3D, kind: String, boss := false) -> void:
	if kind in ["deco", "hazard", "egg", "marker", "poi"]:
		counters["decor"] = int(counters["decor"]) + 1   # décor de combat reçu (mesure E17)
	_entities[id] = {"node": n, "kind": kind, "boss": boss, "buf": InterpolationBuffer.new(), "hp_q": 65535}
	n.set_meta(&"net_ref", id)   # signal de coop : l'invité désigne à l'hôte ce qu'il marque (`NetSession.ref_of_node`)
	root.add_child(n)


func _gone(id: int) -> void:
	var e: Dictionary = _entities.get(id, {})
	_entities.erase(id)
	if e.is_empty() or not is_instance_valid(e["node"]):
		return
	var n: Node = e["node"]
	if e["kind"] == "enemy" and _dead(n):
		return   # animation de mort en cours : elle libère le nœud
	if e["kind"] == "poi" and n.name == &"RiftPortal":
		Audio.play("rift_close", (n as Node3D).global_position)
		FxPortalScript.release(n)   # même fermeture que chez l'hôte (le vortex se résorbe)
	if e["kind"] == "deco" and n is MeshInstance3D and TelegraphDecal.is_decal((n as MeshInstance3D).material_override):
		TelegraphDecal.burn_out(n as Node3D)   # marque d'attaque de boss : même fin que chez l'hôte (2026-12-08)
		return
	n.queue_free()


func _apply_hit(h: Dictionary) -> void:
	var target := node_of(int(h["target"]))
	if target == null or not target.is_inside_tree():
		return
	var flags := int(h["flags"])
	var p: RefCounted = DamagePacket.make(float(h["amount"]), h["origin"], 0.0)
	p.type = str(h["type"])
	p.is_crit = flags & EventBatch.HIT_CRIT != 0
	p.area = flags & EventBatch.HIT_AREA != 0
	p.soft = flags & EventBatch.HIT_SOFT != 0
	p.team = "hero" if flags & EventBatch.HIT_HERO_TEAM != 0 else "enemy"
	p.final_damage = int(h["amount"])
	p.attacker_slot = EventBatch.attacker_of(flags)   # affichage seulement (pas de `source` : rien de gameplay ici)
	Combat.events().damage_taken.emit(p, target)   # chiffres, étincelles, entaille (Feedback), sons
	if p.is_crit:
		Combat.events().crit.emit(p, target)
	if target.has_method("_flash") and not target.is_in_group("player"):
		target.call("_flash", p.is_crit)
	if target.has_method("play_hit_squash"):
		target.call("play_hit_squash", p)


# --- HUD et fin -----------------------------------------------------------------------------------

## État de la partie reçu de l'hôte : horloge, phase, vague, éliminations (le HUD de l'invité lit ces valeurs et ces
## signaux comme en solo).
## `break_s`, `waiting` : pause en cours (WaveManager.break_status de l'hôte), montrée par le HUD de l'invité ;
## `bonus_s` : surplus de pause à plusieurs de l'hôte (horloge de rythme, temps de partie affiché).
func apply_status(tick: int, phase: int, wave: int, total: int, kills: int, streak := 0, break_s := -1,
		waiting := 0, bonus_s := 0, live := true) -> void:
	if not is_instance_valid(server):
		return
	server.set("tick", tick)
	if "break_bonus_ticks" in server:
		server.set("break_bonus_ticks", clampi(bonus_s, 0, 86400) * 60)
	if is_instance_valid(wave_manager) and "mirror_break" in wave_manager:
		wave_manager.set("mirror_break", [clampi(break_s, -1, 3600), waiting & 0x1E])
		if "_boss_is_final" in wave_manager:
			wave_manager.set("_boss_is_final", (waiting & EventBatch.STATUS_FINAL_BOSS) != 0)
		if wave_manager.has_method("mirror_gates"):
			wave_manager.call("mirror_gates", (waiting >> EventBatch.STATUS_GATES_SHIFT) & 0xFFFFFFFF)
	if server.get("streak") != null and int(server.get("streak")) != streak:
		server.set("streak", streak)
		server.emit_signal("streak_changed", streak, MatchMath.streak_damage_bonus(streak))
	if int(server.get("phase")) != phase:
		server.set("phase", phase)
		server.emit_signal("phase_changed", phase)
		if live and phase == MatchServerScript.Phase.BOSS:
			_play_boss_spawn()
	if int(server.get("kills")) != kills:
		server.set("kills", kills)
		server.emit_signal("kills_changed", kills)
	if is_instance_valid(wave_manager) and int(wave_manager.get("current_wave")) != wave and wave > 0:
		var next_wave := wave > int(wave_manager.get("current_wave"))
		wave_manager.set("current_wave", wave)
		if live and next_wave and phase == MatchServerScript.Phase.WAVE:
			Audio.play("wave_start")
			if wave == 1:
				Audio.play("stage_start")
		wave_manager.emit_signal("wave_started", wave, total)


## L'hôte annonce les entités avant l'état de la vague. Le premier boss est le principal,
## ce qui donne un seul son une fois, même quand plusieurs jumeaux arrivent dans le lot.
func _play_boss_spawn() -> void:
	for entry: Dictionary in _entities.values():
		var boss: Variant = entry["node"]
		if bool(entry["boss"]) and is_instance_valid(boss) and not _dead(boss):
			Audio.play("boss_spawn", (boss as Node3D).global_position)
			return


## Fin de partie annoncée par l'hôte : le serveur local prend le résultat et l'écran de fin s'affiche (E16b).
func end(outcome: int, result: String, reason: String) -> void:
	if not is_instance_valid(server) or int(server.get("outcome")) != 0:
		return
	server.set("outcome", outcome)
	server.set("result", result)
	server.set("defeat_reason", reason)
	server.set("phase", 4)   # MatchServer.Phase.OVER
	server.set_meta(&"online_match", true)
	server.emit_signal("match_ended", outcome, result, reason)


## Niveau et XP du héros de ce poste, envoyés par l'hôte (barre d'XP du HUD).
func apply_slot_state(slot: int, state: Dictionary) -> void:
	if is_instance_valid(server) and server.has_method("apply_remote_state"):
		server.call("apply_remote_state", slot, state)   # relances, portefeuille, forge (E16)
	var h := hero(slot)
	if h == null:
		return
	if state.get("level") is int:
		h.set("level", int(state["level"]))
	if state.get("xp") is int and state.get("needed") is int and h.has_signal("xp_changed"):
		h.emit_signal("xp_changed", int(state["xp"]), int(state["needed"]), int(h.get("level")))
