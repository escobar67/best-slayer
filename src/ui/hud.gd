extends CanvasLayer
## HUD de combat (GDD HUD de combat) : vie, XP, niveau et icônes de capacités en bas au centre, vague et chrono
## en haut, kills en haut à gauche, bannières et écrans de fin. Il écoute les signaux du héros local et du
## WaveManager et n'écrit jamais l'état du jeu (ADR-0002).
## Les nœuds de la scène de l'arène sont conservés et repositionnés en code à côté d'une racine `HudRoot`
## (mise à l'échelle du HUD, story hud-007).

const UiTheme := preload("res://src/ui/ui_theme.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const AbilityIcon := preload("res://src/ui/hud_ability_icon.gd")
const Alerts := preload("res://src/ui/hud_alerts.gd")
const EndScreen := preload("res://src/ui/hud_end_screen.gd")
const EndRecap := preload("res://src/ui/end_recap_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const HudScaler := preload("res://src/ui/hud_scaler.gd")
const CelestePlate := preload("res://src/ui/celeste_plate.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")

## Emplacements de capacités (bas centre, à droite de la vie). `ratio` : méthode du héros qui renvoie
## restant / total ; `flight` : méthode optionnelle « compétence en vol » ; `signal` : jauge pilotée par signal
## (value, max). Une autre capacité (héros futurs) s'ajoute ici sans toucher au reste du HUD.
const ABILITY_SLOTS: Array[Dictionary] = [
	{"id": "dash", "action": "dash", "glyph": "dash", "color": Color("#c8d6e5"), "ratio": "get_dash_cooldown_ratio"},
	{"id": "skill", "action": "skill", "glyph": "skill", "color": Color("#ff8a1f"), "ratio": "get_skill_cooldown_ratio",
		"flight": "is_skill_in_flight"},
	{"id": "ult", "action": "ultimate", "glyph": "ult", "color": Color("#ff8a1f"), "signal": "ultimate_changed"},
]

const HUB_SCENE := "res://src/levels/hub/hub.tscn"

@export var wave_manager: Node

@onready var health_bar: ProgressBar = $HealthBar
@onready var health_label: Label = $HealthBar/Value
@onready var kills_label: Label = $Kills
@onready var wave_label: Label = $Wave
@onready var banner: Label = $Banner
@onready var subtitle: Label = $Subtitle
@onready var dash_bar: ProgressBar = $DashBar
@onready var skill_bar: ProgressBar = $SkillBar
@onready var skill_label: Label = $SkillLabel
@onready var level_label: Label = $Level
@onready var xp_bar: ProgressBar = $XpBar
@onready var items_label: Label = $Items

## Racine plein écran de tous les éléments du HUD (échelle / opacité)
var root: Control
## Icônes par id d'emplacement
var icons := {}
var cfg := {}

var _player: Node
var _game_over := false
var _banner_tween: Tween
## Transformations gagnées (noms, ordre d'obtention), en tête de la liste des objets.
var _transfo_names: Array[String] = []
var _item_counts := {}
var _item_order: Array[String] = []
var _crescent_label: Label
var _skill_bar_tween: Tween
var _hp_fill: StyleBoxFlat
var _ready_state := {}
## Bord rouge de vie basse (story hud-003)
var alerts: Control
## Écran de fin affiché (story hud-006), null pendant la partie
var end_screen: Control
## Sortie de la partie depuis l'écran de fin (« Rejouer », « Hub ») : reçoit le chemin de la scène visée. Injecté par
## les tests pour suivre les vrais boutons sans quitter l'arène ; invalide = vrai changement de scène.
var leave_match: Callable = Callable()
## Traînée blanche de la vie perdue : ratio affiché, écart au moment du coup, temps depuis le coup
var trail_ratio := 1.0
var _hp_ratio := 1.0
var _trail_gap := 0.0
var _trail_held := 0.0
var _trail_rect: ColorRect
var _flash_age := {}
var _xp_glow_left := 0.0
var _last_xp := -1


func _ready() -> void:
	cfg = GameData.get_domain("hud")
	_build_root()
	_build_alerts()
	_layout_scene_nodes()
	_build_icons()
	_player = Feedback.local_hero_near(self)   # le héros de CE poste, même s'il n'est pas premier du groupe (E03b)
	if _player:
		_player.connect("health_changed", _on_health_changed)
		_on_health_changed(_player.get("health"), _player.get("max_health"))
		_player.connect("xp_changed", _on_xp_changed)
		_player.connect("item_added", _on_item_added)
		# K.O. : la barre de compétences s'efface pour laisser voir le corps (caméra de mort), revient à la réapparition
		if _player.has_signal("died"):
			_player.connect("died", _fade_skill_bar.bind(false))
		if _player.has_signal("respawned"):
			_player.connect("respawned", _fade_skill_bar.bind(true))
		if _player.has_signal("transformation_gained"):
			_player.connect("transformation_gained", _on_transformation_gained)
		_on_xp_changed(0, int(_player.call("xp_needed")), 1)
		if _player.get("hero_id") == "severe":
			_crescent_label = Label.new()
			add_child(_crescent_label)
			_crescent_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
			_crescent_label.offset_left = -220
			_crescent_label.offset_right = 220
			_crescent_label.offset_top = -216
			_crescent_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			_crescent_label.add_theme_color_override("font_color", Color(1.0, 0.79, 0.56))
			_crescent_label.add_theme_color_override("font_outline_color", Color.BLACK)
			_crescent_label.add_theme_constant_override("outline_size", 5)
		_connect_signal_slots()
	if wave_manager:
		wave_manager.connect("kills_changed", _on_kills_changed)
		wave_manager.connect("wave_started", _on_wave_started)
		wave_manager.connect("victory", _on_victory)
		wave_manager.connect("defeat", _on_defeat)
	_on_kills_changed(0)
	var extra := preload("res://src/ui/hud_extra.gd").new()
	extra.hud = self
	extra.wave_manager = wave_manager
	root.add_child(extra)
	var mutator_banner := preload("res://src/ui/hud_mutators.gd").new()
	mutator_banner.wave_manager = wave_manager
	root.add_child(mutator_banner)
	var pause_menu := preload("res://src/ui/pause_menu.gd").new()
	pause_menu.name = "PauseMenu"
	pause_menu.wave_manager = wave_manager
	add_child(pause_menu)
	if wave_manager and wave_manager.server and wave_manager.server.economy_enabled():
		_add_forge_shop()
	elif wave_manager and wave_manager.server:
		# Coop (plan multijoueur E06b) : la partie démarre une image après ce HUD (héros 2 à 4 créés d'abord) ; l'écran
		# du Forgeron est ajouté au démarrage (première phase) si le mode a un Forgeron.
		wave_manager.server.phase_changed.connect(func(_phase: int) -> void:
			if is_inside_tree() and get_node_or_null("ForgeShop") == null and wave_manager.server.economy_enabled():
				_add_forge_shop(), CONNECT_ONE_SHOT)
	if wave_manager:
		var merchant := preload("res://src/ui/merchant_shop.gd").new()
		merchant.name = "MerchantShop"
		merchant.wave_manager = wave_manager
		add_child(merchant)
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.has_signal("bindings_changed"):
		settings.connect("bindings_changed", _refresh_keys)
	_refresh_keys()
	wave_label.text = Model.wave_text(0, 0)
	banner.modulate.a = 0.0
	subtitle.modulate.a = 0.0
	# Taille et opacité du HUD (story hud-007) : au démarrage, à chaque réglage et si la fenêtre change
	banner.set_meta(HudScaler.FIXED_META, true)   # annonces plein écran : taille et fondu propres
	subtitle.set_meta(HudScaler.FIXED_META, true)
	if settings != null and settings.has_signal("gameplay_changed"):
		settings.connect("gameplay_changed", apply_hud_settings)
	get_viewport().size_changed.connect(apply_hud_settings)
	apply_hud_settings.call_deferred()


## Applique `hud_scale` / `hud_opacity` des réglages joueur (bornés par hud.json) ; pleine opacité en fin de partie.
func apply_hud_settings() -> void:
	if not is_inside_tree():
		return
	var settings := get_node_or_null("/root/Settings")
	var values := HudScaler.read(settings.get("gameplay") if settings != null else {}, cfg)
	if _game_over:
		values["opacity"] = 1.0
	HudScaler.apply(self, root, values)
	# Compteurs de la forge (coin haut droit) : même taille ; opacité pleine (la boutique est un menu)
	var forge := get_node_or_null("ForgeShop") as CanvasLayer
	if forge != null:
		HudScaler.apply(forge, null, {"scale": values["scale"], "opacity": 1.0})


# --- Construction ---------------------------------------------------------------------

func _build_root() -> void:
	root = Control.new()
	root.name = "HudRoot"
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(root)
	move_child(root, 0)
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# Les nœuds de la scène restent enfants directs du HUD (chemins « HUD/Banner »… inchangés) ;
	# la racine, placée en premier, sert de calque arrière (alerte de vie basse) et d'hôte pour les icônes.


## Place un contrôle : ancrage `preset` puis décalages (gauche, haut, droite, bas).
static func place(c: Control, preset: Control.LayoutPreset, l: float, t: float, r: float, b: float) -> void:
	c.set_anchors_preset(preset)
	c.offset_left = l
	c.offset_top = t
	c.offset_right = r
	c.offset_bottom = b


func _build_alerts() -> void:
	alerts = Alerts.new()
	alerts.name = "LowHealthAlert"
	alerts.set("period", float(cfg.get("low_health_pulse_period", 0.9)))
	alerts.set("min_alpha", float(cfg.get("low_health_pulse_min", 0.25)))
	alerts.set("max_alpha", float(cfg.get("low_health_pulse_max", 0.6)))
	root.add_child(alerts)
	root.move_child(alerts, 0)


func _layout_scene_nodes() -> void:
	# Bas centre (maquette design/art/PNG) : éclat sombre, vie en haut, puis niveau à gauche de la barre d'XP
	var plate := PanelContainer.new()
	plate.name = "VitalsPlate"
	plate.theme_type_variation = &"PlatePanel"
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(plate)
	place(plate, Control.PRESET_CENTER_BOTTOM, -330.0, -92.0, 330.0, -6.0)
	place(health_bar, Control.PRESET_CENTER_BOTTOM, -250.0, -74.0, 250.0, -52.0)
	_hp_fill = UiTheme.bar_fill(Model.HP_HIGH_COLOR)
	health_bar.add_theme_stylebox_override("fill", _hp_fill)
	health_bar.add_theme_stylebox_override("background", UiTheme.bar_background())
	xp_bar.add_theme_stylebox_override("fill", UiTheme.bar_fill(Color(0.3, 0.85, 1.0)))
	xp_bar.add_theme_stylebox_override("background", UiTheme.bar_background())
	# Traînée blanche (vie perdue) : dans la partie vide de la barre, entre la vie actuelle et l'ancienne
	_trail_rect = ColorRect.new()
	_trail_rect.name = "DamageTrail"
	# Gris chaud et non blanc : la vie perdue reste lisible à côté de la vie à mi-niveau, ivoire (code couleur 2026-11-23)
	_trail_rect.color = Color(0.56, 0.525, 0.463, 0.9)
	_trail_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	health_bar.add_child(_trail_rect)
	health_bar.move_child(_trail_rect, 0)
	_trail_rect.anchor_top = 0.0
	_trail_rect.anchor_bottom = 1.0
	_trail_rect.offset_top = 1.0
	_trail_rect.offset_bottom = -1.0
	_trail_rect.visible = false
	health_label.add_theme_font_override("font", UiTheme.number_font())
	health_label.add_theme_font_size_override("font_size", 16)
	health_label.add_theme_color_override("font_outline_color", Color.BLACK)
	health_label.add_theme_constant_override("outline_size", 4)
	place(xp_bar, Control.PRESET_CENTER_BOTTOM, -150.0, -36.0, 250.0, -30.0)
	place(level_label, Control.PRESET_CENTER_BOTTOM, -250.0, -46.0, -160.0, -20.0)
	level_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	level_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	level_label.add_theme_color_override("font_color", UiTheme.TEXT)
	level_label.add_theme_font_override("font", UiTheme.number_font())   # chiffres en Inter : le 1 de Cinzel se lit I
	level_label.add_theme_font_size_override("font_size", 15)
	level_label.add_theme_color_override("font_outline_color", Color.BLACK)
	level_label.add_theme_constant_override("outline_size", 4)
	# Haut centre : numéro de vague (temps restant et chrono dessous, voir hud_extra.gd)
	_plate_behind("WavePlate", Control.PRESET_CENTER_TOP, -250.0, 4.0, 250.0, 72.0)
	place(wave_label, Control.PRESET_CENTER_TOP, -260.0, 10.0, 260.0, 40.0)
	wave_label.theme_type_variation = &"NumberLabel"   # « Vague 1 / 20 » : chiffres en Inter (le 1 de Cinzel se lit I)
	wave_label.add_theme_font_size_override("font_size", 22)
	banner.theme_type_variation = &"TitleLabel"
	banner.add_theme_font_size_override("font_size", 84)
	banner.add_theme_color_override("font_color", UiTheme.TEXT)
	# Aide des touches : sous les compteurs du coin haut gauche, pour ne plus chevaucher la vague et les kills
	var hint := get_node_or_null("Controls") as Label
	if hint:
		place(hint, Control.PRESET_TOP_LEFT, 20.0, 78.0, 560.0, 130.0)
		hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		hint.add_theme_font_size_override("font_size", 14)
		hint.add_theme_constant_override("outline_size", 4)
		hint.add_theme_color_override("font_outline_color", Color.BLACK)
	# Haut gauche : kills
	_plate_behind("KillsPlate", Control.PRESET_TOP_LEFT, 8.0, 4.0, 230.0, 60.0)
	place(kills_label, Control.PRESET_TOP_LEFT, 40.0, 16.0, 220.0, 48.0)
	kills_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	kills_label.add_theme_font_override("font", UiTheme.number_font())
	kills_label.add_theme_font_size_override("font_size", 20)
	kills_label.add_theme_color_override("font_outline_color", Color.BLACK)
	kills_label.add_theme_constant_override("outline_size", 4)
	# Barres de recharge et liste d'objets en texte : remplacées par les icônes et le tableau de bord (Tab)
	for n in ["DashLabel", "DashBar", "SkillBar"]:
		var c := get_node_or_null(n) as CanvasItem
		if c:
			c.visible = false
	items_label.visible = false
	# Texte de compétence du héros (rappel, relance, garde…) au-dessus des icônes
	place(skill_label, Control.PRESET_CENTER_BOTTOM, -300.0, -202.0, 300.0, -178.0)
	skill_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	skill_label.add_theme_color_override("font_outline_color", Color.BLACK)
	skill_label.add_theme_constant_override("outline_size", 5)
	if UiTheme.is_celeste():
		_layout_celeste()


## Style d'interface nouveau (design/ux/style-interface.md, brouillon du 2026-11-23) : chaque plaque a sa propre
## découpe d'éclat (graine différente), les éliminations passent en légende + grand nombre, la vague garde sa place.
## Le style est lu à la création du HUD : un changement dans les options vaut pour la partie suivante.
func _layout_celeste() -> void:
	# Céleste v2 (2026-11-25, choix de Juan David) : plaques ornées (arche, filets, constellations), `celeste_plate.gd`.
	var variants := {"VitalsPlate": CelestePlate.Variant.VITALS, "WavePlate": CelestePlate.Variant.ARCH,
			"KillsPlate": CelestePlate.Variant.LEFT}
	for plate_name: String in variants:
		var plate := root.get_node_or_null(plate_name) as PanelContainer
		if plate != null:
			plate.add_theme_stylebox_override("panel", CelestePlate.make(variants[plate_name], 18, 8))
	place(root.get_node("KillsPlate") as Control, Control.PRESET_TOP_LEFT, 10.0, 8.0, 196.0, 78.0)
	var caption := Label.new()
	caption.name = "KillsCaption"
	caption.text = tr("hud.kills_caption")
	caption.theme_type_variation = &"TechLabel"
	caption.add_theme_font_size_override("font_size", 13)
	caption.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.72))
	caption.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(caption)
	place(caption, Control.PRESET_TOP_LEFT, 30.0, 14.0, 190.0, 32.0)
	place(kills_label, Control.PRESET_TOP_LEFT, 30.0, 28.0, 190.0, 70.0)
	kills_label.add_theme_font_size_override("font_size", 32)
	kills_label.add_theme_color_override("font_color", UiTheme.IVORY)
	place(root.get_node("WavePlate") as Control, Control.PRESET_CENTER_TOP, -200.0, 6.0, 200.0, 72.0)
	place(wave_label, Control.PRESET_CENTER_TOP, -210.0, 12.0, 210.0, 40.0)
	wave_label.add_theme_color_override("font_color", UiTheme.IVORY)
	var hint := get_node_or_null("Controls") as Control
	if hint:
		place(hint, Control.PRESET_TOP_LEFT, 20.0, 88.0, 560.0, 140.0)


