extends Node
## Directeur du mode PvP « Manches de la Faille » (GDD multijoueur-pvp.md D7 ; choix de Juan David du 2026-12-20) :
## duel 2v2 en manches courtes dans la cour de La Fonderie, première équipe à `rounds_to_win` manches. Serveur seul
## (`Rng.is_authority()`) ; règles pures dans `manches_rules.gd`, réglages dans `pvp.json > modes.manches`.
##
## Machine à états (une manche = INTRO → FIGHT → OUTRO, puis SHOP entre deux manches ; table `TRANSITIONS`) :
## - SHOP  : tous les héros reviennent à leur départ, PV pleins ; chacun reçoit ses offres (F-M5, rattrapage du
##           perdant) ; aucun coup entre héros. Fin à `shop_s`, ou dès `shop_min_s` si toutes les offres sont prises.
## - INTRO : héros replacés et figés `intro_s` s (compte à rebours) ; aucun coup entre héros.
## - FIGHT : coups entre héros ouverts, pas de réapparition (un relèvement par un allié et par manche, F-M6). La Faille
##           se referme et blesse hors du cercle (F-M1), la Braise du centre s'allume puis se capture (F-M2), le Gardien
##           élite sort de la Faille (bonus de dégâts à l'équipe qui l'achève). Après `round_max_s` : prolongation
##           (F-M6). Verdict F-M3.
## - OUTRO : la manche décidée se regarde `outro_s` s ; score ; fin du match (F-M4) ou nouvelle boutique.
## - OVER  : partie finie (`MatchServer.end_pvp`).
##
## Interface commune avec le directeur du Débordement (écran de fin, menu pause, barre de vie des monstres) : `stats`,
## `winner`, `finished`, `end_reason`, `sudden`, `clock()`, `local_team_now()`, `team_color()`, `fanal()` (aucun ici),
## `abandon_local()`, `enemy_bar_colors()`, `note_native_spawn()`.
##
## Exemple : var d := ManchesDirector.new(); arena.add_child(d); d.setup(wave_manager, server)

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/manches_rules.gd")
const MatchStats := preload("res://src/gameplay/pvp/pvp_match_stats.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const FailleRing := preload("res://src/gameplay/pvp/faille_ring.gd")
const BraiseCentre := preload("res://src/gameplay/pvp/braise_centre.gd")
const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")

enum Phase { SHOP, INTRO, FIGHT, OUTRO, OVER }

## Transitions permises (état → états suivants). Toute autre transition est refusée (`_enter`).
const TRANSITIONS := {
	Phase.SHOP: [Phase.INTRO, Phase.OVER],
	Phase.INTRO: [Phase.FIGHT, Phase.OVER],
	Phase.FIGHT: [Phase.OUTRO, Phase.OVER],
	Phase.OUTRO: [Phase.SHOP, Phase.OVER],
	Phase.OVER: [],
}

## Zone posée sur les monstres de la Faille (`wave_manager.gd > _tag_versus_enemy` : ni moitié ni miroir).
const MONSTER_ZONE := "faille"

## Nouvelle phase (`round_index` = numéro de la manche en cours ou à venir).
signal phase_changed(phase: int, round_index: int)
## Manche décidée : `winner` (« » = égalité), `reason` (elimination, wipe, braise, timeout), score après la manche.
signal round_decided(winner: String, reason: String, score: Dictionary)
## La Faille va se refermer (annonce `rift.warn_s` s avant) ; puis commence à se refermer.
signal rift_warned
signal rift_closing_started
## La Braise s'allume.
signal braise_lit
## Le Gardien sort de la Faille ; puis il est achevé par `team` (bonus de dégâts).
signal gardien_released
signal gardien_slain(team: String)
## Prolongation : le temps réglementaire est fini (F-M6).
signal overtime_started
## Un héros de `team` vient d'être relevé par un allié.
signal hero_revived(team: String)
## Un héros à terre sort de la manche : achevé par un adversaire (`executed`) ou après son saignement (`bled`).
signal hero_out(team: String, how: String)
## Balle de match : `team` est à une manche de la victoire (annoncé en début de boutique).
signal match_point(team: String)
## Partie jouée jusqu'au bout : `winner` = « rouge », « bleu » ou « » (nul).
signal decided(winner: String, reason: String)

var wave_manager: Node
var server: Node
## Réglages : `pvp.json > modes.manches`.
var cfg: Dictionary = {}
var phase := Phase.SHOP
## Temps passé dans la phase en cours (s).
var phase_time := 0.0
## Temps de combat de la manche en cours (s) : la Faille, la Braise et les monstres le lisent.
var round_time := 0.0
## Numéro de la manche en cours ou à venir (1 = première).
var round_index := 1
## Manches jouées (égalités comprises).
var played := 0
var score := {"rouge": 0, "bleu": 0}
## Dernière manche : {"winner", "reason"} (vide avant la première).
var last_round := {}
## Braise du centre (F-M2) : {"team", "value", "contested"}.
var braise := {"team": "", "value": 0.0, "contested": false}
## Rayon actuel de la Faille (m).
var rift_radius := 18.0
## Vrai en prolongation (F-M6).
var overtime := false
## Relèvements déjà faits dans la manche, par équipe.
var revives_used := {"rouge": 0, "bleu": 0}
## Gardien de la Faille en vie (null sinon) ; équipe qui porte son bonus de dégâts (« » : personne).
var gardien: Node = null
var gardien_team := ""
## Fin du bonus du Gardien (temps de manche, s) ; 0 : aucun bonus en cours (lu par l'interface).
var gardien_buff_until := 0.0
## Dernier héros tombé de la manche : {"victim": Node3D, "killer": Node3D ou null} (mise en scène du coup décisif).
var last_kill := {}
var finished := false
var winner := ""
var end_reason := ""
## Aucune mort subite dans ce mode (interface commune avec le Débordement).
var sudden := false
## Équipe du joueur de ce poste à défaut de héros local connu.
var local_team := "rouge"
## Bilan pour l'écran de fin PvP (`pvp_match_stats.gd`).
var stats: RefCounted = MatchStats.new()
## Interface commune : ce mode n'a ni moitiés ni Brèches (lu par `enemy_base.gd` pour les monstres zonés).
var layout: Dictionary = {}
## Captures de Braise et éliminations par équipe (écran de fin).
var round_wins := {"rouge": {"elimination": 0, "braise": 0, "timeout": 0}, "bleu": {"elimination": 0, "braise": 0, "timeout": 0}}

var _rift_tick := 0.0
var _warned := false
var _closing := false
var _lit := false
var _gardien_out := false
var _revive_open := true
var _monsters: Array = []
## Héros à terre de la manche (F-M8) : emplacement → {"t", "exec", "pos", "hero"}.
var _downed := {}
var _hp_seen := {}
var _ring: Node3D
var _braise_fx: Node3D


## Branche le directeur sur la partie et ouvre la première boutique.
func setup(p_wave_manager: Node, p_server: Node) -> void:
	wave_manager = p_wave_manager
	server = p_server
	name = "ManchesDirector"
	add_to_group("pvp_director")
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	cfg = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("manches", {})
	rift_radius = Rules.rift_radius(0.0, cfg.get("rift", {}))
	if is_instance_valid(server):
		server.set("respawn_hold", true)   # mort = hors de la manche ; tout le monde revient à la boutique
		server.set("level_offers", false)   # offres entre deux manches seulement (F-M5)
		var r: Dictionary = cfg.get("revive", {})
		if server.has_method("set_pvp_revive"):
			server.call("set_pvp_revive", {"time": float(r.get("channel_s", 3.0)), "time_growth": 0.0,
				"time_max": float(r.get("channel_s", 3.0)), "radius": float(r.get("radius_m", 2.0)),
				"health": float(r.get("hp_share", 0.35)), "invuln": float(r.get("invuln_s", 1.0)),
				"hit_pause": float(r.get("hit_pause_s", 0.75))})
			server.set("pvp_revive_gate", _can_revive)
		if server.has_signal("hero_revived"):
			server.connect("hero_revived", _on_hero_revived)
	PvpHeroCombat.duels_open = false
	PvpHeroCombat.mode_override = cfg.get("combat_override", {})   # tuer moins vite que dans le Débordement
	Combat.events().killed.connect(_on_killed)
	Combat.events().hit_landed.connect(_on_hit_landed)
	_build_fx()


func _exit_tree() -> void:
	PvpHeroCombat.reset_match_state()
	PvpHeroCombat.mode_override = {}
	if Combat.events().killed.is_connected(_on_killed):
		Combat.events().killed.disconnect(_on_killed)
	if Combat.events().hit_landed.is_connected(_on_hit_landed):
		Combat.events().hit_landed.disconnect(_on_hit_landed)
	if is_instance_valid(server) and server.has_signal("hero_revived") and server.is_connected("hero_revived", _on_hero_revived):
		server.disconnect("hero_revived", _on_hero_revived)


## Rideau de la Faille et Braise du centre (présentation ; leurs valeurs suivent le directeur à chaque image).
func _build_fx() -> void:
	var parent := get_parent()
	if parent == null:
		return
	_ring = FailleRing.new()
	_ring.name = "FailleRing"
	parent.add_child.call_deferred(_ring)
	_ring.call("setup", self, (cfg.get("rift", {}) as Dictionary).get("look", {}))
	_braise_fx = BraiseCentre.new()
	_braise_fx.name = "BraiseCentre"
	parent.add_child.call_deferred(_braise_fx)
	_braise_fx.call("setup", self, cfg.get("braise", {}))


# --- Interface commune -------------------------------------------------------------------------------

## Horloge de la partie (s), pour l'écran de fin.
func clock() -> float:
	return float(server.call("pace_clock")) if is_instance_valid(server) else 0.0


## Équipe d'un héros (« » si ce n'est pas un héros de PvP).
static func team_of(node: Object) -> String:
	if node == null or not is_instance_valid(node) or node.get("pvp_team") == null:
		return ""
	return str(node.get("pvp_team"))


func local_team_now() -> String:
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h) and bool((h as Node).get("is_local")) and team_of(h) != "":
				return team_of(h)
	return local_team


