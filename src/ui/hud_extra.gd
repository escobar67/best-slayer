extends Control
## Compléments du HUD (GDD HUD de combat) : vies restantes, compte à rebours de
## réapparition, bannières des vagues spéciales, barre du boss (marqueurs de phase) avec jauge de déséquilibre
## et état « Étourdi » (GDD Boss scriptés, UI Requirements).
## Construit en code pour ne pas toucher à la scène de l'arène.

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const BossBarModel := preload("res://src/ui/boss_bar_model.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const OfferIndicator := preload("res://src/ui/offer_indicator.gd")
const HudAllies := preload("res://src/ui/hud_allies.gd")
const HudBossBar := preload("res://src/ui/hud_boss_bar.gd")
const HudBossShow := preload("res://src/ui/hud_boss_show.gd")
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const BossArrival := preload("res://src/vfx/boss_arrival.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")
const BossLeapArrival := preload("res://src/vfx/boss_leap_arrival.gd")
const BossRiftArrival := preload("res://src/vfx/boss_rift_arrival.gd")
const BossAssembleArrival := preload("res://src/vfx/boss_assemble_arrival.gd")

## Couleurs de la jauge de déséquilibre : ivoire en charge, blanc pur quand le boss est Étourdi. Jamais l'or,
## réservé aux récompenses (audit point 40).
const STAGGER_COLOR := UiTheme.IVORY
const STUNNED_COLOR := Color(1.0, 1.0, 1.0)

var hud: Node
var _cinematic_alpha: Dictionary = {}
var _cinematic_tween: Tween
var wave_manager: Node
var _player: Node

var _lives_label: Label
var _lives_plate: PanelContainer
var _shown_lives := -1
var _respawn_label: Label
## Coop : alliés à terre (ligne discrète sous le chrono), plan multijoueur E04.
var _allies_label: Label
var _boss_box: VBoxContainer
var _boss_name: Label
## Barre de vie épique (hud_boss_bar.gd, 2026-12-03) et mise en scène des entrées, phases et morts (hud_boss_show.gd).
var _boss_bar: Control
var _boss_show: Control
var _stagger_bar: ProgressBar
## Libellé « ◆ DÉSÉQUILIBRE » à gauche de la jauge (audit point 40).
var _stagger_caption: Label
var _stun_label: Label
## Ancres des marques de phase de la barre (dessinées par hud_boss_bar.gd).
var _phase_markers: Array = []
var _showing_stun := false
var _seed_label: Label
var _respawn_left := -1.0
var _clock: Label
var _streak_label: Label
## Série du HUD v3 (hud_streak.gd) ; null avec le HUD Céleste.
var _streak: Control
## Offres en réserve (« ◆ OFFRE ×N [C] », plan multijoueur E05b).
var _offers: Control
var _rerolls_label: Label
var _rerolls_plate: PanelContainer
var _special := ""


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_build()
	add_child(preload("res://src/ui/hud_danger.gd").new())
	add_child(preload("res://src/ui/hud_gates.gd").new())   # portes de la vague qui vient (R9b, 2026-12-02)
	add_child(preload("res://src/ui/hud_signals.gd").new())   # signal de coop : ennemi, objet, ralliement (2026-12-02)
	var aim := preload("res://src/ui/hud_aim_cursor.gd").new()   # curseur de visée (2026-12-02)
	aim.hud = hud
	add_child(aim)
	add_child(preload("res://src/ui/hud_sheet.gd").new())
	var allies := HudAllies.new()   # coop : portraits des alliés en haut à droite (plan multijoueur E22)
	allies.wave_manager = wave_manager
	add_child(allies)
	_player = Feedback.local_hero_near(self)   # héros local (plan multijoueur E03b)
	if _player:
		_player.connect("respawned", func() -> void: _respawn_left = -1.0; _respawn_label.visible = false)
	if wave_manager and wave_manager.get_parent():
		_offers.set("levelup", wave_manager.get_parent().get_node_or_null(^"LevelUpUI"))
	if wave_manager:
		wave_manager.connect("lives_changed", _on_lives)
		wave_manager.connect("hero_respawning", _on_respawning)
		wave_manager.connect("special_wave", _on_special)
		wave_manager.connect("boss_spawned", _on_boss)
		_on_lives(int(wave_manager.get("lives_left")))
		var srv: Node = wave_manager.get("server")
		if srv != null:
			srv.connect("streak_changed", _on_streak)
		wave_manager.connect("wave_started", func(_w: int, _t: int) -> void:
			_special = ""
			_on_lives(int(wave_manager.get("lives_left"))))
		# Le serveur de partie peut être créé après le HUD : relire les vies au tick suivant
		(func() -> void: _on_lives(int(wave_manager.get("lives_left")))).call_deferred()
		_connect_events.call_deferred()
		_seed_label.text = tr("Graine : %d") % int(Rng.master_seed())


func _build() -> void:
	# Haut gauche : série de kills, sous le compteur de kills (nœud de la scène, placé par hud.gd)
	_streak_label = _label("", UiTheme.TEXT_SECONDARY_MIN, Color("#ffc93c"))
	_place(_streak_label, Control.PRESET_TOP_LEFT, 240.0, 20.0, 560.0, 44.0)
	_streak_label.visible = false
	add_child(_streak_label)
	# Haut centre, sous le numéro de vague : temps restant de la vague · chrono de partie
	_clock = _label("0:00", UiTheme.TEXT_SECONDARY_MIN, Color(0.9, 0.9, 0.95))
	_clock.add_theme_font_override("font", UiTheme.number_font())   # chronomètre : chiffres de même largeur
	_place(_clock, Control.PRESET_CENTER_TOP, -200.0, 42.0, 200.0, 64.0)
	_clock.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_clock)
	# Bas droite : réapparitions restantes (♥ ×N)
	_lives_plate = _corner_plate("LivesPlate", 1, Control.PRESET_BOTTOM_RIGHT, -190.0, -58.0, -10.0, -8.0)
	_lives_label = _label("", 24, Color(1, 0.45, 0.45))
	_place(_lives_label, Control.PRESET_BOTTOM_RIGHT, -260.0, -50.0, -26.0, -14.0)
	_lives_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(_lives_label)
	# Bas gauche : offres en réserve (indicateur, la touche liée à `open_offer`) au-dessus des relances restantes
	_offers = OfferIndicator.new()
	_place(_offers, Control.PRESET_BOTTOM_LEFT, 16.0, -58.0, 16.0, -58.0)
	_offers.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_offers.grow_horizontal = Control.GROW_DIRECTION_END
	add_child(_offers)
	_rerolls_plate = _corner_plate("RerollsPlate", -1, Control.PRESET_BOTTOM_LEFT, 10.0, -46.0, 190.0, -8.0)
	_rerolls_label = _label("", UiTheme.TEXT_SECONDARY_MIN, Color(UiTheme.IVORY, 0.9))
	_place(_rerolls_label, Control.PRESET_BOTTOM_LEFT, 26.0, -38.0, 360.0, -14.0)
	add_child(_rerolls_label)
	if hud != null and HudForgeSkin.enabled(hud.get("cfg")):
		_apply_forged()
	# Graine : déplacée dans le tableau de bord (Tab) ; conservée ici masquée pour les outils
	_seed_label = _label("", UiTheme.TEXT_SECONDARY_MIN, Color(0.8, 0.8, 0.85, 0.7))
	_seed_label.visible = false
	add_child(_seed_label)
	# Compte à rebours de réapparition, au centre (message d'alerte temporaire)
	_respawn_label = _label("", 34, Color(1, 1, 1))
	_place(_respawn_label, Control.PRESET_CENTER, -400.0, 40.0, 400.0, 90.0)
	_respawn_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_respawn_label.visible = false
	add_child(_respawn_label)
	# Coop : alliés à terre, discret, sous le chrono (alerte) ; portraits détaillés en haut à droite (hud_allies.gd)
	_allies_label = _label("", UiTheme.TEXT_SECONDARY_MIN, Color(0.86, 0.86, 0.9, 0.9))
	_place(_allies_label, Control.PRESET_CENTER_TOP, -260.0, 68.0, 260.0, 140.0)
	_allies_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_allies_label.visible = false
	add_child(_allies_label)
	# Barre du boss : remplace la zone de vague en haut au centre (GDD R1, CA-07)
	_boss_box = VBoxContainer.new()
	_boss_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_boss_box.add_theme_constant_override("separation", 3)
	_place(_boss_box, Control.PRESET_CENTER_TOP, -380.0, 6.0, 380.0, 130.0)
	_boss_box.visible = false
	add_child(_boss_box)
	_boss_name = _label("", 30, Color(1, 0.85, 0.6))
	_boss_name.add_theme_font_override("font", UiTheme.title_font())   # nom de boss : caractère occulte
	_boss_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_boss_box.add_child(_boss_name)
	_boss_bar = HudBossBar.new()
	_boss_box.add_child(_boss_bar)
	# Jauge de déséquilibre : libellé + barre ivoire (réglages hud.json > boss_stagger, audit point 40)
	var stagger_cfg: Dictionary = GameData.get_domain("hud").get("boss_stagger", {})
	var stagger_row := HBoxContainer.new()
	stagger_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	stagger_row.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	stagger_row.alignment = BoxContainer.ALIGNMENT_CENTER
	stagger_row.add_theme_constant_override("separation", 8)
	_boss_box.add_child(stagger_row)
	_stagger_caption = _label(tr("hud.desequilibre"), int(stagger_cfg.get("label_px", 14)), UiTheme.IVORY)
	_stagger_caption.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	stagger_row.add_child(_stagger_caption)
	_stagger_bar = _bar(STAGGER_COLOR)
	_stagger_bar.custom_minimum_size = Vector2(float(stagger_cfg.get("width_px", 520.0)), float(stagger_cfg.get("height_px", 12.0)))
	_stagger_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	stagger_row.add_child(_stagger_bar)
	_stun_label = _label(tr("hud.etourdi"), 20, STUNNED_COLOR)
	_stun_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_stun_label.visible = false
	_boss_box.add_child(_stun_label)
	# Mise en scène des boss : plein écran, au-dessus du reste du HUD
	_boss_show = HudBossShow.new()
	add_child(_boss_show)
	move_child(_boss_show, 0)   # sous le reste du HUD : la barre reste visible par-dessus les bandes cinéma
	_boss_show.cinematic_changed.connect(_on_cinematic)


