extends GdUnitTestSuite
## Audit point 48 : les effets d'impact partagent un seul matériau par type (variations par instance via
## `instance uniform` ou transparence d'instance) au lieu d'en créer un à chaque coup.

const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const Fx := preload("res://src/core/fx.gd")

const HITS := 100
const SHOCKS := 20
const RINGS := 20


func _parent() -> Node3D:
	var root: Node3D = auto_free(Node3D.new())
	add_child(root)
	return root


## Nombre de ressources matériau distinctes portées par les enfants MeshInstance3D retenus par `keep`.
func _distinct_materials(root: Node, keep: Callable) -> int:
	var ids := {}
	for c: Node in root.get_children():
		if c is MeshInstance3D and keep.call(c):
			ids[(c as MeshInstance3D).material_override.get_instance_id()] = true
	return ids.size()


func test_hundred_hit_impacts_of_one_kind_share_one_material() -> void:
	# Arrange
	var root := _parent()
	# Act : 100 panneaux du même type, couleurs et tailles différentes
	for i in HITS:
		HitImpact._layer(root, Vector3(i, 0, 0), 0, Color(1, 0.5, 0.2), 1.0 + i * 0.01, 0.3, 0.0, 2.0)
	# Assert
	assert_int(_distinct_materials(root, func(_n: Node) -> bool: return true)).is_equal(1)


func test_shockwaves_share_one_material() -> void:
	var root := _parent()
	for i in SHOCKS:
		FxShock.spawn(root, Vector3(i, 0, 0), 2.0, 0.4, 0.5 + i * 0.1)
	assert_int(root.get_child_count()).is_equal(SHOCKS)
	assert_int(_distinct_materials(root, func(_n: Node) -> bool: return true)).is_equal(1)


func test_rings_of_one_color_share_one_material() -> void:
	var root := _parent()
	for i in RINGS:
		Fx.ring(root, Vector3(i, 0, 0), 2.0, Color(0.3, 0.9, 1.0, 0.8), 1.0)
	var is_ring := func(n: Node) -> bool: return n.has_meta(&"fx_ring")
	assert_int(_distinct_materials(root, is_ring)).is_equal(1)
