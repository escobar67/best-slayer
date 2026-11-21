extends GdUnitTestSuite
## Plan multijoueur E03b : le HUD, la musique et le portefeuille affichés suivent le héros LOCAL, même quand il n'est
## pas le premier héros du groupe « player » (un héros distant est arrivé avant lui).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var decoy: Node3D


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	# Arrange commun : un héros distant entre dans le groupe « player » AVANT l'arène et son héros local
	decoy = (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
	decoy.set("is_local", false)
	decoy.position = Vector3(0.0, 50.0, 0.0)
	add_child(decoy)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	if is_instance_valid(decoy):
		decoy.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func test_hud_shows_local_hero_health_when_not_first_in_group() -> void:
	# Arrange
	var local := arena.get_node("Player") as Node3D
	assert_object(get_tree().get_first_node_in_group("player")).is_same(decoy)
	var bar := arena.get_node("HUD/HealthBar") as ProgressBar
	# Act : seul le héros local est blessé
	Combat.hit(local, 30.0, local.global_position + Vector3(0.0, 0.0, 1.0), 0.0, {"team": "enemy", "type": "physique"})
	await get_tree().process_frame
	# Assert : la barre de vie montre les PV du héros local, pas ceux du héros distant (intact)
	assert_float(float(local.get("health"))).is_less(float(local.get("max_health")))
	assert_float(bar.value).is_equal_approx(float(local.get("health")), 0.01)
	assert_float(float(decoy.get("health"))).is_equal(float(decoy.get("max_health")))


func test_wallet_bar_shows_local_hero_slot() -> void:
	# Arrange : le héros local occupe l'emplacement 2 (le portefeuille 2 a 17 or de plus que le 1)
	var local := arena.get_node("Player")
	local.set("slot", 2)
	server.call("grant", 2, {"gold": 17})
	# Act
	var bar: Node = load("res://src/ui/wallet_bar.gd").new()
	bar.set("server", server)
	add_child(bar)
	await get_tree().process_frame
	# Assert
	assert_int(Feedback.local_slot()).is_equal(2)
	assert_int(int(bar.call("shown_slot"))).is_equal(2)
	var gold_2 := int((server.call("wallet", 2) as RefCounted).call("amount", "gold"))
	assert_int(gold_2).is_not_equal(int((server.call("wallet", 1) as RefCounted).call("amount", "gold")))
	assert_str((bar.call("count_label", "gold") as Label).text).is_equal(str(gold_2))
	bar.queue_free()
	local.set("slot", 1)
