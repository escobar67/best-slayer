extends PanelContainer
## Indicateur des offres en réserve (plan multijoueur E05b ; GDD Multijoueur PVE, Améliorations, règles 10, 11, 15 et
## « Maquette ») : « ◆ OFFRE ×N   [C] » en bas à gauche du HUD, au-dessus des relances. La touche affichée est celle
## RÉELLEMENT liée à `open_offer`, au clavier ou à la manette selon le dernier appui (AM-08). « ★ » et « dont N de boss »
## quand une récompense attend. À partir de `offer_band.insistent_from` offres : cadre plus grand et petite pulsation
## toutes les `offer_band.insistent_pulse_every` s (progression.json). L'or est la couleur des récompenses (art bible) ;
## l'information passe aussi par la forme (◆ ★) et le chiffre, jamais par la couleur seule.
## Lecture seule : il lit l'écran d'amélioration de la même arène (`pending_count`, `pending_boss_count`) et les
## réglages ; il n'écrit rien. En solo, l'offre s'ouvre tout de suite : l'indicateur reste caché.
## Exemple : `var ind := OfferIndicator.new(); ind.levelup = arena.get_node("LevelUpUI"); hud.add_child(ind)`

const SettingsModel := preload("res://src/core/settings_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

## Tailles du texte (unités d'interface, ×1,25 à l'échelle par défaut : 22 et 27 px à 1080p).
const TEXT_SIZE := 18
const INSISTENT_SIZE := 22

## Écran d'amélioration lu (posé par hud_extra.gd ; repli : nœud « LevelUpUI » de la scène courante).
var levelup: Node
var _label: Label
var _style: StyleBox
var _cfg := {}
## Dernier périphérique utilisé : vrai = manette.
var _last_pad := false
## Dernier état affiché : rien n'est recalculé (ni texte ni nom de touche) tant qu'il ne change pas.
var _count := 0
var _boss := 0
var _pad_shown := false
var _keys_dirty := true
var _pulse_left := 0.0


func _ready() -> void:
	name = "OfferIndicator"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_cfg = GameData.get_domain("progression").get("offer_band", {})
	# Cadre unique du HUD (audit visuel du 2026-12-03) : plaque à étoile dorée (récompense)
	_style = UiTheme.hud_plate(0, UiTheme.GOLD, 14, 4)
	add_theme_stylebox_override("panel", _style)
	_label = Label.new()
	_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_label.add_theme_color_override("font_color", UiTheme.GOLD)
	_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_label.add_theme_constant_override("outline_size", 4)
	add_child(_label)
	visible = false
	var settings := get_node_or_null(^"/root/Settings")
	if settings != null and settings.has_signal("bindings_changed"):
		settings.connect("bindings_changed", func() -> void: _keys_dirty = true)


## Texte de l'indicateur ("" si aucune offre). `boss` : récompenses parmi les `count` offres ; `key` : touche liée.
## Exemples : (1, 0, "C") → « ◆ OFFRE ×1   [C] » ; (3, 1, "LB") → « ★ OFFRES ×3   [LB]   dont 1 de boss ».
static func text_for(count: int, boss: int, key: String) -> String:
	if count <= 0:
		return ""
	var many := "many" if count > 1 else "one"
	if boss > 0:
		return TranslationServer.translate("offer.indicator_boss_" + many) % [count, key, boss]
	return TranslationServer.translate("offer.indicator_" + many) % [count, key]


## Nom de la touche liée à `open_offer` pour le périphérique (`pad` : manette), d'après les réglages du joueur.
func key_label(pad: bool) -> String:
	var slot := SettingsModel.SLOT_PAD if pad else SettingsModel.SLOT_KB
	var settings := get_node_or_null(^"/root/Settings")
	if settings == null:
		return SettingsModel.label_of(SettingsModel.action_info("open_offer").get(slot, {}))
	return str(settings.call("binding_label", "open_offer", slot))


## Texte affiché en ce moment (tests, captures).
func shown_text() -> String:
	return _label.text if visible else ""


func _input(event: InputEvent) -> void:
	# Lecture seule : l'appui n'est jamais consommé, il sert juste à savoir quel périphérique décrire
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion \
			and absf((event as InputEventJoypadMotion).axis_value) >= 0.5):
		_last_pad = true
	elif event is InputEventKey or event is InputEventMouseButton:
		_last_pad = false


func _process(delta: float) -> void:
	var ui := _levelup()
	var count := int(ui.call("pending_count")) if ui != null else 0
	var boss := int(ui.call("pending_boss_count")) if ui != null and ui.has_method("pending_boss_count") else 0
	if count != _count or boss != _boss or _last_pad != _pad_shown or _keys_dirty:
		var grew := count > _count
		_count = count
		_boss = boss
		_pad_shown = _last_pad
		_keys_dirty = false
		_apply(count, boss, key_label(_last_pad) if count > 0 else "")
		if grew:
			_pulse()   # nouvelle offre : petit éclat doré
	if count >= int(_cfg.get("insistent_from", 3)):
		_pulse_left -= delta
		if _pulse_left <= 0.0:
			_pulse()


func _apply(count: int, boss: int, key: String) -> void:
	_label.text = text_for(count, boss, key)
	visible = count > 0
	var insistent := count >= int(_cfg.get("insistent_from", 3))
	_label.add_theme_font_size_override("font_size", INSISTENT_SIZE if insistent else TEXT_SIZE)
	_set_insistent_frame(insistent)
	reset_size()


## Offres qui s'accumulent : le filet du cadre passe à l'or (style nouveau) ou la plaque se teinte d'or (classique).
func _set_insistent_frame(insistent: bool) -> void:
	if "ink" in _style:
		_style.set("ink", UiTheme.GOLD if insistent else UiTheme.IVORY)
	elif _style is StyleBoxTexture:
		(_style as StyleBoxTexture).modulate_color = UiTheme.GOLD if insistent else Color.WHITE


## Pulsation douce (luminosité), une fois ; coupée en mode photosensible (réglage d'accessibilité).
func _pulse() -> void:
	_pulse_left = float(_cfg.get("insistent_pulse_every", 10.0))
	var settings := get_node_or_null(^"/root/Settings")
	if settings != null and bool((settings.get("gameplay") as Dictionary).get("photosensitive", false)):
		return
	if not is_inside_tree() or not visible:
		return
	modulate = Color(1.5, 1.5, 1.5)
	create_tween().tween_property(self, "modulate", Color.WHITE, 0.45)


func _levelup() -> Node:
	if is_instance_valid(levelup):
		return levelup
	var scene := get_tree().current_scene if is_inside_tree() else null
	levelup = scene.get_node_or_null(^"LevelUpUI") if scene != null else null
	return levelup