## Texte du compteur d'éliminations selon le style d'interface (nouveau : « 037 » sous la légende ; classique :
## « Kills : 37 »).
static func kills_display(kills: int) -> String:
	return Model.kills_value(kills) if UiTheme.is_celeste() else Model.kills_text(kills)


## Petit éclat sombre derrière un groupe de textes du HUD.
func _plate_behind(node_name: String, preset: Control.LayoutPreset, l: float, t: float, r: float, b: float) -> void:
	var p := PanelContainer.new()
	p.name = node_name
	p.theme_type_variation = &"PlatePanel"
	p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(p)
	place(p, preset, l, t, r, b)


func _build_icons() -> void:
	var row := HBoxContainer.new()
	row.name = "Abilities"
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 14)
	root.add_child(row)
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	place(row, Control.PRESET_CENTER_BOTTOM, -170.0, -172.0, 170.0, -98.0)
	for slot: Dictionary in ABILITY_SLOTS:
		var icon: Control = AbilityIcon.new()
		icon.name = "Icon_%s" % slot["id"]
		icon.set("glyph", slot["glyph"])
		icon.set("accent", slot["color"])
		row.add_child(icon)
		icons[slot["id"]] = icon
		_ready_state[slot["id"]] = true


## Fondu de la barre de compétences au K.O. du héros local (demande de Juan David, 2026-11-26 : le corps filmé par
## la caméra de mort ne doit pas être caché par l'interface) : icônes, nom de la compétence, compteur de croissants.
## Durées : `hud.json > ko_skill_bar`. La vie, l'XP et le décompte de réapparition restent affichés.
func _fade_skill_bar(shown: bool) -> void:
	var ko: Dictionary = cfg.get("ko_skill_bar", {})
	var seconds := float(ko.get("fade_in_s" if shown else "fade_out_s", 0.3))
	if _skill_bar_tween and _skill_bar_tween.is_valid():
		_skill_bar_tween.kill()
	_skill_bar_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
	for c: CanvasItem in [root.get_node_or_null("Abilities"), skill_label, _crescent_label]:
		if c != null:
			_skill_bar_tween.tween_property(c, "modulate:a", 1.0 if shown else 0.0, maxf(seconds, 0.01))