## Entrée de boss : tout le HUD de combat s'efface sous les bandes cinéma, sauf la barre du boss et sa carte-titre,
## puis revient quand les bandes se retirent.
func _on_cinematic(on: bool) -> void:
	if hud == null:
		return
	var targets: Array[CanvasItem] = []
	for n in hud.get_children():
		if n is CanvasItem and n != hud.get("root"):
			targets.append(n)
	for n in (hud.get("root") as Node).get_children():
		if n is CanvasItem and n != self:
			targets.append(n)
	for n in get_children():
		if n is CanvasItem and n != _boss_box and n != _boss_show:
			targets.append(n)
	if _cinematic_tween != null and _cinematic_tween.is_valid():
		_cinematic_tween.kill()
		_cinematic_tween = null
	if on:
		# Fondu court puis masquage : l'opacité de chaque élément est rendue telle quelle, pour ne pas contrarier
		# ses propres fondus (annonces, barre de compétences, écran de fin).
		var faded: Array[CanvasItem] = []
		for c in targets:
			if c.visible and not _cinematic_alpha.has(c):
				_cinematic_alpha[c] = c.modulate.a
				faded.append(c)
		if faded.is_empty():
			return
		_cinematic_tween = create_tween().set_parallel(true)
		for c in faded:
			_cinematic_tween.tween_property(c, "modulate:a", 0.0, 0.25)
		_cinematic_tween.chain().tween_callback(_hide_cinematic_targets)
		return
	_hide_cinematic_targets()
	for c in _cinematic_alpha:
		if is_instance_valid(c):
			(c as CanvasItem).visible = true
	_cinematic_alpha.clear()


