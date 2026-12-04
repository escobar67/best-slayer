extends GdUnitTestSuite
## Couvre : retour du test coop du 2026-12-03 (« quand tu sautes avec Demain-9, il bugge »). Saut puis attaque en l'air
## de Demain-9 = piqué, qui REBONDIT sur l'ennemi touché. Le rebond est décidé chez l'hôte ; l'invité le prédit d'après
## les répliques d'ennemis, montrées en retard. Quand les deux divergent (ici : l'hôte touche, l'invité non), l'invité
## plongeait jusqu'au sol puis était téléporté 2 m plus haut, et sa vitesse prédite le refaisait chuter à chaque accusé
## (yo-yo). Attendu : l'élan de l'hôte est rejoué et gommé comme un recul, sans téléportation ni rejeux en série.
## Même lien simulé que `prediction_link_test.gd` (100 ms de ping, 2 % de pertes, gels de l'invité).

const LinkSuite := preload("res://tests/integration/net/prediction_link_test.gd")
const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")

## Tick du saut ; l'attaque (piqué) part 10 ticks plus tard, près du sommet.
const JUMP_AT := 120
const SPAWN := Vector3(0.0, 0.05, 0.0)


## Ennemi de l'hôte seulement : touché par le piqué de l'hôte ; pour l'invité (sans autorité réelle sur les dégâts), le
## coup ne fait rien, comme une réplique montrée ailleurs que là où l'hôte la voit. Hors du groupe « enemy » : l'invité
## ne prédit donc pas de contact.
class HostOnlyEnemy extends StaticBody3D:
	var guest: Node
	var hits := 0

	func combat_profile() -> Dictionary:
		return {"team": "enemy", "armor": 0.0, "resist": {}, "invulnerable": false, "dead": false}

	func incoming_multiplier(packet: RefCounted) -> float:
		return 0.0 if packet.source == guest else 1.0

	func on_damage(_final: int, _packet: RefCounted) -> void:
		hits += 1


var world: Node3D
var link: Node
var host_hero: CharacterBody3D
var guest_hero: CharacterBody3D


func _hero(predicted: bool) -> CharacterBody3D:
	var h := PlayerScene.instantiate() as CharacterBody3D
	h.set("is_local", false)
	h.set("replica", predicted)
	h.set("hero_id", "demain_9")
	h.position = SPAWN
	world.add_child(h)
	return h


func before_test() -> void:
	Rng.authority_override = 1
	world = Node3D.new()
	add_child(world)
	var floor_body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = Vector3(80.0, 1.0, 80.0)
	cs.shape = shape
	floor_body.add_child(cs)
	floor_body.position = Vector3(0.0, -0.5, 0.0)
	world.add_child(floor_body)
	host_hero = _hero(false)
	guest_hero = _hero(true)
	link = LinkSuite.Link.new()
	link.set("host", host_hero)
	link.set("guest", guest_hero)
	link.set("rx", InputChannel.Receiver.new())
	link.set("tx", InputChannel.Sender.new())
	world.add_child(link)
	await get_tree().physics_frame
	guest_hero.call("enable_prediction", GameData.get_domain("net"))
	var tick := [0]
	guest_hero.set("frame_source", func() -> RefCounted:
		tick[0] += 1
		var b := InputFrame.JUMP if tick[0] == JUMP_AT else (InputFrame.ATTACK if tick[0] == JUMP_AT + 10 else 0)
		return InputFrame.make(tick[0], Vector2.ZERO, 0.0, b))
	guest_hero.connect("replica_frame", link.send_frame)


func after_test() -> void:
	Rng.authority_override = -1
	if is_instance_valid(world):
		world.queue_free()
	await get_tree().process_frame


func test_dive_that_bounces_on_host_only_is_joined_without_teleport_or_yoyo() -> void:
	# Arrange : un ennemi devant le piqué, que seul l'hôte touche
	var enemy := HostOnlyEnemy.new()
	enemy.guest = guest_hero
	enemy.collision_layer = 4   # HitQuery.LAYER_ENEMY
	enemy.collision_mask = 0
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3.ONE
	cs.shape = box
	enemy.add_child(cs)
	while int(link.get("tick")) < JUMP_AT + 2:
		await get_tree().physics_frame
	world.add_child(enemy)
	enemy.global_position = host_hero.global_position + Vector3(0.0, 0.3, -1.6)
	# Act : saut, piqué, rebond chez l'hôte (≈ 0,5 s), puis retombée (1,5 s)
	var c: Dictionary = (guest_hero.get("prediction") as RefCounted).get("counters")
	for i in 30:
		await get_tree().physics_frame
	var n_before := int(c["err_n"])
	var sum_before := float(c["err_sum"])
	for i in 90:
		await get_tree().physics_frame
	var recent := (float(c["err_sum"]) - sum_before) / maxf(float(int(c["err_n"]) - n_before), 1.0)
	print("PIQUÉ ", c, " écart moyen après la correction=", recent)
	# Assert : l'hôte a bien rebondi sur l'ennemi ; chez l'invité, aucune téléportation, un écart gommé, et les accusés
	# suivants ne le recorrigent pas en boucle
	assert_int(enemy.hits).is_equal(1)
	assert_int(int(c["snaps"])).is_equal(0)
	assert_float(recent).is_less(0.05)
	assert_float(guest_hero.global_position.distance_to(host_hero.global_position)).is_less(0.3)