## Emplacements pilotés par signal (jauge d'ultime) : si le héros n'a pas le signal, l'icône est masquée.
func _connect_signal_slots() -> void:
	for slot: Dictionary in ABILITY_SLOTS:
		if not slot.has("signal"):
			continue
		var icon: Control = icons[slot["id"]]
		var sig := str(slot["signal"])
		icon.visible = _player.has_signal(sig)
		if icon.visible:
			var id := str(slot["id"])
			_player.connect(sig, func(v: float, m: float) -> void: _on_gauge(id, v, m))
			var max_v: float = float(_player.call("ult_max")) if _player.has_method("ult_max") else 1.0
			_on_gauge(id, float(_player.get("ult_charge")) if "ult_charge" in _player else 0.0, max_v)


## Touches affichées sous les icônes : lues dans les liaisons (suivent le remappage, CA-05).
func _refresh_keys() -> void:
	var settings := get_node_or_null("/root/Settings")
	for slot: Dictionary in ABILITY_SLOTS:
		var label := "—"
		if settings != null and settings.has_method("binding_label"):
			label = str(settings.call("binding_label", slot["action"], "kb"))
		(icons[slot["id"]] as Control).call("set_key", Model.short_key(label))


# --- Mise à jour ----------------------------------------------------------------------------

