extends CanvasLayer
## Interface des Manches de la Faille (GDD multijoueur-pvp.md D7 ; revue game design et systèmes du 2026-12-20).
## Style du HUD de combat (plaque sombre mate, filet clair d'un pixel, aucun ornement propre au mode) :
## - plaque du haut : score des deux équipes (gros chiffres + une barrette par manche à gagner), numéro de la manche,
##   chrono de la phase ; dessous, l'état de la Faille (« se referme », « prolongation ») et des barrettes de héros
##   vivants par équipe ;
## - jauge de la Braise sous la plaque quand elle brûle (couleur de l'équipe qui la prend ; clignote si contestée) ;
## - bannières du centre, une à la fois (manche, combat, manche gagnée / perdue, balle de match, Gardien, prolongation) ;
## - compte à rebours 3, 2, 1 pendant l'intro ; consigne de la boutique (offres) ; voile violet au bord de l'écran
##   quand le héros local est hors de la Faille.
## - revue AAA du 2026-12-21 : nom et barre de vie au-dessus de chaque autre héros, à la couleur de son équipe, écartés
##   quand ils se touchent ; barres de vie des quatre héros sous la plaque ; Gardien nommé et repéré ; bonus du Gardien
##   et balle de match affichés toute la manche ; intro en face-à-face ; coup décisif marqué (gel, secousse, éclair,
##   son) avant la bannière ; sons propres au mode (`audio.json > manches_*`).
## Lit le directeur (`manches_director.gd`) et n'écrit rien dans la partie, sauf l'ouverture de la réserve d'offres
## du joueur local au début de la boutique et sa fermeture à l'intro (`levelup_ui.gd > open_reserve / shelve`), et la
## mise en scène locale du coup décisif (`Feedback`). Réglages : `hud.json > manches_hud`.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/manches_rules.gd")
const Director := preload("res://src/gameplay/pvp/manches_director.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
## Nom 3D de la coop posé sur chaque héros (`hud_allies.gd`) : remplacé ici par un nom à la couleur de l'équipe.
const ALLY_TAG := "AllyTag"

## Nœuds du HUD de combat masqués dans ce mode (numéro de vague, panneau des touches, fiches coop).
const HIDDEN_ROOT_NODES := ["ControlsPlate", "WaveRule", "WaveVeil", "HudAllies"]

## Directeur du mode (posé par le directeur de vagues avant l'entrée dans l'arbre).
var director: Node
## Réglages `hud.json > manches_hud`.
var cfg: Dictionary = {}
## Bannière affichée : {"title", "sub", "color", "t", "dur"} ({} : aucune) ; file des suivantes (lue par les tests).
var banner: Dictionary = {}
var queue: Array = []

var _view: Control
var _t := 0.0
## Éclair du coup décisif : {"color", "t", "dur"} ({} : aucun).
var _flash: Dictionary = {}
## Traînée claire de chaque barre de vie (id du nœud → part), et durée de la dernière image.
var _trails := {}
var _dt := 0.0
var _quiet_t := 0.0
var _last_count := -1
var _spectating := false
var _stage_cam: Camera3D
var _game_cam: Camera3D
var _pivot_home := Vector3(0.0, 1.6, 0.0)


func _ready() -> void:
	layer = 6
	name = "ManchesHud"
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	cfg = GameData.get_domain("hud").get("manches_hud", {})
	_view = Control.new()
	_view.name = "View"
	_view.set_anchors_preset(Control.PRESET_FULL_RECT)
	_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_view.draw.connect(_draw_view)
	add_child(_view)
	if director == null:
		return
	director.connect("phase_changed", _on_phase)
	_offers_ui.call_deferred()
	director.connect("round_decided", _on_round_decided)
	director.connect("rift_warned", func() -> void:
		push_banner(tr("manches.rift_warn"), tr("manches.rift_warn_sub"), _c("faille"), 0.0, true)
		Audio.play("faille_fissure"))
	director.connect("rift_closing_started", func() -> void: Audio.play("faille_fermeture"))
	director.connect("braise_lit", func() -> void:
		push_banner(tr("manches.braise_lit"), tr("manches.braise_lit_sub"), _c("braise"), 0.0, true)
		Audio.play("gate_open"))
	director.connect("gardien_released", func() -> void:
		push_banner(tr("manches.gardien"), tr("manches.gardien_sub"), _c("faille"), 0.0, true)

		Audio.play("pvp_miniboss_emerge"))
	director.connect("gardien_slain", _on_gardien_slain)
	director.connect("overtime_started", func() -> void:
		push_banner(tr("manches.overtime"), tr("manches.overtime_sub"), _c("overtime"), 0.0, true)
		Audio.play("pvp_fanal_danger"))
	director.connect("hero_revived", func(team: String) -> void:
		push_banner(tr("manches.revived_ally") if team == _team() else tr("manches.revived_enemy"), "", _team_color(team), 0.0, true))
	director.connect("match_point", func(team: String) -> void:
		push_banner(tr("manches.match_point"), tr("manches.match_point_us") if team == _team() else tr("manches.match_point_them"),
			_team_color(team))
		Audio.play("manches_match_point"))


# --- Bannières --------------------------------------------------------------------------------------------

## Ajoute une bannière au centre (après celles déjà en file ; la même bannière n'est pas empilée deux fois).
## `delay` : secondes d'attente avant qu'elle n'apparaisse (le coup décisif se voit d'abord).
## `small` : bannière de combat (Valorant, Overwatch) : courte, plus petite et collée sous la plaque, pour ne jamais
## couvrir les adversaires (`hud.json > manches_hud > fight_banner`).
func push_banner(title: String, sub: String, color: Color, delay := 0.0, small := false) -> void:
	for b: Dictionary in queue:
		if str(b["title"]) == title and str(b["sub"]) == sub:
			return
	var fb: Dictionary = cfg.get("fight_banner", {})
	queue.append({"title": title, "sub": sub, "color": color, "t": -maxf(delay, 0.0), "small": small,
		"dur": float(fb.get("s", 1.6)) if small else float(cfg.get("banner_s", 2.4))})


func _tick_banner(delta: float) -> void:
	if not banner.is_empty():
		banner["t"] = float(banner["t"]) + delta
		if float(banner["t"]) >= float(banner["dur"]):
			banner = {}
	if banner.is_empty() and not queue.is_empty():
		banner = queue.pop_front()


# --- Événements du directeur ------------------------------------------------------------------------------

func _on_phase(phase: int, round_index: int) -> void:
	match phase:
		Director.Phase.SHOP:
			_open_offers.call_deferred()
		Director.Phase.INTRO:
			_close_offers()
			queue.clear()
			banner = {}
			# face-à-face (Brawlhalla, Rocket League) : qui affronte qui, plutôt que le score déjà sur la plaque
			push_banner(tr("manches.round_n").format({"n": round_index}), versus_line(), _c("ink"))
			Audio.play("manches_intro")
		Director.Phase.FIGHT:
			queue.clear()
			banner = {}
			push_banner(tr("manches.fight"), "", _c("ink"), 0.0, true)
			banner = queue.pop_front()
			banner["dur"] = float((cfg.get("fight_banner", {}) as Dictionary).get("go_s", 0.8))
			Audio.play("manches_fight")


func _on_round_decided(winner: String, reason: String, _score: Dictionary) -> void:
	queue.clear()
	banner = {}
	var mine := _team()
	var sub := tr(reason_key(reason, winner, mine))
	var delay := 0.0
	if reason == "elimination":
		delay = _final_blow(winner)
	if winner == "":
		push_banner(tr("manches.round_draw"), sub, _c("ink_dim"), delay)
		Audio.play("pvp_draw")
	elif winner == mine:
		push_banner(tr("manches.round_won"), sub, _team_color(mine), delay)
		Audio.play("manches_round_won")
	else:
		push_banner(tr("manches.round_lost"), sub, _team_color(winner), delay)
		Audio.play("manches_round_lost")


## Prochaine échéance de la manche, annoncée à l'avance (frise d'objectifs de Brawl Stars) : « Braise dans 9 s »,
## « La Faille se referme dans 4 s ». Vide quand tout est en place.
static func next_objective_line(t: float, dcfg: Dictionary, lit: bool, closing: bool) -> String:
	var steps: Array = []
	if not lit:
		steps.append([float((dcfg.get("braise", {}) as Dictionary).get("ignite_s", 20.0)) - t, "manches.next_braise"])
	if not closing:
		steps.append([float((dcfg.get("rift", {}) as Dictionary).get("close_start_s", 15.0)) - t, "manches.next_rift"])
	steps.sort_custom(func(a: Array, b: Array) -> bool: return float(a[0]) < float(b[0]))
	for s: Array in steps:
		if float(s[0]) > 0.0:
			return TranslationServer.translate(str(s[1])).format({"s": ceili(float(s[0]))})
	return ""


## Clé du motif d'une manche, du point de vue de l'équipe `mine` : « Équipe adverse éliminée » quand on gagne,
## « Votre équipe est tombée » quand on perd (une seule clé pour les manches nulles).
static func reason_key(reason: String, winner: String, mine: String) -> String:
	if winner == "":
		return "manches.reason." + reason
	return "manches.reason.%s.%s" % [reason, "won" if winner == mine else "lost"]


## Coup décisif (For Honor, Brawlhalla) : gel des deux corps, secousse, éclair à la couleur du vainqueur et impact
## sonore, puis la bannière. Jamais `Engine.time_scale` (ADR-0005). Renvoie le délai de la bannière (s).
func _final_blow(winner: String) -> float:
	var fb: Dictionary = cfg.get("final_blow", {})
	var kill: Dictionary = director.get("last_kill")
	var nodes: Array = []
	for key: String in ["victim", "killer"]:
		var n: Variant = kill.get(key)
		if n is Node3D and is_instance_valid(n):
			var body: Variant = (n as Node3D).get("body")
			nodes.append(body if body is Node3D else n)
	Feedback.hitstop(int(fb.get("hitstop_ms", 220)), nodes, true)
	Feedback.shake(float(fb.get("shake", 0.6)))
	_flash = {"color": _team_color(winner) if winner != "" else _c("ink"), "t": 0.0, "dur": float(fb.get("flash_s", 0.35))}
	Audio.play("manches_final_blow")
	return float(fb.get("banner_delay_s", 0.45))


func _on_gardien_slain(team: String) -> void:
	var g: Dictionary = (director.get("cfg") as Dictionary).get("gardien", {})
	var sub := tr("manches.gardien_buff").format({"pct": roundi(float(g.get("damage_add", 0.15)) * 100.0),
		"s": roundi(float(g.get("duration_s", 12.0)))})
	push_banner(tr("manches.gardien_ours") if team == _team() else tr("manches.gardien_theirs"), sub, _team_color(team), 0.0, true)
	Audio.play("manches_gardien_slain")


## Bande d'offres du joueur local : jamais d'ouverture seule dans ce mode (ni à la mort, ni à l'arrivée d'une
## offre) ; seule la boutique l'ouvre.
func _offers_ui() -> Node:
	var ui := get_parent().get_node_or_null(^"LevelUpUI") if get_parent() != null else null
	if ui != null and ui.get("auto_open") != null:
		ui.set("auto_open", false)
	return ui


## Début de boutique : la réserve d'offres du joueur local s'ouvre seule (il peut la refermer et y revenir).
func _open_offers() -> void:
	var ui := _offers_ui()
	if ui != null and ui.has_method("open_reserve"):
		ui.call("open_reserve", tr("manches.offer_title").to_upper())


## Fin de la préparation : la réserve d'offres se range (elle revient à la préparation suivante) et le HUD de combat
## (barre de vie, compétences) réapparaît.
func _close_offers() -> void:
	var ui := _offers_ui()
	if ui != null and ui.has_method("shelve"):
		ui.call("shelve")


# --- Lecture de la partie ---------------------------------------------------------------------------------

## « Vous + Sévère   VS   Brèche + Demain-9 » : les deux équipes de la manche, la sienne d'abord.
func versus_line() -> String:
	var mine := _team()
	return tr("manches.versus").format({"a": _team_names(mine, true), "b": _team_names(Rules.other(mine), false)})


func _team_names(team: String, with_you: bool) -> String:
	var names: Array[String] = []
	for h: Variant in director.call("team_heroes", team):
		var node := h as Node
		if with_you and bool(node.get("is_local")):
			names.push_front(tr("manches.you"))
		else:
			names.append(_hero_name(node))
	return " + ".join(names)


func _hero_name(hero: Node) -> String:
	var id := str(hero.get("hero_id"))
	return str(Roster.data(id).get("name", id))


func _team() -> String:
	return str(director.call("local_team_now")) if director != null else "rouge"


func _team_color(team: String) -> Color:
	return Color(str(director.call("team_color", team))) if director != null else Color.WHITE


func _c(key: String) -> Color:
	return Color(str(cfg.get(key, "white")))


func _local_hero() -> Node3D:
	var server: Node = director.get("server")
	if not is_instance_valid(server):
		return null
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and bool((h as Node).get("is_local")):
			return h as Node3D
	return null


## Vrai si le héros local, vivant, est hors du cercle de la Faille pendant le combat.
func local_outside() -> bool:
	if director == null or not bool(director.call("fighting")):
		return false
	var h := _local_hero()
	return h != null and not bool(h.get("_dead")) and Rules.outside_rift(h.global_position, float(director.get("rift_radius")))


## Chrono affiché « m:ss » (secondes arrondies au-dessus).
static func clock_text(seconds: float) -> String:
	var s := maxi(ceili(seconds), 0)
	return "%d:%02d" % [s / 60, s % 60]


func _process(delta: float) -> void:
	if director == null or not is_instance_valid(director):
		return
	_t += delta
	_dt = delta
	_tick_banner(delta)
	if not _flash.is_empty():
		_flash["t"] = float(_flash["t"]) + delta
		if float(_flash["t"]) >= float(_flash["dur"]):
			_flash = {}
	if int(director.get("phase")) == Director.Phase.INTRO:
		var n := ceili(float(director.call("phase_left")))
		if n != _last_count and n > 0:
			_last_count = n
			Audio.play("pvp_lobby_swap")
	else:
		_last_count = -1
	_hide_gardien_marks()
	_spectate(delta)
	_stage(delta)
	_view.queue_redraw()
	_quiet_t -= delta
	if _quiet_t <= 0.0:
		_quiet_t = 0.5
		_quiet_combat_hud()


## Mise en scène (Valorant, CoD Gunfight, Rocket League) : à l'intro, un plan sur notre duo puis un plan sur le duo
## adverse, avant de rendre la caméra de jeu au « 1 » ; en fin de match, un plan sur le duo vainqueur. Caméra à part,
## présentation seule (`hud.json > manches_hud > staging`) : la simulation ne la lit jamais.
func _stage(delta: float) -> void:
	var st: Dictionary = cfg.get("staging", {})
	if st.is_empty() or not bool(st.get("enabled", true)):
		return
	var phase := int(director.get("phase"))
	var pt := float(director.get("phase_time"))
	var team := ""
	var shot_t := 0.0
	if phase == Director.Phase.INTRO:
		var a := float(st.get("intro_ours_s", 1.0))
		var b := float(st.get("intro_theirs_s", 0.9))
		if pt < a:
			team = _team()
			shot_t = pt / a
		elif pt < a + b:
			team = Rules.other(_team())
			shot_t = (pt - a) / b
	elif phase == Director.Phase.OVER and str(director.get("winner")) != "":
		team = str(director.get("winner"))
		shot_t = clampf(pt / float(st.get("winner_s", 4.0)), 0.0, 1.0)
	if team == "":
		_end_stage()
		return
	var heroes: Array = director.call("team_heroes", team)
	if heroes.is_empty():
		_end_stage()
		return
	var mid := Vector3.ZERO
	for h: Node3D in heroes:
		mid += h.global_position
	mid /= float(heroes.size())
	var inward := Vector3(-mid.x, 0.0, -mid.z).normalized() if Vector2(mid.x, mid.z).length() > 0.5 else Vector3.FORWARD
	var side := inward.cross(Vector3.UP).normalized()
	var dist := float(st.get("distance_m", 4.6))
	var drift := float(st.get("drift_m", 1.2)) * (shot_t - 0.5)
	var eye := mid + inward * dist + side * drift + Vector3.UP * float(st.get("height_m", 1.5))
	var look := mid + Vector3.UP * float(st.get("look_height_m", 1.25))
	if _stage_cam == null or not is_instance_valid(_stage_cam):
		_stage_cam = Camera3D.new()
		_stage_cam.name = "ManchesStageCam"
		_stage_cam.fov = float(st.get("fov", 50.0))
		get_parent().add_child(_stage_cam)
	if not _stage_cam.current:
		_game_cam = get_viewport().get_camera_3d()
		_stage_cam.global_position = eye
		_stage_cam.make_current()
	_stage_cam.global_position = _stage_cam.global_position.lerp(eye, clampf(delta * 10.0, 0.0, 1.0))
	if _stage_cam.global_position.distance_to(look) > 0.1:
		_stage_cam.look_at(look, Vector3.UP)


func _end_stage() -> void:
	if _stage_cam != null and is_instance_valid(_stage_cam) and _stage_cam.current:
		_stage_cam.clear_current(false)
		if _game_cam != null and is_instance_valid(_game_cam):
			_game_cam.make_current()


## Caméra du joueur tombé (Valorant, CoD Gunfight) : elle quitte son corps et suit l'allié encore debout, en vue de
## jeu, jusqu'à la fin de la manche ; relevé ou à la manche suivante, elle revient sur son héros.
func _spectate(delta: float) -> void:
	var server: Node = director.get("server")
	if not is_instance_valid(server):
		return
	var me: Node3D = null
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and bool((h as Node).get("is_local")):
			me = h as Node3D
	var pivot := me.get_node_or_null("CameraPivot") as Node3D if me != null else null
	if pivot == null:
		return
	var phase := int(director.get("phase"))
	var follow: Node3D = null
	if bool(me.get("_dead")) and (phase == Director.Phase.FIGHT or phase == Director.Phase.OUTRO):
		for h: Variant in director.call("team_heroes", _team(), true):
			follow = h as Node3D
	if follow == null:
		if _spectating and not bool(me.get("_dead")):
			pivot.position = _pivot_home   # relevé ou manche suivante : la caméra revient sur son héros
			_spectating = false
		return
	if not _spectating:
		_spectating = true
		_pivot_home = pivot.position
	var target := me.to_local(follow.global_position) + Vector3(0.0, _pivot_home.y, 0.0)
	pivot.position = pivot.position.lerp(target, clampf(delta * float(cfg.get("spectate_lerp", 6.0)), 0.0, 1.0))


# --- Dessin -----------------------------------------------------------------------------------------------

func _scale() -> float:
	return _view.size.y / maxf(float(cfg.get("ref_height_px", 1080.0)), 1.0)


func _text(center_x: float, baseline: float, text: String, px: int, color: Color, font: Font) -> void:
	var w := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x
	var at := Vector2(center_x - w / 2.0, baseline)
	# contour sombre : le texte reste lisible sur le rayon de la Braise ou le rideau violet de la Faille
	var outline := maxi(2, roundi(float(px) * float(cfg.get("text_outline_share", 0.16))))
	_view.draw_string_outline(font, at, text, HORIZONTAL_ALIGNMENT_LEFT, -1, px, outline, Color(_c("plate"), color.a * 0.85))
	_view.draw_string(font, at, text, HORIZONTAL_ALIGNMENT_LEFT, -1, px, color)


func _draw_view() -> void:
	if director == null or not is_instance_valid(director) or _view.size.y < 32.0:
		return   # fenêtre sans taille (lancement sans écran) : rien à dessiner, et aucun polygone plat
	var k := _scale()
	if local_outside():
		_draw_vignette(k)
	_draw_markers(k)
	_draw_plate(k)
	_draw_center(k)
	_draw_self_downed(k)
	if not _flash.is_empty():
		var a := (1.0 - float(_flash["t"]) / maxf(float(_flash["dur"]), 0.01)) * float((cfg.get("final_blow", {}) as Dictionary).get("flash_alpha", 0.28))
		_view.draw_rect(Rect2(Vector2.ZERO, _view.size), Color(_flash["color"] as Color, clampf(a, 0.0, 1.0)))


## Héros du poste à terre (Valorant, Apex) : « À TERRE », saignement restant, et l'achèvement adverse en cours.
func _draw_self_downed(k: float) -> void:
	if not director.has_method("downed_state") or int(director.get("phase")) != Director.Phase.FIGHT:
		return
	var server: Node = director.get("server")
	var dn: Dictionary = (director.get("cfg") as Dictionary).get("downed", {})
	for d: Dictionary in director.call("downed_state"):
		var hero := server.call("hero_in_slot", int(d["slot"])) as Node if is_instance_valid(server) else null
		if hero == null or not bool(hero.get("is_local")):
			continue
		var cx := _view.size.x / 2.0
		var y := _view.size.y * float(cfg.get("downed_y_share", 0.68))
		var w := float(cfg.get("downed_bar_w", 360.0)) * k
		var bh := 10.0 * k
		var share := clampf(float(d["left"]) / maxf(float(dn.get("bleed_s", 8.0)), 0.01), 0.0, 1.0)
		_view.draw_rect(Rect2(cx - w / 2.0 - 16.0 * k, y - 46.0 * k, w + 32.0 * k, 96.0 * k), Color(_c("plate"), 0.72))
		_text(cx, y - 14.0 * k, tr("manches.downed_self").to_upper(), roundi(34.0 * k), _c("ink"), UiTheme.title_font())
		var bar := Rect2(cx - w / 2.0, y, w, bh)
		_view.draw_rect(bar, Color(_c("ink"), 0.15))
		_view.draw_rect(Rect2(bar.position, Vector2(w * share, bh)), _team_color(_team()))
		var exec := float(d["exec"])
		var line := tr("manches.downed_self_sub")
		var lc := _c("ink_dim")
		if exec > 0.0:
			_view.draw_rect(Rect2(bar.position + Vector2(0.0, bh + 4.0 * k), Vector2(w * exec, 4.0 * k)), _team_color(Rules.other(_team())))
			line = tr("manches.downed_self_exec")
			lc = _team_color(Rules.other(_team()))
		_text(cx, y + bh + 30.0 * k, line, roundi(20.0 * k), lc, UiTheme.body_font())


## Au-dessus de chaque autre héros vivant (et du Gardien) : nom à la couleur de son équipe, barre de vie avec traînée
## claire, petite pointe vers le bas (Overwatch, Brawlhalla). Deux étiquettes qui se touchent sont écartées en hauteur.
func _draw_markers(k: float) -> void:
	var cam := get_viewport().get_camera_3d()
	var server: Node = director.get("server")
	if cam == null or not is_instance_valid(server):
		return
	if int(director.get("phase")) == Director.Phase.INTRO:
		return   # l'intro nomme déjà les deux équipes dans sa bannière
	var lift := float(cfg.get("marker_lift_m", 2.6))
	var tags: Array[Dictionary] = []
	for h: Variant in server.call("heroes"):
		var hero := h as Node3D
		if hero == null or not is_instance_valid(hero) or bool(hero.get("is_local")) or bool(hero.get("_dead")):
			continue
		var team := str(hero.get("pvp_team"))
		var before_n := tags.size()
		_add_tag(tags, cam, hero, lift, _hero_name(hero), _team_color(team), k)
		if tags.size() > before_n:
			tags[-1]["shape"] = "ally" if team == _team() else "enemy"
	var g: Variant = director.get("gardien")
	if g is Node3D and is_instance_valid(g) and not bool((g as Node).get("is_dead")):
		_add_tag(tags, cam, g as Node3D, float(cfg.get("gardien_lift_m", 3.4)), tr("manches.gardien_name"), _c("faille"),
			k * float(cfg.get("gardien_tag_scale", 1.35)))
	# héros à terre (F-M8) : « Relevez » pour un allié, « Achevez » pour un adversaire ; la barre est le saignement
	var dn: Dictionary = (director.get("cfg") as Dictionary).get("downed", {})
	if director.has_method("downed_state"):
		for d: Dictionary in director.call("downed_state"):
			var hero := server.call("hero_in_slot", int(d["slot"])) as Node3D
			if hero == null or not is_instance_valid(hero) or bool(hero.get("is_local")):
				continue
			var ours := str(d["team"]) == _team()
			var key := "manches.downed_revive" if ours else "manches.downed_execute"
			var col := _team_color(str(d["team"]))
			var before := tags.size()
			_add_tag(tags, cam, hero, 1.2, tr(key).format({"name": _hero_name(hero)}).to_upper(), col, k)
			if tags.size() > before:
				tags[-1]["share"] = clampf(float(d["left"]) / maxf(float(dn.get("bleed_s", 8.0)), 0.01), 0.0, 1.0)
				tags[-1]["id"] = -int(d["slot"])   # traînée propre à la barre de saignement
	place_tags(tags, float(cfg.get("tag_gap_px", 4.0)) * k)
	for t: Dictionary in tags:
		if not bool(t.get("hidden", false)):
			_draw_tag(t, k)


func _add_tag(tags: Array[Dictionary], cam: Camera3D, node: Node3D, lift: float, text: String, color: Color, k: float) -> void:
	var at := node.global_position + Vector3.UP * lift
	if cam.is_position_behind(at):
		return
	var p := cam.unproject_position(at)
	var w := float(cfg.get("marker_bar_w", 64.0)) * k
	if not p.is_finite() or not Rect2(Vector2.ZERO, _view.size).grow(w).has_point(p):
		return
	var font := UiTheme.body_font()
	var px := roundi(float(cfg.get("tag_px", 17)) * k)
	var tw := maxf(font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x, w)
	var hp := float(node.get("health")) if node.get("health") != null else 0.0
	var hp_max := maxf(float(node.get("max_health")) if node.get("max_health") != null else 1.0, 1.0)
	var h := float(px) + (float(cfg.get("marker_bar_h", 6.0)) + 6.0) * k
	tags.append({"anchor": p, "rect": Rect2(p.x - tw / 2.0, p.y - h, tw, h), "text": text, "color": color, "px": px,
		"share": clampf(hp / hp_max, 0.0, 1.0), "id": node.get_instance_id()})


## Écarte en hauteur les étiquettes qui se chevauchent (de la plus basse à la plus haute) : chaque rectangle `rect`
## qui en touche un déjà placé remonte au-dessus de lui, plus `gap` px. Pur, testé.
static func place_tags(tags: Array[Dictionary], gap: float) -> void:
	tags.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return (a["rect"] as Rect2).end.y > (b["rect"] as Rect2).end.y)
	var placed: Array[Rect2] = []
	for t: Dictionary in tags:
		var r: Rect2 = t["rect"]
		if not (r.position.is_finite() and r.size.is_finite()):
			t["hidden"] = true
			continue   # point projeté hors de l'écran (NaN, infini) : Rect2.intersects vaut vrai, la boucle ne finirait pas
		var moved := true
		var guard := placed.size() + 2   # chaque passe monte au-dessus d'un rectangle placé au plus une fois
		while moved and guard > 0:
			moved = false
			guard -= 1
			for o: Rect2 in placed:
				if r.grow(gap * 0.5).intersects(o.grow(gap * 0.5)):
					r.position.y = o.position.y - gap - r.size.y
					moved = true
		t["rect"] = r
		placed.append(r)