## Masque les éléments effacés par l'entrée de boss et leur rend leur opacité d'avant.
func _hide_cinematic_targets() -> void:
	for c in _cinematic_alpha:
		if is_instance_valid(c):
			(c as CanvasItem).visible = false
			(c as CanvasItem).modulate.a = float(_cinematic_alpha[c])


static func _place(c: Control, preset: Control.LayoutPreset, l: float, t: float, r: float, b: float) -> void:
	c.set_anchors_preset(preset)
	c.offset_left = l
	c.offset_top = t
	c.offset_right = r
	c.offset_bottom = b


## Pendant un boss, la barre de boss prend la place de la vague et du chrono (GDD R1, Edge Cases).
func _set_boss_mode(on: bool) -> void:
	_boss_box.visible = on
	_clock.visible = not on
	if hud and hud.get("wave_label") != null:
		(hud.get("wave_label") as Control).visible = not on
	if hud and hud.has_method("set_boss_mode"):
		hud.call("set_boss_mode", on)


func _bar(color: Color) -> ProgressBar:
	var bar := ProgressBar.new()
	bar.show_percentage = false
	bar.max_value = 1.0
	bar.add_theme_stylebox_override("background", UiTheme.bar_background())
	bar.add_theme_stylebox_override("fill", UiTheme.bar_fill(color))
	return bar


