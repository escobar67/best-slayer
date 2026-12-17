extends Node3D
## Malédiction « Brouillard » du Débordement (GDD multijoueur-pvp.md D5), vue du joueur maudit : des bancs de brume
## froide roulent au ras des dalles autour de lui et avalent le fond de sa moitié (la Nuit néon assombrit, la brume
## cache). Volutes de la vapeur de la Fonderie (`FonderieDecor.steam_wisp_image`), fondues au contact du décor et tout
## près de la caméra : jamais un voile plein écran, jamais une tache au sol. Présentation seulement.
## Réglages : `pvp.json > modes.debordement.curses.curse_fog.look`.
##
## Exemple :
##   var fog := FogCurseFx.new(); fog.cfg = look; arena.add_child(fog); fog.target = hero
##   fog.dissipate()   # fin de la malédiction : les bancs se défont puis le nœud se libère

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")

## Réglages (`look`).
var cfg: Dictionary = {}
## Héros suivi (les bancs restent autour de lui).
var target: Node3D
## Vrai une fois la malédiction levée (les bancs se défont).
var leaving := false

var _banks: Array[CPUParticles3D] = []
var _life := 0.0


func _ready() -> void:
	name = "FogCurseFx"
	add_to_group("pvp_fog_fx")
	var tint := Color(str(cfg.get("color", "#6F7C8C")), float(cfg.get("alpha", 0.2)))
	var half := float(cfg.get("half_m", 17.0))
	# Deux nappes : basse et dense (elle noie les pieds et le sol), haute et rare (elle cache le fond)
	for layer: Array in [[cfg.get("low", {}), 0.9, 1.0], [cfg.get("high", {}), 2.8, 0.7]]:
		var c: Dictionary = layer[0]
		var ps := CPUParticles3D.new()
		ps.amount = int(c.get("amount", 70))
		ps.lifetime = float(c.get("life_s", 8.0))
		ps.preprocess = ps.lifetime * 0.5
		ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
		ps.emission_box_extents = Vector3(half, float(c.get("thick_m", 0.7)), half)
		ps.position.y = float(c.get("height_m", layer[1]))
		ps.direction = Vector3(1.0, 0.0, 0.35).normalized()
		ps.spread = 35.0
		ps.gravity = Vector3.ZERO
		ps.initial_velocity_min = float(c.get("drift_min", 0.25))
		ps.initial_velocity_max = float(c.get("drift_max", 0.8))
		ps.angle_max = 360.0
		ps.angular_velocity_min = -6.0
		ps.angular_velocity_max = 6.0
		ps.scale_amount_min = 0.7
		ps.scale_amount_max = 1.4
		var grad := Gradient.new()
		var col := Color(tint, tint.a * float(layer[2]))
		grad.set_color(0, Color(col, 0.0))
		grad.add_point(0.25, col)
		grad.add_point(0.75, col)
		grad.set_color(grad.get_point_count() - 1, Color(col, 0.0))
		ps.color_ramp = grad
		var q := QuadMesh.new()
		var size := float(c.get("size_m", 7.0))
		q.size = Vector2(size, size * 0.6)
		q.material = _material()
		ps.mesh = q
		ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		ps.local_coords = false
		add_child(ps)
		_banks.append(ps)
		_life = maxf(_life, ps.lifetime)
	_follow()


func _material() -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.vertex_color_use_as_albedo = true
	m.vertex_color_is_srgb = true   # la couleur des réglages telle quelle (lue en linéaire, elle virait au blanc)
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.disable_fog = true
	m.proximity_fade_enabled = true
	m.proximity_fade_distance = float(cfg.get("soft_m", 1.2))
	# s'efface tout près de la caméra : la brume enveloppe sans coller à l'objectif
	m.distance_fade_mode = BaseMaterial3D.DISTANCE_FADE_PIXEL_ALPHA
	m.distance_fade_min_distance = float(cfg.get("near_clear_m", 2.0))
	m.distance_fade_max_distance = float(cfg.get("near_full_m", 6.5))
	m.albedo_texture = ImageTexture.create_from_image(FonderieDecor.steam_wisp_image(96))
	return m


func _process(_delta: float) -> void:
	_follow()


func _follow() -> void:
	if is_instance_valid(target) and target.is_inside_tree() and is_inside_tree():
		global_position = Vector3(target.global_position.x, 0.0, target.global_position.z)


## Nombre de volutes émises (pour les tests).
func wisp_count() -> int:
	var n := 0
	for b in _banks:
		n += b.amount
	return n


## Fin de la malédiction : plus aucune volute ne naît, le nœud se libère quand les dernières se sont défaites.
func dissipate() -> void:
	if leaving:
		return
	leaving = true
	remove_from_group("pvp_fog_fx")
	for b in _banks:
		b.emitting = false
	if is_inside_tree():
		get_tree().create_timer(_life).timeout.connect(queue_free)
	else:
		queue_free()
