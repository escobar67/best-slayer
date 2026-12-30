extends Node
## Directeur du mode Débordement (GDD multijoueur-pvp.md D2, D5 ; audit `pvp-equilibrage-objets-rancune-2026-12-13.md`) :
## tient la partie PvP par-dessus le directeur de vagues. Serveur seul (`Rng.is_authority()`).
##
## - Moitiés : chaque monstre porte la méta `pvp_zone` (« rouge » / « bleu ») et ne vise que les héros présents dans sa
##   zone (`enemy_base.gd > _find_target`). Les vagues sont tirées une fois et posées en miroir (`wave_manager.gd`).
## - Fanaux : débordement (F-P9) chaque tick, coups des héros adverses (F-P10, `fanal.gd`), coque d'ouverture.
## - Brèches : calendrier de `pvp.json > modes.debordement > breaches` ; hors Brèche, les héros ne se touchent pas
##   (`PvpHeroCombat.duels_open`) ; à la fermeture, un envahisseur a `return_grace_s` s pour rentrer, puis il est renvoyé
##   devant son Fanal (pas de mort).
## - Rancune et envois : `PvpMatchState` (gains par kill avec fraîcheur, vague propre, prix × s(w), plafonds, rattrapage
##   et prime). Un envoi fait apparaître ses monstres au bord de la moitié adverse, renforcés selon le palier de
##   l'envoyeur ; un monstre envoyé ne rapporte pas de Rancune, seulement la prime à l'équipe visée.
## - Fin : Fanal à 0 = défaite de son équipe ; mort subite à `end.sudden_death_s` (débordement ×2, réapparitions
##   ×1,5) ; à `end.timeout_s`, le Fanal le plus haut en % gagne.
##
## Exemple : var d := DebordementDirector.new(); arena.add_child(d); d.setup(wave_manager, server, layout_node, 30.0)

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const MatchState := preload("res://src/gameplay/pvp/pvp_match_state.gd")
const MatchStats := preload("res://src/gameplay/pvp/pvp_match_stats.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const PvpEconomy := preload("res://src/gameplay/pvp/pvp_economy.gd")
const CentreBoss := preload("res://src/gameplay/pvp/centre_boss.gd")
const Fx := preload("res://src/core/fx.gd")
const PoisonedGift := preload("res://src/gameplay/pvp/poisoned_gift.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const HeavyCurseFx := preload("res://src/vfx/heavy_curse_fx.gd")
const FogCurseFx := preload("res://src/vfx/fog_curse_fx.gd")
const BotBrain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const MinibossArrival := preload("res://src/vfx/pvp_miniboss_arrival.gd")

## Brèches ouvertes, fermées ou annoncées : `warn` vrai pendant l'annonce.
signal breaches_changed(open: bool, warn: bool)
## Résultat d'une demande d'envoi (`reason` : locked, cap, full, funds, cooldown, active, unknown).
signal send_resolved(team: String, kind: String, ok: bool, reason: String)
## Envoi parti de `team` vers l'autre moitié.
signal send_launched(team: String, kind: String, units: int)
## Malédiction `kind` posée (`active` vrai) ou levée sur l'équipe `team`, envoyée par `sender`.
signal curse_changed(team: String, kind: String, active: bool, sender: String)
## Cadeau empoisonné ouvert par `hero` : `outcome` = {"gold": n} ou {"petards": n} ; ou explosé (`outcome` = {}).
signal gift_resolved(team: String, outcome: Dictionary, exploded: bool)
## Envoi cher en attente de la confirmation d'un allié (D5 anti-sabotage, CA-P17) : `pending` = {kind, affix, by,
## price, asked_at, until} ou {} quand l'attente est levée (confirmée, expirée, refusée).
signal send_pending_changed(team: String, pending: Dictionary)
## Champion parti de `team` : son affixe est annoncé aux deux équipes (D5).
signal send_affix_announced(team: String, kind: String, affix: String)
## Rancune gagnée par `team` (kills, vague propre, prime, boss) : retour visuel du HUD.
signal rancune_gained(team: String, amount: float)
## Un mini-boss envoyé par `sender` sortira de terre chez `target` au point `pos`, dans `delay_s` secondes (lot 8).
signal miniboss_incoming(sender: String, target: String, pos: Vector3, delay_s: float)
## Mort subite commencée.
signal sudden_death_started
## Partie jouée jusqu'au bout : `winner` = « rouge », « bleu » ou « » (nul).
signal decided(winner: String, reason: String)

var wave_manager: Node
var server: Node
## Nœud de géométrie (`debordement_layout.gd`) : Fanaux et Brèches.
var layout_node: Node
## Réglages : `pvp.json > modes.debordement` et `arena_debordement.json > layout`.
var deb: Dictionary = {}
var layout: Dictionary = {}
var waves_cfg: Dictionary = {}
## Demi-côté jouable de la cour (m).
var half := 30.0
## Compteurs économiques de la partie.
var state: RefCounted
## Décalage d'horloge (s) pour les essais : la partie commence comme si `clock_offset_s` secondes étaient passées
## (Brèches, ouvertures d'envois, mort subite). Jamais lu en partie normale (0).
var clock_offset_s := 0.0
## Équipes pilotées par l'IA d'envoi (bots seuls dans leur équipe : scène d'essai).
var auto_send_teams: Array[String] = []
## Équipe du joueur de ce poste à défaut de héros local connu (scène sans joueur) ; lire `local_team_now()`.
var local_team := "rouge"
var sudden := false
var winner := ""
var finished := false
## Raison de la fin de partie (« fanal », « timeout » ; « » tant qu'elle n'est pas décidée) : lue par l'écran de fin.
var end_reason := ""
## Bilan pour l'écran de fin PvP (`pvp_match_stats.gd`) : dégâts aux héros par emplacement, Rancune et envois par équipe.
var stats: RefCounted = MatchStats.new()
var _hp_seen := {}

var _breach := {"open": false, "warn": false, "index": -1}
var _return_at := -1.0
var _send_index := {"rouge": 0, "bleu": 0}
## Heure du dernier envoi décidé par l'IA d'envoi de chaque équipe de bots (cadence `bots.send.min_interval_s`).
var _auto_last := {"rouge": -INF, "bleu": -INF}
## Envois déjà faits par l'IA d'envoi de chaque équipe (position dans la suite tournante `bots.send.rotation`).
var _auto_count := {"rouge": 0, "bleu": 0}
## Numéro de la Brèche pendant laquelle l'IA d'envoi a lancé sa Chair lourde (une seule par Brèche) ; −1 : aucune.
var _auto_heavy_breach := {"rouge": -1, "bleu": -1}
## Dernier envoi de chaque équipe (s) : recharge d'équipe `troll_cooldown_s` entre deux envois (D5).
var _last_send := {"rouge": -INF, "bleu": -INF}
## Dernier départ de chaque envoi par équipe ({équipe: {kind: horloge}}) : recharge propre (mini-boss, lot 8).
var _last_kind := {"rouge": {}, "bleu": {}}
var _wave_track := {}
var _tier_timer := 0.0
## Fanaux tombés : équipe → horloge de la chute. Décidé par `Rules.fall_verdict` (fenêtre de nul `end.draw_window_s`).
var _fallen := {}
## Boss commun du centre (`centre_boss.gd`).
var centre_boss: Node
## Malédictions en cours : équipe → {kind: {"until": s, "sender": équipe}} (GDD D5).
var curses := {"rouge": {}, "bleu": {}}
## Cadeaux posés : [{node, target, sender, until, tier}].
var _gifts: Array = []
var _gifts_opened := 0
## Envois en attente de confirmation : équipe → {kind, affix, by, price, asked_at, until, bot_at}.
var _pending := {}
## Dernière Rancune lue par équipe : `rancune_gained` part quand elle monte.
var _rancune_seen := {"rouge": 0.0, "bleu": 0.0}

const HEAVY_SOURCE := "pvp_curse_heavy"
## Méta d'un monstre envoyé déjà retiré du compteur d'envoyés vivants.
const SENT_RELEASED := "pvp_sent_released"
## Méta d'un monstre de vague déjà retiré du suivi de sa vague (vague propre).
const WAVE_RELEASED := "pvp_wave_released"


## Cadence (Hz) à laquelle la pression des moitiés est poussée aux Fanaux (présentation seulement).
const PRESSURE_HZ := 5.0
var _pressure_timer := 0.0

## Branche le directeur sur la partie. Les Fanaux viennent de `p_layout_node.fanaux`.
func setup(p_wave_manager: Node, p_server: Node, p_layout_node: Node, p_half: float) -> void:
	wave_manager = p_wave_manager
	server = p_server
	layout_node = p_layout_node
	half = p_half
	name = "DebordementDirector"
	add_to_group("pvp_director")
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	deb = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	layout = GameData.get_domain("arena_debordement").get("layout", {})
	waves_cfg = GameData.get_domain("arena_waves")
	state = MatchState.new(deb, waves_cfg)
	for team: String in Rules.TEAMS:
		var f: Node = fanal(team)
		if f != null:
			f.set("clock", clock)
			f.set("defended", _is_defended.bind(team))
			f.set("breach_open", breach_open)
			f.connect("destroyed", _on_fanal_destroyed)
	PvpHeroCombat.duels_open = false
	Combat.events().killed.connect(_on_killed)
	Combat.events().hit_landed.connect(_on_hit_landed)
	centre_boss = CentreBoss.new()
	add_child(centre_boss)
	centre_boss.call("setup", self)
	centre_boss.connect("defeated", func(boss_winner: String, _damage: Dictionary, _reward: Dictionary) -> void:
		stats.call("add_boss", boss_winner))


func _exit_tree() -> void:
	PvpHeroCombat.reset_match_state()
	if Combat.events().killed.is_connected(_on_killed):
		Combat.events().killed.disconnect(_on_killed)
	if Combat.events().hit_landed.is_connected(_on_hit_landed):
		Combat.events().hit_landed.disconnect(_on_hit_landed)


## Bilan de l'écran de fin : coup d'un héros sur un héros adverse (dégâts bornés à la vie qu'il lui restait : le coup
## fatal ne gonfle pas le total) ou sur le Fanal adverse (PV retirés, F-P10).
func _on_hit_landed(packet: RefCounted, target: Object) -> void:
	if finished or not is_instance_valid(server) or not (target is Node):
		return
	var src := packet.get("source") as Node
	if src == null or not is_instance_valid(src) or team_of(src) == "":
		return
	var slot := int(server.call("slot_of_hero", src))
	var dealt := int(packet.get("final_damage"))
	if PvpHeroCombat.is_duel(packet, target):
		var id := (target as Node).get_instance_id()
		var before := float(_hp_seen.get(id, float(dealt)))
		stats.call("add_hero_damage", slot, mini(dealt, ceili(before)))
		_hp_seen[id] = maxf(before - float(dealt), 0.0)
	elif dealt > 0 and target == fanal(Rules.other(team_of(src))):
		stats.call("add_fanal_damage", slot, Rules.hero_hit_loss(_is_defended(Rules.other(team_of(src))), deb))


## Vie de chaque héros au début du tick (pour borner les dégâts comptés au bilan).
func _note_hero_health() -> void:
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and (h as Node).get("health") != null:
			_hp_seen[(h as Node).get_instance_id()] = float((h as Node).get("health"))


## Abandon du joueur local en partie locale (menu pause) : la partie se termine, l'équipe adverse l'emporte et
## l'écran de fin dit « Partie abandonnée ».
func abandon_local() -> void:
	_finish(Rules.other(local_team_now()), "abandoned")


## Horloge du mode (s) : celle de la partie, plus le décalage d'essai.
func clock() -> float:
	var t: float = float(server.call("pace_clock")) if is_instance_valid(server) else 0.0
	return t + clock_offset_s


## État des Brèches dans `ticks` ticks d'après l'horaire (forme de `Rules.breach_state`), calculé comme `clock()` le
## sera à ce tick-là (même division, pas d'addition de secondes : aucun tick d'écart à la frontière). L'hôte en ligne
## annonce ainsi chaque changement en avance, avec son tick d'effet (`host_replicator.gd > _watch_breach`).
func breach_ahead(ticks: int) -> Dictionary:
	if not is_instance_valid(server) or not ("tick" in server):
		return Rules.breach_state(clock(), deb)
	var bonus := int(server.get("break_bonus_ticks")) if "break_bonus_ticks" in server else 0
	var future := maxi(int(server.get("tick")) - bonus + maxi(ticks, 0), 0)
	return Rules.breach_state(float(future) / float(Engine.physics_ticks_per_second) + clock_offset_s, deb)


func fanal(team: String) -> Node:
	if layout_node == null:
		return null
	return (layout_node.get("fanaux") as Dictionary).get(team) as Node


func breach_open() -> bool:
	return bool(_breach.get("open", false))


## Secondes avant le prochain changement des Brèches (ouverture si fermées, fermeture si ouvertes).
func breach_seconds_left() -> float:
	var t := clock()
	return maxf(0.0, (float(_breach.get("closes_at", 0.0)) if breach_open() else float(_breach.get("next_open", 0.0))) - t)


## Index du boss commun que fera sortir la prochaine ouverture des Brèches (fermées), ou −1.
func next_breach_has_boss() -> int:
	if breach_open() or centre_boss == null:
		return -1
	var slot := Rules.centre_boss_slot(float(_breach.get("next_open", -100.0)), deb)
	return -1 if slot < 0 or (centre_boss.get("_spawned_slots") as Array).has(slot) else slot


func rancune(team: String) -> float:
	return float((state.get("rancune") as Dictionary).get(team, 0.0))


## Équipe du joueur de CE poste, lue sur son héros local (`is_local`) à chaque appel : jamais celle de l'hôte par
## défaut. Sans héros local d'équipe connue : `local_team`.
func local_team_now() -> String:
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h) and bool((h as Node).get("is_local")) and team_of(h) != "":
				return team_of(h)
	return local_team


## Couleur relative d'une équipe pour le joueur de ce poste (GDD D6 ; paire de La Fonderie) : froid = la mienne, cuivre = l'adverse.
func team_color(team: String) -> String:
	var colors: Dictionary = deb.get("colors", {})
	return str(colors.get("ally", "#BCD0E6")) if team == local_team_now() else str(colors.get("enemy", "#E8A25A"))


## Couleurs relatives des Fanaux (et de tout ce qui porte la couleur d'une équipe) pour le joueur de ce poste.
func apply_team_colors() -> void:
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		if f != null:
			f.call("set_ring_color", Color(team_color(team)))
	if layout_node != null and layout_node.has_method("set_team_view"):
		var mine := local_team_now()
		layout_node.call("set_team_view", mine, Color(team_color(mine)), Color(team_color(Rules.other(mine))))


## Couleurs de la barre de vie d'un monstre (`pvp.json > enemy_bar`) : jamais le rouge du corps à corps. Monstre des
## vagues (`sender` vide) : remplissage neutre ; envoi : couleur relative de l'équipe qui l'envoie (cuivre = l'adversaire).
## Exemple : `enemy_bar_colors("")` → {fill: #A89F92, trail: #EDE4D3, empty: #15131A}.
func enemy_bar_colors(sender: String) -> Dictionary:
	return Rules.enemy_bar_colors(deb, team_color(sender) if sender != "" else "")


## Lueur d'arrivée d'un envoi : couleur relative de l'équipe qui l'envoie.
func send_color(sender: String) -> String:
	return team_color(sender)


## Équipe d'un héros (« » si ce n'est pas un héros de PvP).
static func team_of(node: Object) -> String:
	if node == null or not is_instance_valid(node) or node.get("pvp_team") == null:
		return ""
	return str(node.get("pvp_team"))


# --- Héros -------------------------------------------------------------------------------------

## Place chaque héros devant le Fanal de son équipe (départ de partie).
func place_heroes(heroes: Array) -> void:
	var by_team := {"rouge": [], "bleu": []}
	for h: Variant in heroes:
		if is_instance_valid(h) and by_team.has(team_of(h)):
			(by_team[team_of(h)] as Array).append(h)
	for team: String in by_team:
		var list: Array = by_team[team]
		list.sort_custom(func(a: Node, b: Node) -> bool: return int(a.get("slot")) < int(b.get("slot")))
		var pts := Rules.spawn_points(team, list.size(), layout)
		for i in list.size():
			var hero := list[i] as Node3D
			hero.global_position = pts[i]
			var pivot := hero.get_node_or_null("CameraPivot") as Node3D
			if pivot != null:
				# caméra tournée vers le mur central (l'autre moitié en fond) : l'avant du pivot (−Z) tourné de θ regarde
				# (−sin θ, 0, −cos θ) ; −π/2 regarde +x (rouge, à x < 0), +π/2 regarde −x (bleu). Avant le 2026-12-15 les
				# signes étaient inversés : chaque joueur démarrait face à son propre Fanal.
				pivot.global_rotation.y = Rules.facing_wall_yaw(team)


## Point de réapparition d'un héros : devant son Fanal, à la place de son rang dans l'équipe.
func respawn_point(hero: Node) -> Vector3:
	var team := team_of(hero)
	if team == "":
		return Vector3(0.0, 0.1, 0.0)
	var mates: Array = _team_heroes(team, false)
	mates.sort_custom(func(a: Node, b: Node) -> bool: return int(a.get("slot")) < int(b.get("slot")))
	var pts := Rules.spawn_points(team, maxi(mates.size(), 1), layout)
	return pts[clampi(mates.find(hero), 0, pts.size() - 1)]


func _team_heroes(team: String, living_only: bool) -> Array:
	if not is_instance_valid(server):
		return []
	var list: Array = server.call("living_heroes") if living_only else server.call("heroes")
	return list.filter(func(h: Node) -> bool: return is_instance_valid(h) and team_of(h) == team)


## Défenseur vivant de `team` à moins de `defended_radius` m de son Fanal (F-P10).
func _is_defended(team: String) -> bool:
	var f := fanal(team) as Node3D
	if f == null:
		return false
	var r := float((deb.get("fanal", {}) as Dictionary).get("defended_radius", 8.0))
	for h: Node3D in _team_heroes(team, true):
		var d := h.global_position - f.global_position
		d.y = 0.0
		if d.length() < r:
			return true
	return false


## État du mode pour les invités d'une partie en ligne (lot 10 ; forme de `PvpStateCodec.blank`) : lu par
## `host_replicator.gd`, 5 fois par seconde, encodé par `pvp_state_codec.gd`. Lecture seule : ne change rien à la partie.
func net_state() -> Dictionary:
	var teams := {}
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		var active := {}
		for kind: String in (curses.get(team, {}) as Dictionary):
			active[kind] = curse_seconds_left(team, kind)
		var menu: Array = []
		for e: Dictionary in menu_entries(team):
			menu.append(str(e["reason"]))
		teams[team] = {"hp": float(f.get("health")) if is_instance_valid(f) else 0.0,
			"hp_max": float(f.get("max_health")) if is_instance_valid(f) else 0.0, "alive": weighted_alive(team),
			"rancune": rancune(team), "curses": active, "menu": menu}
	var boss_on: bool = centre_boss != null and bool(centre_boss.call("alive"))
	var boss_node: Node = centre_boss.get("boss") if boss_on else null
	return {"clock": clock(), "wave": int(wave_manager.get("current_wave")) if is_instance_valid(wave_manager) else 0,
		"zone_waves": {"rouge": int(wave_manager.call("zone_wave", "rouge")), "bleu": int(wave_manager.call("zone_wave", "bleu"))} \
			if is_instance_valid(wave_manager) else {},
		"threshold": overflow_threshold_now(), "sudden": sudden, "finished": finished, "breach_open": breach_open(),
		"breach_warn": bool(_breach.get("warn", false)), "breach_index": int(_breach.get("index", -1)),
		"breach_left": breach_seconds_left(), "next_boss": next_breach_has_boss(), "teams": teams,
		"boss": {"alive": boss_on, "hp": float(boss_node.get("health")) if boss_node != null else 0.0,
			"hp_max": float(boss_node.get("max_health")) if boss_node != null else 0.0,
			"damage": (centre_boss.get("damage") as Dictionary).duplicate() if centre_boss != null else {}},
		"winner": winner, "reason": end_reason}


# --- Boucle --------------------------------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if finished or not Rng.is_authority() or not is_instance_valid(server) or bool(server.call("is_over")):
		return
	if not bool(wave_manager.get("_match_started")):
		return
	var t := clock()
	_note_hero_health()
	state.call("advance_clock", t)
	_update_breaches(t)
	_update_overflow(t, delta)
	if _resolve_fallen():
		return
	_update_curses(t)
	_update_gifts(t)
	_update_pending(t)
	_watch_rancune()
	_tier_timer -= delta
	if _tier_timer <= 0.0:
		_tier_timer = 1.0
		_update_tiers()
		_auto_send(t)
	_check_end(t)


func _update_breaches(t: float) -> void:
	var b := Rules.breach_state(t, deb)
	var was_open := breach_open()
	var was_warn := bool(_breach.get("warn", false))
	_breach = b
	if bool(b["open"]) != was_open:
		_apply_respawn_mult()
	if bool(b["open"]) != was_open or bool(b["warn"]) != was_warn:
		if layout_node != null:
			layout_node.call("set_breaches", bool(b["open"]), bool(b["warn"]))
		PvpHeroCombat.duels_open = bool(b["open"])
		if was_open and not bool(b["open"]):
			_return_at = t + float((deb.get("breaches", {}) as Dictionary).get("return_grace_s", 3.0))
		breaches_changed.emit(bool(b["open"]), bool(b["warn"]))
		if centre_boss != null and bool(b["open"]) != was_open:
			centre_boss.call("on_breach", bool(b["open"]), float(b.get("opens_at", t)))
		if bool(b["open"]):
			Audio.play("pvp_breach_open")
			_breach_opened_items()
		elif was_open:
			Audio.play("pvp_breach_close")   # la herse retombe (lot 8)
		elif bool(b["warn"]):
			Audio.play("gate_announce")
	if _return_at >= 0.0 and t >= _return_at and not breach_open():
		_return_at = -1.0
		_send_invaders_home()


## Ouverture d'une Brèche : objets PvP qui y réagissent (Marchand de la Brèche, `pvp_item_behaviors.gd`).
func _breach_opened_items() -> void:
	if server == null or not server.has_method("heroes"):
		return
	for h: Node3D in server.call("heroes"):
		var fx: Variant = h.get("_pvp_fx")
		if fx != null:
			fx.call("on_breach_opened", server)


## Fin de Brèche : tout héros hors de sa moitié est renvoyé devant son Fanal (pas de mort).
func _send_invaders_home() -> void:
	if not is_instance_valid(server):
		return
	for h: Node3D in server.call("living_heroes"):
		var team := team_of(h)
		if team != "" and Rules.zone_of(h.global_position, layout) != team:
			h.global_position = respawn_point(h)
			if h is CharacterBody3D:
				(h as CharacterBody3D).velocity = Vector3.ZERO


## Secondes écoulées depuis le début de la mort subite (0 avant) : le seuil de débordement baisse avec elles.
func sudden_elapsed() -> float:
	if not sudden:
		return 0.0
	return maxf(0.0, clock() - float((deb.get("end", {}) as Dictionary).get("sudden_death_s", 1200.0)))


## Seuil de débordement en vigueur (`Rules.overflow_threshold`) : pour la jauge du HUD.
func overflow_threshold_now() -> float:
	return Rules.overflow_threshold(sudden_elapsed(), deb)


## Monstres vivants de la moitié `team`, pondérés (Élites, mini-boss : `overflow_weight`).
func weighted_alive(team: String) -> float:
	var total := 0.0
	for e: Node in get_tree().get_nodes_in_group("enemy"):
		if str(e.get_meta("pvp_zone", "")) != team or e.is_in_group("boss"):
			continue
		total += Rules.overflow_weight(bool(e.get("is_elite")), bool(e.get_meta("pvp_miniboss", false)), deb)
	return total


## Pression de la moitié `team` (`Rules.pressure`) : monstres vivants pondérés / seuil en vigueur.
func pressure(team: String) -> float:
	return Rules.pressure(weighted_alive(team), overflow_threshold_now())


## Présentation, sur tous les postes (hôte et clients) : chaque Fanal reçoit la pression de sa moitié, `PRESSURE_HZ`
## fois par seconde (la carotte monte avec elle).
func _process(delta: float) -> void:
	_pressure_timer -= delta
	if _pressure_timer > 0.0 or not is_inside_tree():
		return
	_pressure_timer = 1.0 / PRESSURE_HZ
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		if is_instance_valid(f) and f.has_method("set_pressure"):
			f.call("set_pressure", pressure(team))


func _update_overflow(t: float, delta: float) -> void:
	for team: String in Rules.TEAMS:
		var f := fanal(team)
		if f == null:
			continue
		var n := weighted_alive(team)
		var loss := Rules.overflow_loss_per_s(n, sudden, deb, sudden_elapsed())
		if loss > 0.0:
			f.call("lose", loss * delta, t)


func _update_tiers() -> void:
	var fr := fanal("rouge")
	var fb := fanal("bleu")
	if fr == null or fb == null:
		return
	state.call("update_tiers", float(fr.call("ratio")) * 100.0, float(fb.call("ratio")) * 100.0,
		_avg_level("rouge"), _avg_level("bleu"))


func _avg_level(team: String) -> float:
	var list := _team_heroes(team, false)
	if list.is_empty():
		return 1.0
	var total := 0.0
	for h: Node in list:
		total += float(h.get("level")) if h.get("level") != null else 1.0
	return total / float(list.size())


func _check_end(t: float) -> void:
	var end: Dictionary = deb.get("end", {})
	if not sudden and t >= float(end.get("sudden_death_s", 1200.0)):
		sudden = true
		_apply_respawn_mult()
		sudden_death_started.emit()
	if t >= float(end.get("timeout_s", 1500.0)):
		var fr := fanal("rouge")
		var fb := fanal("bleu")
		# Fanal absent (scène incomplète, nœud libéré) : comptée à 0 PV, jamais déréférencée
		_finish(Rules.winner_on_timeout(float(fr.call("ratio")) if is_instance_valid(fr) else 0.0,
			float(fb.call("ratio")) if is_instance_valid(fb) else 0.0), "timeout")


## Délai de réapparition PvP (F-P13) : ×1,5 en mort subite, raccourci tant qu'une Brèche est ouverte
## (`Rules.respawn_mult`) ; lu par `MatchServer.respawn_seconds` au moment de la mort.
func _apply_respawn_mult() -> void:
	if is_instance_valid(server):
		server.set("pvp_respawn_mult", Rules.respawn_mult(sudden, breach_open(), deb))


## Un Fanal tombe : l'heure de sa chute est notée ; `_resolve_fallen` décide (avant le lot 2, rouge passait en premier
## dans `_update_overflow` : deux Fanaux à 0 au même tick donnaient toujours la victoire à bleu).
func _on_fanal_destroyed(team: String) -> void:
	if not _fallen.has(team):
		_fallen[team] = clock()
		Audio.play("pvp_fanal_destroyed")   # entendu des deux moitiés : la partie se décide


## Décide la partie quand un Fanal est tombé (`Rules.fall_verdict`) : `end.draw_window_s` après la première chute,
## l'équipe restée debout gagne ; si l'autre Fanal est tombé dans cette fenêtre, match nul. Un coup de héros qui fait
## tomber rouge un tick avant le débordement de bleu n'est donc un nul que dans la fenêtre, jamais par l'ordre des ticks.
func _resolve_fallen() -> bool:
	if _fallen.is_empty() or finished:
		return finished
	var verdict := Rules.fall_verdict(_fallen, clock(), deb)
	if not bool(verdict["decided"]):
		return false
	_finish(str(verdict["winner"]), "fanal")
	return true


## Fin de partie : le serveur reçoit l'équipe GAGNANTE (`MatchServer.end_pvp`, « » = nul) ; gagné ou perdu se décide
## ensuite pour l'équipe du joueur de ce poste (`Rules.result_for`), pas pour celle de l'hôte.
func _finish(p_winner: String, reason: String) -> void:
	if finished:
		return
	finished = true
	winner = p_winner
	end_reason = reason
	_clear_curses_and_gifts()
	for team: String in _pending.keys():
		cancel_pending(team)
	decided.emit(winner, reason)
	if not is_instance_valid(server):
		return
	server.call("end_pvp", winner, reason, local_team_now())


# --- Rancune -------------------------------------------------------------------------------------

func _on_killed(victim: Object, killer: Object) -> void:
	if finished or not (victim is Node):
		return
	if team_of(victim) != "" and victim.get("hero_id") != null and is_instance_valid(server):
		# Héros mis à terre : K.O. subi, et crédit au héros adverse qui a porté le coup (bilan de l'écran de fin)
		var by := 0
		if killer is Node and is_instance_valid(killer) and team_of(killer) != "" and team_of(killer) != team_of(victim):
			by = int(server.call("slot_of_hero", killer as Node))
		stats.call("add_ko", by, int(server.call("slot_of_hero", victim as Node)))
		return
	if not (victim as Node).has_meta("pvp_zone"):
		return
	var v := victim as Node
	var zone := str(v.get_meta("pvp_zone"))
	if zone != "rouge" and zone != "bleu":
		return
	if v.has_meta("pvp_sent_by"):
		if bool(v.get_meta(SENT_RELEASED, false)):
			return
		v.set_meta(SENT_RELEASED, true)   # compté ici (avec la prime) : sa sortie d'arbre ne décompte plus
		state.call("on_sent_killed", str(v.get_meta("pvp_sent_by")), float(v.get_meta("pvp_price_share", 0.0)),
			int(v.get_meta("pvp_tier", 0)))
		return
	var team := team_of(killer)
	if team == "":
		team = zone
	var t := clock()
	var xp := _base_xp(str(v.get("enemy_id")) if v.get("enemy_id") != null else "")
	var elite := bool(v.get("is_elite"))
	var age := t - float(v.get_meta("pvp_spawn_t", t))
	state.call("add_kill", team, xp, elite, age)
	_track_wave_kill(zone, int(v.get_meta("spawn_wave", -1)), xp * (float(deb.get("rancune_elite_mult", 8.0)) if elite else 1.0), v)


## Monstre envoyé (envoi ou Pétard du cadeau) posé dans l'arène : sa sortie, quelle qu'en soit la cause (mort sans
## tueur, Pétard qui explose seul, retrait, sortie d'arbre), libère sa place d'envoyé vivant une fois et une seule.
func note_sent_spawn(enemy: Node, _zone := "") -> void:
	# pas sur `died` : il part avant `Combat.killed`, qui verse la prime de rattrapage (`_on_killed`)
	enemy.tree_exiting.connect(_release_sent.bind(enemy), CONNECT_ONE_SHOT)


func _release_sent(enemy: Node) -> void:
	if not is_instance_valid(enemy) or bool(enemy.get_meta(SENT_RELEASED, false)) or not enemy.has_meta("pvp_sent_by"):
		return
	enemy.set_meta(SENT_RELEASED, true)
	state.call("release_sent", str(enemy.get_meta("pvp_sent_by")))


func _base_xp(enemy_id: String) -> float:
	var types: Dictionary = GameData.get_domain("enemies").get("types", {})
	return float((types.get(enemy_id, {}) as Dictionary).get("xp", 1))


## Monstre natif posé par le directeur de vagues dans la moitié `zone` : suivi de la vague propre.
func note_native_spawn(enemy: Node, zone: String) -> void:
	enemy.set_meta("pvp_spawn_t", clock())
	var w := int(enemy.get_meta("spawn_wave", -1))
	var key := "%s:%d" % [zone, w]
	var tr: Dictionary = _wave_track.get_or_add(key, {"alive": 0, "sum": 0.0, "start": clock(), "done": false})
	tr["alive"] = int(tr["alive"]) + 1
	# toute sortie (Pétard de vague qui explose seul, retrait) libère sa place dans le suivi, comme pour les envoyés
	enemy.tree_exiting.connect(_release_native.bind(enemy, zone, w), CONNECT_ONE_SHOT)


## Monstre de vague sorti sans être tué (aucun `Combat.killed`) : il ne bloque plus le bonus de vague propre, et ne
## rapporte rien.
func _release_native(enemy: Node, zone: String, w: int) -> void:
	if not is_instance_valid(enemy) or bool(enemy.get_meta(WAVE_RELEASED, false)):
		return
	_track_wave_kill(zone, w, 0.0, enemy)


func _track_wave_kill(zone: String, w: int, value: float, _victim: Node) -> void:
	var key := "%s:%d" % [zone, w]
	if not _wave_track.has(key):
		return
	if is_instance_valid(_victim):
		if bool(_victim.get_meta(WAVE_RELEASED, false)):
			return
		_victim.set_meta(WAVE_RELEASED, true)   # compté une fois : sa sortie d'arbre ne décompte plus
	var tr: Dictionary = _wave_track[key]
	tr["alive"] = maxi(int(tr["alive"]) - 1, 0)
	tr["sum"] = float(tr["sum"]) + value
	var queue_empty := bool(wave_manager.call("zone_done_spawning", zone))
	if int(tr["alive"]) == 0 and queue_empty and not bool(tr["done"]) and int(wave_manager.call("zone_wave", zone)) == w:
		tr["done"] = true
		state.call("add_clean_wave", zone, float(tr["sum"]), clock() - float(tr["start"]))


# --- Envois --------------------------------------------------------------------------------------

## Envois proposés au menu, dans l'ordre (`deb.menu`) : [{kind, price, units, ok, reason}] pour l'équipe `team`.
func menu_entries(team: String) -> Array:
	var out: Array = []
	var t := clock()
	var w := maxi(int(wave_manager.call("zone_wave", Rules.other(team))), 1)
	var room := _room(Rules.other(team))
	for kind: Variant in deb.get("menu", []):
		var k := str(kind)
		var price := PvpEconomy.send_price(k, w, deb, waves_cfg)
		var nature := Rules.send_nature(k, deb)
		if nature == "":
			continue
		var units := PvpEconomy.send_units(k, w, deb, waves_cfg) if (deb.get("send_units", {}) as Dictionary).has(k) \
			else (1 if nature == "monsters" else 0)
		var reason := ""
		if not PvpEconomy.send_unlocked(k, t, deb):
			reason = "locked"
		elif nature == "curse" and curse_active(Rules.other(team), k):
			reason = "active"
		elif send_ready_in(team, k, t) > 0.0:
			reason = "cooldown"
		elif _pending.has(team):
			reason = "pending"
		else:
			reason = str(state.call("send_refusal", team, k, t, w, room))   # cap, full, funds : comme à l'achat
		out.append({"kind": k, "price": price, "units": units, "ok": reason == "", "reason": reason,
			"unlock_s": _unlock_s(k), "nature": nature, "affixes": Rules.send_affixes(k, deb),
			"cooldown_left": send_ready_in(team, k, t),
			"confirm": Rules.send_needs_confirm(float(price), _team_heroes(team, false).size(), deb)})
	return out


## Secondes avant que `team` puisse relancer `kind` : recharge commune et recharge propre (`Rules.send_ready_in`).
func send_ready_in(team: String, kind: String, t: float) -> float:
	return Rules.send_ready_in(kind, t, float(_last_send.get(team, -INF)),
		float((_last_kind.get(team, {}) as Dictionary).get(kind, -INF)), deb)


func _unlock_s(kind: String) -> float:
	var unlock: Dictionary = deb.get("send_unlock_s", {})
	var key := "miniboss" if kind == "miniboss" else ("champion" if kind == "champion" else "small")
	return float(unlock.get(key, 0.0))


## Places libres sous le plafond de vivants de la moitié `zone` (`wave_manager.gd > versus_room`) ; −1 si inconnu.
func _room(zone: String) -> int:
	if not is_instance_valid(wave_manager) or not wave_manager.has_method("versus_room"):
		return -1
	return int(wave_manager.call("versus_room", zone))


## Demande d'envoi de `team` (joueur ou bot) : refus ou départ des monstres chez l'adversaire. Serveur seul.
## `affix` : affixe choisi pour le Champion (`Rules.send_affix`). `by_slot` : emplacement du joueur qui demande (0 =
## inconnu). Un envoi de plus de `confirm.above_rancune` Rancune demandé dans une équipe de 2 ne part pas tout de suite :
## il attend `confirm_send` d'un allié pendant `confirm.window_s` s (retour {"ok": false, "reason": "confirm",
## "pending": true}) ; l'allié bot confirme seul après `confirm.bot_delay_s`. Une équipe de bots seuls ne s'attend pas.
func request_send(team: String, kind: String, affix := "", by_slot := 0) -> Dictionary:
	return _request(team, kind, affix, by_slot, false)


## Un allié (`by_slot`, autre que le demandeur) confirme l'envoi en attente de `team` : il part s'il est encore permis.
## Refus : "none" (rien en attente ou délai passé), "self" (le demandeur ne se confirme pas lui-même).
func confirm_send(team: String, by_slot := 0) -> Dictionary:
	var p: Dictionary = _pending.get(team, {})
	if p.is_empty() or not Rules.confirm_open(float(p["asked_at"]), clock(), deb):
		return {"ok": false, "reason": "none"}
	if by_slot != 0 and by_slot == int(p["by"]):
		return {"ok": false, "reason": "self"}
	_pending.erase(team)
	send_pending_changed.emit(team, {})
	return _request(team, str(p["kind"]), str(p["affix"]), int(p["by"]), true)


## Le demandeur (ou son allié) retire l'envoi en attente de `team` : rien n'est débité.
func cancel_pending(team: String) -> void:
	if _pending.erase(team):
		send_pending_changed.emit(team, {})


## Envoi en attente de confirmation pour `team` ({} si aucun) : copie pour l'interface et les tests.
func pending_send(team: String) -> Dictionary:
	return (_pending.get(team, {}) as Dictionary).duplicate()


## Emplacement d'un bot allié du demandeur `by_slot` dans `team` (0 si aucun) : il confirme à la place d'un humain.
func _bot_ally(team: String, by_slot: int) -> int:
	var bots := {}
	for e: Dictionary in MatchSettings.players:
		if bool(e.get("bot", false)):
			bots[int(e.get("slot", 0))] = true
	for h: Node in _team_heroes(team, false):
		var slot := int(h.get("slot")) if h.get("slot") != null else 0
		if slot != by_slot and bots.has(slot):
			return slot
	return 0


func _update_pending(t: float) -> void:
	for team: String in _pending.keys():
		var p: Dictionary = _pending[team]
		if not Rules.confirm_open(float(p["asked_at"]), t, deb):
			_pending.erase(team)
			send_pending_changed.emit(team, {})
			send_resolved.emit(team, str(p["kind"]), false, "unconfirmed")
		elif int(p["bot"]) != 0 and t >= float(p["bot_at"]):
			confirm_send(team, int(p["bot"]))


func _watch_rancune() -> void:
	for team: String in Rules.TEAMS:
		var now := rancune(team)
		if now > float(_rancune_seen[team]) + 0.001:
			rancune_gained.emit(team, now - float(_rancune_seen[team]))
		_rancune_seen[team] = now


func _request(team: String, kind: String, affix: String, by_slot: int, confirmed: bool) -> Dictionary:
	var nature := Rules.send_nature(kind, deb)
	if finished or nature == "" or not (deb.get("menu", []) as Array).has(kind):
		send_resolved.emit(team, kind, false, "unknown")
		return {"ok": false, "reason": "unknown"}
	var t := clock()
	if send_ready_in(team, kind, t) > 0.0:
		send_resolved.emit(team, kind, false, "cooldown")
		return {"ok": false, "reason": "cooldown"}
	if nature == "curse" and curse_active(Rules.other(team), kind):
		send_resolved.emit(team, kind, false, "active")
		return {"ok": false, "reason": "active"}
	var w := maxi(int(wave_manager.call("zone_wave", Rules.other(team))), 1)
	if not confirmed:
		if _pending.has(team):
			send_resolved.emit(team, kind, false, "pending")
			return {"ok": false, "reason": "pending"}
		# CA-P17 (D5 anti-sabotage) : un envoi cher qui partirait attend d'abord la confirmation d'un allié
		var price := float(PvpEconomy.send_price(kind, w, deb, waves_cfg))
		var mates := _team_heroes(team, false).size()
		if not auto_send_teams.has(team) and Rules.send_needs_confirm(price, mates, deb) \
				and str(state.call("send_refusal", team, kind, t, w, _room(Rules.other(team)))) == "":
			var c: Dictionary = deb.get("confirm", {})
			var p := {"kind": kind, "affix": Rules.send_affix(kind, affix, deb), "by": by_slot, "price": price,
				"asked_at": t, "until": t + float(c.get("window_s", 5.0)), "bot": _bot_ally(team, by_slot),
				"bot_at": t + float(c.get("bot_delay_s", 1.0))}
			_pending[team] = p
			send_pending_changed.emit(team, p.duplicate())
			return {"ok": false, "reason": "confirm", "pending": true}
	# CA-P17 : le plafond de vivants de la moitié visée vaut aussi pour les envois (refus, Rancune gardée)
	var r: Dictionary = state.call("try_send", team, kind, t, w, _room(Rules.other(team)))
	send_resolved.emit(team, kind, bool(r["ok"]), str(r.get("reason", "")))
	if not bool(r["ok"]):
		return r
	stats.call("add_send", team, int(r.get("price", 0)))
	_last_send[team] = t
	(_last_kind[team] as Dictionary)[kind] = t
	var target := Rules.other(team)
	var tier := int(r.get("tier", 0))
	var hp_mult := float((deb.get("catchup_hp_mult", [1.0, 1.25, 1.5]) as Array)[clampi(tier, 0, 2)])
	var dmg_mult := float((deb.get("catchup_dmg_mult", [1.0, 1.1, 1.2]) as Array)[clampi(tier, 0, 2)])
	if nature == "curse":
		_apply_curse(target, kind, team, t)
		send_launched.emit(team, kind, 0)
		return r
	if nature == "gift":
		_drop_gift(target, team, int(_send_index[team]), tier, t)
		_send_index[team] = int(_send_index[team]) + 1
		send_launched.emit(team, kind, 1)
		return r
	var entries := Rules.send_entries(kind, int(r["units"]), deb, affix)
	var center := Rules.send_arrival_for(kind, target, int(_send_index[team]), layout, half, deb)
	_send_index[team] = int(_send_index[team]) + 1
	var spread := float((deb.get("sends", {}) as Dictionary).get("spread", 2.5))
	var share := float(r["price"]) / float(maxi(entries.size(), 1))
	for i in maxi(int(r["units"]) - entries.size(), 0):
		state.call("release_sent", team)   # unités comptées mais sans monstre à poser : place rendue
	for i in entries.size():
		var a := TAU * float(i) / float(maxi(entries.size(), 1))
		var pos := center + (Vector3(cos(a), 0.0, sin(a)) * spread if entries.size() > 1 else Vector3.ZERO)
		pos = Rules.fold(pos, target, layout, half)
		var entry: Dictionary = entries[i]
		entry["_zone"] = target
		entry["_sent_by"] = team
		entry["_price_share"] = share
		entry["_tier"] = tier
		entry["_hp_mult"] = hp_mult
		entry["_dmg_mult"] = dmg_mult
		wave_manager.call("spawn_pvp", entry, pos)
		if bool(entry.get("_miniboss", false)):
			_announce_miniboss(team, target, pos, float(entry.get("_marker_time", 0.0)))
	send_launched.emit(team, kind, entries.size())
	if not Rules.send_affixes(kind, deb).is_empty():
		r["affix"] = Rules.send_affix(kind, affix, deb)
		send_affix_announced.emit(team, kind, str(r["affix"]))
	return r


## Annonce d'un mini-boss (lot 8) : colonne de poussière et faisceau à la couleur de l'envoyeur au point de sortie,
## pendant tout le délai d'arrivée (`pvp_miniboss_arrival.gd`, présentation seule) ; les interfaces suivent le signal.
func _announce_miniboss(sender: String, target: String, pos: Vector3, delay_s: float) -> void:
	miniboss_incoming.emit(sender, target, pos, delay_s)
	var parent := get_parent() if get_parent() != null else self
	if not parent.is_inside_tree():
		return
	var fx := MinibossArrival.new()
	fx.call("configure", deb.get("miniboss_arrival", {}), Color(send_color(sender)), maxf(delay_s, 0.1))
	parent.add_child(fx)
	fx.global_position = Vector3(pos.x, 0.0, pos.z)


## IA d'envoi des équipes de bots (plan PvP lot 7) : une fois par seconde, `PvpBotBrain.plan_send` choisit un envoi
## (suite tournante pondérée, dépense régulière au-dessus de la réserve, duel en Brèche → une Chair lourde par Brèche,
## cadence plafonnée : `bots.send`) ; il part par `request_send`, avec les mêmes prix, recharges et plafonds qu'un joueur.
func _auto_send(t: float) -> void:
	var cfg: Dictionary = deb.get("bots", {})
	var breach_index := int(_breach.get("index", -1))
	for team: String in auto_send_teams:
		var kind := BotBrain.plan_send({"rancune": rancune(team), "menu": menu_entries(team),
			"enemy_pressure": pressure(Rules.other(team)), "duel": heroes_dueling(),
			"heavy_used": int(_auto_heavy_breach[team]) == breach_index, "send_index": int(_auto_count[team]),
			"now": t, "last_send": float(_auto_last[team])}, cfg)
		if kind != "" and bool(request_send(team, kind).get("ok", false)):
			_auto_last[team] = t
			if ((cfg.get("send", {}) as Dictionary).get("duel_kinds", []) as Array).has(kind):
				_auto_heavy_breach[team] = breach_index
			else:
				_auto_count[team] = int(_auto_count[team]) + 1   # la Chair lourde ne décale pas la suite tournante


## Vrai si une Brèche est ouverte et qu'un héros vivant se bat hors de sa moitié (envahisseur ou héros dans la fosse).
func heroes_dueling() -> bool:
	if not breach_open() or not is_instance_valid(server):
		return false
	for h: Node3D in server.call("living_heroes"):
		var team := team_of(h)
		if team != "" and Rules.zone_of(h.global_position, layout) != team:
			return true
	return false


# --- Malédictions (GDD D5) -----------------------------------------------------------------------

## Vrai si l'équipe `team` subit la malédiction `kind`.
func curse_active(team: String, kind: String) -> bool:
	return (curses.get(team, {}) as Dictionary).has(kind)


## Vrai pendant l'annonce d'une Brèche (avant son ouverture) : lu par le HUD, ici comme chez l'invité (miroir).
func breach_warn() -> bool:
	return bool(_breach.get("warn", false))


## Secondes restantes de la malédiction `kind` sur `team` (0 si aucune).
func curse_seconds_left(team: String, kind: String) -> float:
	var c: Dictionary = (curses.get(team, {}) as Dictionary).get(kind, {})
	return maxf(0.0, float(c.get("until", 0.0)) - clock()) if not c.is_empty() else 0.0


func _apply_curse(target: String, kind: String, sender: String, t: float) -> void:
	(curses[target] as Dictionary)[kind] = {"until": t + Rules.curse_duration(kind, deb), "sender": sender}
	if kind == "curse_heavy":
		for h: Node in _team_heroes(target, false):
			_set_heavy(h, true)
	curse_changed.emit(target, kind, true, sender)
	_apply_curse_view()


func _update_curses(t: float) -> void:
	for team: String in Rules.TEAMS:
		var list: Dictionary = curses[team]
		for kind: String in list.keys():
			if t >= float((list[kind] as Dictionary)["until"]):
				var sender := str((list[kind] as Dictionary)["sender"])
				list.erase(kind)
				if kind == "curse_heavy":
					for h: Node in _team_heroes(team, false):
						_set_heavy(h, false)
				curse_changed.emit(team, kind, false, sender)
				_apply_curse_view()
		# un héros qui réapparaît pendant la Chair lourde la garde
		if list.has("curse_heavy"):
			for h: Node in _team_heroes(team, false):
				_set_heavy(h, true)


## Chair lourde : saut et dash ×`move_mult` (la distance baisse d'autant ; la recharge ne change pas).
func _set_heavy(hero: Node, on: bool) -> void:
	set_heavy(hero, on, deb, Color(send_color(Rules.other(team_of(hero)))), true)


## Chair lourde sur `hero` (ou levée) : modificateurs de saut et de dash si `with_stats` (héros simulé ici : chez l'hôte,
## et chez l'invité son héros prédit, sinon la prédiction le corrige sans cesse) et chaînes lestées à la couleur
## `tint` de l'équipe qui maudit (présentation, partout). Sans effet si l'état est déjà celui demandé.
static func set_heavy(hero: Node, on: bool, deb_cfg: Dictionary, tint: Color, with_stats: bool) -> void:
	if hero == null or not is_instance_valid(hero) or bool(hero.get_meta(HEAVY_SOURCE, false)) == on:
		return
	hero.set_meta(HEAVY_SOURCE, on)
	var curse: Dictionary = (deb_cfg.get("curses", {}) as Dictionary).get("curse_heavy", {})
	var block: Variant = hero.get("stat_block") if with_stats else null
	if block != null:
		if on:
			var mult := float(curse.get("move_mult", 0.8))
			block.call("add_modifier", &"jump_velocity_mult", "mult", mult, HEAVY_SOURCE)
			block.call("add_modifier", &"dash_speed_mult", "mult", mult, HEAVY_SOURCE)
		else:
			block.call("remove_source", HEAVY_SOURCE)
	# sur le corps (qui tourne avec le héros) : les chaînes traînent derrière lui
	var holder: Node = hero.get_node_or_null("Body") if hero.has_node("Body") else hero
	var fx: Node = holder.get_node_or_null("HeavyCurseFx")
	if on and fx == null and holder is Node3D:
		fx = HeavyCurseFx.new()
		fx.name = "HeavyCurseFx"
		fx.set("tint", tint)
		fx.set("cfg", curse.get("look", {}))
		holder.add_child(fx)
	elif not on and fx != null:
		fx.queue_free()


## Brouillard : la Nuit néon s'abat sur l'écran du joueur de ce poste quand SON équipe est maudite (sa moitié).
func _apply_curse_view() -> void:
	var on := curse_active(local_team_now(), "curse_fog")
	for n: Node in get_tree().get_nodes_in_group("neon_night"):
		n.call("set_forced", on)
	# Bancs de brume autour du joueur maudit (`fog_curse_fx.gd`) : la malédiction se VOIT, elle n'assombrit pas seulement
	var fogs := get_tree().get_nodes_in_group("pvp_fog_fx")
	if on and fogs.is_empty():
		var hero := _local_hero()
		if hero != null:
			var fog := FogCurseFx.new()
			fog.set("cfg", ((deb.get("curses", {}) as Dictionary).get("curse_fog", {}) as Dictionary).get("look", {}))
			fog.set("target", hero)
			(get_parent() if get_parent() != null else self).add_child(fog)
	elif not on:
		for f: Node in fogs:
			f.call("dissipate")


## Héros du joueur de ce poste (null s'il n'y en a pas).
func _local_hero() -> Node3D:
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h) and bool((h as Node).get("is_local")):
				return h as Node3D
	return null