## Plaque de coin du HUD (cadre unique, `UiTheme.hud_plate`), posée sous le texte qu'elle porte ; `side` -1 / 1 :
## coin gauche / droit. Elle suit la visibilité de son texte (`_sync_corner_plates`).
func _corner_plate(node_name: String, side: int, preset: Control.LayoutPreset, l: float, t: float, r: float, b: float) -> PanelContainer:
	var p := PanelContainer.new()
	p.name = node_name
	p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	p.add_theme_stylebox_override("panel", UiTheme.hud_plate(side))
	_place(p, preset, l, t, r, b)
	add_child(p)
	return p


func _sync_corner_plates() -> void:
	_lives_plate.visible = _lives_label.visible and _lives_label.text != ""
	_rerolls_plate.visible = _rerolls_label.visible and _rerolls_label.text != ""


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	# Gros libellés (vies, alertes) en chiffres Inter, stables en mouvement ; petits textes en police de lecture
	if size >= 20:
		l.add_theme_font_override("font", UiTheme.number_font())
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


func _process(delta: float) -> void:
	if wave_manager:
		# Vies : relues tant qu'elles diffèrent (le serveur de partie peut naître après le HUD)
		var lives := int(wave_manager.get("lives_left"))
		if lives != _shown_lives:
			_on_lives(lives)
		var e := float(wave_manager.get("elapsed"))
		var left := float(wave_manager.call("wave_time_left")) if wave_manager.has_method("wave_time_left") else -1.0
		var parts: Array[String] = []
		if _special != "":
			parts.append(_special)
		var lt := Model.wave_time_text(left)
		if lt != "":
			parts.append(lt)
		parts.append(Model.format_clock(e))
		_clock.text = "   ·   ".join(parts)
		_refresh_corner_counters()
	_refresh_coop_downs()
	_sync_corner_plates()
	if _respawn_left >= 0.0 and not get_tree().paused:
		_respawn_left = maxf(_respawn_left - delta, 0.0)
		_respawn_label.text = tr("Réapparition dans %.1f s") % _respawn_left


## Coop / PVP (plan multijoueur E04) : compte à rebours du héros local en grand, alliés à terre en petit, relus sur le
## serveur à chaque image (lecture seule). Pas de vies en coop : le compteur ♥ est masqué. Le solo ne passe pas ici.
func _refresh_coop_downs() -> void:
	var srv: Node = wave_manager.get("server") if wave_manager else null
	if srv == null or not srv.has_method("downed") or bool(srv.call("is_solo")):
		return
	_lives_label.visible = false
	var mine := Feedback.local_slot(self)
	var own := ""
	var lines: Array[String] = []
	for d: Dictionary in srv.call("downed"):
		if int(d["slot"]) == mine:
			own = Model.coop_respawn_text(float(d["seconds_left"]), float(d["revive"]))
		else:
			lines.append(Model.ally_down_text(int(d["slot"]), float(d["seconds_left"])))
	_respawn_label.offset_bottom = 130.0   # deux lignes : délai puis réanimation en cours
	if _respawn_label.text != own:   # pas de réécriture (ni de remise en page) tant que le texte ne change pas
		_respawn_label.text = own
	_respawn_label.visible = own != ""
	var allies := "\n".join(lines)
	if _allies_label.text != allies:
		_allies_label.text = allies
	_allies_label.visible = not lines.is_empty()


