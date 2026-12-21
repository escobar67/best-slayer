extends GdUnitTestSuite
## Étiquettes des héros des Manches de la Faille (revue AAA du 2026-12-21, point 3) : deux noms qui se touchent à
## l'écran sont écartés en hauteur, jamais écrits l'un sur l'autre.

const Hud := preload("res://src/ui/manches_hud.gd")
const GAP := 4.0


func _tag(x: float, y: float) -> Dictionary:
	return {"rect": Rect2(x, y, 120.0, 30.0)}


func test_overlapping_tags_are_stacked_without_touching() -> void:
	# Arrange : deux héros côte à côte au loin (J2 et J4 de la capture « boutique »)
	var tags: Array[Dictionary] = [_tag(700.0, 300.0), _tag(760.0, 302.0)]
	# Act
	Hud.place_tags(tags, GAP)
	# Assert
	var a: Rect2 = tags[0]["rect"]
	var b: Rect2 = tags[1]["rect"]
	assert_bool(a.intersects(b)).is_false()
	assert_float(absf(a.position.y - b.position.y)).is_greater_equal(30.0 + GAP)


func test_separate_tags_stay_where_they_are() -> void:
	var tags: Array[Dictionary] = [_tag(100.0, 300.0), _tag(900.0, 300.0)]
	Hud.place_tags(tags, GAP)
	for t: Dictionary in tags:
		assert_float((t["rect"] as Rect2).position.y).is_equal(300.0)


func test_three_tags_in_a_pile_never_overlap() -> void:
	var tags: Array[Dictionary] = [_tag(700.0, 300.0), _tag(720.0, 305.0), _tag(740.0, 310.0)]
	Hud.place_tags(tags, GAP)
	for i in tags.size():
		for j in range(i + 1, tags.size()):
			assert_bool((tags[i]["rect"] as Rect2).intersects(tags[j]["rect"] as Rect2)).is_false()


func test_a_tag_projected_to_nan_is_hidden_and_does_not_hang() -> void:
	# Arrange : héros à terre sous la caméra (projection NaN) à côté d'un nom normal ; Rect2.intersects vaut vrai
	# avec NaN, l'ancienne boucle ne finissait jamais (partie d'essai figée, 2026-12-21)
	var tags: Array[Dictionary] = [_tag(700.0, 300.0), {"rect": Rect2(NAN, NAN, 120.0, 30.0)}]
	# Act
	Hud.place_tags(tags, GAP)
	# Assert
	var hidden := tags.filter(func(t: Dictionary) -> bool: return bool(t.get("hidden", false)))
	assert_int(hidden.size()).is_equal(1)
