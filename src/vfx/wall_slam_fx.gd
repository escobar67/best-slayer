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


## Choc au point de contact `at` (normale `normal` du mur, vitesse d'impact `speed` m/s) : éclats de pierre projetés
## hors du mur et bouffée de poussière, d'autant plus fournis que l'impact est fort (`speed_full` = plein effet).
static func impact(parent: Node, at: Vector3, normal: Vector3, speed: float, cfg: Dictionary) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k := clampf(speed / maxf(float(cfg.get("speed_full", 10.0)), 0.1), 0.4, 1.0)
	var out := Vector3(normal.x, 0.0, normal.z)
	out = out.normalized() if out.length_squared() > 0.0001 else Vector3.FORWARD
	var pos := Vector3(at.x, maxf(at.y, float(cfg.get("min_height_m", 0.8))), at.z)
	var stone := Color(str(cfg.get("debris_color", "#8C8E96")))
	var dust := Color(str(cfg.get("dust_color", "#A3A9B8")))
	FxBursts.emit(parent, FxBursts.DEBRIS, pos, (out + Vector3.UP * 0.6).normalized(), stone,
			roundi(float(cfg.get("debris", 12)) * k), 0.8 + 0.4 * k)
	FxBursts.emit(parent, FxBursts.SMOKE, pos + out * 0.2, (out + Vector3.UP * 0.3).normalized(), dust,
			roundi(float(cfg.get("dust", 6)) * k), 1.0, float(cfg.get("dust_size", 0.8)), float(cfg.get("dust_life", 0.8)))
	FxBursts.emit(parent, FxBursts.SPARKS, pos, out, Color(str(cfg.get("spark_color", "#FFF4DE"))),
			roundi(float(cfg.get("sparks", 8)) * k), 0.7)


## Repère « sonné » posé sur `enemy` à `height` m : quelques étoiles ivoire qui tournent au-dessus de sa tête tant
## qu'il est étourdi. L'appelant le libère à la fin de l'étourdissement. Renvoie le nœud créé.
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
		star.mesh = _quad()
		star.material_override = _material(color)
		star.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var a := TAU * float(i) / float(count)
		star.position = Vector3(cos(a) * radius, 0.08 * sin(a * 2.0), sin(a) * radius)
		star.scale = Vector3.ONE * size
		root.add_child(star)
	enemy.add_child(root)
	var turn := maxf(float(cfg.get("mark_turn_s", 0.8)), 0.1)
	var tw := root.create_tween().set_loops()
	tw.tween_property(root, "rotation:y", TAU, turn).from(0.0)
	return root


static func _quad() -> QuadMesh:
	if _mark_mesh == null:
		_mark_mesh = QuadMesh.new()
	return _mark_mesh


static func _material(color: Color) -> StandardMaterial3D:
	if _mark_mat == null or _mark_mat.albedo_color != color:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		m.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		m.no_depth_test = true
		m.albedo_texture = FxBursts.TEX_FLARE
		m.albedo_color = color
		_mark_mat = m
	return _mark_mat
