extends SkeletonModifier3D
## Rouages d'épaule du Grand Recycleur qui tournent sans arrêt tant qu'il est en vie (retour de Juan David du
## 2026-12-10 : « qu'ils tournent à plein régime, qu'on sente qu'il est vivant, que ça fasse des étincelles de temps
## en temps »). Après l'animation, ce modificateur fait tourner chaque scie de `bones` sur elle-même : autour de l'axe
## du disque (`axis_local`) et de son centre (`center_local`), dans le repère de son os, à `rpm` tours par minute (sens
## `spin_dir`), plus la rotation du clip joué (les Scies accélèrent encore). Depuis le 2026-12-11 (retour de Juan
## David : « ça fait tourner toute l'épaule ») les scies sont des pièces à part dans le GLB (tools/blender/
## rouages_separes.py) : seul le disque tourne, l'épaule reste fixe.
## Étincelles : de petites gerbes jaillissent du bord de la scie, de plus en plus nombreuses et vives avec la vitesse
## (`spark_min_rpm` → `spark_full_rpm` ; `spark_rate` gerbes/s, `spark_count`, `spark_speed`), plus une grosse gerbe
## de temps en temps (`spark_every_s`, intervalle tiré d'un hachage, pas de hasard de jeu).
##
## 2026-12-12 (Juan David : « accélère encore la rotation » ; « des petites étincelles sur les rouages, c'est du métal
## qui tourne, il n'y en a toujours pas ») : rotation plus rapide, FLOU DE VITESSE (`blur`, assets/shaders/
## scie_flou.gdshader : à l'écran une scie à dents rapide paraît lente, effet stroboscopique), et un JET D'ÉTINCELLES
## PERMANENT par scie (`stream`) : émetteur dédié collé au bord de la lame (jamais pris par les autres effets),
## étincelles étirées qui filent dans le sens de rotation et retombent, lueur orange qui vacille sur la lame. Les
## grosses gerbes crépitent (`crackle_event`).
##
## Présentation seulement (ADR-0005) : rien ici ne lit ni n'écrit l'état de partie. À la mort, boss_model.gd coupe le
## modificateur (`stop`) : les rouages sont alors arrachés par boss_shatter.gd.
## Réglages : `bosses.json > grand_recycleur > rouages_vivants` (section absente ou `enabled` faux = rouages figés).
##
## Exemple : `RouagesVivants.install(modele, cfg)` puis, à la mort, `noeud.stop()`.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const BLUR_SHADER := preload("res://assets/shaders/scie_flou.gdshader")
const PARTICLE_SHADER := preload("res://assets/shaders/fx_particle.gdshader")
const TEX_SHARDS := preload("res://assets/vfx/textures/fx_shards.png")

var _cfg := {}
var _bones := PackedInt32Array()
var _dirs := PackedFloat32Array()
var _axes: Array[Vector3] = []
var _centers: Array[Vector3] = []
var _clip_prev := PackedFloat32Array()
var _rpm_now := PackedFloat32Array()
var _small_acc := PackedFloat32Array()
var _angle := 0.0
var _boost := PackedFloat32Array()
var _spark_left := PackedFloat32Array()
var _spark_n := 0
var _small_n := 0
var _running := true
## Régime (0 = arrêtées, 1 = plein régime) : l'entrée du boss (boss_assemble_arrival.gd, 2026-12-12) les garde à 0 tant
## qu'il se construit, puis les fait monter en régime en gros plan. Multiplie vitesse, flou et étincelles.
var power := 1.0
## Par scie : disques de flou [avant, arrière], jet d'étincelles, lueur (créés à l'entrée dans l'arbre)
var _blur: Array = []
var _streams: Array[GPUParticles3D] = []
var _lights: Array[OmniLight3D] = []
var _flicker := 0.0


## Installe le modificateur sur le squelette de `model`. Renvoie le nœud, ou null (réglages coupés, os absents).
static func install(model: Node, cfg: Dictionary) -> Node:
	if model == null or cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return null
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null:
		return null
	var node: SkeletonModifier3D = load("res://src/gameplay/bosses/rouages_vivants.gd").new()
	node.name = "RouagesVivants"
	if not node.call("configure", sk, cfg):
		node.free()
		return null
	sk.add_child(node)
	return node


