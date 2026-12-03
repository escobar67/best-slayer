extends GdUnitTestSuite
## Viseur fixe, morceau 2 (2026-12-03 ; décision de Juan David du 2026-12-02 : « tout part vers le viseur ») :
## compétences, ultimes et charges partent vers la visée de la trame (`player.gd > aim_forward`), pas vers le pivot
## de la caméra ; le Sceau de Sévère se pose sous le viseur ; la lame du Fantassin monte quand on vise en hauteur.
## Chaque test place la visée à 90° à gauche du pivot : un coup qui suivrait encore le pivot partirait droit devant.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

const LEFT := PI / 2.0   # lacet 90° : vers −X (convention du jeu, lacet 0 = −Z)

var _root: Node3D
var _previous_hero: String


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _hero(id: String) -> CharacterBody3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.hub_mode = false
	hero.pivot.rotation.y = 0.0
	# Physique coupée : le héros peut flotter au-dessus du sol du hub ; on le pose dessus (le Sceau mesure le vrai sol)
	var from := hero.global_position + Vector3.UP * 2.0
	var ray := PhysicsRayQueryParameters3D.create(from, from + Vector3.DOWN * 20.0, 1, [hero.get_rid()])
	var hit := hero.get_world_3d().direct_space_state.intersect_ray(ray)
	if not hit.is_empty():
		hero.global_position.y = (hit["position"] as Vector3).y
	await get_tree().physics_frame
	return hero


func _skill_range(hero: Node) -> float:
	return float(hero.hero["skill"].get("range", 4.7))


func test_severe_seal_lands_under_the_crosshair() -> void:
	# Arrange : viseur à gauche, baissé vers le sol à 3 m (poitrine à `aim.origin_height`)
	var hero := await _hero("severe")
	var height := float(GameData.get_domain("hero_controller")["aim"]["origin_height"])
	hero.aim_yaw = LEFT
	hero.aim_pitch = -atan2(height, 3.0)
	# Act
	hero._use_skill()
	# Assert : le sceau est à 3 m à gauche du héros, pas devant lui à pleine portée
	var offset: Vector3 = hero._roster_kit._zone - hero.global_position
	assert_float(Vector2(offset.x, offset.z).length()).is_equal_approx(3.0, 0.05)
	assert_float(offset.x).is_less(-2.9)
	assert_float(absf(offset.z)).is_less(0.05)


func test_severe_seal_keeps_its_range_when_aiming_level() -> void:
	var hero := await _hero("severe")
	hero.aim_yaw = LEFT
	hero.aim_pitch = 0.0
	hero._use_skill()
	var offset: Vector3 = hero._roster_kit._zone - hero.global_position
	assert_float(-offset.x).is_equal_approx(_skill_range(hero), 0.05)


func test_fantassin_blade_flies_toward_the_aim_and_rises_when_aiming_up() -> void:
	var hero := await _hero("fantassin")
	hero.aim_yaw = LEFT
	hero.aim_pitch = 0.4
	hero._use_skill()
	var dir: Vector3 = hero._boomerangs[0].direction
	assert_vector(dir).is_equal_approx(AimRules.vector(LEFT, 0.4), Vector3(0.0001, 0.0001, 0.0001))
	assert_float(dir.y).is_greater(0.3)


func test_fantassin_blade_stays_level_when_aiming_down() -> void:
	# Viseur baissé : la lame vole à plat à hauteur de poitrine (elle touche déjà les ennemis au sol)
	var hero := await _hero("fantassin")
	hero.aim_yaw = LEFT
	hero.aim_pitch = -0.5
	hero._use_skill()
	var dir: Vector3 = hero._boomerangs[0].direction
	assert_vector(dir).is_equal_approx(Vector3.LEFT, Vector3(0.0001, 0.0001, 0.0001))


func test_demain_rewind_dash_goes_toward_the_aim() -> void:
	var hero := await _hero("demain_9")
	var at := hero.global_position
	hero.aim_yaw = LEFT
	hero._use_skill()
	var moved := hero.global_position - at
	assert_float(moved.x).is_less(-1.0)
	assert_float(absf(moved.z)).is_less(absf(moved.x) * 0.2)


func test_severe_ultimate_cone_opens_toward_the_aim() -> void:
	var hero := await _hero("severe")
	hero.aim_yaw = LEFT
	hero._release_ultimate()
	assert_vector(hero._roster_kit.crescents._cone_direction).is_equal_approx(Vector3.LEFT,
		Vector3(0.0001, 0.0001, 0.0001))



# --- Aide à la visée à la manette ---

