extends CanvasLayer
## Étal du Marchand Louche (GDD Événements aléatoires, F1, R6, CA-03). S'ouvre quand le directeur d'événements
## signale `merchant_requested` (Interagir au contact du marchand). Affichage et demandes seulement : chaque
## achat est validé par le serveur (`EventDirector.request_buy`). En solo, la partie est en pause tant que
## l'étal est ouvert (comme chez le Forgeron). L'inconvénient d'un objet maudit est écrit en toutes lettres
## avant l'achat (« Maudit : … ») : le boniment du marchand peut mentir, jamais les chiffres.
## Coop (plan multijoueur E06a-b) : l'étal s'ouvre pour le joueur LOCAL quand c'est SON héros qui interagit ; il montre
## SON étal (tiré pour son emplacement, `EventDirector.stock_of`), ses achats sont payés avec SON portefeuille et vont à
## SON héros ; jamais de pause (`MatchServer.set_paused`, refusé hors solo). Le héros ne reçoit aucune commande tant que
## l'étal est ouvert, et l'étal se ferme si le héros tombe ou s'éloigne du marchand.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const ACCENT := Color(1.0, 0.79, 0.3)
const CURSE := Color(0.86, 0.55, 1.0)
const DIM := Color(0.81, 0.79, 0.85)
const LocalInput := preload("res://src/gameplay/player/local_input.gd")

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
## Lecteur d'entrées du héros local retenu pendant que l'étal est ouvert.
var _held_input: Node


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 12
	_build()
	_connect_director.call_deferred()


## Images d'attente au plus avant d'abandonner la recherche du directeur d'événements (coop : il naît après le
## démarrage de la partie, une à deux images après ce HUD).
const CONNECT_TRIES := 120
var _connect_tries := 0


## Le directeur d'événements est créé par le directeur de vagues, parfois après ce HUD (coop : après l'arrivée des
## héros 2 à 4). On réessaie à l'image suivante tant qu'il manque.
func _connect_director() -> void:
	_director = wave_manager.get("events") if wave_manager else null
	if _director == null:
		_connect_tries += 1
		if wave_manager != null and _connect_tries < CONNECT_TRIES and is_inside_tree():
			get_tree().process_frame.connect(_connect_director, CONNECT_ONE_SHOT)
		return
	_director.connect("merchant_requested", _on_requested)
	_director.connect("merchant_changed", _refresh)
	if _director.has_signal("buy_answered"):   # invité réseau : l'hôte répond à l'achat
		_director.connect("buy_answered", func(ok: bool, reason: String) -> void:
			_status.text = tr("Affaire conclue.") if ok else reason
			_refresh())
	_director.connect("event_ended", func(_id: String, _why: String) -> void: _close())
	var server: Node = wave_manager.get("server")
	if server != null and server.has_signal("wallet_changed"):
		server.connect("wallet_changed", func(_slot: int) -> void: _refresh())


## Vrai tant que l'étal est affiché.
func is_open() -> bool:
	return _panel.visible


func _on_requested(slot: int) -> void:
	if slot >= 1 and slot == _slot() and not get_tree().paused:   # l'interface locale sert le joueur local
		open()


## Emplacement servi : celui du héros local (1 en solo ; 0 si ce joueur a quitté la partie).
func _slot() -> int:
	return Feedback.local_slot(self)


## Coop : l'étal se ferme si le héros local tombe, quitte la partie ou s'éloigne du marchand (le jeu continue).
func _process(_delta: float) -> void:
	if not _panel.visible or _director == null:
		return
	var server: Node = wave_manager.get("server") if wave_manager else null
	if server == null or bool(server.call("is_solo")):
		return
	var hero := _hero()
	var poi: Node = _director.call("poi")
	if hero == null or bool(hero.get("_dead")) or poi == null or not bool(poi.call("has_hero", hero)):
		_close()


## Ouvre l'étal ; en solo, met la partie en pause (par le serveur, qui décide selon le mode).
func open() -> void:
	if _director == null or str(_director.get("active_kind")) != "merchant":
		return
	if _slot() < 1:
		return
	var server: Node = wave_manager.get("server")
	_paused_by_shop = false
	if server != null and not get_tree().paused:
		server.call("set_paused", true)
		_paused_by_shop = get_tree().paused
	if server != null and server.has_method("set_forge_open"):
		server.call("set_forge_open", _slot(), true)   # à plusieurs, la pause entre les vagues attend ce joueur
	if _held_input == null:
		_held_input = LocalInput.hold(Feedback.local_hero_near(self))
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
		var server: Node = wave_manager.get("server") if wave_manager else null
		if server != null:
			server.call("set_paused", false)
		else:
			get_tree().paused = false
	_paused_by_shop = false
	var shop_server: Node = wave_manager.get("server") if wave_manager else null
	if shop_server != null and shop_server.has_method("set_forge_open"):
		shop_server.call("set_forge_open", _slot(), false)
	LocalInput.release(_held_input)
	_held_input = null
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
	_close_button.add_theme_font_size_override("font_size", 18)
	_close_button.pressed.connect(_close)
	box.add_child(_close_button)
	_panel.hide()


## Reconstruit les lignes de l'étal : un bouton par objet, puis description, malédiction et boniment.
func _fill() -> void:
	for child in _rows.get_children():
		_rows.remove_child(child)
		child.queue_free()
	_buttons.clear()
	var stock: Array = _director.call("stock_of", _slot())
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
			var curse := _label(tr("Maudit : %s") % str(entry["curse"]), 18, CURSE)
			curse.name = "Curse"
			row.add_child(curse)
		var pitch := _label(tr("« %s »") % str(entry["pitch"]), 18, DIM)
		pitch.name = "Pitch"
		row.add_child(pitch)
		var note := _label("", 18, DIM)
		note.name = "Reason"
		row.add_child(note)
	_refresh()


## Met à jour le solde, les boutons (vendu, or insuffisant) et la raison affichée sous chacun.
func _refresh() -> void:
	if _director == null or not _panel or _buttons.is_empty():
		return
	var server: Node = wave_manager.get("server")
	var hero := _hero()
	_balance.text = tr("%d or") % int((server.call("wallet", maxi(_slot(), 1)) as RefCounted).call("amount", "gold"))
	var stock: Array = _director.call("stock_of", _slot())
	for i in mini(_buttons.size(), stock.size()):
		var reason := str(_director.call("buy_refusal", hero, i))
		_buttons[i].disabled = reason != ""
		var note := _buttons[i].get_parent().get_node("Reason") as Label
		note.text = reason
		note.visible = reason != ""


## Héros de l'acheteur : celui du joueur local (son emplacement) ; solo : le seul héros.
func _hero() -> Node3D:
	var server := wave_manager.get("server") as Node
	var hero := server.call("hero_in_slot", _slot()) as Node3D
	if hero != null or not bool(server.call("is_solo")):
		return hero
	var heroes: Array = server.call("heroes")
	return heroes[0] if not heroes.is_empty() and is_instance_valid(heroes[0]) else null


func _buy(index: int) -> void:
	if _slot() < 1:
		return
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
