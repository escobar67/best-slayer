extends GdUnitTestSuite
## Impact au sol des héros sans anneau ni fissures (2026-11-25, retour de Juan David : « cette espèce de cercle avec
## des fissures, c'est pas beau »). `Fx.ground_hit` remplace `Fx.ring` / `Fx.impact` côté héros ; `Fx.ring` reste le
## langage des télégraphes et des explosions ennemies. GDD feedback-et-juice, R-F6.

const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
## Fichiers des héros : seuls les anneaux longs listés (télégraphes, préparation d'ultime) y restent permis.
const HERO_FILES := ["res://src/gameplay/player/player.gd", "res://src/gameplay/player/hero_moves.gd",
	"res://src/gameplay/player/roster_kit.gd", "res://src/gameplay/player/severe_crescents.gd",
	"res://src/gameplay/player/hero_entrance.gd", "res://src/gameplay/player/hero_ultimate.gd",
	"res://src/gameplay/player/hero_emprise.gd", "res://src/gameplay/player/hero_skill.gd",
	"res://src/gameplay/player/hero_hurt.gd", "res://src/gameplay/player/hero_items.gd",
	"res://src/gameplay/player/hero_attack.gd", "res://src/gameplay/player/hero_plunge.gd",
	"res://src/gameplay/player/hero_rush.gd", "res://src/gameplay/player/hero_setup.gd", "res://src/gameplay/player/hero_progress.gd",
	"res://src/gameplay/player/hero_life.gd", "res://src/gameplay/player/hero_tick.gd"]
const ALLOWED_RINGS := 3


func _meshes(world: Node) -> Array[Mesh]:
	var out: Array[Mesh] = []
	for n in world.find_children("*", "MeshInstance3D", true, false):
		var mi := n as MeshInstance3D
		if mi.mesh != null:
			out.append(mi.mesh)
	return out


func test_ground_hit_draws_no_ring_and_no_cracks() -> void:
	# Arrange
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	# Act
	Fx.ground_hit(world, Vector3.ZERO, 2.0, Color(0.9, 0.95, 1.0, 0.9), 0.3)
	# Assert : une lueur au sol au moins, aucun tore (anneau) ni maillage de fissures
	var meshes := _meshes(world)
	assert_int(meshes.size()).is_greater(0)
	for m in meshes:
		assert_bool(m is TorusMesh).is_false()
		assert_bool(m is ImmediateMesh).is_false()
	world.queue_free()
	await get_tree().process_frame


func test_short_ring_draws_glow_and_light_but_no_flat_ring_nor_cracks() -> void:
	# Arrange (témoin : le test précédent distingue bien les deux rendus)
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	# Act
	Fx.ring(world, Vector3.ZERO, 2.0, Color(1.0, 0.55, 0.12, 0.95), 0.3)
	# Assert
	# 2026-12-10 (Juan David : plus aucun cercle au sol ni de fissures « en racine ») : halo et flaque de lumière,
	# jamais d'anneau ni de fissures dessinées
	var kinds := _meshes(world).map(func(m: Mesh) -> String: return m.get_class())
	assert_array(kinds).not_contains(["TorusMesh", "ImmediateMesh"])
	assert_array(kinds).contains(["QuadMesh"])
	assert_int(world.find_children("*", "OmniLight3D", true, false).size()).is_greater(0)
	world.queue_free()
	await get_tree().process_frame


func test_ground_hit_settings_come_from_feedback_data() -> void:
	var c: Dictionary = GameData.get_domain("feedback").get("ground_hit", {})
	assert_bool(c.is_empty()).is_false()
	assert_float(float(c["min_s"])).is_less(float(c["max_s"]))
	assert_float(float(c["shock_dust"])).is_less(0.18)


func test_hero_code_uses_no_impact_cracks_and_only_long_rings() -> void:
	# Arrange / Act : relevé des appels dans le code des héros
	var rings := 0
	for path: String in HERO_FILES:
		var src := FileAccess.get_file_as_string(path)
		# Assert : plus aucun éclat à fissures côté héros
		assert_int(src.count("Fx.impact(")).is_equal(0)
		rings += src.count("Fx.ring(")
	assert_int(rings).is_equal(ALLOWED_RINGS)