# --- Cadeau empoisonné (GDD D5) ------------------------------------------------------------------

func _drop_gift(target: String, sender: String, send_index: int, tier: int, t: float) -> void:
	var gift_cfg: Dictionary = deb.get("gift", {})
	var pos := Rules.gift_drop(target, send_index, deb, layout, half)
	var g := PoisonedGift.new()
	g.director = self
	g.target_team = target
	g.sender_team = sender
	g.ribbon = Color(send_color(sender))
	var parent := get_parent() if get_parent() != null else self
	parent.add_child(g)
	g.global_position = Vector3(pos.x, 0.05, pos.z)
	g.rotation.y = atan2(Rules.side(target), 0.0)   # crâne tourné vers le départ de l'équipe visée (d'où elle arrive)
	g.call("set_open_radius", float(gift_cfg.get("open_radius", 1.2)))
	_gifts.append({"node": g, "target": target, "sender": sender, "born": t,
		"until": t + float(gift_cfg.get("fuse_s", 20.0)), "tier": tier})


## Cadeaux posés encore fermés (pour les tests et l'interface).
func gifts() -> Array:
	return _gifts.map(func(e: Dictionary) -> Node: return e["node"])


func _gift_entry(node: Node) -> Dictionary:
	for e: Dictionary in _gifts:
		if e["node"] == node:
			return e
	return {}