## Couleur relative d'une équipe pour ce poste : froid = la mienne, cuivre = l'adverse (`colors`).
func team_color(team: String) -> String:
	var colors: Dictionary = cfg.get("colors", {})
	return str(colors.get("ally", "#BCD0E6")) if team == local_team_now() else str(colors.get("enemy", "#E8A25A"))


## Aucun Fanal dans ce mode.
func fanal(_team: String) -> Node:
	return null


## Barre de vie d'un monstre de la Faille : la teinte neutre du PvP (jamais le rouge du corps à corps).
func enemy_bar_colors(_sender: String) -> Dictionary:
	var c: Dictionary = ((GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}) as Dictionary).get("enemy_bar", {})
	return {"fill": Color(str(c.get("fill", "#A89F92"))), "trail": Color(str(c.get("trail", "#EDE4D3"))),
		"empty": Color(str(c.get("empty", "#15131A")))}


## Gardien posé par le directeur de vagues : PV × `gardien.health_mult`, suivi pour être retiré à la fin de la manche.
## Arrivé hors du combat (annoncé juste avant la fin de la manche) : retiré tout de suite.
func note_native_spawn(enemy: Node, _zone: String) -> void:
	if phase != Phase.FIGHT:
		enemy.queue_free()
		return
	_monsters.append(enemy)
	var sb: Variant = enemy.get("stat_block")
	var mult := float((cfg.get("gardien", {}) as Dictionary).get("health_mult", 1.0))
	if sb != null and mult != 1.0:
		sb.call("add_modifier", &"max_health", "mult", mult, "manches_gardien")
		enemy.set("max_health", float(sb.call("get_stat", &"max_health")))
		enemy.set("health", float(enemy.get("max_health")))
	gardien = enemy