func _draw_tag(t: Dictionary, k: float) -> void:
	var r: Rect2 = t["rect"]
	var color: Color = t["color"]
	var px := int(t["px"])
	var cx := r.get_center().x
	_text(cx, r.position.y + float(px) * 0.85, str(t["text"]), px, color, UiTheme.body_font())
	# forme d'équipe en plus de la couleur (daltonisme) : chevron ▲ allié, losange ◆ adversaire, à gauche du nom
	var shape := str(t.get("shape", ""))
	if shape != "":
		var tw := UiTheme.body_font().get_string_size(str(t["text"]), HORIZONTAL_ALIGNMENT_LEFT, -1, px).x
		var c := Vector2(cx - tw / 2.0 - 10.0 * k, r.position.y + float(px) * 0.5)
		var sz := 5.5 * k
		var pts := PackedVector2Array([c + Vector2(0, -sz), c + Vector2(sz, sz * 0.8), c + Vector2(-sz, sz * 0.8)]) if shape == "ally" \
			else PackedVector2Array([c + Vector2(0, -sz), c + Vector2(sz, 0), c + Vector2(0, sz), c + Vector2(-sz, 0)])
		_view.draw_colored_polygon(pts, color)
	var bw := float(cfg.get("marker_bar_w", 64.0)) * k
	var bh := float(cfg.get("marker_bar_h", 6.0)) * k
	var bar := Rect2(cx - bw / 2.0, r.end.y - bh - 4.0 * k, bw, bh)
	_hp_bar(bar, float(t["share"]), color, int(t["id"]), k)
	# pointe vers le héros quand l'étiquette a été écartée de lui
	var anchor: Vector2 = t["anchor"]
	if anchor.y - r.end.y > 6.0 * k:
		_view.draw_line(Vector2(cx, r.end.y), Vector2(anchor.x, anchor.y), Color(color, 0.45), maxf(1.0, k))
	var tri := PackedVector2Array([Vector2(cx - 5.0 * k, r.end.y), Vector2(cx + 5.0 * k, r.end.y), Vector2(cx, r.end.y + 6.0 * k)])
	_view.draw_colored_polygon(tri, color)


