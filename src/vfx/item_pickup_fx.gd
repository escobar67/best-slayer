extends RefCounted
## Retour de prise d'objet (GDD Objets & raretés R12) — présentation locale, aucune pause ni ralenti.
## Anneau au sol + colonne à la couleur de la rareté, puis texte flottant qui monte à côté du héros : le nom en Cinzel à
## la couleur de la rareté, et dessous, plus petit, la première ligne de l'effet en Inter ivoire (audit visuel du
## 2026-12-03, axe 3 : « Puissance brute » écrasait l'action ; le texte est plus petit, hiérarchisé et décalé sur le
## côté du héros au lieu d'être au-dessus de sa tête). Réglages : `loot_items.json` > `pickup_fx`.
##
##   ItemPickupFx.play(world, hero, item, catalog)
##   ItemPickupFx.transformation(world, hero, t)      # éclat d'une transformation (R14, R15)

const Fx := preload("res://src/core/fx.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

## Hauteur de départ du texte au-dessus des pieds du héros (m), et décalage entre deux textes encore visibles.
const TEXT_HEIGHT := 1.9
const TEXT_STACK := 0.45
const MAX_EFFECT_TEXT_LENGTH := 48


## Réglage de la rareté (repli : commun).
static func rarity_fx(catalog: Dictionary, rarity: String) -> Dictionary:
	var cfg: Dictionary = catalog.get("pickup_fx", {})
	return cfg.get(rarity, cfg.get("commun", {}))


## Texte flottant d'un objet : nom, puis la première phrase de la description (ou des effets d'un Unique).
static func caption(item: Dictionary) -> String:
	var line := effect_line(item)
	return str(item.get("name", "?")) if line == "" else "%s\n%s" % [str(item.get("name", "?")), line]


## Ligne d'effet sous le nom : première ligne de la description, « » si elle manque ou dépasse
## `MAX_EFFECT_TEXT_LENGTH` caractères (le nom seul reste lisible ; l'effet complet est dans la fiche).
static func effect_line(item: Dictionary) -> String:
	var desc := str(item.get("description", "")).strip_edges()
	if desc == "":
		return ""
	var first := desc.split("\n")[0]
	return "" if first.length() > MAX_EFFECT_TEXT_LENGTH else first


## `stack` : nombre de textes de prise encore visibles au-dessus du héros (le nouveau se place au-dessus).
static func play(world: Node, hero: Node3D, item: Dictionary, catalog: Dictionary, stack := 0) -> void:
	if world == null or hero == null or not world.is_inside_tree():
		return
	var rarity := str(item.get("rarity", "commun"))
	var cfg := rarity_fx(catalog, rarity)
	var color := Color(str(((catalog.get("rarities", {}) as Dictionary).get(rarity, {}) as Dictionary).get("color", "#ffffff")))
	var seconds := float(cfg.get("seconds", 0.5))
	var pos := hero.global_position
	Fx.ring(world, pos, float(cfg.get("ring", 1.5)), color, maxf(seconds, 0.4))
	var pillar_height := float(cfg.get("pillar", 0.0))
	if pillar_height > 0.0:
		Fx.pillar(world, pos, color, 0.9, pillar_height, seconds)
	var t: Dictionary = catalog.get("pickup_fx", {})
	if not bool(t.get("text_in_world", true)):
		return   # nom et effet dans le bandeau d'annonces du HUD (audit du 2026-12-04, point 41)
	var height := float(t.get("text_height", TEXT_HEIGHT)) + float(t.get("text_stack", TEXT_STACK)) * float(stack)
	var label := float_text(world, pos + Vector3(0.0, height, 0.0), str(item.get("name", "?")), color,
		float(t.get("text_seconds", 1.6)), float(t.get("text_rise", 1.2)), int(t.get("text_font_size", 40)),
		effect_line(item), int(t.get("text_effect_font_size", 0)), float(t.get("text_offset_x", 0.0)))
	# Taille constante à l'écran (audit du 2026-11-30 : près de la caméra d'épaule, le texte couvrait le héros et les
	# ennemis) ; `text_pixel_size` est alors la taille d'un pixel de police rapportée à la hauteur de l'écran.
	if label != null and bool(t.get("text_fixed_size", false)):
		for l: Label3D in [label] + label.get_children().filter(func(c: Node) -> bool: return c is Label3D):
			l.fixed_size = true
			l.pixel_size = float(t.get("text_pixel_size", 0.001))


## Éclat d'une transformation : grande colonne, double anneau et éclairs au sol à sa couleur (le nom est dans la
## bannière du HUD : pas de second texte au centre de l'écran).
static func transformation(world: Node, hero: Node3D, t: Dictionary) -> void:
	if world == null or hero == null or not world.is_inside_tree():
		return
	var color := Color(str(t.get("color", "#ffffff")))
	var pos := hero.global_position
	Fx.pillar(world, pos, color, 1.6, 11.0, 1.0)
	Fx.ring(world, pos, 4.5, color, 0.6)
	Fx.ring(world, pos, 2.6, Color(1, 1, 1, 0.8), 0.4)
	Fx.nova(world, pos, 3.5, color, 9, 0.35)


## Texte 3D qui monte et s'efface (toujours face caméra, au-dessus du décor). Renvoie le texte créé. `sub` : ligne
## secondaire plus petite (`sub_size`, 0 = 60 % de `size`) en Inter ivoire, sous le titre, portée par un Label3D enfant.
## `offset_x` : décalage horizontal à l'écran (en pixels de police) pour poser le texte à côté du héros. Avec `sub`, le
## titre est en Cinzel ; sans, en Inter gras (chiffres).
static func float_text(world: Node, pos: Vector3, text: String, color: Color, seconds: float, rise: float,
		size := 40, sub := "", sub_size := 0, offset_x := 0.0) -> Label3D:
	var label := _text_label(text, UiFonts.celeste_title() if sub != "" else UiFonts.number(), size, color)
	label.offset = Vector2(offset_x, 0.0)
	world.add_child(label)
	label.global_position = pos
	var sub_label: Label3D = null
	if sub != "":
		var s := sub_size if sub_size > 0 else int(size * 0.6)
		sub_label = _text_label(sub, UiFonts.body(), s, Color(0.94, 0.92, 0.87, 0.95))
		sub_label.outline_size = 8
		sub_label.offset = Vector2(offset_x, -(size * 0.62 + s * 0.75))
		label.add_child(sub_label)
	label.scale = Vector3.ONE * 0.6
	var tween := label.create_tween().set_parallel()
	tween.tween_property(label, "scale", Vector3.ONE, 0.18).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "global_position", pos + Vector3(0.0, rise, 0.0), seconds).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "modulate:a", 0.0, seconds * 0.4).set_delay(seconds * 0.6)
	if sub_label != null:
		tween.tween_property(sub_label, "modulate:a", 0.0, seconds * 0.4).set_delay(seconds * 0.6)
		tween.tween_property(sub_label, "outline_modulate:a", 0.0, seconds * 0.4).set_delay(seconds * 0.6)
	tween.tween_property(label, "outline_modulate:a", 0.0, seconds * 0.4).set_delay(seconds * 0.6)
	tween.chain().tween_callback(label.queue_free)
	return label


static func _text_label(text: String, font: Font, size: int, color: Color) -> Label3D:
	var label := Label3D.new()
	label.text = text
	label.font = font
	label.font_size = size
	label.outline_size = 10
	label.outline_modulate = Color(0.02, 0.025, 0.04, 0.92)
	label.modulate = color
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.fixed_size = false
	label.pixel_size = 0.006
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return label