## Abandon du joueur local en partie locale (menu pause) : l'équipe adverse l'emporte.
func abandon_local() -> void:
	_finish(Rules.other(local_team_now()), "abandoned")


## Vrai pendant le combat d'une manche (lu par le rideau de la Faille et la Braise).
func fighting() -> bool:
	return phase == Phase.FIGHT


## Manches remportées par `team`.
func rounds_won(team: String) -> int:
	return int(score.get(team, 0))


## Secondes restantes de la phase en cours (compte à rebours du HUD) ; −1 en combat sans limite proche.
func phase_left() -> float:
	match phase:
		Phase.SHOP:
			return maxf(float(cfg.get("shop_s", 18.0)) - phase_time, 0.0)
		Phase.INTRO:
			return maxf(float(cfg.get("intro_s", 3.0)) - phase_time, 0.0)
		Phase.FIGHT:
			var end := float(cfg.get("round_max_s", 75.0))
			if overtime:
				end += float((cfg.get("overtime", {}) as Dictionary).get("max_s", 25.0))
			return maxf(end - round_time, 0.0)
		Phase.OUTRO:
			return maxf(float(cfg.get("outro_s", 4.0)) - phase_time, 0.0)
	return 0.0


## Héros de `team` (vivants seulement si `living_only`).
func team_heroes(team: String, living_only := false) -> Array:
	var out: Array = []
	if not is_instance_valid(server):
		return out
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and team_of(h) == team and (not living_only or not bool((h as Node).get("_dead"))):
			out.append(h)
	out.sort_custom(func(a: Node, b: Node) -> bool: return int(a.get("slot")) < int(b.get("slot")))
	return out


