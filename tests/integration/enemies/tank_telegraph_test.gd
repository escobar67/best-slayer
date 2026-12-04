extends GdUnitTestSuite
## Couvre : audit complet du 2026-12-04, point 25 — Tank contournable et zone de coup visible.
## 1) l'orientation se fige après `turn_lock_fraction` de la préparation (le contournement devient possible) ;
## 2) le cône au sol apparaît dès le début de la préparation, à la portée et à l'angle réels du coup.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D
var _data: Dictionary


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(25)
	_data = GameData.load_json("res://assets/data/enemies.json")["types"]["tank"]
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


## Fait apparaître un Tank à 2 m du héros et attend le début de sa préparation.
func _tank_in_windup() -> Node3D:
	var e: Node3D = arena.spawn("tank", Vector3(0, 0, -2.0))
	for i in 240:
		await arena.ticks(1)
		if int(e.get("ai_phase")) == P.WINDUP:
			break
	assert_int(int(e.get("ai_phase"))).is_equal(P.WINDUP)
	return e


func test_lock_fraction_is_data_driven_between_50_and_60_percent() -> void:
	var f := float(_data["turn_lock_fraction"])
	assert_float(f).is_between(0.5, 0.6)


func test_facing_frozen_after_lock_fraction() -> void:
	var e := await _tank_in_windup()
	var windup := float(e.get("_windup"))
	var lock_t := windup * float(_data.get("turn_lock_fraction", 0.55))
	while float(e.get("phase_time")) < lock_t + 0.02:
		await arena.ticks(1)
	var body := e.get_node("Body") as Node3D
	var yaw := body.rotation.y
	# Le héros contourne : il passe sur le flanc du Tank
	arena.hero.global_position = e.global_position + Vector3(3.0, 0, 0)
	while int(e.get("ai_phase")) == P.WINDUP:
		await arena.ticks(1)
	assert_float(body.rotation.y).is_equal_approx(yaw, 0.0001)


func test_facing_still_tracks_before_lock() -> void:
	var e := await _tank_in_windup()
	var body := e.get_node("Body") as Node3D
	var yaw := body.rotation.y
	arena.hero.global_position = e.global_position + Vector3(3.0, 0, 0)
	await arena.ticks(6)
	assert_float(absf(angle_difference(body.rotation.y, yaw))).is_greater(0.01)


func test_ground_cone_matches_real_hit_from_windup_start() -> void:
	var e := await _tank_in_windup()
	var mark: MeshInstance3D = e.call("telegraph_mark")
	assert_object(mark).is_not_null()
	assert_bool(TelegraphDecal.is_decal(mark.material_override)).is_true()
	var mat := mark.material_override as ShaderMaterial
	var scale := float(e.get("_visual_scale"))
	var reach := float(_data["slam_range"]) * scale + float(_data.get("slam_hit_margin", 0.5))
	assert_float(float(e.call("slam_reach"))).is_equal_approx(reach, 0.0001)
	assert_float(float(mat.get_shader_parameter("r_out"))).is_equal_approx(reach, 0.0001)
	assert_float(float(mat.get_shader_parameter("arc"))).is_equal_approx(
			deg_to_rad(2.0 * float(_data["slam_half_angle"])), 0.0001)


func test_ground_cone_gone_after_slam() -> void:
	var e := await _tank_in_windup()
	while int(e.get("ai_phase")) != P.RECOVER:
		await arena.ticks(1)
	await arena.ticks(1)
	assert_object(e.call("telegraph_mark")).is_null()
