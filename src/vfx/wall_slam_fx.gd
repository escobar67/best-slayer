extends RefCounted
## Présentation de la projection contre le décor (idée retenue du 2026-12-02 « projeter un ennemi contre un mur ou un
## obstacle l'étourdit », réglages `feedback.json > wall_slam`). Effets locaux seulement (ADR-0005) : le choc est joué
## par le serveur qui le décide, le repère « sonné » suit la phase STUNNED, décidée ou reçue de l'hôte.
## Aucun anneau ni éclair au sol (réservés aux télégraphes des ennemis, leçons du 2026-11-22) ; teintes neutres de
## pierre et d'ivoire pour ne jamais effacer la couleur de lecture de l'ennemi.
##
## Exemple : `WallSlamFx.impact(get_parent(), contact, normale, 8.0, GameData.get_domain("feedback")["wall_slam"])`

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

static var _mark_mat: StandardMaterial3D
static var _mark_mesh: QuadMesh
static var _star_mesh: ArrayMesh


## Choc au point de contact `at` (normale `normal` du mur, vitesse d'impact `speed` m/s) : éclats de pierre projetés
## hors du mur et bouffée de poussière, d'autant plus fournis que l'impact est fort (`speed_full` = plein effet).
static func impact(parent: Node, at: Vector3, normal: Vector3, speed: float, cfg: Dictionary, top_y := NAN) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k := clampf(speed / maxf(float(cfg.get("speed_full", 10.0)), 0.1), 0.4, 1.0)
	var out := Vector3(normal.x, 0.0, normal.z)
	out = out.normalized() if out.length_squared() > 0.0001 else Vector3.FORWARD
	var pos := Vector3(at.x, maxf(at.y, float(cfg.get("min_height_m", 0.8))), at.z)
	# Gerbe au-dessus de l'arête de l'obstacle : visible par-dessus les silhouettes qui cachent la face du bloc
	var edge := pos
	if not is_nan(top_y):
		edge = Vector3(at.x, top_y + 0.1, at.z) - out * 0.15
	var stone := Color(str(cfg.get("debris_color", "#9A968E")))
	var dust := Color(str(cfg.get("dust_color", "#8A847A")))
	FxBursts.emit(parent, FxBursts.DEBRIS, edge, (Vector3.UP + out * 0.5).normalized(), stone,
			roundi(float(cfg.get("debris", 12)) * k), float(cfg.get("debris_speed", 0.7)), float(cfg.get("debris_size", 1.0)),
			float(cfg.get("debris_life", 0.8)))
	FxBursts.emit(parent, FxBursts.SMOKE, edge, (Vector3.UP + out * 0.4).normalized(), dust,
			roundi(float(cfg.get("dust", 6)) * k), 1.0, float(cfg.get("dust_size", 0.8)), float(cfg.get("dust_life", 0.8)))
	FxBursts.emit(parent, FxBursts.SPARKS, pos, out, Color(str(cfg.get("spark_color", "#FFF4DE"))),
			roundi(float(cfg.get("sparks", 8)) * k), 0.7)
	_wall_flash(parent, pos + out * 0.05, out, k, cfg)


## Éclat bref plaqué sur la face du mur au point de choc (jamais au sol : pas d'anneau), qui grandit et s'éteint en
## `flash_s` s. Alpha plafonné (`flash_alpha`) : il ne blanchit pas l'ennemi qui le masque en partie.
static func _wall_flash(parent: Node, pos: Vector3, out: Vector3, k: float, cfg: Dictionary) -> void:
	var size := float(cfg.get("flash_size_m", 1.1)) * lerpf(0.7, 1.0, k)
	var life := maxf(float(cfg.get("flash_s", 0.14)), 0.02)
	var color := Color(str(cfg.get("flash_color", "#FFF1D6")))
	color.a = float(cfg.get("flash_alpha", 0.6))
	var quad := MeshInstance3D.new()
	quad.mesh = _quad()
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.albedo_texture = FxBursts.TEX_FLARE
	m.albedo_color = color
	quad.material_override = m
	quad.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	quad.add_to_group(&"fx")
	parent.add_child(quad)
	# Le quad regarde hors du mur (son +Z suit la normale)
	quad.global_transform = Transform3D(Basis.looking_at(-out, Vector3.UP), pos)
	quad.scale = Vector3.ONE * size * 0.5
	var tw := quad.create_tween().set_parallel()
	tw.tween_property(quad, "scale", Vector3.ONE * size, life).set_ease(Tween.EASE_OUT)
	tw.tween_property(m, "albedo_color:a", 0.0, life).set_ease(Tween.EASE_IN)
	tw.chain().tween_callback(quad.queue_free)