# --- Boucle --------------------------------------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if finished or not Rng.is_authority() or not is_instance_valid(server) or bool(server.call("is_over")):
		return
	if not bool(wave_manager.get("_match_started")):
		return
	if phase == Phase.SHOP and played == 0 and phase_time == 0.0 and round_index == 1:
		_begin_shop()   # première boutique : héros placés, premières offres
	phase_time += delta
	_note_hero_health()
	match phase:
		Phase.SHOP:
			if phase_time >= float(cfg.get("shop_s", 18.0)) \
					or (phase_time >= float(cfg.get("shop_min_s", 4.0)) and not _offers_pending()):
				_begin_intro()
		Phase.INTRO:
			if phase_time >= float(cfg.get("intro_s", 3.0)):
				_begin_fight()
		Phase.FIGHT:
			_tick_fight(delta)
		Phase.OUTRO:
			if phase_time >= float(cfg.get("outro_s", 4.0)):
				var v := Rules.match_verdict(score, played, cfg)
				if bool(v["over"]):
					_finish(str(v["winner"]), "rounds")
				else:
					round_index += 1
					_begin_shop()


func _enter(next: Phase) -> bool:
	if not (TRANSITIONS.get(phase, []) as Array).has(next) and not (phase == Phase.SHOP and next == Phase.SHOP):
		push_warning("Manches : transition refusée %d → %d" % [phase, next])
		return false
	phase = next
	phase_time = 0.0
	phase_changed.emit(phase, round_index)
	return true


func _begin_shop() -> void:
	if phase != Phase.SHOP and not _enter(Phase.SHOP):
		return
	phase_time = 0.0
	PvpHeroCombat.duels_open = false
	_clear_monsters()
	_clear_gardien_buff()
	_reset_heroes(false)
	# Offres équitables (revue AAA 2026-12-21, modèle : Arena de LoL) : une rareté par préparation, tirée dans le flux
	# commun « rift », la même pour les quatre joueurs ; les cartes restent propres à chacun.
	if played == 0 and is_instance_valid(server):
		# Relances d'offres du match (revue AAA : la chance ne décide pas d'une manche courte) ; posées au premier tour,
		# après la remise à zéro du serveur au lancement
		var rr := int((cfg.get("offers", {}) as Dictionary).get("rerolls", -1))
		var reroll_state: Variant = server.get("rerolls")
		if rr >= 0 and reroll_state != null:
			reroll_state.call("reset", rr)
	if bool((cfg.get("offers", {}) as Dictionary).get("shared_rarity", false)) and is_instance_valid(server):
		server.set("pvp_offer_rank", PvpItems._roll_rank(Rng.stream("rift"), PvpItems.catalog()))
	for h: Node in team_heroes("rouge") + team_heroes("bleu"):
		var slot := int(server.call("slot_of_hero", h))
		var team := team_of(h)
		for i in Rules.offers_for(team, str(last_round.get("winner", "")), played == 0, cfg):
			server.call("reserve_offer", slot, false)
	if played == 0:
		phase_changed.emit(phase, round_index)
	for team: String in Rules.TEAMS:
		if Rules.match_point(score, team, cfg):
			match_point.emit(team)


func _begin_intro() -> void:
	if not _enter(Phase.INTRO):
		return
	_reset_heroes(true)
	round_time = 0.0
	_rift_tick = 0.0
	_warned = false
	_closing = false
	_lit = false
	overtime = false
	_gardien_out = false
	_revive_open = true
	last_kill = {}
	_downed.clear()
	revives_used = {"rouge": 0, "bleu": 0}
	braise = {"team": "", "value": 0.0, "contested": false}
	rift_radius = Rules.rift_radius(0.0, cfg.get("rift", {}))


