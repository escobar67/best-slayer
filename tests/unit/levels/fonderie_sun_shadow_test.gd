extends GdUnitTestSuite
## « Trait de lumière » de La Fonderie (retour de Juan David, 2026-12-10) : à 16° de hauteur, le soleil du rendu peint
## jetait l'ombre des murs crénelés (≈ 13,5 m) sur presque toute la cour, avec un bord net qui la traversait en
## diagonale et coupait les arcades d'en face. Règles vérifiées sur les vraies données (`arena_fonderie.json >
## lighting_peint`) : l'ombre des murs reste dans la bordure, et son bord est adouci en toutes qualités.

const GameData := preload("res://src/core/game_data.gd")
const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")

## Part du demi-côté que l'ombre des murs peut couvrir depuis le pied du mur (au-delà : la bordure sombre du sol finit,
## `floor.edge_width` = 7 m ; on garde de la marge pour les vues de biais).
const MAX_SHADOW_SHARE := 0.5


func _painted() -> Dictionary:
	return GameData.get_domain("arena_fonderie")["lighting_peint"]


## Hauteur du soleil (degrés au-dessus de l'horizon) d'après `moon_rotation_deg` (tangage négatif = vers le bas).
func _sun_elevation_deg() -> float:
	var r: Array = _painted()["moon_rotation_deg"]
	var b := Basis.from_euler(Vector3(deg_to_rad(float(r[0])), deg_to_rad(float(r[1])), deg_to_rad(float(r[2]))))
	var light_dir := -b.z   # la lumière part vers -Z de son repère
	return rad_to_deg(asin(-light_dir.y))


func test_wall_shadow_stays_in_the_border_of_the_court() -> void:
	var half := float(GameData.get_domain("arena_fonderie")["half"])
	var wall := FonderieDecor.WALL_TOP + 1.0   # créneaux compris
	var reach := wall / tan(deg_to_rad(_sun_elevation_deg()))
	assert_float(reach).is_less_equal(half * MAX_SHADOW_SHARE)


func test_wall_shadow_edge_is_soft_in_every_quality() -> void:
	var c := _painted()
	assert_float(float(c.get("moon_shadow_blur", 0.0))).is_greater_equal(2.0)
	assert_float(float(c.get("moon_soft_deg", 0.0))).is_greater_equal(3.0)