func _on_streak(streak: int, bonus: float) -> void:
	_streak_label.text = HudModel.streak_text(streak, bonus)
	_streak_label.visible = streak > 0 and _streak == null
	if _streak != null:
		_streak.call("show_streak", streak, bonus)


## HUD v3 « fer forgé » (hud_forge_skin.gd) : série en grand en haut à gauche, chrono sous le filet de la vague,
## vies à côté de la vie, relances sous l'XP. Les plaques de coin disparaissent.
func _apply_forged() -> void:
	var v: Array = (HudForgeSkin.settings(hud.get("cfg")).get("vitals", [58.0, -120.0, 576.0])) as Array
	var left := float(v[0])
	var top := float(v[1])
	_streak = preload("res://src/ui/hud_streak.gd").new()
	_streak.name = "Streak"
	add_child(_streak)
	_place(_streak, Control.PRESET_TOP_LEFT, left, 30.0, left + 360.0, 150.0)
	_place(_clock, Control.PRESET_CENTER_TOP, -200.0, 86.0, 200.0, 110.0)
	_clock.add_theme_color_override("font_color", HudForgeSkin.INK)
	_clock.add_theme_constant_override("outline_size", 0)
	_clock.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	_clock.add_theme_constant_override("shadow_offset_y", 2)
	_lives_plate.add_theme_stylebox_override("panel", StyleBoxEmpty.new())
	_rerolls_plate.add_theme_stylebox_override("panel", StyleBoxEmpty.new())
	_place(_lives_label, Control.PRESET_BOTTOM_LEFT, left + 150.0, top - 34.0, left + 300.0, top - 2.0)
	_lives_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	_lives_label.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	_lives_label.add_theme_font_size_override("font_size", 20)
	_lives_label.add_theme_constant_override("outline_size", 0)
	_lives_label.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	_lives_label.add_theme_constant_override("shadow_offset_y", 2)
	_place(_rerolls_label, Control.PRESET_BOTTOM_LEFT, left, top + 50.0, left + 300.0, top + 74.0)
	_rerolls_label.add_theme_color_override("font_color", Color(HudForgeSkin.INK, 0.7))
	_rerolls_label.add_theme_constant_override("outline_size", 0)
	_rerolls_label.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	_rerolls_label.add_theme_constant_override("shadow_offset_y", 1)
	_place(_offers, Control.PRESET_BOTTOM_LEFT, left, top - 48.0, left, top - 48.0)


func _on_lives(lives: int) -> void:
	_shown_lives = lives
	_lives_label.text = Model.lives_text(lives)


## Bas gauche : relances (compteur du serveur), en lecture seule ; les offres en attente ont leur indicateur.
func _refresh_corner_counters() -> void:
	var srv: Node = wave_manager.get("server")
	if srv != null and srv.get("rerolls") != null:
		_rerolls_label.text = Model.rerolls_text(int((srv.get("rerolls") as RefCounted).call("remaining", Feedback.local_slot(self))))


func _on_respawning(seconds: float, lives: int) -> void:
	_respawn_left = seconds
	_respawn_label.visible = true
	_on_lives(lives)
	if hud and hud.has_method("_show_banner"):
		hud.call("_show_banner", tr("hud.ko_title"), (tr("hud.ko_lives_many") if lives > 1 else tr("hud.ko_lives_one")) % lives, false,
			"ko")


## Événements aléatoires (GDD Événements aléatoires, UI) : bandeau à l'apparition, après un court délai pour ne pas
## couvrir l'annonce de fin de vague. Le directeur est créé par le directeur de vagues, parfois après ce HUD.
func _connect_events() -> void:
	var director: Node = wave_manager.get("events") if wave_manager else null
	if director != null and not director.is_connected("event_announced", _on_event):
		director.connect("event_announced", _on_event)
	var rift: Node = wave_manager.get("rift") if wave_manager else null
	if rift != null and not rift.is_connected("rift_announced", _on_rift):
		rift.connect("rift_announced", _on_rift)
		rift.connect("rift_rewarded", _on_rift_reward)
	var observer: Node = wave_manager.get("boss_observer") if wave_manager else null
	if observer != null and not observer.is_connected("habit_announced", _on_boss_habit):
		observer.connect("habit_announced", _on_boss_habit)


