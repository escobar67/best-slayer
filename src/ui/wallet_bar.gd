extends VBoxContainer
## Barre compacte des ressources du HUD (GDD Monnaies & matériaux n° 20) : une icône et un nombre par
## ressource détenue, trois par ligne au HUD pour ne pas recouvrir le bandeau de vague (la seconde ligne n'apparaît
## que si un matériau supplémentaire est détenu) ; sur une seule ligne à l'écran du Forgeron (`per_row = 0`, audit p60). Les ressources sans icône ont un losange à leur couleur. Un gain rare fait
## pulser son compteur ; un gain au plafond affiche un message discret (surplus converti en XP).
## Lit `MatchServer.wallet(slot)` ; ne modifie jamais le portefeuille.

const GameData := preload("res://src/core/game_data.gd")
const WalletModel := preload("res://src/ui/wallet_model.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

var server: Node
## Emplacement du portefeuille affiché ; 0 (défaut) = celui du héros local, lu à chaque mise à jour (plan multijoueur
## E03b : 1 en solo, l'emplacement de ce poste en coop).
var slot := 0

const PER_ROW := 3

## Ressources par ligne (à régler avant l'ajout à l'arbre) ; 0 = toutes sur une seule ligne (écran du Forgeron).
var per_row := PER_ROW

## Taille des nombres et des icônes (à régler avant l'ajout à l'arbre). HUD : 20 px ; écran du Forgeron : plus grand.
var count_font_size := 20
var icon_size := Vector2(30, 34)

var _entries := {}
var _grid: GridContainer
var _notice: Label
var _notice_tween: Tween


func _ready() -> void:
	add_theme_constant_override("separation", 2)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_grid = GridContainer.new()
	_grid.columns = (per_row if per_row > 0 else maxi(_rows().size(), 1)) * 2
	_grid.add_theme_constant_override("h_separation", 8)
	_grid.add_theme_constant_override("v_separation", 0)
	_grid.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_grid)
	_notice = _text("", 15, UiTheme.TEXT)
	_notice.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_notice.visible = false
	add_child(_notice)
	for row: Dictionary in _rows():
		_entries[row["id"]] = _entry(row)
	if server != null:
		server.connect("wallet_changed", func(_slot: int) -> void: refresh())
		server.connect("resource_gained", _on_gained)
	refresh()


## Met à jour les nombres et masque les matériaux non détenus.
func refresh() -> void:
	for row: Dictionary in _rows():
		var entry: Dictionary = _entries.get(row["id"], {})
		if entry.is_empty():
			continue
		(entry["count"] as Label).text = str(row["amount"])
		(entry["icon"] as Control).visible = row["compact"]
		(entry["count"] as Label).visible = row["compact"]


## Compteur affiché d'une ressource (tests, captures) ; null si elle est inconnue.
func count_label(id: String) -> Label:
	return (_entries.get(id, {}) as Dictionary).get("count") as Label


func _rows() -> Array[Dictionary]:
	var amounts: Dictionary = server.call("wallet", shown_slot()).call("amounts") if server != null else {}
	return WalletModel.rows(GameData.get_domain("currencies"), amounts)


func _entry(row: Dictionary) -> Dictionary:
	var icon: Control
	if str(row["icon"]) != "":
		var picture := TextureRect.new()
		picture.texture = UiTheme.texture(str(row["icon"]))
		picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
		icon = picture
	else:
		icon = Control.new()
		var gem := ColorRect.new()
		gem.color = row["color"]
		gem.size = Vector2(14, 14)
		gem.pivot_offset = Vector2(7, 7)
		gem.position = icon_size / 2.0 - Vector2(7, 7)
		gem.rotation = PI / 4.0
		gem.mouse_filter = Control.MOUSE_FILTER_IGNORE
		icon.add_child(gem)
	icon.custom_minimum_size = icon_size
	icon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	icon.tooltip_text = tr("wallet.tooltip") % [row["label"], row["usage"]]
	_grid.add_child(icon)
	var count := _text("0", count_font_size, UiTheme.TEXT)
	count.add_theme_font_override("font", UiTheme.number_font())
	count.custom_minimum_size = Vector2(count_font_size * 2.2, 0)
	count.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_grid.add_child(count)
	return {"icon": icon, "count": count, "color": row["color"]}


func _text(text: String, size: int, color: Color) -> Label:
	var label := Label.new()
	label.text = text
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return label


## Emplacement réellement affiché : `slot` s'il est fixé, sinon celui du héros local.
func shown_slot() -> int:
	return slot if slot >= 1 else Feedback.local_slot(self)


func _on_gained(gain_slot: int, gains: Dictionary, overflow_xp: int) -> void:
	if gain_slot != shown_slot():
		return
	var cfg: Dictionary = GameData.get_domain("currencies")
	var fx: Dictionary = cfg.get("feedback", {})
	for id: String in WalletModel.rare_gains(cfg, gains):
		_pulse(id, float(fx.get("rare_pulse_scale", 1.5)), float(fx.get("rare_pulse_time", 0.35)))
	if overflow_xp > 0:
		_notice.text = tr("wallet.overflow") % overflow_xp
		_notice.visible = true
		_notice.modulate.a = 1.0
		if _notice_tween != null:
			_notice_tween.kill()
		_notice_tween = create_tween()
		_notice_tween.tween_interval(float(fx.get("overflow_message_time", 2.0)))
		_notice_tween.tween_property(_notice, "modulate:a", 0.0, 0.4)
		_notice_tween.tween_callback(func() -> void: _notice.visible = false)


## Petit effet du gain rare : le compteur grossit et prend la couleur de la ressource, puis revient.
func _pulse(id: String, grow: float, time: float) -> void:
	var entry: Dictionary = _entries.get(id, {})
	if entry.is_empty():
		return
	var count := entry["count"] as Label
	count.pivot_offset = count.size / 2.0
	count.scale = Vector2.ONE * grow
	count.modulate = (entry["color"] as Color).lightened(0.2)
	var tween := create_tween().set_parallel(true)
	tween.tween_property(count, "scale", Vector2.ONE, time).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tween.tween_property(count, "modulate", Color.WHITE, time * 2.0)