func _process(delta: float) -> void:
	_update_feedback(delta)
	if wave_manager and not _game_over:
		if wave_manager.phase == wave_manager.Phase.BOSS:
			wave_label.text = "Boss final" if wave_manager._boss_is_final else "Boss intermédiaire"
		elif wave_manager.phase == wave_manager.Phase.BREAK:
			# Compte à rebours, ou joueurs que la pause attend en coop (retour du test du 2026-11-22)
			wave_label.text = Model.break_text(wave_manager.break_left(), wave_manager.break_waiting_slots(),
				wave_manager.final_boss_in() >= 0.0, tr)
	if not _player:
		return
	# Texte de compétence propre à chaque héros (relance, rappel…) et croissants de Sévère
	skill_label.text = str(_player.call("skill_prompt"))
	if _crescent_label:
		_crescent_label.text = str(_player.call("crescent_prompt"))
	for slot: Dictionary in ABILITY_SLOTS:
		if not slot.has("ratio") or not _player.has_method(slot["ratio"]):
			continue
		var in_flight := slot.has("flight") and _player.has_method(slot["flight"]) and bool(_player.call(slot["flight"]))
		var st := Model.ability_state(float(_player.call(slot["ratio"])), in_flight)
		_apply_icon(str(slot["id"]), st)