## Barre de vie : fond sombre, part blanche qui suit (traînée), part pleine à la couleur de l'équipe, filet.
func _hp_bar(r: Rect2, share: float, color: Color, id: int, k: float) -> void:
	var trail := float(_trails.get(id, share))
	trail = share if share > trail else move_toward(trail, share, float(cfg.get("trail_per_s", 0.6)) * _dt)
	_trails[id] = trail
	_view.draw_rect(r, Color(_c("plate"), 0.85))
	_view.draw_rect(Rect2(r.position, Vector2(r.size.x * trail, r.size.y)), Color(_c("ink"), 0.75))
	_view.draw_rect(Rect2(r.position, Vector2(r.size.x * share, r.size.y)), color)
	_view.draw_rect(r, Color(_c("plate"), 0.95), false, maxf(1.0, k))


## Plaque du haut : [barrettes · score allié] [manche · chrono] [score adverse · barrettes].
func _draw_plate(k: float) -> void:
	var mine := _team()
	var theirs := Rules.other(mine)
	var score: Dictionary = director.get("score")
	var dcfg: Dictionary = director.get("cfg")
	var need := int(dcfg.get("rounds_to_win", 4))
	var cx := _view.size.x / 2.0
	var w := float(cfg.get("plate_w", 460.0)) * k
	var h := float(cfg.get("plate_h", 92.0)) * k
	var top := float(cfg.get("top_y", 18.0)) * k
	var rect := Rect2(cx - w / 2.0, top, w, h)
	_view.draw_rect(rect, Color(_c("plate"), float(cfg.get("plate_alpha", 0.78))))
	_view.draw_rect(rect, Color(_c("line"), 0.35), false, maxf(1.0, k))
	var ally := _team_color(mine)
	var enemy := _team_color(theirs)
	# barre d'accent de chaque équipe sur son bord
	_view.draw_rect(Rect2(rect.position, Vector2(3.0 * k, h)), ally)
	_view.draw_rect(Rect2(rect.position + Vector2(w - 3.0 * k, 0.0), Vector2(3.0 * k, h)), enemy)
	var num := UiTheme.number_font()
	var title := UiTheme.title_font()
	var body := UiTheme.body_font()
	var spx := roundi(float(cfg.get("score_px", 50)) * k)
	var side := w * 0.36
	_text(cx - side, top + h * 0.62, str(int(score.get(mine, 0))), spx, ally, num)
	_text(cx + side, top + h * 0.62, str(int(score.get(theirs, 0))), spx, enemy, num)
	_draw_pips(Vector2(cx - side, top + h * 0.84), need, int(score.get(mine, 0)), ally, k)
	_draw_pips(Vector2(cx + side, top + h * 0.84), need, int(score.get(theirs, 0)), enemy, k)
	var lpx := roundi(float(cfg.get("label_px", 18)) * k)
	var phase := int(director.get("phase"))
	var label := tr("manches.round_n").format({"n": int(director.get("round_index"))}).to_upper()
	if phase == Director.Phase.SHOP:
		label = tr("manches.shop").to_upper()
	_text(cx, top + h * 0.3, label, lpx, _c("ink_dim"), title)
	var left := float(director.call("phase_left"))
	var tcolor := _c("ink")
	if phase == Director.Phase.FIGHT and left <= float(cfg.get("low_time_s", 10.0)):
		tcolor = _c("overtime") if bool(director.get("overtime")) else _c("braise")
	if phase == Director.Phase.OUTRO or phase == Director.Phase.OVER:
		# fin de manche : le motif (« ÉLIMINATION ») plutôt qu'un chrono qui fait croire que la manche continue
		var why := str((director.get("last_round") as Dictionary).get("reason", ""))
		if why != "":
			_text(cx, top + h * 0.7, tr("manches.why." + why).to_upper(), roundi(float(cfg.get("label_px", 18)) * 1.25 * k), _c("ink"), title)
	elif phase != Director.Phase.INTRO:   # l'intro a son grand compte à rebours : pas de chrono en double
		_text(cx, top + h * 0.7, clock_text(left), roundi(float(cfg.get("timer_px", 34)) * k), tcolor, num)
	# balle de match (Rocket League) : le bord de l'équipe concernée bat toute la manche
	for t: String in [mine, theirs]:
		if Rules.match_point(score, t, dcfg) and phase != Director.Phase.OVER:
			var pulse := 0.45 + 0.55 * absf(sin(_t * PI * float(cfg.get("match_point_hz", 1.2))))
			var edge := Rect2(rect.position, Vector2(3.0 * k, h)) if t == mine else Rect2(rect.position + Vector2(w - 3.0 * k, 0.0), Vector2(3.0 * k, h))
			_view.draw_rect(edge.grow(2.0 * k), Color(_team_color(t), pulse))
			_view.draw_rect(rect.grow(1.0 * k), Color(_team_color(t), pulse * 0.6), false, maxf(1.5, 2.0 * k))
	# sous la plaque : état de la Faille, héros vivants de chaque équipe
	var status := ""
	var scolor := _c("faille")
	if phase == Director.Phase.FIGHT:
		if bool(director.get("overtime")):
			status = tr("manches.status_overtime")
			scolor = _c("overtime")
		elif bool(director.get("_closing")):
			status = tr("manches.status_closing")
		else:
			status = next_objective_line(float(director.get("round_time")), dcfg, bool(director.get("_lit")), bool(director.get("_closing")))
			scolor = _c("ink_dim")
	elif phase == Director.Phase.SHOP:
		status = tr("manches.status_shop")
		scolor = _c("ink_dim")
	var gteam := str(director.get("gardien_team"))
	var buff_left := float(director.get("gardien_buff_until")) - float(director.get("round_time"))
	if phase == Director.Phase.FIGHT and gteam != "" and buff_left > 0.0:
		# bonus du Gardien : qui l'a et combien de temps il reste
		var g: Dictionary = dcfg.get("gardien", {})
		status = tr("manches.gardien_buff_live").format({"pct": roundi(float(g.get("damage_add", 0.15)) * 100.0),
			"s": ceili(buff_left)})
		scolor = _team_color(gteam)
	elif status == "" and phase != Director.Phase.OVER:
		for t: String in [mine, theirs]:
			if Rules.match_point(score, t, dcfg):
				status = tr("manches.match_point_us") if t == mine else tr("manches.match_point_them")
				scolor = _team_color(t)
	var below := top + h + 22.0 * k
	var lit := bool(director.get("_lit")) and phase == Director.Phase.FIGHT
	if status != "" or lit:
		# bandeau sombre sous la plaque : l'état et la jauge ne se perdent pas dans la lumière de l'arène
		var bw := float(cfg.get("braise_w", 300.0)) * k + 40.0 * k
		var bh := (14.0 if status != "" else 0.0) * k + (40.0 if lit else 10.0) * k + 8.0 * k
		_view.draw_rect(Rect2(cx - bw / 2.0, top + h + 4.0 * k, bw, bh), Color(_c("plate"), float(cfg.get("plate_alpha", 0.78)) * 0.8))
	if status != "":
		_text(cx, below, status, lpx, scolor, body)
		below += 14.0 * k
	# barres de vie des deux équipes de part et d'autre de la plaque (portraits d'équipe de Valorant)
	_draw_alive(Vector2(rect.position.x - 12.0 * k, top + h * 0.38), mine, ally, k, true)
	_draw_alive(Vector2(rect.end.x + 12.0 * k, top + h * 0.38), theirs, enemy, k, false)
	if lit:
		_draw_braise(Vector2(cx, below + 6.0 * k), k, mine)


