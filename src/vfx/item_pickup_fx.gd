extends RefCounted
## Retour de prise d'objet (GDD Objets & raretés R12) — présentation locale, aucune pause ni ralenti.
## Anneau au sol + colonne à la couleur de la rareté, puis texte flottant (nom + première ligne de l'effet) qui monte
## au-dessus du héros. Réglages par rareté : `loot_items.json` > `pickup_fx`.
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
	var name := str(item.get("name", "?"))
	var desc := str(item.get("description", "")).strip_edges()
	if desc == "":
		return name
	var first := desc.split("\n")[0]
	if first.length() > MAX_EFFECT_TEXT_LENGTH:
		return name
	return "%s\n%s" % [name, first]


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
	var height := float(t.get("text_height", TEXT_HEIGHT)) + float(t.get("text_stack", TEXT_STACK)) * float(stack)
	var label := float_text(world, pos + Vector3(0.0, height, 0.0), caption(item), color,
		float(t.get("text_seconds", 1.6)), float(t.get("text_rise", 1.2)), int(t.get("text_font_size", 40)))
	# Taille constante à l'écran (audit du 2026-11-30 : près de la caméra d'épaule, le texte couvrait le héros et les
	# ennemis) ; `text_pixel_size` est alors la taille d'un pixel de police rapportée à la hauteur de l'écran.
	if label != null and bool(t.get("text_fixed_size", false)):
		label.fixed_size = true
		label.pixel_size = float(t.get("text_pixel_size", 0.001))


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


## Texte 3D qui monte et s'efface (toujours face caméra, au-dessus du décor). Renvoie le texte créé.
static func float_text(world: Node, pos: Vector3, text: String, color: Color, seconds: float, rise: float,
		size := 40) -> Label3D:
	var label := Label3D.new()
	label.text = text
	label.font = UiFonts.number()
	label.font_size = size
	label.outline_size = 12
	label.outline_modulate = Color(0.02, 0.02, 0.04, 0.9)
	label.modulate = color
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.fixed_size = false
	label.pixel_size = 0.006
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	world.add_child(label)
	label.global_position = pos
	label.scale = Vector3.ONE * 0.6
	var tween := label.create_tween().set_parallel()
	tween.tween_property(label, "scale", Vector3.ONE, 0.18).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "global_position", pos + Vector3(0.0, rise, 0.0), seconds).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "modulate:a", 0.0, seconds * 0.4).set_delay(seconds * 0.6)
	tween.chain().tween_callback(label.queue_free)
	return label