func _apply_icon(id: String, st: Dictionary) -> void:
	var icon: Control = icons[id]
	icon.call("set_state", st["fill"], st["barred"], st["ready"])
	if Model.just_ready(bool(_ready_state.get(id, true)), bool(st["ready"])):
		on_ability_ready(id)
	_ready_state[id] = st["ready"]


## Une capacité vient d'être prête (front montant) : petit flash de l'icône, une seule fois.
func on_ability_ready(id: String) -> void:
	_flash_age[id] = 0.0


## Lecture des changements (GDD R6) : traînée de vie, flash des icônes, éclat de l'XP.
func _update_feedback(delta: float) -> void:
	_trail_held += delta
	trail_ratio = Model.trail_step(trail_ratio, _hp_ratio, _trail_gap, _trail_held, delta,
		float(cfg.get("damage_trail_hold", 0.15)), float(cfg.get("damage_trail_fade", 0.4)))
	_trail_rect.visible = trail_ratio > _hp_ratio + 0.001
	if _trail_rect.visible:
		_trail_rect.anchor_left = _hp_ratio
		_trail_rect.anchor_right = trail_ratio
		_trail_rect.offset_left = 0.0
		_trail_rect.offset_right = 0.0
	var flash_time := float(cfg.get("ready_flash_time", 0.3))
	for id: String in _flash_age.keys():
		_flash_age[id] = float(_flash_age[id]) + delta
		var f := Model.flash_alpha(float(_flash_age[id]), flash_time)
		(icons[id] as Control).set("flash", f)
		if f <= 0.0:
			_flash_age.erase(id)
	if _xp_glow_left > 0.0:
		_xp_glow_left = maxf(_xp_glow_left - delta, 0.0)
		var g := Model.flash_alpha(float(cfg.get("xp_glow_time", 0.35)) - _xp_glow_left, float(cfg.get("xp_glow_time", 0.35)))
		xp_bar.modulate = Color(1.0 + 0.8 * g, 1.0 + 0.8 * g, 1.0 + 0.8 * g, xp_bar.modulate.a)