## `need` barrettes centrées en `at`, les `won` premières pleines.
func _draw_pips(at: Vector2, need: int, won: int, color: Color, k: float) -> void:
	var pw := float(cfg.get("pip_w", 22.0)) * k
	var ph := float(cfg.get("pip_h", 7.0)) * k
	var gap := float(cfg.get("pip_gap", 6.0)) * k
	var total := pw * need + gap * maxi(need - 1, 0)
	for i in need:
		var r := Rect2(at.x - total / 2.0 + float(i) * (pw + gap), at.y - ph / 2.0, pw, ph)
		if i < won:
			_view.draw_rect(r, color)
		else:
			_view.draw_rect(r, Color(color, 0.18))
			_view.draw_rect(r, Color(color, 0.55), false, maxf(1.0, k))


## Une barre de vie par héros de `team` (creuse et barrée : à terre), alignée sur un bord de la plaque.
func _draw_alive(at: Vector2, team: String, color: Color, k: float, from_right: bool) -> void:
	var list: Array = director.call("team_heroes", team)
	var bw := float(cfg.get("alive_bar_w", 70.0)) * k
	var bh := float(cfg.get("alive_bar_h", 6.0)) * k
	for i in list.size():
		var hero := list[i] as Node
		var x := at.x - (bw if from_right else 0.0)
		var r := Rect2(x, at.y + float(i) * (bh + 5.0 * k), bw, bh)
		if bool(hero.get("_dead")):
			_view.draw_rect(r, Color(color, 0.5), false, maxf(1.0, k))
			_view.draw_line(r.position, r.end, Color(color, 0.5), maxf(1.0, k))
		else:
			var share := clampf(float(hero.get("health")) / maxf(float(hero.get("max_health")), 1.0), 0.0, 1.0)
			_hp_bar(r, share, color, hero.get_instance_id(), k)


