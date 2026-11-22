extends CanvasLayer
## Écran « Connexion perdue » de l'invité (plan multijoueur E26) : posé par NetSession quand la liaison avec l'hôte
## tombe en partie ; montre le temps restant pour revenir (délai de grâce) et se retire seul quand la liaison est
## retrouvée. Échap / B : quitter tout de suite (gains de méta gardés, retour au menu avec le bilan).
## Affichage seulement : relit `session.reconnect_seconds_left()` à chaque image ; textes dans fr.po (« net.reconnect.* »).

## Session suivie (posée par NetSession).
var session: Node
var _label: Label


func _ready() -> void:
	name = "ReconnectOverlay"
	layer = 90
	process_mode = Node.PROCESS_MODE_ALWAYS
	var shade := ColorRect.new()
	shade.color = Color(0.0, 0.0, 0.0, 0.55)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(shade)
	_label = Label.new()
	_label.name = "Message"
	_label.set_anchors_preset(Control.PRESET_CENTER)
	_label.offset_left = -480
	_label.offset_right = 480
	_label.offset_top = -60
	_label.offset_bottom = 60
	_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_label.add_theme_font_size_override("font_size", 26)
	_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_label.add_theme_constant_override("outline_size", 5)
	add_child(_label)
	_refresh()


func _process(_delta: float) -> void:
	_refresh()


func _refresh() -> void:
	if not is_instance_valid(session) or not bool(session.call("is_reconnecting")):
		queue_free()
		return
	var text := tr("net.reconnect.lost").format({"seconds": ceili(float(session.call("reconnect_seconds_left")))}) \
		+ "\n" + tr("net.reconnect.quit")
	if _label.text != text:
		_label.text = text


func _input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel") and is_instance_valid(session):
		get_viewport().set_input_as_handled()
		session.call("give_up_reconnect")