## Un héros touche un cadeau : seul un héros de l'équipe visée l'ouvre. Serveur seul. Retourne l'issue ({} = refus).
func open_gift(node: Node, hero: Node) -> Dictionary:
	var e := _gift_entry(node)
	if e.is_empty() or finished or not Rng.is_authority() or not is_instance_valid(hero) or bool(hero.get("_dead")):
		return {}
	if team_of(hero) != str(e["target"]):
		return {}
	var stream: RefCounted = Rng.stream("events") if Rng.get_state() == Rng.State.SEEDED else null
	# hors partie à graine (scène lancée seule) : suite déterministe à pas d'or (0,618…) plutôt qu'un or garanti ;
	# jamais de hasard global (rng_lint_test)
	_gifts_opened += 1
	var roll := float(stream.call("float01")) if stream != null else fposmod(float(_gifts_opened) * 0.618034, 1.0)
	var outcome := Rules.gift_outcome(roll, _avg_level(str(e["target"])), deb)
	var at := (node as Node3D).global_position
	if outcome.has("gold"):
		var slot := int(server.call("slot_of_hero", hero)) if is_instance_valid(server) else 0
		if slot > 0:
			server.call("grant", slot, {"gold": int(outcome["gold"])})
		var gold_sound := str((GameData.get_domain("currencies").get("feedback", {}) as Dictionary).get("sound_gold", ""))
		if gold_sound != "":
			Audio.play(gold_sound, at)
	elif _gift_fit(str(e["target"]), int(outcome["petards"])) < int(outcome["petards"]):
		# moitié pleine (ou plafond d'envoyés atteint) : les Pétards ne tiendraient pas tous ; le cadeau saute au
		# visage de qui l'ouvre plutôt que de ne rien faire (l'envoyeur n'a pas payé pour rien)
		_explode_gift(e)
		return {"petards": 0, "exploded": true}
	else:
		_gift_petards(e, at, int(outcome["petards"]))
	_close_gift(e)
	gift_resolved.emit(str(e["target"]), outcome, false)
	return outcome