func _on_gauge(id: String, value: float, maximum: float) -> void:
	var st := Model.ult_state(value, maximum)
	var icon: Control = icons[id]
	icon.set("glow", st["ready"])
	_apply_icon(id, {"fill": st["fill"], "barred": false, "ready": st["ready"]})


## Fin de partie : Entrée / Échap sont gérés par l'écran de fin seul (`hud_end_screen.gd`), derrière son verrou.
## Un raccourci ici passait par-dessus : un saut (même touche que « valider ») relançait la partie à la victoire.


func _on_health_changed(current: float, maximum: float) -> void:
	health_bar.max_value = maximum
	health_bar.value = current
	health_label.text = Model.hp_text(current, maximum)
	var ratio := clampf(current / maxf(maximum, 1.0), 0.0, 1.0)
	var low := float(cfg.get("low_health_threshold", 0.3))
	_hp_fill.bg_color = Model.hp_color(ratio, low, float(cfg.get("mid_health_threshold", 0.6)))
	if ratio < _hp_ratio:
		# Coup reçu : la traînée garde l'ancienne valeur, puis fond (perte en deux temps)
		trail_ratio = maxf(trail_ratio, _hp_ratio)
		_trail_gap = trail_ratio - ratio
		_trail_held = 0.0
	else:
		trail_ratio = ratio
	_hp_ratio = ratio
	if alerts:
		alerts.call("set_active", Model.low_health_alert(ratio, low))


func _on_kills_changed(kills: int) -> void:
	kills_label.text = kills_display(kills)


func _on_wave_started(wave: int, total: int) -> void:
	wave_label.text = Model.wave_text(wave, total)
	# Centre et haut dégagés en combat (CA-02) : l'aide des touches s'efface à la première vague
	var hint := get_node_or_null("Controls") as CanvasItem
	if hint and hint.visible:
		var tw := create_tween()
		tw.tween_property(hint, "modulate:a", 0.0, 0.6)
		tw.tween_callback(func() -> void: hint.visible = false)
	var sub := tr("Dernière vague avant le boss !") if wave == total else ""
	_show_banner(tr("VAGUE %d") % wave, sub, false)


func _on_victory(time: float, kills: int) -> void:
	if end_screen != null:
		return   # une seule fin par partie : la première affichée reste
	_game_over = true
	_end_backdrop("bg_victoire")
	_show_end_screen(true, "", time, kills, int(wave_manager.get("current_wave")) if wave_manager else 0)


func _on_defeat(wave: int, kills: int) -> void:
	if end_screen != null:
		return
	_game_over = true
	_end_backdrop("bg_defaite")
	var reason := str(wave_manager.get("defeat_reason")) if wave_manager else ""
	var time := float(wave_manager.get("elapsed")) if wave_manager else 0.0
	_show_end_screen(false, reason, time, kills, wave)


## Écran du Forgeron (Vulcain 2.0), branché sur le serveur de partie.
func _add_forge_shop() -> void:
	var forge := preload("res://src/ui/forge_shop.gd").new()
	forge.name = "ForgeShop"
	forge.server = wave_manager.server
	add_child(forge)


