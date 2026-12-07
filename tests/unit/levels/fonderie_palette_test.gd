extends GdUnitTestSuite
## Rouille de la Fonderie (rendu AAA du 2026-12-06, écart 4) : brune patinée, jamais rouge. Le rouge est réservé au
## corps à corps (bible d'art § 4) ; l'ancien brun-rouge virait au rouge danger sur les treillis et les socles.

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func test_rust_is_a_muted_brown_not_a_danger_red() -> void:
	var decor: Node3D = auto_free(FonderieDecor.new())
	decor.call("_make_materials")
	var c: Color = (decor.get("rust") as StandardMaterial3D).albedo_color
	assert_float(c.s).is_less(0.4)   # désaturée (grande surface du décor)
	assert_float(c.r - c.g).is_less(0.04)   # brun, pas rouge
	assert_bool(c.r >= c.b).is_true()   # reste chaude
