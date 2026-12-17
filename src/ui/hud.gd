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
const VictoryStage := preload("res://src/gameplay/camera/victory_stage.gd")
const EndScreenModel := preload("res://src/ui/end_screen_model.gd")
const EndRecap := preload("res://src/ui/end_recap_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const HudScaler := preload("res://src/ui/hud_scaler.gd")
const CelestePlate := preload("res://src/ui/celeste_plate.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")
const TutorialModel := preload("res://src/levels/tutorial/tutorial_model.gd")
const AnnounceQueue := preload("res://src/ui/hud_announce_queue.gd")
const ItemPickupFx := preload("res://src/vfx/item_pickup_fx.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const PvpEndScreen := preload("res://src/ui/pvp_end_screen.gd")
const PvpLobbyModel := preload("res://src/ui/pvp_lobby_model.gd")
const HealthBar3D := preload("res://src/ui/health_bar_3d.gd")
const MAIN_MENU_SCENE := "res://src/ui/main_menu.tscn"

## Barre de compétences (icônes dash, compétence, ultime) : coin bas-droit, au-dessus des vies (audit AAA 2026-12-09,
## constat 3d). Posée au centre bas, juste au-dessus de la barre de vie, elle tombait sur les pieds du héros (y ≈ 720
## à 800 px sur 900) ; au coin bas-droit, elle est du côté des boutons de la manette et loin du héros, que la vue à
## l'épaule place à gauche du centre. Décalages (px, écran de 1080 px de haut) depuis le coin bas-droit.
const ABILITY_BAR_LEFT := -360.0
const ABILITY_BAR_TOP := -152.0
const ABILITY_BAR_RIGHT := -28.0
const ABILITY_BAR_BOTTOM := -76.0

## Emplacements de capacités (coin bas-droit, `ABILITY_BAR_*`). `ratio` : méthode du héros qui renvoie
## restant / total ; `flight` : méthode optionnelle « compétence en vol » ; `signal` : jauge pilotée par signal
## (value, max). `color` : accent fixe ; sans `color`, l'accent est celui du héros (audit du 2026-12-04, point 18 :
## plus d'orange feu pour tous, voir `Model.hero_ability_accent`). Une autre capacité (héros futurs) s'ajoute ici sans
## toucher au reste du HUD.
const ABILITY_SLOTS: Array[Dictionary] = [
	{"id": "dash", "action": "dash", "glyph": "dash", "color": Color("#c8d6e5"), "ratio": "get_dash_cooldown_ratio",
		"seconds": "get_dash_cooldown_seconds"},
	{"id": "skill", "action": "skill", "glyph": "skill", "ratio": "get_skill_cooldown_ratio",
		"flight": "is_skill_in_flight", "seconds": "get_skill_cooldown_seconds"},
	{"id": "ult", "action": "ultimate", "glyph": "ult", "signal": "ultimate_changed"},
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
## Fil des objets ramassés, à gauche (hud_pickup_feed.gd, audit AAA constat 11).
var pickup_feed: Control

## Racine plein écran de tous les éléments du HUD (échelle / opacité)
var root: Control
## Icônes par id d'emplacement
var icons := {}
var cfg := {}

var _player: Node
var _game_over := false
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
## Illustration de fin (fondu piloté par l'écran de fin).
var _end_bg: CanvasItem
## Mise en page de l'écran de fin : « hero » quand le moment héros de la victoire tourne, sinon « full ».
var _end_layout := "full"
## Moment héros de la victoire (`victory_stage.gd`), null sans victoire ou sans héros vivant.
var victory_stage: Node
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
## Plaque sombre derrière les annonces (vague, boss, événement) : suit le fondu de la bannière
var _banner_plate: PanelContainer
## File des annonces (audit du 2026-12-04, point 41) : au plus `announce > max_visible` lignes empilées en bande haute,
## par priorité. Les lignes affichées : {title, sub, plate} ; la première réutilise Banner / Subtitle / BannerPlate.
var announce_queue: AnnounceQueue
var _rows: Array[Dictionary] = []
var _boss_mode := false
## Aide des touches (premières parties seulement) : secondes avant son fondu, < 0 = rien à effacer
var _hint_left := -1.0
## Fondu du HUD sous l'écran d'amélioration (audit point 42) : facteur d'opacité 0 – 1 appliqué par-dessus le réglage
## joueur, et opacité du réglage joueur (hud_opacity) en vigueur.
var offer_alpha := 1.0
var _base_opacity := 1.0
var _offer_tween: Tween
## Barre de compétences effacée au K.O. (le fondu de l'écran d'amélioration ne la fait pas revenir).
var _skill_bar_hidden := false


func _ready() -> void:
	cfg = GameData.get_domain("hud")
	# Filets du HUD à la couleur froide de l'arène (DA globale 2026-12-14, choix D), avant toute plaque
	UiTheme.hud_line = MapCatalog.ui_line(GameData.get_domain("arena_maps"), str(MatchSettings.map), UiTheme.ACCENT)
	_build_root()
	_build_alerts()
	_layout_scene_nodes()
	_build_icons()
	_player = Feedback.local_hero_near(self)   # le héros de CE poste, même s'il n'est pas premier du groupe (E03b)
	if _player:
		_apply_hero_accent(str(_player.get("hero_id")))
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
			# Au-dessus du nom de la compétence, dans le coin bas-droit avec la barre (audit AAA 2026-12-09, constat 3d)
			place(_crescent_label, Control.PRESET_BOTTOM_RIGHT, ABILITY_BAR_LEFT - 110.0, ABILITY_BAR_TOP - 58.0,
				ABILITY_BAR_RIGHT, ABILITY_BAR_TOP - 32.0)
			_crescent_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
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
	pickup_feed = preload("res://src/ui/hud_pickup_feed.gd").new(cfg.get("pickup_feed", {}) as Dictionary)
	root.add_child(pickup_feed)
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
	_connect_offer_screen.call_deferred()


## Applique `hud_scale` / `hud_opacity` des réglages joueur (bornés par hud.json) ; pleine opacité en fin de partie.
func apply_hud_settings() -> void:
	if not is_inside_tree():
		return
	var settings := get_node_or_null("/root/Settings")
	var values := HudScaler.read(settings.get("gameplay") if settings != null else {}, cfg)
	if _game_over:
		values["opacity"] = 1.0
	_base_opacity = float(values["opacity"])
	values["opacity"] = _base_opacity * (1.0 if _game_over else offer_alpha)
	HudScaler.apply(self, root, values)
	_hide_skill_bar_if_ko()
	# Compteurs de la forge (coin haut droit) : même taille ; opacité pleine (la boutique est un menu)
	var forge := get_node_or_null("ForgeShop") as CanvasLayer
	if forge != null:
		HudScaler.apply(forge, null, {"scale": values["scale"], "opacity": 1.0})


## Écran d'amélioration de la même arène (groupe « offer_screen ») : son signal `screen_shown` pilote le fondu du HUD
## (audit point 42). Aucun lien avec le jeu : l'écran annonce qu'il s'affiche, le HUD s'efface.
func _connect_offer_screen() -> void:
	if not is_inside_tree():
		return
	for screen in get_tree().get_nodes_in_group(&"offer_screen"):
		if screen.get_parent() != get_parent() or not screen.has_signal("screen_shown"):
			continue
		if not screen.is_connected("screen_shown", _on_offer_screen_shown):
			screen.connect("screen_shown", _on_offer_screen_shown)
		if screen.has_method("is_screen_shown") and bool(screen.call("is_screen_shown")):
			_on_offer_screen_shown(true)


## Fondu de sortie (écran ouvert) ou de retour (écran fermé) du texte et des icônes du HUD. Durées : `hud.json >
## offer_screen`. Le tween tourne aussi jeu en pause (solo : l'écran met le jeu en pause à l'ouverture).
func _on_offer_screen_shown(shown: bool) -> void:
	var fade: Dictionary = cfg.get("offer_screen", {})
	var target := 0.0 if shown else 1.0
	var seconds := float(fade.get("fade_out_s" if shown else "fade_in_s", 0.2))
	if _offer_tween and _offer_tween.is_valid():
		_offer_tween.kill()
	if seconds <= 0.0 or is_equal_approx(offer_alpha, target):
		_set_offer_alpha(target)
		return
	_offer_tween = create_tween().set_pause_mode(Tween.TWEEN_PAUSE_PROCESS).set_trans(Tween.TRANS_SINE) \
		.set_ease(Tween.EASE_OUT)
	_offer_tween.tween_method(_set_offer_alpha, offer_alpha, target, seconds)


func _set_offer_alpha(value: float) -> void:
	offer_alpha = clampf(value, 0.0, 1.0)
	if _game_over:
		return   # écran de fin : pleine opacité (apply_hud_settings)
	HudScaler.apply_opacity(self, root, _base_opacity * offer_alpha)
	_hide_skill_bar_if_ko()


func _hide_skill_bar_if_ko() -> void:
	if not _skill_bar_hidden or (_skill_bar_tween and _skill_bar_tween.is_running()):
		return
	for c: CanvasItem in [skill_label, _crescent_label]:
		if c != null:
			c.modulate.a = 0.0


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
	health_label.add_theme_font_size_override("font_size", UiTheme.HUD_HEALTH_TEXT)
	health_label.add_theme_color_override("font_outline_color", Color.BLACK)
	health_label.add_theme_constant_override("outline_size", 4)
	place(xp_bar, Control.PRESET_CENTER_BOTTOM, -150.0, -36.0, 250.0, -30.0)
	place(level_label, Control.PRESET_CENTER_BOTTOM, -250.0, -46.0, -160.0, -20.0)
	level_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	level_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	level_label.add_theme_color_override("font_color", UiTheme.TEXT)
	level_label.add_theme_font_override("font", UiTheme.number_font())   # chiffres en Inter : le 1 de Cinzel se lit I
	level_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	level_label.add_theme_color_override("font_outline_color", Color.BLACK)
	level_label.add_theme_constant_override("outline_size", 4)
	# Haut centre : numéro de vague (temps restant et chrono dessous, voir hud_extra.gd)
	_plate_behind("WavePlate", Control.PRESET_CENTER_TOP, -250.0, 4.0, 250.0, 72.0)
	place(wave_label, Control.PRESET_CENTER_TOP, -260.0, 10.0, 260.0, 40.0)
	wave_label.theme_type_variation = &"NumberLabel"   # « Vague 1 / 20 » : chiffres en Inter (le 1 de Cinzel se lit I)
	wave_label.add_theme_font_size_override("font_size", 22)
	_layout_banner()
	# Aide des touches : sous les compteurs du coin haut gauche, pour ne plus chevaucher la vague et les kills
	_layout_controls_hint()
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
	# Texte de compétence du héros (rappel, relance, garde…) au-dessus des icônes, aligné sur elles à droite
	place(skill_label, Control.PRESET_BOTTOM_RIGHT, ABILITY_BAR_LEFT - 110.0, ABILITY_BAR_TOP - 30.0,
		ABILITY_BAR_RIGHT, ABILITY_BAR_TOP - 6.0)
	skill_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	skill_label.add_theme_color_override("font_outline_color", Color.BLACK)
	skill_label.add_theme_constant_override("outline_size", 5)
	if UiTheme.is_celeste():
		_layout_celeste()
	# HUD v3 « fer forgé » (maquette validée le 2026-12-14) : `hud.json > forged_hud.enabled`
	if HudForgeSkin.enabled(cfg):
		HudForgeSkin.apply(self)


## Style d'interface nouveau (design/ux/style-interface.md, brouillon du 2026-11-23) : chaque plaque a sa propre
## découpe d'éclat (graine différente), les éliminations passent en légende + grand nombre, la vague garde sa place.
## Le style est lu à la création du HUD : un changement dans les options vaut pour la partie suivante.
func _layout_celeste() -> void:
	# Céleste v2 (2026-11-25, choix de Juan David) : plaques ornées (arche, filets, constellations), `celeste_plate.gd`.
	# Un seul style de cadre (audit visuel du 2026-12-03) : toutes les plaques du HUD sont des `CelestePlate` au même
	# fond (UiTheme.HUD_PLATE_ALPHA) ; coins = `UiTheme.hud_plate`, comme les relances, les vies et la bourse.
	var variants := {"VitalsPlate": CelestePlate.Variant.VITALS, "WavePlate": CelestePlate.Variant.ARCH}
	for plate_name: String in variants:
		var plate := root.get_node_or_null(plate_name) as PanelContainer
		if plate != null:
			var sb := CelestePlate.make(variants[plate_name], 18, 8)
			sb.set("fill_alpha", UiTheme.HUD_PLATE_ALPHA)
			sb.set("accent", UiTheme.hud_line)
			plate.add_theme_stylebox_override("panel", sb)
	(root.get_node("KillsPlate") as PanelContainer).add_theme_stylebox_override("panel", UiTheme.hud_plate(-1))
	place(root.get_node("KillsPlate") as Control, Control.PRESET_TOP_LEFT, 10.0, 8.0, 196.0, 78.0)
	var caption := Label.new()
	caption.name = "KillsCaption"
	caption.text = tr("hud.kills_caption")
	caption.theme_type_variation = &"TechLabel"
	caption.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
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


## Annonces (vague, boss, événement, transformation) : bandeau court en haut, sous la vague, sur une plaque sombre
## (audit visuel du 2026-12-03, axe 3 : « VAGUE 1 » écrasait l'action au centre de l'écran). Réglages `hud.json > banner`.
func _layout_banner() -> void:
	var b: Dictionary = cfg.get("banner", {})
	var top := float(b.get("top_px", 104.0))
	var title_px := int(b.get("title_px", 40))
	var sub_px := int(b.get("sub_px", 19))
	banner.theme_type_variation = &"TitleLabel"
	banner.add_theme_font_size_override("font_size", title_px)
	banner.add_theme_constant_override("outline_size", 6)
	banner.add_theme_color_override("font_color", UiTheme.TEXT)
	banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	banner.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	place(banner, Control.PRESET_CENTER_TOP, -600.0, top, 600.0, top + title_px * 1.35)
	subtitle.add_theme_font_size_override("font_size", sub_px)
	subtitle.add_theme_constant_override("outline_size", 4)
	subtitle.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	subtitle.vertical_alignment = VERTICAL_ALIGNMENT_TOP
	place(subtitle, Control.PRESET_CENTER_TOP, -600.0, top + title_px * 1.35, 600.0, top + title_px * 1.35 + sub_px * 1.6)
	_banner_plate = PanelContainer.new()
	_banner_plate.name = "BannerPlate"
	_banner_plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_banner_plate.add_theme_stylebox_override("panel", UiTheme.hud_plate(0))
	_banner_plate.set_meta(HudScaler.FIXED_META, true)   # suit la bannière, qui garde sa propre taille
	_banner_plate.visible = false
	add_child(_banner_plate)
	move_child(_banner_plate, banner.get_index())   # derrière le titre et le sous-titre
	var a: Dictionary = cfg.get("announce", {})
	announce_queue = AnnounceQueue.new(a)
	_rows = [{"title": banner, "sub": subtitle, "plate": _banner_plate}]
	for i in range(1, announce_queue.max_visible):
		var row := {"plate": _banner_plate.duplicate() as PanelContainer, "title": banner.duplicate() as Label,
			"sub": subtitle.duplicate() as Label}
		for key: String in ["plate", "title", "sub"]:
			var c := row[key] as Control
			c.name = "Announce%d%s" % [i, key.capitalize()]
			c.set_meta(HudScaler.FIXED_META, true)
			c.modulate.a = 0.0
			add_child(c)
		(row["plate"] as Control).visible = false
		_rows.append(row)


## Tailles (titre, sous-titre) d'une annonce de genre `kind` : `announce > kinds > <kind>`, sinon `banner`.
func _kind_px(kind: String) -> Vector2i:
	var b: Dictionary = cfg.get("banner", {})
	var k: Dictionary = ((cfg.get("announce", {}) as Dictionary).get("kinds", {}) as Dictionary).get(kind, {})
	return Vector2i(int(k.get("title_px", b.get("title_px", 40))), int(k.get("sub_px", b.get("sub_px", 19))))


## Hauteur de la ligne d'une annonce (plaque comprise) : sert à les empiler sans chevauchement.
func _row_height(kind: String, has_sub: bool) -> float:
	var px := _kind_px(kind)
	return px.x * 1.35 + (px.y * 1.6 if has_sub else 0.0) + 12.0


## Pose une ligne d'annonce en haut de l'écran à `e.y` (px, 1080p) et ajuste sa plaque à la largeur du texte.
func _place_row(row: Dictionary, e: Dictionary) -> void:
	var title := row["title"] as Label
	var sub := row["sub"] as Label
	var px := _kind_px(str(e["kind"]))
	var y := float(e["y"]) + 6.0
	title.text = str(e["title"])
	sub.text = str(e["sub"])
	title.add_theme_font_size_override("font_size", px.x)
	sub.add_theme_font_size_override("font_size", px.y)
	title.add_theme_color_override("font_color", e.get("color", UiTheme.TEXT))
	place(title, Control.PRESET_CENTER_TOP, -600.0, y, 600.0, y + px.x * 1.35)
	place(sub, Control.PRESET_CENTER_TOP, -600.0, y + px.x * 1.35, 600.0, y + px.x * 1.35 + px.y * 1.6)
	var pad := float((cfg.get("banner", {}) as Dictionary).get("pad_px", 34.0))
	var width := _text_width(title, title.text)
	if sub.text != "":
		width = maxf(width, _text_width(sub, sub.text))
	var half := minf(width * 0.5 + pad, 600.0)
	var bottom := sub.offset_bottom if sub.text != "" else title.offset_bottom
	place(row["plate"] as Control, Control.PRESET_CENTER_TOP, -half, title.offset_top - 6.0, half, bottom + 6.0)
	title.pivot_offset = Vector2(600.0, px.x * 0.675)


static func _text_width(label: Label, text: String) -> float:
	var font := label.get_theme_font("font")
	return font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, label.get_theme_font_size("font_size")).x


## Aide des touches (audit visuel du 2026-12-03, axe 3 : la retirer après le tuto) : écrite d'après les liaisons
## (suit le remappage et la disposition du clavier, plus de « ZQSD » en dur), sur la plaque commune du HUD, et
## seulement pendant les premières parties du profil (`hud.json > controls_hint > max_matches`). Elle s'efface au
## bout de `show_s` secondes.
func _layout_controls_hint() -> void:
	var hint := get_node_or_null("Controls") as Label
	if hint == null:
		return
	hint.visible = false   # texte en dur de la scène (« ZQSD… ») : remplacé par la plaque ci-dessous
	var h: Dictionary = cfg.get("controls_hint", {})
	if not show_controls_hint(_played_matches(), int(h.get("max_matches", 3))):
		return
	var settings := get_node_or_null("/root/Settings")
	var rows := controls_hint_rows(GameData.get_domain("tutorial"), tr, func(action: String) -> String:
		return str(settings.call("binding_label", action, "kb")) if settings != null and settings.has_method("binding_label") else "—")
	var plate := PanelContainer.new()
	plate.name = "ControlsPlate"
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", UiTheme.hud_plate(0, UiTheme.ACCENT, 16, 10))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 14)
	grid.add_theme_constant_override("v_separation", 3)
	grid.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_child(grid)
	for row: PackedStringArray in rows:
		var key := Label.new()
		key.text = row[1]
		key.theme_type_variation = &"NumberLabel"
		key.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		key.add_theme_color_override("font_color", UiTheme.IVORY)
		key.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		var what := Label.new()
		what.text = row[0]
		what.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		what.add_theme_color_override("font_color", Color(UiTheme.IVORY, 0.7))
		for l: Label in [key, what]:
			l.mouse_filter = Control.MOUSE_FILTER_IGNORE
			grid.add_child(l)
	root.add_child(plate)
	plate.set_anchors_preset(Control.PRESET_TOP_LEFT)
	plate.position = Vector2(10.0, float(h.get("top_px", 96.0)))
	_hint_left = float(h.get("show_s", 25.0))


## Vrai si l'aide des touches s'affiche : profil qui a joué moins de `max_matches` parties (le tutoriel compte à part).
static func show_controls_hint(played: int, max_matches: int) -> bool:
	return played < max_matches


## Lignes de l'aide des touches : [libellé, touches] par entrée de `tutorial.json > keys` (mêmes libellés et mêmes
## touches que le tutoriel). `binding` : touche affichée d'une action (suit le remappage).
static func controls_hint_rows(tutorial: Dictionary, translate: Callable, binding: Callable) -> Array[PackedStringArray]:
	return TutorialModel.key_rows(tutorial, translate, binding)


func _played_matches() -> int:
	var profile_service := get_node_or_null("/root/ProfileService")
	if profile_service == null:
		return 0
	var stats: Variant = (profile_service.get("profile") as Dictionary).get("stats", {}) if profile_service.get("profile") is Dictionary else {}
	return int((stats as Dictionary).get("played", 0)) if stats is Dictionary else 0


## Efface l'aide des touches et sa plaque en fondu (`hud.json > controls_hint > fade_s`).
func _fade_controls_hint() -> void:
	_hint_left = -1.0
	var plate := root.get_node_or_null("ControlsPlate") as CanvasItem
	if plate == null or not plate.visible:
		return
	var tw := create_tween()
	tw.tween_property(plate, "modulate:a", 0.0, float((cfg.get("controls_hint", {}) as Dictionary).get("fade_s", 0.6)))
	tw.tween_callback(func() -> void: plate.visible = false)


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
	row.alignment = BoxContainer.ALIGNMENT_END
	place(row, Control.PRESET_BOTTOM_RIGHT, ABILITY_BAR_LEFT, ABILITY_BAR_TOP, ABILITY_BAR_RIGHT, ABILITY_BAR_BOTTOM)
	var forged := HudForgeSkin.enabled(cfg)
	var fs := HudForgeSkin.settings(cfg)
	if forged:
		# Biseaux de fer (v3) : plus grands, touche en cabochon dessous ; `hud.json > forged_hud`
		var px := float(fs.get("ability_px", 82.0))
		row.add_theme_constant_override("separation", int(fs.get("ability_gap_px", 18)))
		place(row, Control.PRESET_BOTTOM_RIGHT, -640.0, -float(fs.get("ability_bottom_px", 24.0)) - px - 34.0,
			-float(fs.get("ability_right_px", 70.0)), -float(fs.get("ability_bottom_px", 24.0)))
		place(skill_label, Control.PRESET_BOTTOM_RIGHT, -640.0, -float(fs.get("ability_bottom_px", 24.0)) - px - 70.0,
			-float(fs.get("ability_right_px", 70.0)), -float(fs.get("ability_bottom_px", 24.0)) - px - 42.0)
	for slot: Dictionary in ABILITY_SLOTS:
		var icon: Control = AbilityIcon.new()
		icon.name = "Icon_%s" % slot["id"]
		if forged:
			icon.set("forged", true)
			icon.set("size_px", float(fs.get("ability_px", 82.0)))
		icon.set("glyph", slot["glyph"])
		icon.set("accent", slot.get("color", UiTheme.IVORY))   # accent du héros posé par _apply_hero_accent
		row.add_child(icon)
		icons[slot["id"]] = icon
		_ready_state[slot["id"]] = true


## Accent des icônes sans couleur fixe (compétence, ultime) : couleur du héros, ou ivoire neutre si elle tombe dans
## un code réservé de la bible (audit du 2026-12-04, point 18).
func _apply_hero_accent(hero_id: String) -> void:
	var accent := Model.hero_ability_accent(Roster.COLORS.get(hero_id, UiTheme.IVORY),
		GameData.get_domain("feedback"), cfg)
	if HudForgeSkin.enabled(cfg):
		for slot: Dictionary in ABILITY_SLOTS:
			if icons.has(slot["id"]):
				icons[slot["id"]].set("glyph_texture", HudForgeSkin.ability_texture(cfg, hero_id, str(slot["id"])))
	for slot: Dictionary in ABILITY_SLOTS:
		if not slot.has("color") and icons.has(slot["id"]):
			var icon: Control = icons[slot["id"]]
			icon.set("accent", accent)
			icon.queue_redraw()


## Fondu de la barre de compétences au K.O. du héros local (demande de Juan David, 2026-11-26 : le corps filmé par
## la caméra de mort ne doit pas être caché par l'interface) : icônes, nom de la compétence, compteur de croissants.
## Durées : `hud.json > ko_skill_bar`. La vie, l'XP et le décompte de réapparition restent affichés.
func _fade_skill_bar(shown: bool) -> void:
	var ko: Dictionary = cfg.get("ko_skill_bar", {})
	var seconds := float(ko.get("fade_in_s" if shown else "fade_out_s", 0.3))
	_skill_bar_hidden = not shown
	if _skill_bar_tween and _skill_bar_tween.is_valid():
		_skill_bar_tween.kill()
	_skill_bar_tween = create_tween().set_parallel(true).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
	for c: CanvasItem in [root.get_node_or_null("Abilities"), skill_label, _crescent_label]:
		if c != null:
			# Retour au réglage d'opacité, sans réapparaître sous un écran d'amélioration ouvert (audit point 42)
			var shown_alpha := (_base_opacity * offer_alpha) if c != root.get_node_or_null("Abilities") else 1.0
			_skill_bar_tween.tween_property(c, "modulate:a", shown_alpha if shown else 0.0, maxf(seconds, 0.01))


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
	_tick_announces(delta)
	if _hint_left > 0.0:
		_hint_left -= delta
		if _hint_left <= 0.0:
			_fade_controls_hint()
	if wave_manager and not _game_over:
		if wave_manager.phase == wave_manager.Phase.BOSS:
			wave_label.text = tr("hud.boss_final") if wave_manager._boss_is_final else tr("hud.boss_intermediaire")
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
		# Secondes restantes au-delà d'1 s (audit du 2026-12-04, point 39) ; rien quand la compétence est en vol
		var secs := 0.0
		if not in_flight and slot.has("seconds") and _player.has_method(slot["seconds"]):
			secs = float(_player.call(slot["seconds"]))
		var ic: Dictionary = cfg.get("ability_icon", {})
		(icons[slot["id"]] as Control).call("set_count", Model.cooldown_text(secs, float(ic.get("seconds_min_s", 1.0))),
			int(ic.get("seconds_px", 20)))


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
	# Pourcentage pendant la charge, rien quand l'ultime est plein (halo net) : audit du 2026-12-04, point 39
	icon.call("set_count", Model.ult_percent_text(float(st["fill"]), tr),
		int((cfg.get("ability_icon", {}) as Dictionary).get("percent_px", 16)))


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
	# L'aide des touches (haut gauche, hors du tiers central de CA-02) reste ses `show_s` secondes, même en vague :
	# auparavant effacée au début de la vague 1, elle n'était lisible que quelques secondes.
	var sub := tr("Dernière vague avant le boss !") if wave == total else ""
	_show_banner(tr("VAGUE %d") % wave, sub, false)


func _on_victory(time: float, kills: int) -> void:
	if end_screen != null:
		return   # une seule fin par partie : la première affichée reste
	_game_over = true
	if _show_pvp_end("won", ""):
		return
	# Boss final qui tombe : l'écran de fin attend que la dépouille s'écrase (fracas, gerbe dorée), retour de Juan
	# David du 2026-12-10 ; présentation seule, la partie est déjà gagnée
	var wait := float(GameData.get_domain("feedback").get("boss_death", {}).get("offer_delay_s", 0.0))
	if wait > 0.0 and get_tree().get_first_node_in_group("boss_corpse_falling") != null:
		await get_tree().create_timer(wait, false).timeout
		if end_screen != null or not is_inside_tree():
			return
	else:
		wait = 0.0
	# Temps fort de la victoire (écran de fin refait le 2026-12-10) : le son de victoire part, puis l'illustration et
	# l'écran arrivent (`hud.json > victory_beat_s`, moins l'attente de la chute du boss déjà jouée)
	var beat := maxf(float(cfg.get("victory_beat_s", 0.0)) - wait, 0.0)
	Audio.play(str((cfg.get("end_screen_anim", {}) as Dictionary).get("sound", "victory")))
	# Moment héros (2026-12-11, « pas digne d'un jeu AAA ») : la caméra vient cadrer le héros dans l'arène, les ennemis
	# se dissolvent ; l'écran se range sur le côté (`layout = "hero"`). Sans héros vivant, l'illustration de victoire.
	_end_layout = "full"
	if _start_victory_stage():
		_end_layout = "hero"
		_end_bg = null
		_hide_combat_hud(null)
		beat = maxf(beat, float(cfg.get("victory_stage_beat_s", 0.0)) - wait)
	else:
		_end_backdrop("bg_victoire")
	_show_end_screen(true, "", time, kills, int(wave_manager.get("current_wave")) if wave_manager else 0, beat)


## Lance `VictoryStage` sur le héros local s'il est vivant (victoire), ou même mort (défaite, `key` = "defeat_stage").
## Faux sinon (coop : héros à terre à la victoire, réglages absents).
func _start_victory_stage(key := "victory_stage") -> bool:
	if not is_instance_valid(_player) or not _player.is_inside_tree():
		return false
	if key == "victory_stage" and float(_player.get("health")) <= 0.0:
		return false
	var cam := _player.get("camera") as Camera3D
	var stage := VictoryStage.new()
	_player.get_parent().add_child(stage)
	if not stage.start(_player, cam, [], "", key):
		stage.queue_free()
		return false
	victory_stage = stage
	return true


func _on_defeat(wave: int, kills: int) -> void:
	if end_screen != null:
		return
	_game_over = true
	if _show_pvp_end("lost", str(wave_manager.get("defeat_reason")) if wave_manager else ""):
		return
	# Défaite mise en scène comme la victoire (2026-12-11, « trop brutal, je ne vois même pas mon personnage
	# mourir ») : le héros finit son clip de mort, la caméra descend sur lui, puis l'écran se range sur le côté
	# (`hud.json > defeat_stage_beat_s`). Sans héros local, l'illustration de défaite comme avant.
	_end_layout = "full"
	var beat := 0.0
	if _start_victory_stage("defeat_stage"):
		_end_layout = "hero"
		_end_bg = null
		_hide_combat_hud(null)
		beat = float(cfg.get("defeat_stage_beat_s", 0.0))
	else:
		_end_backdrop("bg_defaite")
	var reason := str(wave_manager.get("defeat_reason")) if wave_manager else ""
	var time := float(wave_manager.get("elapsed")) if wave_manager else 0.0
	_show_end_screen(false, reason, time, kills, wave, beat)


## Fin d'une partie de Débordement (plan PvP lot 6) : écran de fin par équipe (`pvp_end_screen.gd`) à la place du bilan
## solo. Faux hors Débordement (aucun directeur du mode). `result` / `reason` : ceux du serveur pour ce poste, lus
## seulement si le mode n'a rien décidé lui-même. « Rejouer » relance l'arène avec les mêmes équipes, « Changer
## d'équipes » rouvre le salon 2v2 de l'accueil, « Retour à l'accueil » y revient.
func _show_pvp_end(result: String, reason: String) -> bool:
	var director: Node = wave_manager.get("versus") if wave_manager else null
	if not is_instance_valid(director):
		return false
	var server: Node = wave_manager.get("server")
	if announce_queue != null:
		announce_queue.clear()
		_refresh_rows()
	_hide_combat_hud(null)
	_hide_world_labels(director.get_parent(), server)
	# L'interface du mode (jauges des Foreuses, menu d'envois) s'efface aussi
	for n: Node in director.get_parent().get_children():
		if n is CanvasLayer and n != self and n.get("director") == director:
			(n as CanvasLayer).visible = false
	var end_cfg: Dictionary = (cfg.get("pvp_menus", {}) as Dictionary).get("end", {})
	var screen := PvpEndScreen.new()
	screen.set_meta("hud_fixed", true)
	screen.lock = float(cfg.get("end_screen_lock", 0.8))
	screen.lock_quiet = float(cfg.get("end_screen_lock_quiet", 0.35))
	screen.lock_max = float(cfg.get("end_screen_lock_max", 2.5))
	var data := PvpEndScreen.gather(director, server, MatchSettings.players, result, reason)
	var abandoned := str(data.get("reason_id", "")) in ["abandon", "abandoned"]
	# La chute de la Foreuse se regarde d'abord ; un abandon s'affiche tout de suite
	screen.start_delay = 0.0 if abandoned else float(end_cfg.get("delay_s", 0.0))
	add_child(screen)
	screen.replay_requested.connect(_replay_pvp)
	screen.lobby_requested.connect(_leave_pvp.bind(true))
	screen.menu_requested.connect(_leave_pvp.bind(false))
	screen.show_result(data)
	if abandoned:
		MatchSettings.pvp_roster = []   # partie abandonnée : plus rien à rejouer (le salon garde `pvp_choices`)
	end_screen = screen
	apply_hud_settings()
	return true


## Étiquettes de nom des alliés et barres de vie 3D : masquées sous l'écran de fin PvP (elles traversaient le voile).
func _hide_world_labels(arena: Node, server: Node) -> void:
	for n: Node in find_children("*", "VBoxContainer", true, false):
		if n.has_method("refresh") and n.get("local_slot") != null:
			n.process_mode = Node.PROCESS_MODE_DISABLED   # portraits des alliés : ne reposent plus les étiquettes
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			if is_instance_valid(h):
				for tag: Node in (h as Node).find_children("*", "Label3D", true, false):
					(tag as Label3D).layers = 0   # plus rendue, même si son propriétaire la remontre
	if is_instance_valid(arena):
		for bar: Node in arena.find_children("*", "MeshInstance3D", true, false):
			if bar.get_script() == HealthBar3D:
				(bar as MeshInstance3D).layers = 0


## « Rejouer » du Débordement : la même arène, les mêmes équipes (`MatchSettings.pvp_roster`), une nouvelle graine,
## derrière l'écran de chargement du mode (sa carte et ses quatre joueurs, pas ceux du solo).
func _replay_pvp() -> void:
	Engine.time_scale = 1.0
	_unpause()
	var path := match_scene_path()
	if leave_match.is_valid():
		leave_match.call(path)
	elif path.is_empty():
		get_tree().reload_current_scene()
	else:
		LoadingScreen.launch(get_tree(), path, PvpLobbyModel.loading_info(MatchSettings.pvp_roster))


## Quitte le Débordement vers l'accueil : `to_lobby` rouvre le salon 2v2 avec les mêmes choix
## (`MatchSettings.pvp_choices`) ; la liste de la partie finie est oubliée dans les deux cas.
func _leave_pvp(to_lobby: bool) -> void:
	Engine.time_scale = 1.0
	_unpause()
	MatchSettings.menu_screen = "pvp_lobby" if to_lobby else ""
	MatchSettings.pvp_roster = []
	_leave(MAIN_MENU_SCENE, false)


## Écran du Forgeron (Vulcain 2.0), branché sur le serveur de partie.
func _add_forge_shop() -> void:
	var forge := preload("res://src/ui/forge_shop.gd").new()
	forge.name = "ForgeShop"
	forge.server = wave_manager.server
	add_child(forge)


## Écran de fin (story hud-006) : bilan du modèle pur, « Rejouer » / « Hub ».
func _show_end_screen(won: bool, reason: String, time: float, kills: int, wave: int, delay := 0.0) -> void:
	var level := int(_player.get("level")) if _player else 0
	var server: Node = wave_manager.get("server") if wave_manager else null
	var damage := int(server.get("damage_dealt")) if server != null else -1
	# Les annonces en cours (vague, boss) s'effacent : l'écran de fin les remplace
	if announce_queue != null:
		announce_queue.clear()
		_refresh_rows()
	var screen := EndScreen.new()
	screen.set_meta("hud_fixed", true)   # ni mise à l'échelle ni opacité du HUD (story hud-007)
	screen.lock = float(cfg.get("end_screen_lock", 0.8))
	screen.lock_quiet = float(cfg.get("end_screen_lock_quiet", 0.35))
	screen.lock_max = float(cfg.get("end_screen_lock_max", 2.5))
	screen.start_delay = delay
	screen.backdrop = _end_bg
	screen.anim = cfg.get("end_screen_anim", {})
	screen.layout = _end_layout
	screen.photosensitive = bool(Feedback.get("photosensitive"))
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
	var summary := Model.end_summary(won, reason, time, kills, level, wave, damage, mine)
	summary.merge(_end_extras(won, server, time, kills, level, wave, damage, mine))
	screen.show_summary(summary)
	screen.show_meta(ProfileService.last_meta_report)   # PM, objectifs, rang, déblocages (Méta-progression)
	_show_recap(screen, server)
	end_screen = screen
	apply_hud_settings()   # l'illustration de fin reste opaque quel que soit le réglage d'opacité


## Données de l'écran de fin refait (2026-12-10) : accroche du boss final, ligne de contexte, tuiles du bilan.
func _end_extras(won: bool, server: Node, time: float, kills: int, level: int, wave: int, damage: int,
		mine: Dictionary) -> Dictionary:
	var boss_name := ""
	var b: Variant = wave_manager.get("boss") if wave_manager else null
	if won and is_instance_valid(b) and (b as Object).get("boss") is Dictionary:
		boss_name = str(((b as Object).get("boss") as Dictionary).get("name", ""))
	var hero_name := ""
	if is_instance_valid(_player):
		hero_name = str(GameData.get_domain("hero_" + str(_player.get("hero_id"))).get("name", ""))
	var total := int(wave_manager.call("total_waves")) if wave_manager and wave_manager.has_method("total_waves") else 0
	var bosses := -1
	if server != null and server.get("run_stats") != null:
		bosses = int((server.get("run_stats") as Object).get("bosses_killed"))
	return {
		"won": won,
		"kicker": EndScreenModel.kicker(won, boss_name),
		"subtitle": EndScreenModel.subtitle(hero_name, _map_name(), wave, total, level),
		"tiles": EndScreenModel.tiles(won, time, kills, damage, bosses, mine),
		"me_line": EndScreenModel.me_line(mine),
	}


## Nom de la carte jouée (`arena_maps.json > label_key`), "" s'il est inconnu.
func _map_name() -> String:
	var maps: Dictionary = GameData.get_domain("arena_maps")
	var entry: Variant = (maps.get("maps", maps) as Dictionary).get(str(MatchSettings.map), {})
	if entry is Dictionary and str((entry as Dictionary).get("label_key", "")) != "":
		return tr(str(entry["label_key"]))
	return ""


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
	# Fondu piloté par l'écran de fin sur son horloge réelle (`hud_end_screen.gd > backdrop`), après le temps fort de la
	# victoire ; un Tween suivait le temps de jeu et restait à mi-chemin quand les images ralentissaient.
	_end_bg = bg
	_hide_combat_hud(bg)


## Fin de partie : tout le HUD de combat s'efface (barres, minuteur, série, compétences, vies, curseur de visée, cadres
## ornés) pour que seuls le monde, puis l'illustration et l'écran de fin restent. Le menu pause et les écrans fixes
## (`hud_fixed`, dont l'écran de fin) gardent leur état.
func _hide_combat_hud(keep: Node) -> void:
	for parent: Node in [root, self]:
		for c in parent.get_children():
			if c == keep or c == root or c.name == &"PauseMenu" or not (c is CanvasItem) or c.has_meta("hud_fixed"):
				continue
			(c as CanvasItem).visible = false


## Annonce passagère (vague, K.O., événement…) ; `persistent` : reste jusqu'à l'écran de fin. Passe par la file.
func _show_banner(title: String, sub: String, persistent: bool, kind := "wave", color := UiTheme.TEXT) -> void:
	announce(kind, title, sub, color, persistent)


## Ajoute une annonce à la file (audit du 2026-12-04, point 41) : `kind` donne sa priorité et sa durée
## (`hud.json > announce > kinds`). Rien pendant l'écran de fin, sauf une annonce persistante.
func announce(kind: String, title: String, sub: String, color := UiTheme.TEXT, persistent := false) -> void:
	if (_game_over and not persistent) or announce_queue == null:
		return
	var k: Dictionary = ((cfg.get("announce", {}) as Dictionary).get("kinds", {}) as Dictionary).get(kind, {})
	var seconds := -1.0 if persistent else float(k.get("seconds", cfg.get("banner_seconds", 2.0)))
	announce_queue.push(kind, title, sub, int(k.get("priority", 1)), seconds, _row_height(kind, sub != ""),
		{"color": color})
	_refresh_rows()


## Réserve la place de la carte-titre du boss (hud_boss_show.gd, posée à `announce > boss_top_px`) pendant `seconds` :
## les autres annonces s'empilent dessous au lieu de s'y superposer.
func reserve_boss_card(seconds: float) -> void:
	if announce_queue == null:
		return
	announce_queue.remove_kind("boss_card")
	var a: Dictionary = cfg.get("announce", {})
	var k: Dictionary = (a.get("kinds", {}) as Dictionary).get("boss_card", {})
	announce_queue.push("boss_card", "", "", int(k.get("priority", 4)), seconds, float(a.get("boss_card_px", 140.0)))
	_refresh_rows()


## Combat de boss : la bande des annonces descend sous la barre de vie du boss.
func set_boss_mode(on: bool) -> void:
	_boss_mode = on
	if not on and announce_queue != null:
		announce_queue.remove_kind("boss_card")
	_refresh_rows()


## Lignes d'annonce affichées (titre, sous-titre, plaque), de haut en bas.
func announce_rows() -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for row: Dictionary in _rows:
		if row.has("entry"):
			out.append(row)
	return out


func _tick_announces(delta: float) -> void:
	if announce_queue == null:
		return
	var before: Array = announce_queue.visible.map(func(e: Dictionary) -> int: return int(e["serial"]))
	announce_queue.tick(delta)
	var after: Array = announce_queue.visible.map(func(e: Dictionary) -> int: return int(e["serial"]))
	if after != before:
		_refresh_rows()
	var a: Dictionary = cfg.get("announce", {})
	var fade := float(a.get("fade_s", 0.4))
	var pop_s := float(a.get("pop_s", 0.25))
	var pop := float((cfg.get("banner", {}) as Dictionary).get("pop_scale", 1.15))
	for row: Dictionary in _rows:
		if not row.has("entry"):
			continue
		var e: Dictionary = row["entry"]
		var alpha := AnnounceQueue.alpha_of(e, fade)
		for key: String in ["title", "sub", "plate"]:
			(row[key] as CanvasItem).modulate.a = alpha
		var t := clampf(float(e["age"]) / maxf(pop_s, 0.001), 0.0, 1.0)
		(row["title"] as Control).scale = Vector2.ONE * lerpf(pop, 1.0, 1.0 - pow(1.0 - t, 3.0))


## Répartit les annonces affichées sur les lignes (la carte du boss n'a pas de ligne : sa place reste vide).
func _refresh_rows() -> void:
	if announce_queue == null:
		return
	var a: Dictionary = cfg.get("announce", {})
	var top := float(a.get("boss_top_px", 150.0)) if _boss_mode else float(a.get("top_px", 106.0))
	announce_queue.layout(top)
	var shown: Array[Dictionary] = []
	for e: Dictionary in announce_queue.visible:
		if e["kind"] != "boss_card":
			shown.append(e)
	for i in _rows.size():
		var row := _rows[i]
		var on := i < shown.size()
		if on:
			row["entry"] = shown[i]
			_place_row(row, shown[i])
			for key: String in ["title", "sub", "plate"]:
				(row[key] as CanvasItem).modulate.a = AnnounceQueue.alpha_of(shown[i], float(a.get("fade_s", 0.4)))
		else:
			row.erase("entry")
			for key: String in ["title", "sub", "plate"]:
				(row[key] as CanvasItem).modulate.a = 0.0
		(row["plate"] as Control).visible = on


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
	# Ramassage dans le fil de gauche (audit AAA constat 11 ; avant : bandeau du haut, point 41) : rien au centre
	# de l'action ; rien à la reprise d'une partie
	if _player != null and not bool(_player.get("_replaying_items")):
		var info: Dictionary = ItemDB.rarity_info(str(item.get("rarity", "commun")))
		var color := Color(str(info.get("color", "#ffffff")))
		if pickup_feed != null:
			pickup_feed.call("push", item_name, ItemPickupFx.effect_line(item), color)
		else:
			announce("pickup", item_name, ItemPickupFx.effect_line(item), color)


## Transformation de build (GDD Objets & raretés R14, R15) : bannière à sa couleur et ligne en tête de la liste.
## Rien pendant la reprise d'une partie suspendue (le héros rejoue ses objets) : seule la liste est remise.
func _on_transformation_gained(info: Dictionary) -> void:
	_transfo_names.append(str(info.get("name", "?")))
	_refresh_items_label()
	if _player != null and bool(_player.get("_replaying_items")):
		return
	var kind := tr("ÉVEIL") if str(info.get("kind", "")) == "awakening" else tr("TRANSFORMATION")
	_show_banner(tr("%s : %s") % [kind, str(info.get("name", "")).to_upper()], tr(str(info.get("sub", ""))), false,
		"transformation", Color(str(info.get("color", "#ffffff"))))


func _refresh_items_label() -> void:
	var lines: Array[String] = []
	for n in _transfo_names:
		lines.append(tr("✦ %s") % n)
	lines.append(tr("Objets :"))
	for n in _item_order:
		var count := int(_item_counts[n])
		lines.append(n + (" x%d" % count if count > 1 else ""))
	items_label.text = "\n".join(lines)


## Les menus hors partie gardent le cyan du style Céleste : le froid de l'arène ne vaut que pendant la partie.
func _exit_tree() -> void:
	UiTheme.hud_line = UiTheme.ACCENT