func _begin_fight() -> void:
	if not _enter(Phase.FIGHT):
		return
	PvpHeroCombat.duels_open = true


## Remet chaque héros à son départ, PV pleins, tourné vers le centre ; `lock` : figé pendant `intro_s` s.
func _reset_heroes(lock: bool) -> void:
	var ticks := int(round(float(cfg.get("intro_s", 3.0)) * Engine.physics_ticks_per_second)) if lock else 0
	for team: String in Rules.TEAMS:
		var list := team_heroes(team)
		var pts := Rules.spawn_points(team, list.size(), cfg)
		for i in list.size():
			var hero := list[i] as Node3D
			if server.has_method("respawn_hero_now"):
				server.call("respawn_hero_now", hero, pts[i], 0.0)
			else:
				hero.call("respawn", pts[i], 0.0)
			var pivot := hero.get_node_or_null("CameraPivot") as Node3D
			if pivot != null:
				pivot.global_rotation.y = Rules.facing_yaw(team)
			var ult: Variant = hero.get("_ult")
			if lock and bool(cfg.get("ult_reset_each_round", false)) and ult != null and (ult as Object).has_method("set_charge"):
				(ult as Object).call("set_charge", 0.0)   # chaque manche repart à égalité (Valorant : orbes à prendre)
			if ticks > 0 and "_stagger_ticks" in hero:
				hero.set("_stagger_ticks", maxi(int(hero.get("_stagger_ticks")), ticks))


## Vrai tant qu'un héros a une offre en réserve.
func _offers_pending() -> bool:
	for h: Node in team_heroes("rouge") + team_heroes("bleu"):
		if int(server.call("pending_offers", int(server.call("slot_of_hero", h)))) > 0:
			return true
	return false


func _tick_fight(delta: float) -> void:
	round_time += delta
	var rift: Dictionary = cfg.get("rift", {})
	rift_radius = Rules.rift_radius(round_time, rift)
	if not _warned and Rules.rift_warning(round_time, rift):
		_warned = true
		rift_warned.emit()
	if not _closing and Rules.rift_closing(round_time, rift):
		_closing = true
		rift_closing_started.emit()
	if not overtime and Rules.in_overtime(round_time, cfg):
		overtime = true
		overtime_started.emit()
	if _revive_open and round_time >= float((cfg.get("revive", {}) as Dictionary).get("lock_after_s", 60.0)):
		_revive_open = false
		if server.has_method("drop_revives"):
			server.call("drop_revives")   # plus de relèvement passé cette heure : les stèles s'éteignent
	_rift_tick += delta
	var step := float(rift.get("tick_s", 0.25))
	while _rift_tick >= step:
		_rift_tick -= step
		_hurt_outside(step)
	_tick_gardien()
	_tick_downed(delta)
	var b := Rules.braise_now(round_time, cfg)
	if Rules.braise_lit(round_time, b):
		if not _lit:
			_lit = true
			braise_lit.emit()
		braise = Rules.braise_step(braise, _near_braise(float(b.get("radius_m", 3.5))), delta, b)
	var alive := {"rouge": team_heroes("rouge", true).size(), "bleu": team_heroes("bleu", true).size()}
	var shares := {"rouge": _team_share("rouge"), "bleu": _team_share("bleu")}
	var v := Rules.round_verdict(alive, braise, Rules.round_expired(round_time, cfg), shares, cfg)
	if bool(v["decided"]):
		_decide_round(str(v["winner"]), str(v["reason"]))


## F-M1 : blessure de la Faille sur chaque héros vivant hors du cercle (dégâts de type « faille », sans armure ni recul).
func _hurt_outside(step: float) -> void:
	var share := Rules.rift_share_now(round_time, cfg) * step
	for h: Node in team_heroes("rouge", true) + team_heroes("bleu", true):
		var hero := h as Node3D
		if not Rules.outside_rift(hero.global_position, rift_radius):
			continue
		var base := float(hero.get("max_health")) * share
		Combat.hit(hero, base, Vector3.ZERO, 0.0, {"team": "enemy", "type": "faille", "soft": true, "tag": "faille"})


func _near_braise(radius: float) -> Dictionary:
	var out := {"rouge": 0, "bleu": 0}
	for team: String in Rules.TEAMS:
		for h: Node in team_heroes(team, true):
			var p := (h as Node3D).global_position
			if Vector2(p.x, p.z).length() <= radius:
				out[team] = int(out[team]) + 1
	return out


