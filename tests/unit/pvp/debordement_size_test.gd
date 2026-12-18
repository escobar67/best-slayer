extends GdUnitTestSuite
## Taille de la cour du Débordement (2026-12-18, choix de Juan David : 80 m au lieu de 60, chaque moitié plus grande
## que La Fonderie en solo). Tout ce qui est posé dans une moitié tient dans la cour agrandie, à sa place relative.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

var arena: Dictionary
var layout: Dictionary
var deb: Dictionary
var half: float


func before_test() -> void:
	arena = GameData.get_domain("arena_debordement")
	layout = arena["layout"]
	deb = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	half = float(arena["half"])


func test_each_half_is_larger_than_the_solo_foundry() -> void:
	var solo := float(GameData.get_domain("arena_fonderie").get("half", 24.0))
	# une moitié = half × 2·half (moins le mur central) ; La Fonderie solo = (2·solo)²
	assert_float(half * 2.0 * half).is_greater((2.0 * solo) * (2.0 * solo))


func test_fanal_stands_near_the_back_with_room_to_walk_behind() -> void:
	var fx := float(layout["fanal_x"])
	var edge := half - float(layout.get("spawn_edge", 1.5))
	assert_float(fx + Rules.fanal_reach(layout) + 2.0).is_less(edge)   # un héros passe derrière lui
	assert_float(fx).is_greater(half * 0.7)                              # il reste au fond de la moitié
	assert_float(float(layout["spawn_x"])).is_less(fx - Rules.fanal_reach(layout))


func test_props_breaches_and_drops_stay_inside_the_court() -> void:
	for p: Dictionary in arena["plinths"]:
		var v: Array = p["pos"]
		assert_float(absf(float(v[0])) + float(p["radius"])).is_less(half)
		assert_float(absf(float(v[1])) + float(p["radius"])).is_less(half)
	for it: Dictionary in (arena["islands"] as Dictionary)["items"]:
		var v: Array = it["pos"]
		assert_float(maxf(absf(float(v[0])), absf(float(v[1])))).is_less(half - 3.0)
	for z: float in layout["gaps_z"]:
		assert_float(absf(z) + float(layout["gap_width"])).is_less(half)
	var gift: Dictionary = deb["gift"]
	assert_float(float(gift["drop_x"])).is_less(float(layout["fanal_x"]) - Rules.fanal_reach(layout))
	for team: String in Rules.TEAMS:
		for i in 5:
			var p := Rules.send_arrival_for("pack", team, i, layout, half, deb)
			assert_float(maxf(absf(p.x), absf(p.z))).is_less(half)