## Pétards du cadeau qui tiennent chez `target` : sous le plafond d'envoyés vivants (`max_sent_alive`) ET sous le
## plafond de vivants de sa moitié (CA-P17).
func _gift_fit(target: String, count: int) -> int:
	var alive: Dictionary = state.get("sent_alive")
	var fit := mini(count, maxi(int(deb.get("max_sent_alive", 12)) - int(alive.get(target, 0)), 0))
	var room := _room(target)
	return mini(fit, room) if room >= 0 else fit


func _gift_petards(e: Dictionary, at: Vector3, count: int) -> void:
	var tier := int(e["tier"])
	var share := 0.0
	# les Pétards du cadeau comptent dans le plafond d'envoyés vivants (`max_sent_alive`)
	var alive: Dictionary = state.get("sent_alive")
	var target := str(e["target"])
	count = _gift_fit(target, count)
	alive[target] = int(alive.get(target, 0)) + count
	var spread := float((deb.get("gift", {}) as Dictionary).get("petard_spread", 1.8))
	for i in count:
		var a := TAU * float(i) / float(maxi(count, 1))
		var pos := Rules.fold(at + Vector3(cos(a), 0.0, sin(a)) * spread, target, layout, half)
		wave_manager.call("spawn_pvp", {"type": "petard", "elite": false, "affix": "", "_zone": str(e["target"]),
			"_sent_by": str(e["sender"]), "_price_share": share, "_tier": tier,
			"_hp_mult": float((deb.get("catchup_hp_mult", [1.0]) as Array)[clampi(tier, 0, 2)]),
			"_dmg_mult": float((deb.get("catchup_dmg_mult", [1.0]) as Array)[clampi(tier, 0, 2)])}, pos)


