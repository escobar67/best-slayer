extends GdUnitTestSuite
## Marques de Rouille d'un invité Fantassin (`src/net/mark_mirror.gd`, plan multijoueur 2026-11-22) : l'hôte relève
## les marques d'UN emplacement, n'envoie que les changements (une marque tombée part à 0) ; l'invité refuse un paquet
## mal formé.

const MarkMirror := preload("res://src/net/mark_mirror.gd")
const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")


## Ennemi minimal : `is_dead` comme un vrai ennemi.
class Foe extends Node3D:
	var is_dead := false


func _enemy(marks_by_slot: Dictionary) -> Node3D:
	var e: Node3D = auto_free(Foe.new())
	for slot: int in marks_by_slot:
		var label: Label3D = RustMarks.attach(e, RustMarks.node_name_for(slot), slot, false, 4.0)
		for i in int(marks_by_slot[slot]):
			label.call("add_mark", 3, 3)
	return e


func test_collect_keeps_only_the_marks_of_the_given_slot() -> void:
	# Arrange : un ennemi marqué par J1 (2) et J2 (1), un autre par J1 seul, un troisième sans id réseau
	var a := _enemy({1: 2, 2: 1})
	var b := _enemy({1: 3})
	var c := _enemy({2: 2})
	var ids := {a: 11, b: 12, c: 0}
	# Act
	var got := MarkMirror.collect([a, b, c], MarkMirror.path_for(2), func(n: Node) -> int: return int(ids[n]))
	# Assert
	assert_dict(got).is_equal({11: Vector3i(1, 3, 3)})


func test_collect_skips_dead_enemies_and_empty_labels() -> void:
	# Arrange : un ennemi marqué mais mort (animation de mort en cours), un autre sans marque posée
	var dead := _enemy({2: 2})
	dead.set("is_dead", true)
	var empty := _enemy({2: 0})
	var ids := {dead: 5, empty: 6}
	# Act
	var got := MarkMirror.collect([dead, empty], MarkMirror.path_for(2), func(n: Node) -> int: return int(ids[n]))
	# Assert
	assert_dict(got).is_empty()


func test_diff_sends_new_and_changed_marks_and_zero_for_dropped_ones() -> void:
	# Arrange
	var before := {1: Vector3i(1, 3, 3), 2: Vector3i(2, 3, 3), 3: Vector3i(3, 3, 3)}
	var after := {1: Vector3i(1, 3, 3), 2: Vector3i(3, 3, 3), 4: Vector3i(1, 4, 3)}
	# Act
	var packet := MarkMirror.diff(before, after)
	# Assert : 1 inchangée (absente), 2 changée, 4 nouvelle, 3 tombée à 0
	assert_array(Array(MarkMirror.decode(packet))).contains_exactly_in_any_order(
		[[2, 3, 3, 3], [4, 1, 4, 3], [3, 0, 0, 0]])


func test_diff_of_identical_states_is_empty() -> void:
	assert_int(MarkMirror.diff({7: Vector3i(2, 3, 3)}, {7: Vector3i(2, 3, 3)}).size()).is_equal(0)


func test_decode_refuses_malformed_packets() -> void:
	# Taille non multiple de 4, id nul, compte négatif, plafond démesuré, paquet trop long
	assert_array(MarkMirror.decode(PackedInt32Array([1, 2, 3]))).is_empty()
	assert_array(MarkMirror.decode(PackedInt32Array([0, 1, 3, 3]))).is_empty()
	assert_array(MarkMirror.decode(PackedInt32Array([5, -1, 3, 3]))).is_empty()
	assert_array(MarkMirror.decode(PackedInt32Array([5, 1, 999, 3]))).is_empty()
	var huge := PackedInt32Array()
	for i in MarkMirror.MAX_ENTRIES + 1:
		huge.append_array([i + 1, 1, 3, 3])
	assert_array(MarkMirror.decode(huge)).is_empty()


func test_mirror_shows_the_host_count_and_never_expires_locally() -> void:
	# Arrange : marques recopiées chez l'invité
	var e := _enemy({})
	var label: Label3D = RustMarks.attach(e, "RustMarks", 2, true, 4.0)
	add_child(e)
	# Act : état de l'hôte, puis bien plus que la durée des marques sans nouveau message
	label.call("mirror", 2, 3, 3)
	for i in 10:
		label.call("_physics_process", 1.0)
	# Assert : toujours 2 marques affichées ; l'hôte seul les fait tomber
	assert_int(int(label.get("count"))).is_equal(2)
	assert_bool(label.visible).is_true()
	assert_str(label.text).is_equal("◆◆◇")
	label.call("mirror", 0, 3, 3)
	assert_bool(label.visible).is_false()