func _team_share(team: String) -> float:
	var rows: Array = []
	for h: Node in team_heroes(team):
		rows.append({"health": float(h.get("health")), "max": float(h.get("max_health")), "dead": bool(h.get("_dead"))})
	return Rules.hp_share(rows)


## Gardien de la Faille : un Tank élite neutre à `gardien.at_s` s, au bord du cercle, loin des deux équipes.
func _tick_gardien() -> void:
	var g: Dictionary = cfg.get("gardien", {})
	if _gardien_out or g.is_empty() or round_time < float(g.get("at_s", 35.0)):
		return
	if bool(g.get("decisive_only", false)) and not Rules.decisive_round(score, played, cfg):
		return
	_gardien_out = true
	# nord ou sud selon la manche (axe loin des deux départs)
	var spots := Rules.monster_spots(rift_radius, 2, 0, float(g.get("edge_inset_m", 3.0)))
	var entry := {"type": str(g.get("type", "tank")), "elite": true, "_zone": MONSTER_ZONE, "_wave": int(g.get("wave", 3))}
	if wave_manager.has_method("spawn_pvp"):
		wave_manager.call("spawn_pvp", entry, spots[round_index % 2])
	gardien_released.emit()


## Bonus du Gardien : +`damage_add` aux dégâts des héros de `team` pendant `duration_s` s (modificateur à durée).
func _grant_gardien_buff(team: String) -> void:
	var g: Dictionary = cfg.get("gardien", {})
	var ticks := int(round(float(g.get("duration_s", 12.0)) * Engine.physics_ticks_per_second))
	gardien_team = team
	gardien_buff_until = round_time + float(g.get("duration_s", 12.0))
	for h: Node in team_heroes(team):
		var sb: Variant = h.get("stat_block")
		if sb != null:
			sb.call("remove_source", "manches_gardien")
			sb.call("add_modifier", &"damage_mult", "add", float(g.get("damage_add", 0.15)), "manches_gardien", ticks)
	gardien_slain.emit(team)


func _clear_gardien_buff() -> void:
	gardien_team = ""
	gardien_buff_until = 0.0
	for h: Node in team_heroes("rouge") + team_heroes("bleu"):
		var sb: Variant = h.get("stat_block")
		if sb != null:
			sb.call("remove_source", "manches_gardien")


## Relèvement autorisé pour ce héros mort (passé au serveur : `pvp_revive_gate`).
func _can_revive(hero: Node) -> bool:
	var team := team_of(hero)
	return phase == Phase.FIGHT and team != "" \
		and Rules.revive_allowed(int(revives_used.get(team, 0)), round_time, cfg.get("revive", {}))


func _on_hero_revived(hero: Node3D, _rescuer_slot: int) -> void:
	var team := team_of(hero)
	if team == "":
		return
	revives_used[team] = int(revives_used.get(team, 0)) + 1
	hero_revived.emit(team)


## F-M8 : chaque héros à terre saigne ; un adversaire seul près de lui l'achève. Relevé : il quitte la liste.
func _tick_downed(delta: float) -> void:
	var dn: Dictionary = cfg.get("downed", {})
	for h: Node in team_heroes("rouge") + team_heroes("bleu"):   # nouvelles chutes (stèle posée par le serveur)
		var hs := int(server.call("slot_of_hero", h))
		if bool(h.get("_dead")) and not _downed.has(hs) and _has_stele(hs):
			_downed[hs] = {"t": round_time, "exec": 0.0, "pos": (h as Node3D).global_position, "hero": h}
	for slot: int in _downed.keys():
		var e: Dictionary = _downed[slot]
		var hero := e["hero"] as Node3D
		if not is_instance_valid(hero) or not bool(hero.get("_dead")) or not _has_stele(slot):
			_downed.erase(slot)
			continue
		var team := team_of(hero)
		var r := float(dn.get("execute_radius_m", 2.2))
		var foes := 0
		var mates := 0
		for h: Node in team_heroes(Rules.other(team), true):
			if Vector2((h as Node3D).global_position.x - (e["pos"] as Vector3).x, (h as Node3D).global_position.z - (e["pos"] as Vector3).z).length() <= r:
				foes += 1
		for h: Node in team_heroes(team, true):
			if Vector2((h as Node3D).global_position.x - (e["pos"] as Vector3).x, (h as Node3D).global_position.z - (e["pos"] as Vector3).z).length() <= r:
				mates += 1
		var step := Rules.downed_step(e, round_time, foes, mates, delta, dn)
		e["exec"] = float(step["exec"])
		if str(step["outcome"]) != "":
			server.call("drop_revive", slot)
			_downed.erase(slot)
			hero_out.emit(team, str(step["outcome"]))