## Écran de fin (story hud-006) : bilan du modèle pur, « Rejouer » / « Hub ».
func _show_end_screen(won: bool, reason: String, time: float, kills: int, wave: int) -> void:
	var level := int(_player.get("level")) if _player else 0
	var server: Node = wave_manager.get("server") if wave_manager else null
	var damage := int(server.get("damage_dealt")) if server != null else -1
	# Les annonces en cours (vague, boss) s'effacent : l'écran de fin les remplace
	if _banner_tween and _banner_tween.is_valid():
		_banner_tween.kill()
	banner.modulate.a = 0.0
	subtitle.modulate.a = 0.0
	var screen := EndScreen.new()
	screen.set_meta("hud_fixed", true)   # ni mise à l'échelle ni opacité du HUD (story hud-007)
	screen.lock = float(cfg.get("end_screen_lock", 0.8))
	screen.lock_quiet = float(cfg.get("end_screen_lock_quiet", 0.35))
	screen.lock_max = float(cfg.get("end_screen_lock_max", 2.5))
	add_child(screen)
	screen.replay_requested.connect(_replay)
	screen.hub_requested.connect(_go_hub)
	if not replay_target(server).is_empty():
		# Partie en ligne : « Rejouer » ramène tout le monde au salon ; le hub quitte le salon (retour du test du 2026-11-22)
		screen.replay_button.text = tr("end.replay_together")
		screen.hub_button.text = tr("end.leave_to_hub")
	# Coop / PVP (plan multijoueur E07) : bilan de l'équipe, puis celui du joueur local
	var mine: Dictionary = {}
	if server != null and not bool(server.call("is_solo")) and is_instance_valid(_player):
		mine = server.call("player_stats", int(server.call("slot_of_hero", _player)))
	screen.show_summary(Model.end_summary(won, reason, time, kills, level, wave, damage, mine))
	screen.show_meta(ProfileService.last_meta_report)   # PM, objectifs, rang, déblocages (Méta-progression)
	_show_recap(screen, server)
	end_screen = screen
	apply_hud_settings()   # l'illustration de fin reste opaque quel que soit le réglage d'opacité


## Récapitulatif du joueur local (dégâts par source, objets décisifs) : lecture seule du serveur de partie et du héros.
func _show_recap(screen: Control, server: Node) -> void:
	if server == null or not is_instance_valid(_player) or not server.has_method("damage_sources") \
			or not server.has_method("slot_of_hero"):
		return
	var slot := int(server.call("slot_of_hero", _player))
	if slot < 1:
		return   # héros local non inscrit : jamais les dégâts d'un autre joueur à sa place
	var hero_id := str(_player.get("hero_id"))
	var recap_cfg: Dictionary = cfg.get("end_recap", {})
	var recap := EndRecap.build(server.call("damage_sources", slot), recap_cfg,
		GameData.get_domain("hero_" + hero_id), _player.get("picked_items"))
	screen.call("show_recap", recap, Roster.COLORS.get(hero_id, UiTheme.ACCENT),
		GameData.get_domain("loot_items").get("rarities", {}), recap_cfg)


## Rejouer / hub depuis l'écran de fin : la pause est levée par le serveur (ADR-0011, plan multijoueur E06a) ; la
## remise de `Engine.time_scale` à 1 n'est qu'une garde (aucun ralenti global en jeu). Réseau (E16b) : seul l'hôte
## relancera, l'invité retournera au menu.
func _replay() -> void:
	Engine.time_scale = 1.0
	_unpause()
	var target := replay_target(wave_manager.get("server") if wave_manager else null)
	if not target.is_empty():
		_leave(target, false)
		return
	# Même arène, relancée derrière l'écran de chargement comme depuis le hub : plus de gel sur l'écran de fin, et
	# l'arrivée du héros attend la fin du chargement (GDD Menus & hub R10-R11)
	var path := match_scene_path()
	if path.is_empty() and not leave_match.is_valid():
		get_tree().reload_current_scene()
	else:
		_leave(path, true)


## Où mène « Rejouer » : "" = relancer la même arène (solo, coop locale) ; l'accueil après une coop EN RÉSEAU : la session
## y est restée ouverte et son salon s'y rouvre (« Rejouer ensemble », `NetSession._back_to_lobby`) ; si l'hôte est parti,
## l'accueil montre son message. Relancer l'arène donnerait une coop sans réseau aux héros inertes.
static func replay_target(server: Object) -> String:
	if server != null and is_instance_valid(server) and server.has_meta(&"online_match"):
		return "res://src/ui/main_menu.tscn"
	return ""


func _go_hub() -> void:
	Engine.time_scale = 1.0
	_unpause()
	_leave(HUB_SCENE, false)


