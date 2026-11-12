extends Control
## Boîte de confirmation réutilisable (Menus & hub, Profil R12) : un message, « Confirmer » et « Annuler ».
## Annuler (ou Échap) ne change rien. À ajouter à un CanvasLayer ; se détruit après le choix.

signal confirmed
signal cancelled

var _confirm_button: Button
var _cancel_button: Button


## Crée et affiche la boîte sous `parent` (textes passés par `tr()` : clé de traduction ou texte déjà traduit). Le focus part sur « Annuler » (choix sûr).
static func ask(parent: Node, message: String, confirm_text := "confirm.ok", cancel_text := "confirm.cancel") -> Control:
	var d: Control = (load("res://src/ui/confirm_dialog.gd") as GDScript).new()
	parent.add_child(d)
	d.call("_build", message, confirm_text, cancel_text)
	return d


func _build(message: String, confirm_text: String, cancel_text: String) -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var shade := ColorRect.new()
	shade.color = Color(0.0, 0.0, 0.0, 0.8)
	add_child(shade)
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var plate := PanelContainer.new()
	center.add_child(plate)
	var box := VBoxContainer.new()
	box.custom_minimum_size = Vector2(520, 0)
	box.add_theme_constant_override("separation", 14)
	plate.add_child(box)
	var l := Label.new()
	l.text = tr(message)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", 20)
	box.add_child(l)
	_confirm_button = Button.new()
	_confirm_button.text = tr(confirm_text)
	_confirm_button.custom_minimum_size = Vector2(0, 52)
	_confirm_button.pressed.connect(func() -> void:
		confirmed.emit()
		queue_free())
	box.add_child(_confirm_button)
	_cancel_button = Button.new()
	_cancel_button.text = tr(cancel_text)
	_cancel_button.custom_minimum_size = Vector2(0, 52)
	_cancel_button.pressed.connect(_cancel)
	box.add_child(_cancel_button)
	_cancel_button.grab_focus()


func _cancel() -> void:
	cancelled.emit()
	queue_free()


func _input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel"):
		get_viewport().set_input_as_handled()
		_cancel()
