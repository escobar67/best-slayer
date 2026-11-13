extends GdUnitTestSuite
## Couvre : GDD Héros & compétences CA-04 — marques de Rouille : plafond 3, expiration après 4 s sans coup,
## rafraîchies à chaque coup. Story heros-et-competences-003.

const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func _marks() -> Label3D:
	var m: Label3D = auto_free(RustMarks.new())
	m.set("duration", float(Roster.data("fantassin")["passive"]["mark_duration"]))
	add_child(m)
	return m


func test_fourth_hit_does_not_exceed_three_marks() -> void:
	var m := _marks()
	var cap := int(Roster.data("fantassin")["passive"]["max_marks"])
	for i in 4:
		m.add_mark(cap)
	assert_int(m.count).is_equal(3)


func test_one_mark_expires_after_four_seconds_without_hit() -> void:
	var m := _marks()
	m.add_mark(3)
	m._physics_process(3.9)
	assert_int(m.count).is_equal(1)
	m._physics_process(0.2)
	assert_int(m.count).is_equal(0)
	assert_bool(m.visible).is_false()


func test_new_hit_refreshes_duration() -> void:
	var m := _marks()
	m.add_mark(3)
	m._physics_process(3.0)
	m.add_mark(3)
	m._physics_process(3.0)
	assert_int(m.count).is_equal(2)


func test_take_all_returns_marks_and_clears() -> void:
	var m := _marks()
	m.add_mark(3)
	m.add_mark(3)
	assert_int(m.take_all()).is_equal(2)
	assert_int(m.count).is_equal(0)
