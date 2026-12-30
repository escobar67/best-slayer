extends RefCounted
## Traces de combat (2026-12-30, idée 4 des réels, demandée par Juan David) : les coups lourds laissent dans la dalle une
## entaille sombre et mate qui reste quelques secondes puis s'efface. Discret exprès : jamais lumineux, un seul trait dans
## le sens du coup, jamais de cercle ni d'étoile (`no_ground_rings_test.gd`), nombre plafonné par scène.
## Les nœuds sont réutilisés : au-delà du plafond, la plus vieille trace laisse sa place. Présentation seule (ADR-0005).
## Réglages : `feedback.json > ground_scars` (plafond, tenue, fondu, puis un bloc par nature de coup).
##   GroundScars.cut(get_parent(), feet, dir, "fantassin_finisher", 3.0)

const GameData := preload("res://src/core/game_data.gd")
const SHADER := preload("res://assets/shaders/fx_ground_scar.gdshader")
const HOLDER := "TracesDeCombat"
## Écart entre deux sondes du sol, et trace trop courte pour valoir le coup (m).
const PROBE_STEP := 0.3
const MIN_LENGTH := 0.6

static var _plane: PlaneMesh
static var _count := 0


## Bloc `feedback.json > ground_scars` (vide si les données ne sont pas chargées).
static func cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return GameData.get_domain("feedback").get("ground_scars", {})


## Plafond de traces selon la qualité des effets (0 basse, 1 moyenne, 2 haute). Pure.
##   GroundScars.cap({"max": 12, "max_low": 4}, 0)   # → 4
static func cap(c: Dictionary, quality: int) -> int:
	return int(c.get("max_low", 4)) if quality <= 0 else int(c.get("max", 12))