## Lit les réglages ; faux si aucun os de `bones` n'existe sur `sk`.
func configure(sk: Skeleton3D, cfg: Dictionary) -> bool:
	_cfg = cfg
	var names: Array = cfg.get("bones", [])
	var dirs: Array = cfg.get("spin_dir", [])
	var axes: Array = cfg.get("axis_local", [])
	var centers: Array = cfg.get("center_local", [])
	for i in names.size():
		var b := sk.find_bone(str(names[i]))
		if b < 0:
			continue
		_bones.append(b)
		_dirs.append(float(dirs[i]) if i < dirs.size() else 1.0)
		_axes.append(_vec(axes[i], Vector3.UP).normalized() if i < axes.size() else Vector3.UP)
		_centers.append(_vec(centers[i], Vector3.ZERO) if i < centers.size() else Vector3.ZERO)
		_spark_left.append(spark_delay(i, 0, cfg))
		_clip_prev.append(NAN)
		_rpm_now.append(0.0)
		_small_acc.append(0.0)
		_boost.append(0.0)
	return not _bones.is_empty()


static func _vec(v: Variant, fallback: Vector3) -> Vector3:
	if v is Array and (v as Array).size() >= 3:
		return Vector3(float(v[0]), float(v[1]), float(v[2]))
	return fallback


## Attente (s) avant la gerbe d'étincelles `n` du rouage `i` : dans les bornes `spark_every_s`, hachage déterministe.
static func spark_delay(i: int, n: int, cfg: Dictionary) -> float:
	var span: Array = cfg.get("spark_every_s", [0.6, 1.6])
	var x := sin(float(i) * 12.9898 + float(n) * 78.233) * 43758.5453
	return lerpf(float(span[0]), float(span[1]), x - floor(x))


## Angle de rotation (rad) après `seconds` s à `rpm` tours par minute.
static func angle_after(rpm: float, seconds: float) -> float:
	return fposmod(rpm / 60.0 * TAU * seconds, TAU)


## Part (0 à 1) de la pluie d'étincelles à `rpm` tours par minute : rien sous `spark_min_rpm`, tout à `spark_full_rpm`.
static func spark_share(rpm: float, cfg: Dictionary) -> float:
	var lo := float(cfg.get("spark_min_rpm", 200.0))
	var hi := maxf(float(cfg.get("spark_full_rpm", 600.0)), lo + 1.0)
	return clampf((absf(rpm) - lo) / (hi - lo), 0.0, 1.0)


## Rotation de la scie à l'angle `angle` autour de son axe et de son centre, composée avec la rotation `base` de l'os
## (repos, inclinaison du clip). Rend [rotation, décalage de position] à ajouter à la pose. Pur.
static func spin_about(base: Quaternion, axis: Vector3, center: Vector3, angle: float) -> Array:
	var s := Quaternion(axis.normalized(), angle)
	return [base * s, base * (center - s * center)]


## Part (0 à 1) du flou de vitesse à `rpm` : rien sous `blur.min_rpm`, complet à `blur.full_rpm`. Pur.
static func blur_share(rpm: float, cfg: Dictionary) -> float:
	var b: Dictionary = cfg.get("blur", {})
	var lo := float(b.get("min_rpm", 200.0))
	var hi := maxf(float(b.get("full_rpm", 600.0)), lo + 1.0)
	return clampf((absf(rpm) - lo) / (hi - lo), 0.0, 1.0)


## Étincelles par seconde du jet permanent d'une scie à `rpm` : `stream.rate` à `spark_full_rpm`, proportionnel en
## dessous (dès `spark_min_rpm`). Pur.
static func stream_rate(rpm: float, cfg: Dictionary) -> float:
	var st: Dictionary = cfg.get("stream", {})
	return float(st.get("rate", 0.0)) * spark_share(rpm, cfg)


