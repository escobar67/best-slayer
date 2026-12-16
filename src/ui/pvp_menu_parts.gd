extends RefCounted
## Briques communes du salon 2v2 et de l'écran de fin PvP (plan PvP lot 6), dans le style v3 « fer forgé » déjà posé
## par l'onglet Arme du Forgeron (`forge_sheet.gd`) : cadres droits, filet or désaturé, encre ivoire, aucun ornement.
## Tailles et délais : `hud.json > pvp_menus`.
## Exemple : `var b := PvpMenuParts.button(tr("pvp.lobby.launch"), true, Vector2(300, 58)); box.add_child(b)`

const ForgeSheet := preload("res://src/ui/forge_sheet.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const EndParts := preload("res://src/ui/end_screen_parts.gd")
## Méta posée sur une pastille de touche : vrai = manette, faux = clavier (`set_device`).
const CAP_META := &"pvp_cap_pad"

const INK := ForgeSheet.INK
const INK_DIM := ForgeSheet.INK_DIM
const GOLD := ForgeSheet.GOLD
const GOLD_LIGHT := ForgeSheet.GOLD_LIGHT
const IRON := ForgeSheet.IRON
const IRON_DARK := ForgeSheet.IRON_DARK
const RUST := ForgeSheet.RUST


## Réglages `hud.json > pvp_menus > section` (« lobby » ou « end ») ; vide si les données manquent.
static func settings(section: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return (GameData.get_domain("hud").get("pvp_menus", {}) as Dictionary).get(section, {})


## Cadre droit : fond de fer, filet `border` de `width` px, marge intérieure `pad`.
static func plate(bg: Color, border: Color, width := 1, pad := 0) -> StyleBoxFlat:
	var st := StyleBoxFlat.new()
	st.bg_color = bg
	st.border_color = border
	st.set_border_width_all(width)
	st.set_corner_radius_all(2)
	st.set_content_margin_all(pad)
	return st


## Bouton à cadre droit. `primary` : filet or plein ; sinon filet discret. Focus : filet ivoire, lisible sans la couleur.
static func button(text: String, primary: bool, min_size: Vector2, font_px := 22) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = min_size
	b.add_theme_font_size_override("font_size", font_px)
	b.add_theme_color_override("font_color", INK)
	b.add_theme_color_override("font_hover_color", INK)
	b.add_theme_color_override("font_focus_color", INK)
	b.add_theme_color_override("font_pressed_color", GOLD_LIGHT)
	b.add_theme_color_override("font_disabled_color", Color(INK_DIM, 0.7))
	var rest := Color(GOLD, 0.95) if primary else Color(GOLD, 0.4)
	b.add_theme_stylebox_override("normal", plate(Color(IRON, 0.94), rest, 2 if primary else 1, 10))
	b.add_theme_stylebox_override("hover", plate(Color(IRON.lightened(0.06), 0.96), GOLD_LIGHT, 2, 10))
	b.add_theme_stylebox_override("pressed", plate(Color(IRON_DARK, 0.98), GOLD_LIGHT, 2, 10))
	b.add_theme_stylebox_override("disabled", plate(Color(IRON_DARK, 0.8), Color(GOLD, 0.2), 1, 10))
	var focus := plate(Color(0, 0, 0, 0), INK, 2, 10)
	focus.draw_center = false
	focus.set_expand_margin_all(4.0)
	b.add_theme_stylebox_override("focus", focus)
	return b


## Libellé : `title` vrai = Cormorant (titres courts, ≥ 24 px), sinon police de lecture.
static func label(parent: Node, text: String, px: int, color: Color, title := false) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", color)
	if title:
		l.add_theme_font_override("font", UiFonts.celeste_title())
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(l)
	return l


## Filet horizontal or, 1 px.
static func rule(parent: Node, alpha := 0.55) -> ColorRect:
	var r := ColorRect.new()
	r.color = Color(GOLD, alpha)
	r.custom_minimum_size = Vector2(0, 1)
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(r)
	return r


## Aide d'une touche : pastille de manette `pad_text` ou de clavier `key_text` (une seule visible, `set_device`),
## suivie de `text`. Pastilles de l'écran de fin solo (`end_screen_parts.gd > keycap`).
static func key_hint(parent: Node, pad_text: String, key_text: String, text: String, px := 18) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(row)
	for pad: bool in [true, false]:
		var cap := EndParts.keycap(pad_text if pad else key_text, pad)
		cap.set_meta(CAP_META, pad)
		cap.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		cap.visible = not pad
		row.add_child(cap)
	label(row, text, px, INK_DIM)
	return row


## Montre les pastilles de la manette (`pad` vrai) ou du clavier sous `root`.
static func set_device(root: Node, pad: bool) -> void:
	for n: Node in root.find_children("*", "PanelContainer", true, false):
		if n.has_meta(CAP_META):
			(n as Control).visible = bool(n.get_meta(CAP_META)) == pad


## Vrai / faux si `event` vient d'une manette / du clavier ou de la souris ; null sinon (mouvement de souris…).
static func device_of(event: InputEvent) -> Variant:
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion
			and absf((event as InputEventJoypadMotion).axis_value) > 0.5):
		return true
	if event is InputEventKey or event is InputEventMouseButton:
		return false
	return null


## Réduit `content` (centré) s'il dépasse la place `room` : grande taille d'interface, petite fenêtre.
static func fit(content: Control, room: Vector2, margin := 24.0) -> void:
	var need := content.get_combined_minimum_size()
	if need.x <= 0.0 or need.y <= 0.0:
		return
	var k := minf(1.0, minf((room.x - margin * 2.0) / need.x, (room.y - margin * 2.0) / need.y))
	content.pivot_offset = content.size / 2.0
	content.scale = Vector2(k, k)
