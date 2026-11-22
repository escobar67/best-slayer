extends GdUnitTestSuite
## Lisibilité à plusieurs (GDD Multijoueur PVE L1, « Conflits de couleur », recommandation 12) : l'aura permanente d'une
## transformation n'utilise jamais le rouge réservé au corps à corps ennemi (art bible). Le Bourreau était `#ff3b2f`.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

## Rouge réservé : teinte à moins de 20° du rouge pur, saturée (s ≥ 0,5) et vive (v ≥ 0,5).
const RED_HUE_TOLERANCE := 20.0 / 360.0
const MIN_SATURATION := 0.5
const MIN_VALUE := 0.5
## Couleur neutre : presque sans teinte (argent, acier clair), visible sur le sol sombre (v > MIN_VALUE).
const NEUTRAL_MAX_SATURATION := 0.15


func _is_reserved_red(c: Color) -> bool:
	var hue_distance := minf(c.h, 1.0 - c.h)
	return hue_distance <= RED_HUE_TOLERANCE and c.s >= MIN_SATURATION and c.v >= MIN_VALUE


func test_reserved_red_detector_flags_the_old_bourreau_color() -> void:
	assert_bool(_is_reserved_red(Color("#ff3b2f"))).is_true()
	assert_bool(_is_reserved_red(Color("#efe3c2"))).is_false()


## Le Bourreau (famille « puissance ») porte une couleur neutre, loin de toutes les couleurs réservées (rouge, orange,
## or, vert acide, bleu foudre, violet de la Faille) : saturation < NEUTRAL_MAX_SATURATION. Le magenta `#e655d4` du
## 2026-11-22 matin se lisait comme le violet de la Faille depuis la caméra de jeu.
func test_bourreau_aura_is_a_neutral_color() -> void:
	var color := Color(str(ItemDB.data()["transformations"]["families"]["puissance"]["color"]))
	assert_float(color.s).override_failure_message("Bourreau : %s (s = %.2f)" % [color.to_html(false), color.s]).is_less(NEUTRAL_MAX_SATURATION)
	assert_float(color.v).is_greater(MIN_VALUE)


func test_no_transformation_family_uses_the_melee_red() -> void:
	var families: Dictionary = ItemDB.data()["transformations"]["families"]
	for family: String in families:
		var color := Color(str((families[family] as Dictionary).get("color", "#ffffff")))
		assert_bool(_is_reserved_red(color)).override_failure_message("%s : %s" % [family, color.to_html(false)]).is_false()