func _close_gift(e: Dictionary) -> void:
	_gifts.erase(e)
	var node: Node = e["node"]
	if is_instance_valid(node):
		node.set("opened", true)
		node.queue_free()


func _update_gifts(t: float) -> void:
	for e: Dictionary in _gifts.duplicate():
		var node: Node = e["node"]
		if not is_instance_valid(node):
			_gifts.erase(e)
			continue
		var span := maxf(float(e["until"]) - float(e["born"]), 0.01)
		node.set("fuse_ratio", clampf((float(e["until"]) - t) / span, 0.0, 1.0))
		if t >= float(e["until"]):
			_explode_gift(e)


## Cadeau ignoré : il explose comme un Pétard envoyé (dégâts et rayon du Pétard, renforcés comme l'envoi) et ne blesse
## que l'équipe visée.
func _explode_gift(e: Dictionary) -> void:
	var node := e["node"] as Node3D
	var at := node.global_position + Vector3(0.0, 0.4, 0.0)
	var petard: Dictionary = (GameData.get_domain("enemies").get("types", {}) as Dictionary).get("petard", {})
	var tier := int(e["tier"])
	var w := maxi(int(wave_manager.call("zone_wave", str(e["target"]))), 1)
	var dmg := float(petard.get("damage", 30)) * WaveComposer.damage_multiplier(w, waves_cfg) \
		* float((deb.get("catchup_dmg_mult", [1.0]) as Array)[clampi(tier, 0, 2)])
	var radius := float((deb.get("gift", {}) as Dictionary).get("radius", petard.get("radius", 3.0)))
	var kb := float(petard.get("knockback", 9.0))
	for h: Node3D in _team_heroes(str(e["target"]), true):
		var d := h.global_position - at
		d.y = 0.0
		if d.length() <= radius:
			Combat.hit(h, dmg, at, kb, {"team": "enemy", "type": str(petard.get("damage_type", "feu")), "area": true})
	Audio.play("petard_explosion", at)
	var parent := node.get_parent()
	Fx.explosion(parent, at, radius)
	Feedback.shake_near("petard_explosion", at)
	_close_gift(e)
	gift_resolved.emit(str(e["target"]), {}, true)


## Fin de partie : malédictions levées (stats, nuit) et cadeaux retirés sans explosion.
func _clear_curses_and_gifts() -> void:
	for team: String in Rules.TEAMS:
		var list: Dictionary = curses[team]
		for kind: String in list.keys():
			var sender := str((list[kind] as Dictionary)["sender"])
			list.erase(kind)
			curse_changed.emit(team, kind, false, sender)
		for h: Node in _team_heroes(team, false):
			_set_heavy(h, false)
	_apply_curse_view()
	for e: Dictionary in _gifts.duplicate():
		_close_gift(e)