## Repère « sonné » posé sur `enemy` à `height` m : quelques étoiles ivoire qui tournent autour de sa tête, sur un
## cercle penché de `mark_tilt_deg`, tant qu'il est étourdi. L'appelant le libère à la fin de l'étourdissement. Renvoie le nœud créé.
static func stun_mark(enemy: Node3D, height: float, cfg: Dictionary) -> Node3D:
	var root := Node3D.new()
	root.name = "StunMark"
	root.position = Vector3(0.0, height, 0.0)
	var count := maxi(int(cfg.get("mark_stars", 3)), 1)
	var radius := float(cfg.get("mark_radius_m", 0.42))
	var size := float(cfg.get("mark_size_m", 0.3))
	var color := Color(str(cfg.get("mark_color", "#FFFBE6")))
	for i in count:
		var star := MeshInstance3D.new()
		star.mesh = _star()
		star.material_override = _material(color)
		star.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var a := TAU * float(i) / float(count)
		star.position = Vector3(cos(a) * radius, 0.08 * sin(a * 2.0), sin(a) * radius)
		star.scale = Vector3.ONE * size
		root.add_child(star)
	root.rotation.x = deg_to_rad(float(cfg.get("mark_tilt_deg", 15.0)))
	var spin := Node3D.new()
	for star in root.get_children():
		root.remove_child(star)
		spin.add_child(star)
	root.add_child(spin)
	enemy.add_child(root)
	var turn := maxf(float(cfg.get("mark_turn_s", 0.8)), 0.1)
	var tw := spin.create_tween().set_loops()
	tw.tween_property(spin, "rotation:y", TAU, turn).from(0.0)
	return root


## Étoile pleine à 5 branches (rayon 0,5, rayon intérieur `inner` × 0,5), à plat face à +Z : lisible comme une étoile
## même à 30 px de haut, ce que les rayons fins d'une texture d'éclat ne sont pas.
static func _star(inner := 0.5) -> ArrayMesh:
	if _star_mesh != null:
		return _star_mesh
	var verts := PackedVector3Array()
	for i in 10:
		var r := 0.5 if i % 2 == 0 else 0.5 * inner
		var a := PI * 0.5 + TAU * float(i) / 10.0
		verts.append(Vector3(cos(a) * r, sin(a) * r, 0.0))
	var tris := PackedVector3Array()
	for i in 10:
		tris.append(Vector3.ZERO)
		tris.append(verts[(i + 1) % 10])
		tris.append(verts[i])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = tris
	_star_mesh = ArrayMesh.new()
	_star_mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return _star_mesh


static func _quad() -> QuadMesh:
	if _mark_mesh == null:
		_mark_mesh = QuadMesh.new()
	return _mark_mesh


static func _material(color: Color) -> StandardMaterial3D:
	if _mark_mat == null or _mark_mat.albedo_color != color:
		# Mélange normal, sans additif : en rendu de compatibilité l'additif tourne au blanc pur et se confond avec
		# les losanges blancs de la barre de posture (relecture DA du 2026-12-02)
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		m.billboard_keep_scale = true   # sinon le panneau ignore l'échelle du nœud (étoiles de 1 m)
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.albedo_color = color
		_mark_mat = m
	return _mark_mat