## Jauge de la Braise : remplie à la couleur de l'équipe qui la prend ; contestée = clignote ; libellé au-dessus.
func _draw_braise(center_top: Vector2, k: float, mine: String) -> void:
	var b: Dictionary = director.get("braise")
	var w := float(cfg.get("braise_w", 300.0)) * k
	var h := float(cfg.get("braise_h", 8.0)) * k
	var r := Rect2(center_top.x - w / 2.0, center_top.y + 14.0 * k, w, h)
	var team := str(b.get("team", ""))
	var fill := _c("braise") if team == "" else _team_color(team)
	var contested := bool(b.get("contested", false))
	var blink := 0.55 + 0.45 * absf(sin(_t * PI * float(cfg.get("blink_hz", 3.0)))) if contested else 1.0
	_view.draw_rect(r, Color(_c("plate"), 0.8))
	_view.draw_rect(Rect2(r.position, Vector2(w * clampf(float(b.get("value", 0.0)), 0.0, 1.0), h)), Color(fill, blink))
	_view.draw_rect(r, Color(_c("braise"), 0.7), false, maxf(1.0, k))
	var label := tr("manches.braise").to_upper()
	if contested:
		label = tr("manches.braise_contested").to_upper()
	elif team == mine:
		label = tr("manches.braise_ours").to_upper()
	elif team != "":
		label = tr("manches.braise_theirs").to_upper()
	_text(center_top.x, center_top.y + 8.0 * k, label, roundi(16.0 * k), _c("braise"), UiTheme.title_font())