func _enemy_near_crosshair(hero: Node, side_deg: float, dist: float) -> Node3D:
	var cam: Camera3D = hero.camera
	var dir := (-cam.global_basis.z).rotated(Vector3.UP, deg_to_rad(side_deg))
	var target := cam.global_position + dir * (dist + cam.global_position.distance_to(hero.global_position))
	var enemy := Node3D.new()
	enemy.add_to_group("enemy")
	_root.add_child(enemy)
	var height := float(GameData.get_domain("hero_controller")["aim"]["assist"]["target_height"])
	enemy.global_position = target - Vector3.UP * height
	return enemy


func test_gamepad_assist_slows_and_pulls_toward_an_enemy_near_the_crosshair() -> void:
	var hero := await _hero("fantassin")
	_enemy_near_crosshair(hero, 2.0, 8.0)   # 2° à gauche du centre de l'écran
	var assist: Dictionary = hero.gamepad_aim_assist(1.0, 1.0 / 60.0)
	assert_float(float(assist.get("slow", 1.0))).is_less(1.0)
	assert_float((assist.get("pull", Vector2.ZERO) as Vector2).x).is_greater(0.0)


func test_gamepad_assist_does_nothing_away_from_enemies_or_when_turned_off() -> void:
	var hero := await _hero("fantassin")
	_enemy_near_crosshair(hero, 25.0, 8.0)   # loin du centre de l'écran
	assert_bool(hero.gamepad_aim_assist(1.0, 1.0 / 60.0).is_empty()).is_true()
	_enemy_near_crosshair(hero, 1.0, 8.0)
	var before := bool(Settings.gameplay.get("aim_assist", true))
	Settings.gameplay["aim_assist"] = false
	var off: Dictionary = hero.gamepad_aim_assist(1.0, 1.0 / 60.0)
	Settings.gameplay["aim_assist"] = before
	assert_bool(off.is_empty()).is_true()


# --- Par la trame, comme en jeu (hôte, invité, bot) ---

func test_a_frame_with_aim_sends_the_skill_toward_the_aim() -> void:
	var hero := await _hero("demain_9")
	var at := hero.global_position
	hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, InputFrame.SKILL).call("with_aim", LEFT, 0.0))
	hero._physics_process(1.0 / 60.0)
	var moved := hero.global_position - at
	assert_float(moved.x).is_less(-1.0)
	assert_float(absf(moved.z)).is_less(absf(moved.x) * 0.2)


func test_a_frame_without_aim_keeps_the_camera_pivot_like_before() -> void:
	# Bot, rejeu, test d'or : la trame n'a pas de visée, la compétence part dans l'axe du pivot (lacet de la trame)
	var hero := await _hero("demain_9")
	var at := hero.global_position
	hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, InputFrame.SKILL))
	hero._physics_process(1.0 / 60.0)
	var moved := hero.global_position - at
	assert_float(moved.z).is_less(-1.0)
	assert_float(absf(moved.x)).is_less(absf(moved.z) * 0.2)


func test_severe_seal_lands_under_the_crosshair_while_hovering() -> void:
	# Sévère en lévitation à 2 m : le sol visé à 4 m reste à 4 m (hauteur mesurée au-dessus du vrai sol)
	var hero := await _hero("severe")
	var height := float(GameData.get_domain("hero_controller")["aim"]["origin_height"])
	hero.global_position += Vector3.UP * 2.0
	hero.aim_yaw = LEFT
	hero.aim_pitch = -atan2(height + 2.0, 4.0)
	hero._use_skill()
	var offset: Vector3 = hero._roster_kit._zone - hero.global_position
	assert_float(Vector2(offset.x, offset.z).length()).is_equal_approx(4.0, 0.1)


func test_gamepad_assist_does_not_pull_through_a_wall() -> void:
	var hero := await _hero("fantassin")
	_enemy_near_crosshair(hero, 1.0, 8.0)
	var cam: Camera3D = hero.camera
	var wall := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = BoxShape3D.new()
	(shape.shape as BoxShape3D).size = Vector3(6.0, 6.0, 0.3)
	wall.add_child(shape)
	_root.add_child(wall)
	var ahead := -cam.global_basis.z
	wall.global_position = hero.global_position + Vector3(ahead.x, 0.0, ahead.z).normalized() * 3.0 + Vector3.UP
	wall.look_at(wall.global_position + Vector3(ahead.x, 0.0, ahead.z), Vector3.UP)
	await get_tree().physics_frame
	assert_bool(hero.gamepad_aim_assist(1.0, 1.0 / 60.0).is_empty()).is_true()
