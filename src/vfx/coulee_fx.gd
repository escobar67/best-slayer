extends RefCounted
## Coulée du Contremaître (attaque `furnace`, phase 2) : après le double coup de poings au sol, la fonte jaillit en
## étoile depuis ses pieds. Chaque couloir devient une rivière de métal en fusion qui court jusqu'au bout, bouillonne
## (flammes, braises) pendant la brûlure, puis refroidit en croûte sombre. Remplace les seuls couloirs orange plats
## (retour de Juan David, 2026-12-10 : « une attaque en étoile par terre [...] je comprends pas ce que c'est »).
## Purement visuel : les dégâts restent décidés par contremaitre.gd (`_burn`, BossZones.in_corridor).
##
## Exemple : `var fx := CouleeFx.make(get_parent(), centre, lanes, 1.7, 12.0, 1.8, Color(1.0, 0.54, 0.12))`
## puis à chaque image `CouleeFx.advance(fx, t_depuis_le_coup, part_restante, delta)` et `fx.queue_free()` à la fin.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

const SHADER := """
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform float progress = 0.0;
uniform float heat = 1.0;
uniform float length_m = 12.0;
uniform float seed = 0.0;
uniform vec3 hot : source_color = vec3(1.0, 0.62, 0.18);
uniform vec3 molten : source_color = vec3(1.0, 0.45, 0.08);
uniform float energy = 0.9;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}

void fragment() {
	float along = UV.y;
	// Front qui court : bord avant bouillonnant, pas une coupure nette
	float front = progress - along + 0.04 * noise(vec2(UV.x * 6.0, TIME * 3.0 + seed));
	if (front < 0.0) discard;
	vec2 p = vec2(UV.x * 2.2, along * length_m * 0.9);
	// Le métal coule vers l'extérieur (le motif descend le couloir) et se plisse
	float flow = noise(p + vec2(seed, -TIME * 2.4)) * 0.65 + noise(p * 2.7 + vec2(-seed, -TIME * 4.1)) * 0.35;
	float across = 1.0 - pow(abs(UV.x * 2.0 - 1.0), 1.6 + 1.4 * noise(p * 1.3 + seed));
	float body = smoothstep(0.05, 0.45, across);
	// Croûte qui refroidit en plaques sombres quand la chaleur tombe
	float crust = smoothstep(0.3 + 0.45 * heat, 0.45 + 0.45 * heat, noise(p * 1.6 + vec2(seed * 3.0, 0.0)));
	// Veines sombres dans le flot : la fonte a du relief au lieu d'un aplat orange
	float veins = 0.3 + 0.7 * smoothstep(0.25, 0.7, flow);
	float glow = body * (1.0 - crust) * heat * veins;
	vec3 col = mix(molten, hot, smoothstep(0.55, 0.95, flow));
	// Bord avant plus chaud (la coulée pousse)
	col += hot * 0.8 * smoothstep(0.08, 0.0, front) * heat;
	ALBEDO = col * energy * glow;
}
"""

static var _shader: Shader


## Coulée prête : une rivière par direction de `lanes` (unitaires, au sol), de `start` m à `start + length` m du
## `center`, large de `width` m, couleur `color` (la teinte de la fonte). Ajoutée sous `parent`.
static func make(parent: Node, center: Vector3, lanes: Array[Vector3], start: float, length: float, width: float,
		color: Color) -> Node3D:
	if _shader == null:
		_shader = Shader.new()
		_shader.code = SHADER
	var root := Node3D.new()
	root.name = "Coulee"
	parent.add_child(root)
	root.global_position = Vector3(center.x, 0.04, center.z)
	var i := 0
	for dir: Vector3 in lanes:
		var plane := PlaneMesh.new()
		plane.size = Vector2(width * 1.15, length)
		plane.subdivide_depth = 0
		var lane := MeshInstance3D.new()
		lane.name = "Lane%d" % i
		lane.mesh = plane
		lane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var mat := ShaderMaterial.new()
		mat.shader = _shader
		mat.set_shader_parameter("length_m", length)
		mat.set_shader_parameter("seed", float(i) * 7.31)
		mat.set_shader_parameter("molten", color)
		lane.material_override = mat
		root.add_child(lane)
		# Axe +Z local du plan (UV.y croissant) le long du couloir
		var flat := Vector3(dir.x, 0.0, dir.z).normalized()
		lane.basis = Basis(Vector3.UP.cross(flat).normalized(), Vector3.UP, flat)
		lane.position = flat * (start + length * 0.5)
		i += 1
	var light := OmniLight3D.new()
	light.name = "Lueur"
	light.light_color = color
	light.omni_range = start + length * 0.6
	light.light_energy = 0.0
	light.position = Vector3(0.0, 1.2, 0.0)
	root.add_child(light)
	root.set_meta(&"coulee_cfg", {"start": start, "length": length, "color": color, "spark": 0.0, "lane": 0})
	return root


