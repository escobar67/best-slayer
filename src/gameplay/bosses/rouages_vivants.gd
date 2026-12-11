extends SkeletonModifier3D
## Rouages d'épaule du Grand Recycleur qui tournent sans arrêt tant qu'il est en vie (retour de Juan David du
## 2026-12-10 : « qu'ils tournent à plein régime, qu'on sente qu'il est vivant, que ça fasse des étincelles de temps
## en temps »). Après l'animation, ce modificateur ajoute à chaque os de `bones` une rotation autour de son propre
## axe (`rpm` tours par minute, sens `spin_dir`), par-dessus le clip joué (les Scies accélèrent encore la rotation).
## De temps en temps, une gerbe d'étincelles jaillit d'un rouage (intervalle tiré d'un hachage, pas de hasard de jeu).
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
var _angle := 0.0
var _spark_left := PackedFloat32Array()
var _spark_n := 0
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
	for i in names.size():
		var b := sk.find_bone(str(names[i]))
		if b < 0:
			continue
		_bones.append(b)
		_dirs.append(float(dirs[i]) if i < dirs.size() else 1.0)
		_spark_left.append(spark_delay(i, 0, cfg))
	return not _bones.is_empty()


## Attente (s) avant la gerbe d'étincelles `n` du rouage `i` : dans les bornes `spark_every_s`, hachage déterministe.
static func spark_delay(i: int, n: int, cfg: Dictionary) -> float:
	var span: Array = cfg.get("spark_every_s", [0.6, 1.6])
	var x := sin(float(i) * 12.9898 + float(n) * 78.233) * 43758.5453
	return lerpf(float(span[0]), float(span[1]), x - floor(x))


## Angle de rotation (rad) après `seconds` s à `rpm` tours par minute.
static func angle_after(rpm: float, seconds: float) -> float:
	return fposmod(rpm / 60.0 * TAU * seconds, TAU)


## Arrête la rotation et les étincelles (mort du boss).
func stop() -> void:
	_running = false
	active = false


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or not _running:
		return
	_angle = fposmod(_angle + angle_after(float(_cfg.get("rpm", 240.0)), delta), TAU)
	for i in _bones.size():
		var b := _bones[i]
		# Axe de l'os (Y local) : le rouage tourne sur lui-même, par-dessus la pose du clip
		sk.set_bone_pose_rotation(b, sk.get_bone_pose_rotation(b) * Quaternion(Vector3.UP, _angle * _dirs[i]))
		_spark_left[i] -= delta
		if _spark_left[i] <= 0.0:
			_spark_n += 1
			_spark_left[i] = spark_delay(i, _spark_n, _cfg)
			_sparks(sk, b)


func _sparks(sk: Skeleton3D, bone: int) -> void:
	var parent := sk.get_tree().current_scene if sk.is_inside_tree() else null
	if parent == null:
		return
	var xf := sk.global_transform * sk.get_bone_global_pose(bone)
	var out := (xf.origin - sk.global_position)
	out.y = 0.0
	var dir := (out.normalized() + Vector3.UP * 0.8).normalized() if out.length() > 0.01 else Vector3.UP
	FxBursts.emit(parent, FxBursts.SPARKS, xf.origin, dir, Color(str(_cfg.get("spark_color", "#FFB347"))),
			int(_cfg.get("spark_count", 10)), float(_cfg.get("spark_speed", 0.8)))