## Centre : compte à rebours de l'intro, sinon la bannière en cours ; consigne de la boutique.
func _draw_center(k: float) -> void:
	var cx := _view.size.x / 2.0
	var y := _view.size.y * float(cfg.get("banner_y_share", 0.3))
	var title := UiTheme.title_font()
	var phase := int(director.get("phase"))
	if not banner.is_empty():
		var small := bool(banner.get("small", false))
		var fbc: Dictionary = cfg.get("fight_banner", {})
		if small:
			y = _view.size.y * float(fbc.get("y_share", 0.17))
		var bt := float(banner["t"])
		var fade := maxf(float(cfg.get("banner_fade_s", 0.25)), 0.01)
		var a := clampf(minf(bt / fade, (float(banner["dur"]) - bt) / fade), 0.0, 1.0)
		var color: Color = banner["color"]
		var px := roundi(float(fbc.get("px", 40) if small else cfg.get("banner_px", 64)) * k)
		var text := str(banner["title"]).to_upper()
		var tw := title.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x
		_text(cx, y, text, px, Color(color, a), title)
		var line_w := 90.0 * k
		var ly := y - px * 0.32
		_view.draw_line(Vector2(cx - tw / 2.0 - 24.0 * k - line_w, ly), Vector2(cx - tw / 2.0 - 24.0 * k, ly), Color(color, a * 0.7), maxf(1.0, k))
		_view.draw_line(Vector2(cx + tw / 2.0 + 24.0 * k, ly), Vector2(cx + tw / 2.0 + 24.0 * k + line_w, ly), Color(color, a * 0.7), maxf(1.0, k))
		if str(banner["sub"]) != "":
			var spx := float(fbc.get("sub_px", 20) if small else cfg.get("banner_sub_px", 24))
			_text(cx, y + (px * 0.55 + spx * 0.9), str(banner["sub"]), roundi(spx * k), Color(_c("ink"), a), UiTheme.body_font())
	if phase == Director.Phase.INTRO:
		var n := ceili(float(director.call("phase_left")))
		if n > 0:
			var frac := float(n) - float(director.call("phase_left"))
			var px := roundi(float(cfg.get("count_px", 120)) * k * (1.0 + 0.25 * (1.0 - frac)))
			_text(cx, _view.size.y * 0.52, str(n), px, Color(_c("ink"), clampf(frac * 3.0, 0.0, 1.0)), UiTheme.number_font())
	elif phase == Director.Phase.SHOP:
		var key := tr("manches.shop_hint")
		_text(cx, _view.size.y * 0.2, key, roundi(20.0 * k), _c("ink"), UiTheme.body_font())