## Fait avancer la coulée : `t` s depuis le coup au sol, `heat` = part de brûlure restante (1 → 0, la fonte
## refroidit), `delta` s. Le front atteint le bout des couloirs en `rush` s.
static func advance(root: Node3D, t: float, heat: float, delta: float, rush := 0.18) -> void:
	if not is_instance_valid(root):
		return
	var cfg: Dictionary = root.get_meta(&"coulee_cfg")
	var progress := clampf(t / maxf(rush, 0.01), 0.0, 1.0)
	var lanes: Array[Vector3] = []
	for child: Node in root.get_children():
		if child is MeshInstance3D:
			var mat := (child as MeshInstance3D).material_override as ShaderMaterial
			mat.set_shader_parameter("progress", progress)
			mat.set_shader_parameter("heat", clampf(heat * 1.4, 0.0, 1.0))
			lanes.append(((child as MeshInstance3D).basis.z).normalized())
	var light := root.get_node_or_null("Lueur") as OmniLight3D
	if light != null:
		light.light_energy = 3.0 * clampf(heat * 1.4, 0.0, 1.0) * progress
	if lanes.is_empty() or heat <= 0.05:
		return
	# Flammes et braises le long des rivières : une gerbe toutes les 50 ms, couloir après couloir, à des distances
	# qui tournent (sans tirage aléatoire : partie déterministe)
	cfg["spark"] = float(cfg["spark"]) - delta
	if float(cfg["spark"]) > 0.0:
		return
	cfg["spark"] = 0.05
	var k := int(cfg["lane"])
	cfg["lane"] = k + 1
	var dir: Vector3 = lanes[k % lanes.size()]
	var reach := float(cfg["length"]) * progress
	var along := float(cfg["start"]) + fposmod(float(k) * 0.618034, 1.0) * reach
	var at := root.global_position + dir * along + Vector3(0.0, 0.1, 0.0)
	var color: Color = cfg["color"]
	FxBursts.emit(root.get_parent(), FxBursts.EMBERS, at, Vector3.UP, color.lightened(0.2), 10, 1.4, 1.1, 0.9)
	if k % 3 == 0:
		FxBursts.emit(root.get_parent(), FxBursts.SMOKE, at + Vector3(0.0, 0.4, 0.0), Vector3.UP,
				Color(0.12, 0.1, 0.09, 0.6), 3, 0.8, 0.9, 1.0)


## Gerbe du coup au sol : éclats de fonte et étincelles qui partent dans chaque couloir depuis les poings.
static func burst(parent: Node, center: Vector3, lanes: Array[Vector3], color: Color) -> void:
	for dir: Vector3 in lanes:
		FxBursts.emit(parent, FxBursts.SPARKS, center + dir * 1.2 + Vector3(0.0, 0.3, 0.0),
				(dir * 2.0 + Vector3.UP).normalized(), color.lightened(0.3), 20, 1.2, 1.2, 0.8, 25.0)
	FxBursts.emit(parent, FxBursts.FLARE, center + Vector3(0.0, 0.5, 0.0), Vector3.UP, color, 2, 1.0, 5.0, 1.4)
	FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3(0.0, 0.3, 0.0), Vector3.UP, Color(0.3, 0.22, 0.18), 14,
			1.0, 1.0, 1.0)