## Fichier de la scène de la partie : la plus haute scène qui contient le HUD (le Radôme instancie l'arène, son
## fichier est celui du Radôme). "" si le HUD n'est dans aucune scène enregistrée.
func match_scene_path() -> String:
	var path := ""
	var n: Node = self
	while n != null:
		if not n.scene_file_path.is_empty():
			path = n.scene_file_path
		n = n.get_parent()
	return path


func _leave(path: String, with_loading_screen: bool) -> void:
	if leave_match.is_valid():
		leave_match.call(path)
	elif with_loading_screen:
		LoadingScreen.launch(get_tree(), path, LoadingScreen.solo_info())
	else:
		get_tree().change_scene_to_file(path)


func _unpause() -> void:
	var server: Node = wave_manager.get("server") if wave_manager else null
	if is_instance_valid(server) and server.has_method("set_paused"):
		server.call("set_paused", false)
	else:
		get_tree().paused = false


## Illustration de fin de partie, en fondu derrière la bannière (le HUD de combat passe dessous).
func _end_backdrop(texture_name: String) -> void:
	var bg := UiTheme.backdrop(texture_name)
	bg.name = "EndBackdrop"
	root.add_child(bg)
	bg.modulate = Color(0.8, 0.8, 0.85, 0.0)   # légèrement assombrie pour que la bannière reste lisible
	create_tween().tween_property(bg, "modulate:a", 1.0, 0.8)
	for c: CanvasItem in [health_bar, xp_bar, level_label, kills_label, wave_label, skill_label, get_node_or_null("Controls"),
			get_node_or_null("KillsCaption")]:
		if c:
			c.visible = false


func _show_banner(title: String, sub: String, persistent: bool) -> void:
	# Une annonce passagère (vague, K.O., vague spéciale) ne doit jamais effacer l'écran de fin de partie
	if _game_over and not persistent:
		return
	banner.add_theme_color_override("font_color", UiTheme.TEXT)   # la couleur d'une transformation ne vaut que pour sa bannière
	if _banner_tween and _banner_tween.is_valid():
		_banner_tween.kill()
	banner.text = title
	subtitle.text = sub
	banner.pivot_offset = banner.size * 0.5
	banner.scale = Vector2.ONE * 1.5
	banner.modulate.a = 1.0
	subtitle.modulate.a = 1.0
	_banner_tween = create_tween()
	_banner_tween.tween_property(banner, "scale", Vector2.ONE, 0.25) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	if not persistent:
		_banner_tween.tween_interval(maxf(float(cfg.get("banner_seconds", 2.0)) - 0.6, 0.2))
		_banner_tween.tween_property(banner, "modulate:a", 0.0, 0.4)
		_banner_tween.parallel().tween_property(subtitle, "modulate:a", 0.0, 0.4)


func _on_xp_changed(xp: int, needed: int, level: int) -> void:
	level_label.text = tr("Niveau %d") % level
	if _last_xp >= 0 and (xp > _last_xp or level > int(level_label.get_meta("level", level))):
		_xp_glow_left = float(cfg.get("xp_glow_time", 0.35))
	_last_xp = xp
	level_label.set_meta("level", level)
	xp_bar.max_value = needed
	xp_bar.value = xp


func _on_item_added(item: Dictionary) -> void:
	var item_name := str(item.get("name", "?"))
	if not _item_counts.has(item_name):
		_item_order.append(item_name)
	_item_counts[item_name] = int(_item_counts.get(item_name, 0)) + 1
	_refresh_items_label()


## Transformation de build (GDD Objets & raretés R14, R15) : bannière à sa couleur et ligne en tête de la liste.
## Rien pendant la reprise d'une partie suspendue (le héros rejoue ses objets) : seule la liste est remise.
func _on_transformation_gained(info: Dictionary) -> void:
	_transfo_names.append(str(info.get("name", "?")))
	_refresh_items_label()
	if _player != null and bool(_player.get("_replaying_items")):
		return
	var kind := tr("ÉVEIL") if str(info.get("kind", "")) == "awakening" else tr("TRANSFORMATION")
	_show_banner(tr("%s : %s") % [kind, str(info.get("name", "")).to_upper()], tr(str(info.get("sub", ""))), false)
	banner.add_theme_color_override("font_color", Color(str(info.get("color", "#ffffff"))))


func _refresh_items_label() -> void:
	var lines: Array[String] = []
	for n in _transfo_names:
		lines.append(tr("✦ %s") % n)
	lines.append(tr("Objets :"))
	for n in _item_order:
		var count := int(_item_counts[n])
		lines.append(n + (" x%d" % count if count > 1 else ""))
	items_label.text = "\n".join(lines)
