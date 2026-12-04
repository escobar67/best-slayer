extends GdUnitTestSuite
## Audit du 2026-12-04, point 70 : chez l'invité réseau, le MatchServer (miroir) ne juge plus la partie à chaque tick.
## Son horloge avance pour l'affichage (recalée par l'état de l'hôte), mais la série répliquée n'est plus remise à 0
## par sa propre logique (`_tick_streak`, sans dernier kill local) ni `streak_changed` émis à chaque tick.
## Témoin : chez l'hôte, la même série expire bien (la logique tourne toujours là où elle a autorité).

const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const Rng := preload("res://src/core/rng.gd")

## Série reçue de l'hôte (comme `ReplicaWorld.apply_status`) : valeur de test, seule compte qu'elle soit > 0.
const HOST_STREAK := 12
const TICKS := 5

var server: Node
var emitted: Array = []


func before_test() -> void:
	emitted = []
	server = MatchServerScript.new()
	server.set("team_mode", "coop")
	add_child(server)
	server.streak_changed.connect(func(s: int, _b: float) -> void: emitted.append(s))


func after_test() -> void:
	Rng.authority_override = -1
	if is_instance_valid(server):
		server.free()


func _run_ticks() -> void:
	for i in TICKS:
		server.call("_physics_process", 1.0 / 60.0)


func test_guest_keeps_the_host_streak_and_only_advances_its_display_clock() -> void:
	# Arrange : poste invité, série posée par l'état de l'hôte
	Rng.authority_override = 0
	server.set("remote", RefCounted.new())
	server.set("streak", HOST_STREAK)
	var tick0 := int(server.get("tick"))
	# Act
	_run_ticks()
	# Assert
	assert_int(int(server.get("streak"))).is_equal(HOST_STREAK)
	assert_array(emitted).is_empty()
	assert_int(int(server.get("tick"))).is_equal(tick0 + TICKS)


func test_host_still_expires_a_stale_streak() -> void:
	# Arrange : hôte, série sans kill récent
	Rng.authority_override = 1
	server.set("streak", HOST_STREAK)
	# Act
	_run_ticks()
	# Assert
	assert_int(int(server.get("streak"))).is_equal(0)
	assert_array(emitted).contains([0])