## Arrête la rotation et les étincelles (mort du boss).
func stop() -> void:
	_running = false
	active = false
	for p in _streams:
		if is_instance_valid(p):
			p.emitting = false
	for l in _lights:
		if is_instance_valid(l):
			l.visible = false
	for pair: Array in _blur:
		for m: MeshInstance3D in pair:
			if is_instance_valid(m):
				m.visible = false


func _enter_tree() -> void:
	if not _streams.is_empty() or _bones.is_empty():
		return
	for i in _bones.size():
		_blur.append(_make_blur(i))
		var p := _make_stream()
		_streams.append(p)
		var l := OmniLight3D.new()
		var st: Dictionary = _cfg.get("stream", {})
		l.light_color = Color(str(st.get("light_color", "#FF9A3C")))
		l.omni_range = float(st.get("light_range_m", 2.4))
		l.light_energy = 0.0
		l.shadow_enabled = false
		_lights.append(l)
		add_child(l)
		add_child(p)


func _make_blur(i: int) -> Array:
	var b: Dictionary = _cfg.get("blur", {})
	var out: Array = []
	if not bool(b.get("enabled", true)) or _cfg.get("blur", null) == null:
		return out
	var quad := QuadMesh.new()
	var d := float(b.get("radius_bone", 0.47)) * 2.0
	quad.size = Vector2(d, d)
	for side in 2:
		var mat := ShaderMaterial.new()
		mat.shader = BLUR_SHADER
		mat.set_shader_parameter("dir", _dirs[i])
		mat.set_shader_parameter("metal", Color(str(b.get("metal", "#211B16"))))
		mat.set_shader_parameter("shine", Color(str(b.get("shine", "#FFB85A"))))
		mat.set_shader_parameter("hot_rim", float(b.get("hot_rim", 0.5)))
		var mi := MeshInstance3D.new()
		mi.name = "FlouScie%d_%d" % [i, side]
		mi.mesh = quad
		mi.material_override = mat
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.top_level = true
		add_child(mi)
		out.append(mi)
	return out


func _make_stream() -> GPUParticles3D:
	var st: Dictionary = _cfg.get("stream", {})
	var p := GPUParticles3D.new()
	p.name = "JetEtincelles"
	p.amount = int(st.get("max", 64))
	p.lifetime = float(st.get("life_s", 0.45))
	p.local_coords = false
	p.top_level = true
	p.emitting = false
	p.explosiveness = 0.0
	p.randomness = 0.6
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-4, -4, -4), Vector3(8, 8, 8))
	var pm := ParticleProcessMaterial.new()
	pm.direction = Vector3.UP
	pm.spread = float(st.get("spread_deg", 22.0))
	var v: Array = st.get("speed", [4.0, 9.0])
	pm.initial_velocity_min = float(v[0])
	pm.initial_velocity_max = float(v[1])
	pm.gravity = Vector3(0.0, float(st.get("gravity", -14.0)), 0.0)
	pm.damping_min = 1.0
	pm.damping_max = 3.0
	var sz: Array = st.get("size", [0.05, 0.1])
	pm.scale_min = float(sz[0])
	pm.scale_max = float(sz[1])
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE
	pm.emission_sphere_radius = float(st.get("emit_radius_m", 0.08))
	pm.particle_flag_align_y = true
	var fade := Gradient.new()
	fade.set_color(0, Color(1.0, 1.0, 0.9, 1.0))
	fade.add_point(0.35, Color(str(st.get("color", "#FFB347"))))
	fade.set_color(fade.get_point_count() - 1, Color(0.9, 0.25, 0.05, 0.0))
	var ramp := GradientTexture1D.new()
	ramp.gradient = fade
	pm.color_ramp = ramp
	var c := Curve.new()
	c.add_point(Vector2(0, 1.0))
	c.add_point(Vector2(1, 0.25))
	var ct := CurveTexture.new()
	ct.curve = c
	pm.scale_curve = ct
	p.process_material = pm
	var quad := QuadMesh.new()
	quad.size = Vector2(1.0, 1.0)
	p.draw_pass_1 = quad
	var m := ShaderMaterial.new()
	m.shader = PARTICLE_SHADER
	m.set_shader_parameter("shape", 0)
	m.set_shader_parameter("energy", float(st.get("energy", 5.0)))
	m.set_shader_parameter("stretch", float(st.get("stretch", 6.0)))
	m.set_shader_parameter("tex", TEX_SHARDS)
	p.material_override = m
	return p


