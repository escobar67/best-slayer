extends GdUnitTestSuite
## Arène du Débordement, lot 4 (2026-12-16) : la caméra de jeu n'entre jamais dans un mur, même en pleine secousse ;
## le Brouillard pose des bancs de brume chez le joueur maudit puis les retire ; les plaques d'équipe suivent l'équipe
## du joueur de ce poste (écusson chez lui, losange en face).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Positions du héros (x, z) contre le décor : muret extérieur, deux angles (l'épaule n'est pas symétrique : l'angle
## sud-ouest laissait passer l'objectif derrière le muret, 2026-12-17), mur central, parapet de la fosse, Fanal.
## Cour de 80 m depuis le 2026-12-18 (muret à 40 m, Fanal à 32 m).
const CAMERA_SPOTS := [Vector2(-13.0, 39.4), Vector2(-39.4, -7.0), Vector2(-39.3, 39.3), Vector2(-39.3, -39.3), Vector2(-0.9, 32.0),
	Vector2(-12.0, 3.5), Vector2(-27.6, 0.0), Vector2(-34.5, 4.6)]
const CAMERA_YAWS := 8
## Tangages essayés (°) : vue de départ, plongée moyenne, forte plongée (la caméra monte et recule).
const CAMERA_PITCHES := [-10.0, -25.0, -45.0]
## Secousse d'écran la plus forte (feedback.json > shake_max_offset), dans les quatre sens.
const SHAKE := 0.35
## Rayon (m) de la sphère qui couvre les coins du plan proche de l'objectif.
const LENS_RADIUS := 0.1

var arena: Node
var fixture: RefCounted
var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	HitQuery.pvp_active = false
	PvpHeroCombat.duels_open = true


func _start() -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", 100.0)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	var director: Node = arena.get_node("DebordementDirector")
	director.set("auto_send_teams", [] as Array[String])
	return director


func test_game_camera_never_enters_a_wall_even_under_full_shake() -> void:
	await _start()
	var p := arena.get_node("Player") as CharacterBody3D
	var pivot := p.get_node("CameraPivot") as Node3D
	var cam := p.get_node("CameraPivot/SpringArm3D/Camera3D") as Camera3D
	var rig: Node = p.get("_cam_rig")
	rig.set("shoulder_k", 1.0e6)   # l'épaule atteint sa place en un pas : on juge la pose tenue, pas la transition
	var half := float(arena.get_node("DebordementLayout").get_meta("half"))
	var lens := SphereShape3D.new()
	lens.radius = LENS_RADIUS
	var inside: Array[String] = []
	for spot: Vector2 in CAMERA_SPOTS:
		for i in CAMERA_YAWS * CAMERA_PITCHES.size():
			for f in 4:
				p.global_position = Vector3(spot.x, 0.1, spot.y)
				p.velocity = Vector3.ZERO
				pivot.global_rotation.y = TAU * float(i % CAMERA_YAWS) / float(CAMERA_YAWS)
				(p.get_node("CameraPivot/SpringArm3D") as Node3D).rotation.x = deg_to_rad(CAMERA_PITCHES[i / CAMERA_YAWS])
				await get_tree().physics_frame
			await get_tree().process_frame
			for raw: Vector2 in [Vector2(SHAKE, 0.0), Vector2(-SHAKE, 0.0), Vector2(0.0, SHAKE), Vector2(0.0, -SHAKE)]:
				var off: Vector2 = rig.call("clear_offset", raw) if rig.has_method("clear_offset") else raw
				var eye := cam.global_position + cam.global_basis.x * off.x + cam.global_basis.y * off.y
				var q := PhysicsShapeQueryParameters3D.new()
				q.shape = lens
				q.transform = Transform3D(Basis.IDENTITY, eye)
				q.collision_mask = 1
				q.exclude = [p.get_rid()]
				var hits := p.get_world_3d().direct_space_state.intersect_shape(q, 1)
				if not hits.is_empty() or absf(eye.x) > half or absf(eye.z) > half:
					inside.append("héros %s, lacet %d/%d, tangage %d°, secousse %s → objectif %s" % [spot, i % CAMERA_YAWS, CAMERA_YAWS, int(CAMERA_PITCHES[i / CAMERA_YAWS]), raw, eye])
	assert_array(inside).is_empty()


## Régression (2026-12-18, cour passée de 60 à 80 m) : les murs de collision de l'arène héritée (à 30,5 m) restaient
## actifs et coupaient chaque moitié d'une ligne invisible. Un rayon à hauteur de buste traverse la moitié rouge du
## muret extérieur jusqu'au mur central sans rien toucher, sur une ligne libre de mobilier (z = 21 : entre les poutrelles et les Brèches, hors de la fosse).
func test_court_has_no_invisible_wall_between_the_muret_and_the_centre() -> void:
	# Arrange
	await _start()
	var half := float(arena.get_node("DebordementLayout").get_meta("half"))
	var space := (arena.get_node("Player") as Node3D).get_world_3d().direct_space_state
	# Act
	var q := PhysicsRayQueryParameters3D.create(Vector3(-half + 0.5, 1.0, 21.0), Vector3(-1.0, 1.0, 21.0), 1)
	var hit := space.intersect_ray(q)
	# Assert
	assert_bool(hit.is_empty()).override_failure_message("obstacle invisible à %s (%s)" % [hit.get("position"),
		hit.get("collider")]).is_true()
	assert_float(half).is_greater(30.0)


func test_fog_curse_rolls_mist_around_the_cursed_local_player_then_clears() -> void:
	var director: Node = await _start()
	assert_array(get_tree().get_nodes_in_group("pvp_fog_fx")).is_empty()
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 200.0
	var r: Dictionary = director.call("request_send", "bleu", "curse_fog")
	assert_bool(bool(r["ok"])).is_true()
	for i in 3:
		await get_tree().physics_frame
	var fogs := get_tree().get_nodes_in_group("pvp_fog_fx")
	assert_int(fogs.size()).is_equal(1)
	assert_object(fogs[0].get("target")).is_same(arena.get_node("Player"))
	((director.get("curses") as Dictionary)["rouge"]["curse_fog"] as Dictionary)["until"] = float(director.call("clock")) - 1.0
	for i in 4:
		await get_tree().physics_frame
	assert_array(get_tree().get_nodes_in_group("pvp_fog_fx")).is_empty()
	assert_array(catcher.errors).is_empty()


func test_team_plates_follow_the_local_player_team() -> void:
	var director: Node = await _start()
	var layout := arena.get_node("DebordementLayout")
	var mine := str(director.call("local_team_now"))
	assert_str(str(layout.get("view_team"))).is_equal(mine)
	for e: Node3D in layout.call("emblems_of", mine):
		assert_bool(bool(e.get_meta("ally"))).is_true()
	assert_array(catcher.errors).is_empty()
