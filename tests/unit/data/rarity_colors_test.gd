# GdUnit generated
extends GdUnitTestSuite
## Régression de l'audit du 2026-12-04, point 17 : couleurs de rareté de `assets/data/loot_items.json` alignées sur
## la bible artistique (`design/art/art-bible.md`, section Palette, lignes « Raretés ») et hors des codes réservés.

const GameData := preload("res://src/core/game_data.gd")

## Couleurs fixées par la bible : commun gris, rare bleu, super rare violet, épique magenta, légendaire or.
const BIBLE := {
	"commun": "#9AA0A6",
	"rare": "#3D7BFF",
	"super_rare": "#A35BFF",
	"epique": "#FF3FA4",
	"legendaire": "#FFC93C",
}

## Codes réservés de la bible (tableau Palette) : rouge mêlée, vert acide tirs, orange feu, bleu foudre,
## turquoise du Fantassin, violet Faille, or récompenses.
const RESERVED := {
	"melee": "#E0331F", "tirs": "#6CFF4F", "feu": "#FF8A1F", "foudre": "#3FA8FF",
	"fantassin": "#40F2D9", "faille": "#9B4DFF", "recompense": "#FFC93C",
}

## Écart de teinte minimal (en tours, 0-1) entre une couleur saturée laissée au choix et un code réservé.
const MIN_HUE_GAP := 30.0 / 360.0
## En dessous de cette saturation, la teinte ne se lit plus : la couleur ne peut pas être prise pour un code réservé.
const NEUTRAL_SATURATION := 0.2


func _rarities() -> Dictionary:
	return GameData.load_json("res://assets/data/loot_items.json").get("rarities", {})


func _color_of(rarity: String) -> Color:
	return Color(str((_rarities().get(rarity, {}) as Dictionary).get("color", "")))


func _hue_gap(a: float, b: float) -> float:
	var d := absf(a - b)
	return minf(d, 1.0 - d)


func test_rarity_colors_bible_values_match_data() -> void:
	for rarity: String in BIBLE:
		assert_str(_color_of(rarity).to_html(false)).override_failure_message(
			"Rareté %s : %s au lieu de %s (bible)" % [rarity, _color_of(rarity).to_html(false), BIBLE[rarity]]
		).is_equal(Color(BIBLE[rarity]).to_html(false))


func test_rarity_colors_epique_and_legendaire_not_fire_or_rift() -> void:
	# Le constat de l'audit : épique violet Faille, légendaire orange feu.
	assert_float(_hue_gap(_color_of("epique").h, Color(RESERVED["faille"]).h)).is_greater_equal(MIN_HUE_GAP)
	assert_float(_hue_gap(_color_of("legendaire").h, Color(RESERVED["feu"]).h)).is_greater(0.0)
	assert_str(_color_of("legendaire").to_html(false)).is_not_equal(Color(RESERVED["feu"]).to_html(false))


func test_rarity_colors_unique_outside_reserved_hues() -> void:
	# La bible dit « unique arc-en-ciel animé » (le liseré de la carte) : la couleur fixe de la donnée sert aux textes
	# et au fond, et ne doit ressembler à aucun code réservé (l'ancien #ff3c64 lisait comme le rouge de mêlée).
	var c := _color_of("unique")
	assert_bool(_rarities().has("unique")).is_true()
	if c.s < NEUTRAL_SATURATION:
		return
	for key: String in RESERVED:
		assert_float(_hue_gap(c.h, Color(RESERVED[key]).h)).override_failure_message(
			"Unique %s trop proche du code réservé %s" % [c.to_html(false), key]).is_greater_equal(MIN_HUE_GAP)


func test_rarity_colors_all_distinct() -> void:
	var seen := {}
	for rarity: String in _rarities():
		var html := _color_of(rarity).to_html(false)
		assert_bool(seen.has(html)).override_failure_message("Couleur %s partagée par deux raretés" % html).is_false()
		seen[html] = true
