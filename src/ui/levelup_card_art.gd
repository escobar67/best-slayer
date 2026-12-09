extends RefCounted
## Illustration des cartes de l'écran d'amélioration (audit visuel 2026-12-03, axe 8 ; GDD Écran d'amélioration,
## Visual/Audio Requirements). Une zone en haut de la carte : fond commun « Cour des Astres Morts », halo de la couleur
## de rareté, emblème de l'objet, puis un fondu vers l'encre de l'interface pour que le texte posé dessus reste lisible.
## Emblèmes et fond : `assets/ui/cards/` (tools/art/gen_card_art.py) ; choix de l'emblème et mise en page :
## `assets/ui/cards/card_art.json`.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")

const DATA_PATH := "res://assets/ui/cards/card_art.json"

static var _data: Dictionary = {}


## Données de `card_art.json` (lues une fois).
static func data() -> Dictionary:
	if _data.is_empty():
		var text := FileAccess.get_file_as_string(DATA_PATH)
		var parsed: Variant = JSON.parse_string(text)
		_data = parsed if parsed is Dictionary else {}
	return _data


## Clé d'emblème d'un objet : Unique → objet → héros du kit (et pièce du kit) → famille → repli. Pure (testable sans scène).
static func art_key(item: Dictionary, art: Dictionary) -> String:
	if LevelupModel.is_unique(item):
		return str(art.get("unique", "unique"))
	var id := str(item.get("id", ""))
	var by_item: Dictionary = art.get("items", {})
	if by_item.has(id):
		return str(by_item[id])
	var by_hero: Dictionary = art.get("heroes", {})
	var hero := str(item.get("hero", ""))
	if by_hero.has(hero):
		# Audit AAA 2026-12-09 constat 21 : un médaillon par pièce du kit (attaque, compétence, ultime, passif),
		# sinon deux objets du même héros sur deux pièces différentes avaient la même icône.
		var kit := str(item.get("kit", ""))
		if (art.get("hero_kits", []) as Array).has(kit):
			return "%s_%s" % [by_hero[hero], kit]
		return str(by_hero[hero])
	var by_family: Dictionary = art.get("families", {})
	var family := str(item.get("family", ""))
	if by_family.has(family):
		return str(by_family[family])
	return str(art.get("fallback", "defaut"))


## Chemin de l'emblème d'une clé ; repli si le fichier n'existe pas.
static func emblem_path(key: String, art: Dictionary) -> String:
	var pattern := str(art.get("emblem_path", "res://assets/ui/cards/emblem_%s.png"))
	var path := pattern % key
	if ResourceLoader.exists(path):
		return path
	return pattern % str(art.get("fallback", "defaut"))


static func layout(art: Dictionary = data()) -> Dictionary:
	return art.get("layout", {})


## Hauteur (px de base) laissée au-dessus du texte de la carte pour l'illustration.
static func text_offset(art: Dictionary = data()) -> float:
	var l := layout(art)
	return float(l.get("height", 118)) + float(l.get("inset", 16)) - float(l.get("text_overlap", 22)) - 34.0


## Zone d'illustration d'une carte (ne capte jamais la souris). `color` : couleur de la rareté.
static func build(item: Dictionary, color: Color) -> Control:
	var art := data()
	var l := layout(art)
	var inset := float(l.get("inset", 16))
	var height := float(l.get("height", 118))
	var area := Control.new()
	area.name = "Art"
	area.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.clip_contents = true
	area.set_anchors_preset(Control.PRESET_TOP_WIDE)
	area.offset_left = inset
	area.offset_right = -inset
	area.offset_top = inset
	area.offset_bottom = inset + height
	var key := art_key(item, art)
	area.set_meta("art_key", key)

	var bg := TextureRect.new()
	bg.name = "Background"
	bg.texture = load(str(art.get("background", "")))
	bg.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	bg.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.add_child(bg)

	# Halo de rareté, additif : la même gravure se lit commune ou légendaire
	var halo := TextureRect.new()
	halo.name = "Halo"
	var grad := Gradient.new()
	grad.set_color(0, Color(color, 1.0))
	grad.set_color(1, Color(color, 0.0))
	grad.add_point(0.45, Color(color, 0.35))
	var tex := GradientTexture2D.new()
	tex.gradient = grad
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(0.5, 0.0)
	tex.width = 128
	tex.height = 128
	halo.texture = tex
	halo.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	halo.stretch_mode = TextureRect.STRETCH_SCALE
	var halo_size := Vector2(height * 2.4, height * 1.5)
	halo.set_anchors_preset(Control.PRESET_CENTER)
	halo.offset_left = -halo_size.x * 0.5
	halo.offset_right = halo_size.x * 0.5
	halo.offset_top = -halo_size.y * 0.5 - height * 0.08
	halo.offset_bottom = halo_size.y * 0.5 - height * 0.08
	var add := CanvasItemMaterial.new()
	add.blend_mode = CanvasItemMaterial.BLEND_MODE_ADD
	halo.material = add
	halo.modulate.a = float(l.get("halo_alpha", 0.55))
	halo.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.add_child(halo)

	var emblem := TextureRect.new()
	emblem.name = "Emblem"
	emblem.texture = load(emblem_path(key, art))
	emblem.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	emblem.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	var e := float(l.get("emblem_size", 104))
	emblem.set_anchors_preset(Control.PRESET_CENTER_TOP)
	emblem.offset_left = -e * 0.5
	emblem.offset_right = e * 0.5
	emblem.offset_top = 2.0
	emblem.offset_bottom = 2.0 + e
	emblem.pivot_offset = Vector2(e, e) * 0.5
	emblem.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.add_child(emblem)

	# Fondu vers l'encre : la ligne de rareté se pose sur une zone sombre (contraste ≥ 4,5:1, bible d'art § 4)
	var fade := TextureRect.new()
	fade.name = "Fade"
	var fg := Gradient.new()
	fg.set_color(0, Color(UiTheme.INK, 0.0))
	fg.set_color(1, Color(UiTheme.INK, float(l.get("fade_alpha", 0.96))))
	fg.set_offset(0, float(l.get("fade_from", 0.45)))
	var ft := GradientTexture2D.new()
	ft.gradient = fg
	ft.fill_from = Vector2(0.5, 0.0)
	ft.fill_to = Vector2(0.5, 1.0)
	ft.width = 4
	ft.height = 64
	fade.texture = ft
	fade.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	fade.stretch_mode = TextureRect.STRETCH_SCALE
	fade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	fade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	area.add_child(fade)

	# Apparition : l'emblème « claque » (bible d'art § 7 : ≤ 0,15 s, léger rebond)
	emblem.ready.connect(func() -> void:
		emblem.scale = Vector2(1.18, 1.18)
		var tw := emblem.create_tween()
		tw.tween_property(emblem, "scale", Vector2.ONE, 0.15).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	, CONNECT_ONE_SHOT)
	return area


## Carte survolée / sélectionnée : halo plus fort.
static func set_highlight(area: Control, on: bool) -> void:
	if area == null:
		return
	var halo := area.get_node_or_null("Halo") as CanvasItem
	if halo == null:
		return
	var l := layout()
	halo.modulate.a = float(l.get("halo_alpha_selected" if on else "halo_alpha", 0.55))