## Voile violet sur les bords de l'écran (héros local hors de la Faille), qui bat doucement.
func _draw_vignette(k: float) -> void:
	var sz := _view.size
	var d := float(cfg.get("vignette_px", 220.0)) * k
	var pulse := 0.75 + 0.25 * sin(_t * TAU * float(cfg.get("vignette_pulse_hz", 1.6)))
	var c := Color(_c("faille"), float(cfg.get("vignette_alpha", 0.55)) * pulse)
	var clear := Color(c, 0.0)
	var edges := [
		[Vector2.ZERO, Vector2(sz.x, 0.0), Vector2(sz.x - d, d), Vector2(d, d)],
		[Vector2(0.0, sz.y), Vector2(d, sz.y - d), Vector2(sz.x - d, sz.y - d), Vector2(sz.x, sz.y)],
		[Vector2.ZERO, Vector2(d, d), Vector2(d, sz.y - d), Vector2(0.0, sz.y)],
		[Vector2(sz.x, 0.0), Vector2(sz.x, sz.y), Vector2(sz.x - d, sz.y - d), Vector2(sz.x - d, d)],
	]
	for pts: Array in edges:
		var poly := PackedVector2Array(pts)
		var cols := PackedColorArray()
		for p: Vector2 in pts:
			var on_edge := p.x <= 0.0 or p.y <= 0.0 or p.x >= sz.x or p.y >= sz.y
			cols.append(c if on_edge else clear)
		_view.draw_polygon(poly, cols)


