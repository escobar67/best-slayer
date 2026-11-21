extends CanvasLayer
## Étal du Marchand Louche (GDD Événements aléatoires, F1, R6, CA-03). S'ouvre quand le directeur d'événements
## signale `merchant_requested` (Interagir au contact du marchand). Affichage et demandes seulement : chaque
## achat est validé par le serveur (`EventDirector.request_buy`). En solo, la partie est en pause tant que
## l'étal est ouvert (comme chez le Forgeron). L'inconvénient d'un objet maudit est écrit en toutes lettres
## avant l'achat (« Maudit : … ») : le boniment du marchand peut mentir, jamais les chiffres.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const ACCENT := Color(1.0, 0.79, 0.3)
const CURSE := Color(0.86, 0.55, 1.0)
const DIM := Color(0.81, 0.79, 0.85)

## Directeur de vagues de l'arène (il porte le serveur et le directeur d'événements).
var wave_manager: Node

var _director: Node
var _panel: ColorRect
var _balance: Label
var _rows: VBoxContainer
var _status: Label
var _close_button: Button
var _buttons: Array[Button] = []
var _paused_by_shop := false


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 12
	_build()
	_connect_director.call_deferred()


## Le directeur d'événements est créé par le directeur de vagues, parfois après ce HUD.
func _connect_director() -> void:
	_director = wave_manager.get("events") if wave_manager else null
	if _director == null:
		return
	_director.connect("merchant_requested", _on_requested)
	_director.connect("merchant_changed", _refresh)
	_director.connect("event_ended", func(_id: String, _why: String) -> void: _close())
	var server: Node = wave_manager.get("server")
	if server != null and server.has_signal("wallet_changed"):
		server.connect("wallet_changed", func(_slot: int) -> void: _refresh())


## Vrai tant que l'étal est affiché.
func is_open() -> bool:
	return _panel.visible


func _on_requested(slot: int) -> void:
	if slot == 1 and not get_tree().paused:   # l'interface locale sert l'emplacement 1
		open()


## Ouvre l'étal ; en solo, met la partie en pause.
func open() -> void:
	if _director == null or str(_director.get("active_kind")) != "merchant":
		return
	var server: Node = wave_manager.get("server")
	_paused_by_shop = server != null and (server.call("heroes") as Array).size() <= 1
	if _paused_by_shop:
		get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_status.text = ""
	_fill()
	_panel.show()
	_focus_available()


func _close() -> void:
	if not _panel.visible:
		return
	_panel.hide()
	if _paused_by_shop:
		get_tree().paused = false
	_paused_by_shop = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _input(event: InputEvent) -> void:
	if _panel.visible and (event.is_action_pressed("interact") or event.is_action_pressed("ui_cancel")):
		get_viewport().set_input_as_handled()
		_close()


func _build() -> void:
	_panel = ColorRect.new()
	_panel.add_to_group(&"ui_modal")   # visible = étal au premier plan (bande d'offre en coop : elle lui laisse les touches)
	_panel.name = "Panel"
	_panel.color = Color(0.04, 0.03, 0.05, 0.9)
	add_child(_panel)
	_panel.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	_panel.add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 10)
	plate.add_child(box)
	var title := _label(tr("MARCHAND LOUCHE"), 40, ACCENT)
	title.theme_type_variation = &"HeaderLabel"
	box.add_child(title)
	_balance = _label("", 20, ACCENT)
	box.add_child(_balance)
	_rows = VBoxContainer.new()
	_rows.add_theme_constant_override("separation", 12)
	box.add_child(_rows)
	_status = _label("", 18)
	box.add_child(_status)
	_close_button = Button.new()
	_close_button.text = tr("Reprendre la partie")
	_close_button.custom_minimum_size.y = 42
	_close_button.add_theme_font_size_override("font_size", 17)
	_close_button.pressed.connect(_close)
	box.add_child(_close_button)
	_panel.hide()


## Reconstruit les lignes de l'étal : un bouton par objet, puis description, malédiction et boniment.
func _fill() -> void:
	for child in _rows.get_children():
		_rows.remove_child(child)
		child.queue_free()
	_buttons.clear()
	var stock: Array = _director.get("stock")
	for i in stock.size():
		var entry: Dictionary = stock[i]
		var item: Dictionary = entry["item"]
		var rarity: Dictionary = ItemDB.rarity_info(str(item.get("rarity", "")))
		var row := VBoxContainer.new()
		row.add_theme_constant_override("separation", 2)
		_rows.add_child(row)
		var button := Button.new()
		button.custom_minimum_size = Vector2(640, 44)
		button.add_theme_font_size_override("font_size", 18)
		button.add_theme_color_override("font_color", Color(str(rarity.get("color", "#ffffff"))))
		button.text = tr("%s  ·  %s  ·  %d or  (−%d %%)") % [str(item.get("name", "?")), str(rarity.get("label", "")),
			int(entry["price"]), roundi(float(entry["discount"]) * 100.0)]
		button.pressed.connect(_buy.bind(i))
		row.add_child(button)
		_buttons.append(button)
		row.add_child(_label(str(item.get("description", "")), 15, DIM))
		if bool(entry["cursed"]):
			var curse := _label(tr("Maudit : %s") % str(entry["curse"]), 16, CURSE)
			curse.name = "Curse"
			row.add_child(curse)
		var pitch := _label(tr("« %s »") % str(entry["pitch"]), 14, DIM)
		pitch.name = "Pitch"
		row.add_child(pitch)
		var note := _label("", 15, DIM)
		note.name = "Reason"
		row.add_child(note)
	_refresh()


## Met à jour le solde, les boutons (vendu, or insuffisant) et la raison affichée sous chacun.
func _refresh() -> void:
	if _director == null or not _panel or _buttons.is_empty():
		return
	var server: Node = wave_manager.get("server")
	var hero := _hero()
	_balance.text = tr("%d or") % int((server.call("wallet", Feedback.local_slot(self)) as RefCounted).call("amount", "gold"))
	var stock: Array = _director.get("stock")
	for i in mini(_buttons.size(), stock.size()):
		var reason := str(_director.call("buy_refusal", hero, i))
		_buttons[i].disabled = reason != ""
		var note := _buttons[i].get_parent().get_node("Reason") as Label
		note.text = reason
		note.visible = reason != ""


func _hero() -> Node3D:
	var heroes: Array = (wave_manager.get("server") as Node).call("heroes")
	return heroes[0] if not heroes.is_empty() and is_instance_valid(heroes[0]) else null


func _buy(index: int) -> void:
	var answer: Dictionary = _director.call("request_buy", _hero(), index)
	_status.text = tr("Affaire conclue.") if bool(answer["ok"]) else str(answer["reason"])
	_refresh()
	var focused := get_viewport().gui_get_focus_owner() as Button
	if focused == null or focused.disabled:
		_focus_available()


func _focus_available() -> void:
	for button: Button in _buttons + [_close_button]:
		if button and not button.disabled:
			button.grab_focus()
			return


func _label(content: String, size: int, color := Color.WHITE) -> Label:
	var label := Label.new()
	label.text = content
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", 5)
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.custom_minimum_size.x = 640
	return label
