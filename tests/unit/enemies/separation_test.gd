extends GdUnitTestSuite
## Couvre : GDD IA ennemie R6 / CA-13 (logique) — pilotage de séparation. Story ia-006.

const Separation := preload("res://src/gameplay/enemies/separation.gd")
const GameData := preload("res://src/core/game_data.gd")

const DT := 1.0 / 60.0
const SPEED := 4.0      # vitesse du Rouillard (m/s)
const STOP := 1.2       # il s'arrête à 1,2 m du héros


func _ai() -> Dictionary:
	return GameData.load_json("res://assets/data/enemies.json")["ai"]


func test_no_neighbor_keeps_desired_velocity() -> void:
	var v := Separation.steer(Vector3.ZERO, Vector3(3, 0, 0), PackedVector3Array(), 1.2, 10.0)
	assert_vector(v).is_equal(Vector3(3, 0, 0))


func test_chase_toward_close_neighbor_is_cancelled_and_pushed_back() -> void:
	# Voisin à 0,8 m devant : on n'avance plus vers lui, on recule
	var v := Separation.steer(Vector3.ZERO, Vector3(0, 0, -4), PackedVector3Array([Vector3(0, 0, -0.8)]), 1.2, 10.0)
	assert_float(v.z).is_greater(0.0)


func test_sideways_motion_preserved_next_to_neighbor() -> void:
	var v := Separation.steer(Vector3.ZERO, Vector3(4, 0, 0), PackedVector3Array([Vector3(0, 0, -1.3)]), 1.2, 10.0)
	assert_vector(v).is_equal(Vector3(4, 0, 0))


func test_coincident_centers_get_pushed_apart() -> void:
	var v := Separation.steer(Vector3.ZERO, Vector3.ZERO, PackedVector3Array([Vector3.ZERO]), 1.2, 10.0)
	assert_float(v.length()).is_greater(1.0)


## Simulation pure de CA-13 : 20 poursuivants sur deux anneaux (2 m et 3 m) autour d'un héros à l'origine.
func test_twenty_chasers_keep_min_distance_after_one_second() -> void:
	var cfg := _ai()
	var min_dist := float(cfg["separation_distance"])
	var gain := float(cfg["separation_gain"])
	var look := float(cfg["separation_lookahead"])
	var pts := PackedVector3Array()
	for i in 20:
		var r := 2.0 if i < 10 else 3.0
		var a := TAU * float(i % 10) / 10.0 + (0.3 if i >= 10 else 0.0)
		pts.append(Vector3(cos(a) * r, 0.0, sin(a) * r))
	for tick in 60:
		var next := PackedVector3Array()
		for i in pts.size():
			var to := -pts[i]
			to.y = 0.0
			var desired := to.normalized() * SPEED if to.length() > STOP else Vector3.ZERO
			var others := pts.duplicate()
			others.remove_at(i)
			next.append(pts[i] + Separation.steer(pts[i], desired, others, min_dist, gain, look) * DT)
		pts = next
	assert_float(Separation.min_pair_distance(pts)).is_greater_equal(min_dist - 0.1)