## Vitesse actuelle (tours/min) de la scie `i`, clip compris (pour les tests et les étincelles).
func rpm_of(i: int) -> float:
	return _rpm_now[i] if i < _rpm_now.size() else 0.0


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or not _running:
		return
	var base_rpm := float(_cfg.get("rpm", 240.0)) * clampf(power, 0.0, 1.0)
	_angle = fposmod(_angle + angle_after(base_rpm, delta), TAU)
	for i in _bones.size():
		var b := _bones[i]
		# Rotation du clip autour de l'axe de l'os (Y) = vitesse en plus ; reportée sur l'axe vrai du disque
		var rest := sk.get_bone_rest(b).basis.get_rotation_quaternion()
		var pose := sk.get_bone_pose_rotation(b)
		var local := rest.inverse() * pose
		var twist := Quaternion(0.0, local.y, 0.0, local.w).normalized()
		var swing := local * twist.inverse()
		var clip_angle := 2.0 * atan2(local.y, local.w)
		var clip_speed := 0.0
		if not is_nan(_clip_prev[i]) and delta > 0.0:
			clip_speed = wrapf(clip_angle - _clip_prev[i], -PI, PI) / delta
		_clip_prev[i] = clip_angle
		# Les Scies : le clip fait tourner la scie, `clip_gain` fois plus vite à l'écran (vraie montée en régime)
		var gain := float(_cfg.get("clip_gain", 4.0))
		clip_speed *= clampf(power, 0.0, 1.0)
		_boost[i] = fposmod(_boost[i] + clip_speed * (gain - 1.0) * delta, TAU)
		_rpm_now[i] = base_rpm + absf(clip_speed) * gain / TAU * 60.0
		var spin := spin_about(rest * swing, _axes[i], _centers[i], _angle * _dirs[i] + clip_angle + _boost[i])
		sk.set_bone_pose_rotation(b, spin[0])
		sk.set_bone_pose_position(b, sk.get_bone_pose_position(b) + (spin[1] as Vector3))
		_saw_fx(sk, i, _angle * _dirs[i] + clip_angle + _boost[i], delta)
		_small_sparks(sk, i, delta)
		_spark_left[i] -= delta * clampf(power, 0.0, 1.0)
		if _spark_left[i] <= 0.0:
			_spark_n += 1
			_spark_left[i] = spark_delay(i, _spark_n, _cfg)
			_sparks(sk, i, int(_cfg.get("spark_count", 10)), float(_cfg.get("spark_speed", 0.8)))
			var crackle := str(_cfg.get("crackle_event", ""))
			if crackle != "" and sk.is_inside_tree():
				Audio.play(crackle, _rim_point(sk, i)[0])


## Bord de la scie `i` où jaillissent les étincelles : [point, sens de la gerbe, axe du disque, centre, rayon] (monde).
func _rim_point(sk: Skeleton3D, i: int) -> Array:
	var bone_xf := sk.global_transform * sk.get_bone_global_pose(_bones[i])
	var axis := (bone_xf.basis * _axes[i]).normalized()
	var center := bone_xf * _centers[i]
	var sc := bone_xf.basis.get_scale().x
	var radius := float(_cfg.get("saw_radius_m", 0.38)) * sc
	var down := (Vector3.DOWN - axis * axis.dot(Vector3.DOWN))
	down = down.normalized() if down.length() > 0.01 else Vector3.DOWN
	var tangent := axis.cross(down) * _dirs[i]
	return [center + down * radius, (tangent + Vector3.UP * 0.35).normalized(), axis, center, sc]


