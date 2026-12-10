extends Control
## Fil des objets ramassés, à gauche au-dessus des offres en réserve (audit AAA 2026-12-09, constat 11 : « PUISSANCE BRUTE » et « ÉRUPTION
## ARDENTE » s'empilaient en bandeaux au haut-centre en plein combat). Une ligne par objet : nom à la couleur de sa
## rareté, effet dessous en petit ; la plus récente en bas, au plus `max_lines`, chacune s'efface après `life_s`.
## Réglages `hud.json > pickup_feed`. Le fil attend pendant une pause (écran d'amélioration) : process pausable.
##   feed.push("Puissance brute", "+10 % de dégâts.", Color("#4da3ff"))

var cfg: Dictionary = {}
var _box: VBoxContainer
## {"node": Control, "age": float}
var _entries: Array[Dictionary] = []


func _init(config: Dictionary = {}) -> void:
	cfg = config
	name = "PickupFeed"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	process_mode = Node.PROCESS_MODE_PAUSABLE
	var r: Array = cfg.get("rect", [16.0, -560.0, 436.0, -320.0])
	set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	offset_left = float(r[0])
	offset_top = float(r[1])
	offset_right = float(r[2])
	offset_bottom = float(r[3])
	_box = VBoxContainer.new()
	_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_box.alignment = BoxContainer.ALIGNMENT_END
	_box.add_theme_constant_override("separation", int(cfg.get("gap_px", 6)))
	_box.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_box)


## Ajoute un objet au fil ; la ligne la plus ancienne part si le fil est plein.
func push(title: String, line: String, color: Color) -> void:
	# Plaque sombre ajustée au texte (lisible sur un sol clair, Radôme de jour), liseré à la couleur de la rareté
	var entry := PanelContainer.new()
	entry.mouse_filter = Control.MOUSE_FILTER_IGNORE
	entry.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	entry.add_theme_stylebox_override("panel", UiTheme.hud_plate(-1, color, 14, 5))
	var lines := VBoxContainer.new()
	lines.mouse_filter = Control.MOUSE_FILTER_IGNORE
	lines.add_theme_constant_override("separation", 0)
	lines.add_child(_line(title, int(cfg.get("title_px", 20)), color))
	if line != "":
		lines.add_child(_line(line, int(cfg.get("sub_px", 18)), Color(UiTheme.IVORY, 0.85)))
	entry.add_child(lines)
	_box.add_child(entry)
	_entries.append({"node": entry, "age": 0.0})
	while _entries.size() > int(cfg.get("max_lines", 3)):
		_drop(0)


## Textes affichés, du plus ancien au plus récent (titre seul).
func titles() -> Array[String]:
	var out: Array[String] = []
	for e: Dictionary in _entries:
		out.append(((e["node"] as Control).get_child(0).get_child(0) as Label).text)
	return out


func _process(delta: float) -> void:
	tick(delta)


## Vieillit les lignes, les estompe sur `fade_s` en fin de vie et retire les lignes expirées.
func tick(delta: float) -> void:
	var life := float(cfg.get("life_s", 3.0))
	var fade := maxf(float(cfg.get("fade_s", 0.5)), 0.001)
	for i in range(_entries.size() - 1, -1, -1):
		var e := _entries[i]
		e["age"] = float(e["age"]) + delta
		if float(e["age"]) >= life:
			_drop(i)
		else:
			(e["node"] as Control).modulate.a = clampf((life - float(e["age"])) / fade, 0.0, 1.0)


func _drop(i: int) -> void:
	var node := _entries[i]["node"] as Node
	_entries.remove_at(i)
	if is_instance_valid(node):
		node.queue_free()


func _line(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l
