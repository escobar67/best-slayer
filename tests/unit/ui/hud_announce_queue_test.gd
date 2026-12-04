extends GdUnitTestSuite
## File des annonces du HUD (audit complet du 2026-12-04, point 41 : annonces au centre qui s'écrasaient entre elles).
## Bande bornée, sans chevauchement, priorité boss > vague > ramassage, file d'attente bornée.

const AnnounceQueue := preload("res://src/ui/hud_announce_queue.gd")

const CFG := {"max_visible": 3, "max_pending": 2, "gap_px": 8}
const HEIGHT := 70.0


func _four(q: RefCounted) -> void:
	q.call("push", "pickup", "Puissance brute", "+10 % de dégâts.", 1, 1.6, HEIGHT)
	q.call("push", "wave", "VAGUE 3", "", 2, 2.0, HEIGHT)
	q.call("push", "event", "Autel du Pacte", "", 2, 2.6, HEIGHT)
	q.call("push", "boss", "LE CONTREMAÎTRE", "", 3, 3.0, HEIGHT)


func _kinds(q: RefCounted, list: String) -> Array:
	return (q.get(list) as Array).map(func(e: Dictionary) -> String: return e["kind"])


func test_four_simultaneous_announces_keep_the_band_bounded_and_by_priority() -> void:
	# Arrange
	var q := AnnounceQueue.new(CFG)
	# Act
	_four(q)
	# Assert : 3 lignes, boss en haut, la vague avant l'événement (arrivée), le ramassage chassé
	assert_array(_kinds(q, "visible")).is_equal(["boss", "wave", "event"])
	assert_int(q.pending.size()).is_equal(0)


func test_rows_never_overlap() -> void:
	# Arrange
	var q := AnnounceQueue.new(CFG)
	_four(q)
	# Act
	q.layout(106.0)
	# Assert
	assert_float(float(q.visible[0]["y"])).is_equal(106.0)
	for i in range(1, q.visible.size()):
		var above: Dictionary = q.visible[i - 1]
		assert_float(float(q.visible[i]["y"])).is_greater_equal(float(above["y"]) + float(above["height"]))


func test_lower_priority_waits_then_shows_when_a_row_frees() -> void:
	# Arrange
	var q := AnnounceQueue.new(CFG)
	q.push("boss", "B", "", 3, 3.0, HEIGHT)
	q.push("wave", "V", "", 2, 1.0, HEIGHT)
	q.push("event", "E", "", 2, 3.0, HEIGHT)
	q.push("pickup", "P", "", 1, 1.6, HEIGHT)
	assert_array(_kinds(q, "pending")).is_equal(["pickup"])
	# Act : la vague s'achève
	q.tick(1.1)
	# Assert
	assert_array(_kinds(q, "visible")).is_equal(["boss", "event", "pickup"])
	assert_int(q.pending.size()).is_equal(0)


func test_pending_queue_is_bounded_and_drops_the_least_important() -> void:
	# Arrange
	var q := AnnounceQueue.new(CFG)
	for i in 3:
		q.push("boss", "B%d" % i, "", 3, 3.0, HEIGHT)
	# Act
	q.push("pickup", "P1", "", 1, 1.6, HEIGHT)
	q.push("wave", "V", "", 2, 2.0, HEIGHT)
	var dropped := q.push("pickup", "P2", "", 1, 1.6, HEIGHT)
	# Assert
	assert_array(_kinds(q, "pending")).is_equal(["wave", "pickup"])
	assert_str(str(q.pending[1]["title"])).is_equal("P1")
	assert_bool(dropped.is_empty()).is_true()


func test_persistent_announce_stays_and_timed_one_fades_out() -> void:
	# Arrange
	var q := AnnounceQueue.new(CFG)
	var keep := q.push("wave", "FIN", "", 2, -1.0, HEIGHT)
	var timed := q.push("pickup", "P", "", 1, 1.0, HEIGHT)
	# Act
	q.tick(0.8)
	# Assert
	assert_float(AnnounceQueue.alpha_of(keep, 0.4)).is_equal(1.0)
	assert_float(AnnounceQueue.alpha_of(timed, 0.4)).is_equal_approx(0.5, 0.001)
	q.tick(0.3)
	assert_array(_kinds(q, "visible")).is_equal(["wave"])
	q.clear()
	assert_int(q.visible.size()).is_equal(0)