## La Faille s'ouvre (GDD Événements aléatoires, « La Faille ») : bandeau après l'annonce de fin de vague.
func _on_rift(label: String, sub: String) -> void:
	await get_tree().create_timer(float(GameData.get_domain("events").get("announce_delay", 1.2)), false).timeout
	var rift: Node = wave_manager.get("rift") if wave_manager else null
	if hud and rift != null and bool(rift.call("portal_open")) and not bool(wave_manager.get("game_over")):
		hud.call("_show_banner", label, sub, false, "event")


## Récompense de la Faille pour le joueur local : bandeau avec les gains.
func _on_rift_reward(slot: int, gains: Dictionary, _min_rarity: String) -> void:
	if slot != Feedback.local_slot(self) or hud == null or bool(wave_manager.get("game_over")):
		return
	var rift: Node = wave_manager.get("rift")
	var parts: Array[String] = []
	for id: String in gains:
		var res: Dictionary = (GameData.get_domain("currencies").get("resources", {}) as Dictionary).get(id, {})
		parts.append(tr("+%d %s") % [int(gains[id]), tr(str(res.get("short", id)))])
	var label := str((rift.get("cfg") as Dictionary).get("reward_label", "")) if rift else ""
	hud.call("_show_banner", tr(label), tr("  ·  ").join(parts), false, "event")


## Boss adaptatifs (GDD Boss adaptatifs R6) : le boss dit une fois qu'il a repéré une habitude du joueur local.
func _on_boss_habit(slot: int, _habit: String, boss_name: String, line: String) -> void:
	if slot != Feedback.local_slot(self) or hud == null or line == "" or bool(wave_manager.get("game_over")):
		return
	hud.call("_show_banner", tr(boss_name), tr(line), false, "boss")


func _on_event(id: String, label: String, sub: String) -> void:
	var delay := float(GameData.get_domain("events").get("announce_delay", 1.2))
	await get_tree().create_timer(delay, false).timeout
	var director: Node = wave_manager.get("events") if wave_manager else null
	# Un événement remplacé ou retiré (boss, fin) pendant le délai n'est plus annoncé
	if hud and director != null and str(director.get("active_id")) == id and not bool(wave_manager.get("game_over")):
		hud.call("_show_banner", label, sub, false, "event")


func _on_special(label: String, sub: String) -> void:
	_special = label
	var wave: int = wave_manager.current_wave
	await get_tree().create_timer(1.6, false).timeout
	if hud and wave_manager.phase == wave_manager.Phase.WAVE and wave_manager.current_wave == wave:
		hud.call("_show_banner", label, sub, false, "event")