## Creuse une trace de nature `kind` depuis `start` vers `dir`. `length` en mètres (0 = longueur des réglages). Le sol est
## cherché sous toute la trace, qui s'arrête au bord d'un îlot ou au pied d'un muret ; en l'air ou au-dessus du vide,
## rien. Renvoie la trace, ou null.
static func cut(parent: Node, start: Vector3, dir: Vector3, kind: String, length := 0.0) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	var c := cfg()
	var k: Dictionary = c.get(kind, {})
	if k.is_empty() or not bool(c.get("enabled", true)):
		return null
	var flat := Vector3(dir.x, 0.0, dir.z)
	if flat.length() < 0.01:
		return null
	flat = flat.normalized()
	# Un côté puis l'autre : dans l'axe du coup, la trace resterait cachée par le héros, que la caméra suit de dos
	var hand := 1.0 if _count % 2 == 0 else -1.0
	start += flat.cross(Vector3.UP) * float(k.get("shift", 0.0)) * hand
	flat = flat.rotated(Vector3.UP, -hand * deg_to_rad(float(k.get("turn", 0.0))))
	var len_m := (length if length > 0.0 else float(k.get("length", 2.0))) * float(k.get("length_mult", 1.0))
	var world := (parent as Node3D).get_world_3d() if parent is Node3D else null
	if world == null:
		return null
	var span := _ground_span(world.direct_space_state, start, flat, len_m)
	if span.is_empty() or float(span["length"]) < minf(MIN_LENGTH, len_m * 0.9):
		return null
	len_m = float(span["length"])
	var hit: Dictionary = span["hit"]
	var fb := parent.get_node_or_null("/root/Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var scar := _take(parent, cap(c, quality))
	if scar == null:
		return null
	_count += 1
	var up := hit["normal"] as Vector3
	var along := (flat - up * flat.dot(up)).normalized()
	var width := float(k.get("cut_w", 0.09))
	var size := Vector2(width * 2.0 + 0.5, len_m)
	# UV.y du plan va vers +Z : la trace s'ouvre du héros vers le bout du coup
	var basis := Basis(up.cross(along).normalized(), up, along)
	# Hauteurs un peu décalées : deux traces croisées ne scintillent pas l'une dans l'autre
	scar.global_transform = Transform3D(basis.scaled_local(Vector3(size.x, 1.0, size.y)),
		(hit["position"] as Vector3) + up * (0.012 + 0.0012 * float(_count % 8)))
	var m := scar.material_override as ShaderMaterial
	m.set_shader_parameter("size_m", size)
	m.set_shader_parameter("cut_w", width)
	m.set_shader_parameter("char_k", float(k.get("char", 0.25)))
	m.set_shader_parameter("seed", float(_count % 97) * 1.73)
	m.set_shader_parameter("reach", 0.0)
	m.set_shader_parameter("fade", float(k.get("opacity", 1.0)))
	scar.visible = true
	scar.set_meta(&"born", _count)
	var tw := scar.create_tween()
	scar.set_meta(&"tween", tw)
	tw.tween_method(func(v: float) -> void: m.set_shader_parameter("reach", v), 0.0, 1.05, float(k.get("open_s", 0.07)))
	tw.tween_interval(float(k.get("hold_s", c.get("hold_s", 6.0))))
	tw.tween_method(func(v: float) -> void: m.set_shader_parameter("fade", v), float(k.get("opacity", 1.0)), 0.0,
		float(c.get("fade_s", 3.0)))
	tw.tween_callback(scar.hide)
	return scar


## Plus long morceau de dalle d'un seul tenant sous le trait `start` → `dir` × `len_m`, contenant son milieu ou, à défaut,
## son départ : {length, hit} où `hit` est le sol au milieu de ce morceau. Vide s'il n'y a pas de sol.
static func _ground_span(space: PhysicsDirectSpaceState3D, start: Vector3, dir: Vector3, len_m: float) -> Dictionary:
	var parts := maxi(4, ceili(len_m / PROBE_STEP))
	var hits: Array[Dictionary] = []
	for i in parts + 1:
		var at := start + dir * len_m * (float(i) / parts)
		var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(at + Vector3.UP * 0.8, at + Vector3.DOWN * 0.9, 1))
		var ok := not hit.is_empty() and (hit["normal"] as Vector3).y >= 0.8 and not (hit["collider"] as Object) is CharacterBody3D
		hits.append(hit if ok else {})
	var seed_i := parts / 2 if not hits[parts / 2].is_empty() else 0
	if hits[seed_i].is_empty():
		return {}
	var base := hits[seed_i]
	var n := base["normal"] as Vector3
	var level := func(i: int) -> bool:   # même plan que le morceau de départ : ni marche, ni vide
		return i >= 0 and i <= parts and not hits[i].is_empty() \
			and absf(((hits[i]["position"] as Vector3) - (base["position"] as Vector3)).dot(n)) < 0.04
	var a := seed_i
	var b := seed_i
	while level.call(a - 1):
		a -= 1
	while level.call(b + 1):
		b += 1
	if a == b:
		return {}
	# Le bord exact tombe entre deux sondes : la trace s'arrête à la dernière sonde sûre
	var from := base["position"] as Vector3
	var along := (dir - n * dir.dot(n)) / maxf(n.y, 0.1)
	var mid := from + along * len_m * ((a + b) * 0.5 - seed_i) / parts
	return {"length": len_m * float(b - a) / parts, "hit": {"position": mid, "normal": n}}


## Traces visibles sous `parent` (tests et diagnostic).
static func alive(parent: Node) -> int:
	var holder := parent.get_node_or_null(HOLDER)
	return holder.get_children().filter(func(n: Node) -> bool: return (n as Node3D).visible).size() if holder != null else 0


## Trace libre, sinon une neuve sous le plafond, sinon la plus vieille.
static func _take(parent: Node, limit: int) -> MeshInstance3D:
	if limit <= 0:
		return null
	var holder := parent.get_node_or_null(HOLDER) as Node3D
	if holder == null:
		holder = Node3D.new()
		holder.name = HOLDER
		holder.top_level = true
		parent.add_child(holder)
	var oldest: MeshInstance3D
	for n: Node in holder.get_children():
		var mi := n as MeshInstance3D
		if not mi.visible:
			return mi
		if oldest == null or int(mi.get_meta(&"born", 0)) < int(oldest.get_meta(&"born", 0)):
			oldest = mi
	if holder.get_child_count() >= limit:
		var tw := oldest.get_meta(&"tween", null) as Tween
		if tw != null and tw.is_valid():
			tw.kill()
		return oldest
	if _plane == null:
		_plane = PlaneMesh.new()
		_plane.size = Vector2.ONE
	var scar := MeshInstance3D.new()
	scar.mesh = _plane
	scar.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	scar.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
	var m := ShaderMaterial.new()
	m.shader = SHADER
	m.render_priority = -10   # sous les zones de danger : une trace ne couvre jamais une annonce
	scar.material_override = m
	scar.visible = false
	holder.add_child(scar)
	return scar