## Flou de vitesse, jet d'étincelles permanent et lueur de la scie `i`, à l'angle de lame `angle`.
func _saw_fx(sk: Skeleton3D, i: int, angle: float, delta: float) -> void:
	if i >= _streams.size():
		return
	var rim := _rim_point(sk, i)
	var axis: Vector3 = rim[2]
	var center: Vector3 = rim[3]
	var sc: float = rim[4]
	# Flou : un disque de chaque côté de la lame (épaisseur mesurée dans le GLB, `blur.faces_bone`)
	var b: Dictionary = _cfg.get("blur", {})
	var k := blur_share(_rpm_now[i], _cfg)
	var faces: Array = b.get("faces_bone", [0.03, -0.09])
	var basis := _facing(axis).scaled(Vector3.ONE * sc)
	var pair: Array = _blur[i] if i < _blur.size() else []
	for side in pair.size():
		var mi := pair[side] as MeshInstance3D
		mi.global_transform = Transform3D(basis, center + axis * float(faces[side]) * sc)
		var mat := mi.material_override as ShaderMaterial
		mat.set_shader_parameter("amount", k * float(b.get("alpha", 0.85)))
		mat.set_shader_parameter("angle", angle)
		mi.visible = k > 0.01
	# Jet permanent : au bord de la lame, dans le sens de rotation
	var p := _streams[i]
	var rate := stream_rate(_rpm_now[i], _cfg)
	var st: Dictionary = _cfg.get("stream", {})
	p.global_position = rim[0]
	(p.process_material as ParticleProcessMaterial).direction = rim[1]
	p.amount_ratio = clampf(rate * p.lifetime / float(p.amount), 0.0, 1.0)
	p.emitting = rate > 0.0
	# Lueur qui vacille (bruit déterministe, pas de hasard de jeu)
	_flicker += delta * 23.0
	var l := _lights[i]
	l.global_position = rim[0] + rim[1] * 0.15
	var fl := 0.6 + 0.4 * absf(sin(_flicker * 1.7 + float(i) * 2.1) * sin(_flicker * 0.63 + 0.5))
	l.light_energy = float(st.get("light_energy", 1.6)) * spark_share(_rpm_now[i], _cfg) * fl


## Base dont l'axe Z est `axis` (le quad du flou regarde +Z).
static func _facing(axis: Vector3) -> Basis:
	var z := axis.normalized()
	var ref := Vector3.UP if absf(z.dot(Vector3.UP)) < 0.95 else Vector3.RIGHT
	var x := ref.cross(z).normalized()
	return Basis(x, z.cross(x), z)


## Petites étincelles continues, plus nombreuses et plus vives avec la vitesse.
func _small_sparks(sk: Skeleton3D, i: int, delta: float) -> void:
	var k := spark_share(_rpm_now[i], _cfg)
	if k <= 0.0:
		return
	_small_acc[i] += delta * float(_cfg.get("spark_rate", 14.0)) * k
	while _small_acc[i] >= 1.0:
		_small_acc[i] -= 1.0
		_small_n += 1
		var cnt: Array = _cfg.get("spark_small_count", [1, 5])
		var spd: Array = _cfg.get("spark_small_speed", [2.0, 6.0])
		_sparks(sk, i, roundi(lerpf(float(cnt[0]), float(cnt[1]), k)), lerpf(float(spd[0]), float(spd[1]), k), 0.6)


## Gerbe tirée du bord de la scie, dans le sens de la rotation (tangente au point le plus bas du disque).
func _sparks(sk: Skeleton3D, i: int, count: int, speed: float, size := 1.0) -> void:
	var parent := sk.get_tree().current_scene if sk.is_inside_tree() else null
	if parent == null or count <= 0:
		return
	var bone_xf := sk.global_transform * sk.get_bone_global_pose(_bones[i])
	var axis := (bone_xf.basis * _axes[i]).normalized()
	var center := bone_xf * _centers[i]
	var radius := float(_cfg.get("saw_radius_m", 0.38)) * bone_xf.basis.get_scale().x
	var down := (Vector3.DOWN - axis * axis.dot(Vector3.DOWN))
	down = down.normalized() if down.length() > 0.01 else Vector3.DOWN
	var rim := center + down * radius
	var tangent := axis.cross(down) * _dirs[i]
	var dir := (tangent + Vector3.UP * 0.35).normalized()
	FxBursts.emit(parent, FxBursts.SPARKS, rim, dir, Color(str(_cfg.get("spark_color", "#FFB347"))), count, speed,
			size)