func _on_boss(boss: Node) -> void:
	var data: Dictionary = boss.get("boss")
	_boss_name.text = str(data.get("name", tr("hud.boss")))
	_set_boss_mode(true)
	# Arrivée (2026-12-04) : le boss sort de terre ; à l'impact (`boss_arrival > reveal_share` de intro_time) la carte
	# s'affiche et la barre se remplit sur la part `fill_share` du temps d'entrée qui reste, puis suit sa vie
	var bar_cfg: Dictionary = GameData.get_domain("hud").get("boss_bar", {})
	var arrival_cfg: Dictionary = GameData.get_domain("feedback").get("boss_arrival", {})
	var intro := float(data.get("intro_time", 2.0))
	var reveal := BossArrival.reveal_time(intro, arrival_cfg) if bool(arrival_cfg.get("enabled", true)) \
			and int(boss.get("state")) == 0 else 0.0
	# Entrée par la porte de forge (Contremaître) : la carte vient quand il est sorti, pas à mi-entrée
	var door_reveal := BossDoorArrival.planned_reveal(boss) if reveal > 0.0 else -1.0
	if door_reveal < 0.0 and reveal > 0.0:
		door_reveal = BossLeapArrival.planned_reveal(boss)   # saut géant : la carte tombe après l'atterrissage
	if door_reveal < 0.0 and reveal > 0.0:
		door_reveal = BossRiftArrival.planned_reveal(boss)   # très grande Faille : la carte tombe au cri
	if door_reveal < 0.0 and reveal > 0.0:
		door_reveal = BossAssembleArrival.planned_reveal(boss)   # morceaux assemblés : la carte tombe au cri
	if door_reveal >= 0.0:
		reveal = minf(door_reveal, intro)
	var thresholds: Array = boss.call("phase_thresholds") if boss.has_method("phase_thresholds") else []
	_boss_bar.call("start", thresholds, (intro - reveal) * float(bar_cfg.get("fill_share", 0.9)),
		HudBossShow.accent_of(data), reveal)
	# Garde (Astrarique fermée, 2026-12-10) : la barre montre quand le boss est protégé
	_boss_bar.call("set_guard_source", boss,
		float((data.get("guard", {}) as Dictionary).get("closed_damage_mult", 1.0)))
	boss.connect("boss_health_changed", func(c: float, m: float) -> void: _boss_bar.call("set_health", c, m))
	boss.connect("stagger_changed", func(v: float, m: float) -> void:
		_stagger_bar.max_value = m
		_stagger_bar.value = v
		if BossBarModel.stun_display_ends(_showing_stun, v):
			_set_stun_display(false))
	if boss.has_signal("staggered"):
		boss.connect("staggered", func() -> void: _set_stun_display(true))
	_set_stun_display(false)
	_build_phase_markers(thresholds)
	boss.connect("phase_changed", func(p: int) -> void:
		_reserve_card(float(_boss_show.get("cfg").get("phase_card_seconds", 2.2)))
		_boss_show.call("show_phase", data, p, boss))
	boss.connect("died", func(_b: Node) -> void:
		_set_boss_mode(false)
		# Référence faible : le boss peut être libéré avant l'appel différé (fin de partie, changement de scène) ;
		# un Object libéré passé à call_deferred faisait échouer l'appel et la carte de mort n'était jamais traitée.
		_boss_died.call_deferred(data, weakref(boss)))
	if boss.has_meta("pvp_centre"):
		# Boss commun du Débordement : il peut se retirer sans mourir (fermeture des Brèches) ; la barre part avec lui
		boss.tree_exiting.connect(func() -> void: _set_boss_mode(false))
	_boss_bar.call("set_health", float(boss.get("health")), float(boss.get("max_health")))
	var stagger_config: Dictionary = boss.get("stagger_cfg")
	_stagger_bar.max_value = float(stagger_config.get("threshold", 100.0))
	_stagger_bar.value = float(boss.get("stagger"))
	# La carte-titre du boss prend la première place de la bande des annonces (point 41) : les autres s'empilent dessous
	_reserve_card(reveal + float(_boss_show.get("cfg").get("card_seconds", 3.0)))
	_boss_show.call("show_intro", data, boss, reveal)


## Place de la carte-titre du boss dans la file des annonces du HUD, pendant `seconds`.
func _reserve_card(seconds: float) -> void:
	if hud != null and hud.has_method("reserve_boss_card"):
		hud.call("reserve_boss_card", seconds)


## Mort du boss : gel d'image, flash et secousse, sauf si la partie vient de finir (l'écran de fin prend la place).
func _boss_died(data: Dictionary, boss_ref: WeakRef) -> void:
	var boss := boss_ref.get_ref() as Node if boss_ref != null else null
	var over := (wave_manager != null and bool(wave_manager.get("game_over"))) or (hud != null and bool(hud.get("_game_over")))
	if over:
		_boss_show.call("clear")
	else:
		_boss_show.call("show_death", data, boss)


## Marques de phase de la barre de PV du boss, aux seuils de phase (50 % ; 66 / 33 % pour le final).
func _build_phase_markers(thresholds: Array) -> void:
	_phase_markers = BossBarModel.phase_marker_anchors(thresholds)


## État « Étourdi » de la jauge : couleur éclatante et libellé pendant les 3 s, retour à la normale ensuite.
func _set_stun_display(on: bool) -> void:
	_showing_stun = on
	_stun_label.visible = on
	var fill := _stagger_bar.get_theme_stylebox("fill") as StyleBoxFlat
	if fill:
		fill.bg_color = STUNNED_COLOR if on else STAGGER_COLOR
	if on:
		_stagger_bar.value = _stagger_bar.max_value