## Le Gardien n'a que l'étiquette du mode (nom + barre) : son affixe d'élite et sa barre 3D, que chaque coup reçu
## rallume, sont masqués à chaque image.
func _hide_gardien_marks() -> void:
	var g: Variant = director.get("gardien")
	if not (g is Node) or not is_instance_valid(g):
		return
	for child: Node in (g as Node).get_children():
		if child is Label3D:
			(child as Label3D).visible = false
	var bar: Variant = (g as Node).get("health_bar")
	if bar is Node3D:
		(bar as Node3D).visible = false


## Masque du HUD de combat ce qui n'a pas de sens ici (numéro de vague, chronomètre de vague, panneau des touches,
## fiches coop) : même méthode que le Débordement.
func _quiet_combat_hud() -> void:
	var hud := get_parent().get_node_or_null(^"HUD") if get_parent() != null else null
	if hud == null:
		return
	# numéro de vague, niveau et barre d'expérience du solo : sans objet en manches (aucun niveau ni XP)
	for prop: String in ["wave_label", "level_label", "xp_bar"]:
		var item := hud.get(prop) as CanvasItem
		if item != null:
			item.visible = false
			item.self_modulate.a = 0.0
	for child: Node in hud.find_children("*", "", true, false):
		for prop: String in ["_clock", "_allies_label", "_rerolls_label"]:
			var label := child.get(prop) as CanvasItem
			if label != null:
				label.self_modulate.a = 0.0
	var server: Node = director.get("server")
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			var tag := (h as Node).get_node_or_null(ALLY_TAG) as Node3D if is_instance_valid(h) else null
			if tag != null:
				tag.visible = false
	var root := hud.get("root") as Node
	for n: String in HIDDEN_ROOT_NODES:
		var node := (root.find_child(n, true, false) if root != null else null) as CanvasItem
		if node == null:
			node = hud.find_child(n, true, false) as CanvasItem
		if node != null:
			node.visible = false
			node.set_process(false)
