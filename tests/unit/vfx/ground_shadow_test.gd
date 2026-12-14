extends GdUnitTestSuite
## Couvre : ombre de contact au sol des héros, ennemis et boss (demande de Juan David, 2026-12-14 ;
## src/vfx/ground_shadow.gd, feedback.json > ground_shadow). Présentation seule.

const GroundShadow := preload("res://src/vfx/ground_shadow.gd")
const GameData := preload("res://src/core/game_data.gd")


func _host(radius: float) -> Node3D:
	var host: Node3D = auto_free(Node3D.new())
	var col := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = radius
	col.shape = cap
	host.add_child(col)
	return host


func test_radius_follows_collision_with_a_minimum() -> void:
	var cfg := {"radius_factor": 1.6, "min_radius": 0.4}
	assert_float(GroundShadow.radius_for(0.45, cfg)).is_equal_approx(0.72, 0.001)
	assert_float(GroundShadow.radius_for(0.1, cfg)).is_equal_approx(0.4, 0.001)


func test_attach_puts_a_decal_under_the_feet_sized_by_the_body() -> void:
	# Arrange
	var host := _host(2.5)
	var cfg := {"enabled": true, "radius_factor": 1.0, "min_radius": 0.1, "depth": 2.0, "lip": 0.1, "opacity": 0.5}
	# Act
	var d := GroundShadow.attach(host, cfg, "boss")
	# Assert : 5 m de large, sommet de la boîte 0,1 m au-dessus des pieds, 2 m sous eux
	assert_object(d).is_not_null()
	assert_float(d.size.x).is_equal_approx(5.0, 0.001)
	assert_float(d.position.y + d.size.y * 0.5).is_equal_approx(0.1, 0.001)
	assert_float(d.position.y - d.size.y * 0.5).is_equal_approx(-2.0, 0.001)
	assert_float(d.modulate.a).is_equal_approx(0.5, 0.001)


func test_attach_twice_keeps_one_shadow_and_disabled_adds_none() -> void:
	var host := _host(0.5)
	GroundShadow.attach(host, {"enabled": true}, "enemy")
	var second := GroundShadow.attach(host, {"enabled": true}, "enemy")
	var live := host.get_children().filter(func(c: Node) -> bool: return c is Decal and not c.is_queued_for_deletion())
	assert_int(live.size()).is_equal(1)
	assert_object(second).is_same(live[0])
	assert_object(GroundShadow.attach(_host(0.5), {"enabled": false}, "enemy")).is_null()


func test_texture_fades_to_nothing_at_the_edge_without_a_ring() -> void:
	# Règle « aucun cercle plat au sol » (2026-12-10) : opacité décroissante du centre au bord, nulle au bord
	var g := GroundShadow.texture(0.6).gradient
	var prev := 2.0
	for i in 21:
		var a := g.sample(i / 20.0).a
		assert_float(a).is_less_equal(prev + 0.0001)
		prev = a
	assert_float(g.sample(1.0).a).is_equal_approx(0.0, 0.001)


func test_data_enables_the_shadow_for_everyone() -> void:
	var cfg: Dictionary = GameData.get_domain("feedback").get("ground_shadow", {})
	assert_bool(bool(cfg.get("enabled", false))).is_true()
	for kind in ["hero", "enemy", "boss"]:
		assert_float(float(cfg.get("opacity", 0.0)) * float(cfg.get("opacity_" + kind, 1.0))).is_greater(0.2)


func test_shadow_slides_away_from_the_light_and_not_under_a_vertical_one() -> void:
	var off := GroundShadow.shadow_offset(Vector3(0, -1, -1).normalized(), 1.0, 0.5)
	assert_vector(off).is_equal_approx(Vector3(0, 0, -0.5), Vector3.ONE * 0.001)
	assert_vector(GroundShadow.shadow_offset(Vector3.DOWN, 1.0, 0.5)).is_equal(Vector3.ZERO)
