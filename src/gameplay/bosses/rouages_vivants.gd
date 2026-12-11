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
## Présentation seulement (ADR-0005) : rien ici ne lit ni n'écrit l'état de partie. À la mort, boss_model.gd coupe le
## modificateur (`stop`) : les rouages sont alors arrachés par boss_shatter.gd.
## Réglages : `bosses.json > grand_recycleur > rouages_vivants` (section absente ou `enabled` faux = rouages figés).
##
## Exemple : `RouagesVivants.install(modele, cfg)` puis, à la mort, `noeud.stop()`.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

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


## Arrête la rotation et les étincelles (mort du boss).
func stop() -> void:
	_running = false
	active = false


## Vitesse actuelle (tours/min) de la scie `i`, clip compris (pour les tests et les étincelles).
func rpm_of(i: int) -> float:
	return _rpm_now[i] if i < _rpm_now.size() else 0.0


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or not _running:
		return
	var base_rpm := float(_cfg.get("rpm", 240.0))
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
		_boost[i] = fposmod(_boost[i] + clip_speed * (gain - 1.0) * delta, TAU)
		_rpm_now[i] = base_rpm + absf(clip_speed) * gain / TAU * 60.0
		var spin := spin_about(rest * swing, _axes[i], _centers[i], _angle * _dirs[i] + clip_angle + _boost[i])
		sk.set_bone_pose_rotation(b, spin[0])
		sk.set_bone_pose_position(b, sk.get_bone_pose_position(b) + (spin[1] as Vector3))
		_small_sparks(sk, i, delta)
		_spark_left[i] -= delta
		if _spark_left[i] <= 0.0:
			_spark_n += 1
			_spark_left[i] = spark_delay(i, _spark_n, _cfg)
			_sparks(sk, i, int(_cfg.get("spark_count", 10)), float(_cfg.get("spark_speed", 0.8)))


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