## État des héros à terre pour l'interface et les bots : [{"slot", "team", "pos", "left" (s de saignement),
## "exec" (part d'achèvement 0..1)}].
func downed_state() -> Array:
	var dn: Dictionary = cfg.get("downed", {})
	var out: Array = []
	for slot: int in _downed.keys():
		var e: Dictionary = _downed[slot]
		if not is_instance_valid(e["hero"]):
			continue
		out.append({"slot": slot, "team": team_of(e["hero"]), "pos": e["pos"],
			"left": maxf(float(dn.get("bleed_s", 8.0)) - (round_time - float(e["t"])), 0.0),
			"exec": clampf(float(e["exec"]) / maxf(float(dn.get("execute_s", 1.5)), 0.01), 0.0, 1.0)})
	return out


func _has_stele(slot: int) -> bool:
	var downs: Variant = server.get("_downs") if is_instance_valid(server) else null
	if not (downs is Dictionary) or not (downs as Dictionary).has(slot):
		return false
	return not (((downs as Dictionary)[slot] as Dictionary).get("revive", {}) as Dictionary).is_empty()


func _clear_monsters() -> void:
	for e: Variant in _monsters:
		if is_instance_valid(e):
			(e as Node).queue_free()
	_monsters.clear()
	gardien = null


func _decide_round(round_winner: String, reason: String) -> void:
	played += 1
	if round_winner != "":
		score[round_winner] = int(score[round_winner]) + 1
		var w: Dictionary = round_wins[round_winner]
		if w.has(reason):
			w[reason] = int(w[reason]) + 1
	last_round = {"winner": round_winner, "reason": reason}
	PvpHeroCombat.duels_open = false
	_enter(Phase.OUTRO)
	round_decided.emit(round_winner, reason, score.duplicate())


func _finish(p_winner: String, reason: String) -> void:
	if finished:
		return
	finished = true
	winner = p_winner
	end_reason = reason
	phase = Phase.OVER
	phase_changed.emit(phase, round_index)
	PvpHeroCombat.duels_open = false
	decided.emit(winner, reason)
	if is_instance_valid(server):
		server.call("end_pvp", winner, reason, local_team_now())


# --- Bilan -------------------------------------------------------------------------------------------

func _note_hero_health() -> void:
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and (h as Node).get("health") != null:
			_hp_seen[(h as Node).get_instance_id()] = float((h as Node).get("health"))


func _on_hit_landed(packet: RefCounted, target: Object) -> void:
	if finished or not is_instance_valid(server) or not (target is Node):
		return
	var src := packet.get("source") as Node
	if src == null or not is_instance_valid(src) or team_of(src) == "" or not PvpHeroCombat.is_duel(packet, target):
		return
	var id := (target as Node).get_instance_id()
	var dealt := int(packet.get("final_damage"))
	var before := float(_hp_seen.get(id, float(dealt)))
	stats.call("add_hero_damage", int(server.call("slot_of_hero", src)), mini(dealt, ceili(before)))
	_hp_seen[id] = maxf(before - float(dealt), 0.0)


func _on_killed(victim: Object, killer: Object) -> void:
	if finished:
		return
	if victim != null and victim == gardien:
		gardien = null
		var src := killer as Node
		if src != null and is_instance_valid(src) and team_of(src) != "":
			_grant_gardien_buff(team_of(src))
		return
	if not (victim is Node) or team_of(victim) == "" or victim.get("hero_id") == null:
		return
	if not is_instance_valid(server):
		return
	last_kill = {"victim": victim, "killer": killer if killer is Node3D and is_instance_valid(killer) else null}
	var by := 0
	if killer is Node and is_instance_valid(killer) and team_of(killer) != "" and team_of(killer) != team_of(victim):
		by = int(server.call("slot_of_hero", killer as Node))
	stats.call("add_ko", by, int(server.call("slot_of_hero", victim as Node)))
