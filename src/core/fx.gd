extends RefCounted
## Effets visuels réutilisables : anneaux, éclairs, chiffres de dégâts.

const Rng := preload("res://src/core/rng.gd")

## Priorités du GDD Feedback R3 : P1 télégraphes, P2 coups reçus/danger au sol, P3 coups portés/objets, P4 ambiance.
const P1 := 1
const P2 := 2
const P3 := 3
const P4 := 4


## Échelle accordée par le budget de lisibilité (autoload Feedback) ; 1 si absent (tests, outils).
static func budget_scale(priority: int, duration: float) -> float:
	var tree := Engine.get_main_loop() as SceneTree
	var fb := tree.root.get_node_or_null("Feedback") if tree != null else null
	if fb == null or not fb.has_method("register_effect"):
		return 1.0
	return float(fb.call("register_effect", priority, duration))

static func glow_material(color: Color) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = color
	return mat


## Anneau qui s'élargit au sol (explosions, écho de dash, montée de niveau…)
## `priority` (P1..P4) : soumis au budget de lisibilité ; un P1 est dessiné au-dessus des autres effets.
static func ring(parent: Node, pos: Vector3, radius: float, color: Color, duration := 0.3, priority := P3) -> void:
	var k := budget_scale(priority, duration)
	if k <= 0.0:
		return
	color.a *= k
	duration *= lerpf(0.5, 1.0, k)
	var ring_mesh := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 0.88
	torus.outer_radius = 1.0
	ring_mesh.mesh = torus
	var mat := glow_material(color)
	if priority <= P1:
		mat.render_priority = 30
		mat.no_depth_test = true
	ring_mesh.material_override = mat
	ring_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(ring_mesh)
	ring_mesh.global_position = pos + Vector3(0.0, 0.15, 0.0)
	ring_mesh.scale = Vector3(0.2, 0.3, 0.2) * radius
	var tween := ring_mesh.create_tween().set_parallel()
	tween.tween_property(ring_mesh, "scale", Vector3(radius, 0.3, radius), duration) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tween.tween_property(mat, "albedo_color:a", 0.0, duration)
	tween.chain().tween_callback(ring_mesh.queue_free)


## Rayon lumineux bref entre deux points (éclairs)
static func beam(parent: Node, from: Vector3, to: Vector3, color: Color, duration := 0.18, priority := P3) -> void:
	var length := from.distance_to(to)
	if length < 0.05:
		return
	var k := budget_scale(priority, duration)
	if k <= 0.0:
		return
	color.a *= k
	var beam_mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(0.14, 0.14, 1.0)
	beam_mesh.mesh = box
	beam_mesh.material_override = glow_material(color)
	beam_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(beam_mesh)
	beam_mesh.global_position = (from + to) * 0.5
	var dir := (to - from) / length
	var up := Vector3.UP if absf(dir.y) < 0.99 else Vector3.FORWARD
	beam_mesh.look_at(to, up)
	beam_mesh.scale = Vector3(1.0, 1.0, length)
	var tween := beam_mesh.create_tween()
	tween.tween_property(beam_mesh, "scale", Vector3(0.0, 0.0, length), duration)
	tween.tween_callback(beam_mesh.queue_free)


## Chiffre de dégâts qui saute au-dessus de la cible (jaune et plus gros en critique)
static func damage_number(parent: Node, pos: Vector3, amount: float, crit: bool) -> void:
	var label := Label3D.new()
	label.text = ("%d!" if crit else "%d") % roundi(amount)
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.pixel_size = 0.012
	label.font_size = 64 if crit else 42
	label.outline_size = 14
	label.modulate = Color(1.0, 0.85, 0.2) if crit else Color(1.0, 1.0, 1.0)
	label.outline_modulate = Color(0.0, 0.0, 0.0)
	label.render_priority = 20
	label.outline_render_priority = 19
	parent.add_child(label)
	label.global_position = pos + Vector3(Rng.cosmetic().randf_range(-0.3, 0.3), 0.0, Rng.cosmetic().randf_range(-0.3, 0.3))
	var tween := label.create_tween().set_parallel()
	tween.tween_property(label, "position:y", label.position.y + 1.0, 0.6) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "modulate:a", 0.0, 0.3).set_delay(0.3)
	tween.tween_property(label, "outline_modulate:a", 0.0, 0.3).set_delay(0.3)
	tween.chain().tween_callback(label.queue_free)
