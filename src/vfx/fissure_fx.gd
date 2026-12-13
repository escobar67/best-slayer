extends RefCounted
## Fissure du Fissureur en volume (2026-12-13, chantier 5 de l'audit extérieur du 12 : « ses fissures sont un rectangle
## orange plat avec des cubes gris non texturés »). Remplace, pour le Fissureur seulement, la coulée plate (CouleeFx)
## par une vraie crevasse :
## - au sol, une cicatrice dessinée par `fx_fissure_scar.gdshader` : terre brûlée à bord organique, fêlures qui
##   rougeoient, crevasse brisée aux parois sombres éclairées par la lave du fond ;
## - de chaque côté, des plaques du sol (une MultiMesh, un seul appel de dessin) que le front soulève par le bord
##   intérieur, comme un dallage qui éclate, tranche rougeoyante, puis qui retombent quand la lave refroidit ;
## - deux lueurs de lave, des éclats de roche chauds au passage du front (FxBursts.ROCK), braises et fumée.
## Pendant l'annonce (avant l'éruption), seules les fêlures et un fil de lueur avancent dans l'axe : la zone de danger
## reste celle du couloir annoncé (BossZones.mark_corridor), que cet effet ne remplace pas.
## Purement visuel (ADR-0005) : les dégâts restent décidés par fissureur.gd (`_tick_zones`, `in_fissure`). Aucun
## tirage de jeu : formes et rythmes viennent d'un hachage de `seed` (même résultat chez l'hôte et l'invité).
##
## Exemple : `var fx := FissureFx.make(parent, origine, dir, 4.0, 1.6, look, 3.7)`, puis à chaque image
## `FissureFx.telegraph(fx, part_annoncee)` avant l'éruption, `FissureFx.erupt(fx)` au coup, puis
## `FissureFx.advance(fx, t_depuis_eruption, chaleur, delta, course)`, et `fx.queue_free()` à la fin.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const SCAR_SHADER := preload("res://assets/shaders/fx_fissure_scar.gdshader")
const ROCK_SHADER := preload("res://assets/shaders/fx_fissure_rock.gdshader")
## Dalles du sol de l'arène : les plaques soulevées sont le sol lui-même, cassé par la poussée
const STONE_TEX := preload("res://assets/textures/arena/dalles_albedo.png")
const RockMesh := preload("res://src/vfx/rock_mesh.gd")

## Points de contrôle de l'axe (le shader en attend exactement autant : `offs[12]`).
const AXIS_POINTS := 12
const META := &"fissure_cfg"

## Réglages par défaut (remplacés par `enemies.json > types > fissureur > fissure_look`).
const DEFAULT_LOOK := {
	"axis_amp": 0.12, "slab_step": 0.42, "slab_size": [0.55, 0.42, 0.18], "slab_tilt_deg": [22.0, 42.0],
	"slab_rise": 0.16, "slab_rise_time": 0.14, "sink_from_heat": 0.3, "scar_width_mult": 2.6,
	"light_energy": 1.1, "light_range_mult": 2.2, "rock_tint": "#B0A9A2", "chunk_count": 2, "ember_every": 0.07,
}

static var _slab_mesh: ArrayMesh
static var _rock_mat: ShaderMaterial


## Hachage déterministe [0, 1) de (`seed`, `i`) : formes de la crevasse sans flux de hasard de jeu. Pur.
static func h01(seed: float, i: int) -> float:
	return RockMesh.h01(seed, i)


## Décalages en travers (m) des `AXIS_POINTS` points de l'axe, répartis de 0 à la longueur. Les deux bouts restent
## sur l'axe de la zone (la crevasse naît et finit dans le couloir annoncé) ; amplitude bornée à `amp` m. Pur.
static func centerline(seed: float, amp: float) -> PackedFloat32Array:
	var out := PackedFloat32Array()
	out.resize(AXIS_POINTS)
	for i in AXIS_POINTS:
		var edge := minf(float(i), float(AXIS_POINTS - 1 - i))
		var damp := clampf(edge / 2.0, 0.0, 1.0)
		out[i] = (h01(seed, i) * 2.0 - 1.0) * amp * damp
	return out


## Décalage de l'axe à `z` m le long d'une crevasse longue de `length` : même interpolation que le shader. Pur.
static func axis_at(offs: PackedFloat32Array, z: float, length: float) -> float:
	var f := clampf(z / maxf(length, 0.01), 0.0, 1.0) * float(AXIS_POINTS - 1)
	var i := mini(int(floor(f)), AXIS_POINTS - 2)
	return lerpf(offs[i], offs[i + 1], smoothstep(0.0, 1.0, f - float(i)))


## Dalles d'une crevasse longue de `length` : une paire (gauche, droite) tous les `step` m, sans les bouts.
## Chaque dalle : `z` (m le long), `side` (−1 / +1), `tilt` (rad, vers l'extérieur), `yaw` (rad), `scale`. Pur.
static func slab_layout(length: float, seed: float, look: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var step := maxf(float(look.get("slab_step", 0.42)), 0.15)
	var tilt: Array = look.get("slab_tilt_deg", [22.0, 42.0])
	var n := maxi(int(floor((length - 0.5) / step)), 1)
	for k in n:
		var z := 0.25 + (float(k) + 0.5) * (length - 0.5) / float(n)
		for side: float in [-1.0, 1.0]:
			var i := k * 2 + (0 if side < 0.0 else 1)
			out.append({
				"z": z + (h01(seed + 1.7, i) - 0.5) * step * 0.5,
				"side": side,
				"tilt": deg_to_rad(lerpf(float(tilt[0]), float(tilt[1]), h01(seed + 3.1, i))),
				"yaw": (h01(seed + 5.3, i) - 0.5) * 0.7,
				"scale": 0.75 + 0.5 * h01(seed + 7.9, i),
			})
	return out


## Hauteur de sortie d'une dalle (0 enfouie → 1 dressée), `since` s après le passage du front, avec un léger
## dépassement à la fin de la poussée, puis retombée quand la chaleur passe sous `sink_from` (0-1). Pur.
static func slab_rise(since: float, rise_time: float, heat: float, sink_from: float) -> float:
	if since <= 0.0:
		return 0.0
	var k := clampf(since / maxf(rise_time, 0.01), 0.0, 1.0)
	var up := 1.0 - pow(1.0 - k, 3.0) + 0.12 * sin(k * PI)
	return up * clampf(heat / maxf(sink_from, 0.01), 0.0, 1.0)


## Crevasse prête (encore fermée) : du bout `origin` vers `dir` (au sol), longue de `length`, zone large de `width`.
## `look` : réglages (voir DEFAULT_LOOK, plus `molten`, `hot`, `energy`) ; `seed` : forme. Ajoutée sous `parent`.
static func make(parent: Node, origin: Vector3, dir: Vector3, length: float, width: float, look: Dictionary,
		seed: float) -> Node3D:
	var cfg := DEFAULT_LOOK.duplicate()
	cfg.merge(look, true)
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	if flat.length() < 0.01:
		flat = Vector3.FORWARD
	var root := Node3D.new()
	root.name = "Fissure"
	parent.add_child(root)
	root.global_position = Vector3(origin.x, 0.0, origin.z)
	# +Z local le long de la crevasse, +X en travers
	root.basis = Basis(Vector3.UP.cross(flat).normalized(), Vector3.UP, flat)
	var offs := centerline(seed, float(cfg["axis_amp"]) * width)
	var molten: Color = cfg.get("molten", Color("#D8400A"))
	var hot: Color = cfg.get("hot", Color("#FF8A2A"))

	# Cicatrice au sol
	var plane := PlaneMesh.new()
	plane.size = Vector2(width * float(cfg["scar_width_mult"]), length + 0.6)
	var scar := MeshInstance3D.new()
	scar.name = "Cicatrice"
	scar.mesh = plane
	scar.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	scar.position = Vector3(0.0, 0.035, length * 0.5)
	var sm := ShaderMaterial.new()
	sm.shader = SCAR_SHADER
	sm.set_shader_parameter("length_m", length)
	sm.set_shader_parameter("half_w", width * 0.5)
	sm.set_shader_parameter("z_shift", length * 0.5)
	sm.set_shader_parameter("offs", offs)
	sm.set_shader_parameter("seed", fposmod(seed, 97.0))
	sm.set_shader_parameter("molten", molten)
	sm.set_shader_parameter("hot", hot)
	sm.set_shader_parameter("energy", float(cfg.get("energy", 1.0)))
	scar.material_override = sm
	root.add_child(scar)

	# Dalles de roche : une MultiMesh, transformées à chaque image
	var slabs := slab_layout(length, seed, cfg)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = slab_mesh()
	mm.instance_count = slabs.size()
	var mmi := MultiMeshInstance3D.new()
	mmi.name = "Dalles"
	mmi.multimesh = mm
	mmi.material_override = rock_material(Color(str(cfg["rock_tint"])), molten)
	root.add_child(mmi)

	var lights: Array[OmniLight3D] = []
	for f: float in [0.3, 0.75]:
		var light := OmniLight3D.new()
		light.name = "Lueur%d" % lights.size()
		light.light_color = hot
		light.omni_range = width * float(cfg["light_range_mult"])
		light.light_energy = 0.0
		light.shadow_enabled = false
		light.position = Vector3(axis_at(offs, length * f, length), 0.35, length * f)
		root.add_child(light)
		lights.append(light)

	cfg["length"] = length
	cfg["width"] = width
	cfg["offs"] = offs
	cfg["slabs"] = slabs
	cfg["seed"] = seed
	cfg["erupted"] = false
	cfg["ember_t"] = 0.0
	cfg["ember_k"] = 0
	cfg["chunks"] = 0
	cfg["molten_c"] = molten
	cfg["hot_c"] = hot
	root.set_meta(META, cfg)
	_place_slabs(root, -1.0, 0.0, 1.0)
	return root


## Annonce : `k` (0-1) = part du télégraphe écoulée ; les fêlures avancent depuis le bout arrière.
static func telegraph(root: Node3D, k: float) -> void:
	var sm := _scar(root)
	if sm == null:
		return
	sm.set_shader_parameter("tele", clampf(k, 0.0, 1.0))
	sm.set_shader_parameter("reach", 0.0)
	sm.set_shader_parameter("open_k", 0.0)


## Éruption : la crevasse s'ouvre ; gerbe de roche chaude au départ du front.
static func erupt(root: Node3D) -> void:
	if not is_instance_valid(root):
		return
	var cfg: Dictionary = root.get_meta(META)
	cfg["erupted"] = true
	var molten: Color = cfg["molten_c"]
	var at := root.to_global(Vector3(0.0, 0.2, 0.3))
	var fwd := root.global_basis.z
	FxBursts.emit(root.get_parent(), FxBursts.ROCK, at, (Vector3.UP * 1.6 + fwd).normalized(), molten, 3, 1.0, 1.0,
			1.0, 35.0)
	FxBursts.emit(root.get_parent(), FxBursts.SPARKS, at, (Vector3.UP + fwd).normalized(), molten.lightened(0.3), 14,
			1.0, 1.0, 0.8, 30.0)


## Fait vivre la crevasse : `t` s depuis l'éruption, `heat` = part de brûlure restante (1 → 0), `delta` s ; le front
## atteint le bout en `rush` s.
static func advance(root: Node3D, t: float, heat: float, delta: float, rush: float) -> void:
	if not is_instance_valid(root):
		return
	var cfg: Dictionary = root.get_meta(META)
	var length := float(cfg["length"])
	var reach := clampf(t / maxf(rush, 0.01), 0.0, 1.0)
	var h := clampf(heat, 0.0, 1.0)
	var sm := _scar(root)
	if sm != null:
		sm.set_shader_parameter("tele", 1.0)
		sm.set_shader_parameter("reach", reach)
		# La crevasse s'écarte vite puis se resserre un peu en refroidissant
		sm.set_shader_parameter("open_k", clampf(t / maxf(rush * 1.5, 0.01), 0.0, 1.0) * (0.75 + 0.25 * h))
		sm.set_shader_parameter("heat", h)
		# La croûte refroidie s'efface sur le dernier cinquième de la brûlure : pas de contour qui reste collé au sol
		sm.set_shader_parameter("fade", smoothstep(0.0, 0.2, h))
	_place_slabs(root, t, h, rush)
	for i in 2:
		var light := root.get_node_or_null("Lueur%d" % i) as OmniLight3D
		if light != null:
			var lit := clampf((reach - (0.3 if i == 0 else 0.75)) * 6.0 + 1.0, 0.0, 1.0)
			light.light_energy = float(cfg["light_energy"]) * h * lit
	if h <= 0.04 or root.get_parent() == null:
		return
	var offs: PackedFloat32Array = cfg["offs"]
	var molten: Color = cfg["molten_c"]
	# Éclats de roche chauds au passage du front (au plus `chunk_count` gerbes)
	var chunk_max := int(cfg["chunk_count"])
	if reach < 1.0 or int(cfg["chunks"]) < chunk_max:
		var want := mini(int(ceil(reach * float(chunk_max))), chunk_max)
		while int(cfg["chunks"]) < want:
			var z := length * (float(cfg["chunks"]) + 0.5) / float(chunk_max)
			var at := root.to_global(Vector3(axis_at(offs, z, length), 0.25, z))
			var out := root.global_basis.x * (1.0 if int(cfg["chunks"]) % 2 == 0 else -1.0)
			FxBursts.emit(root.get_parent(), FxBursts.ROCK, at, (Vector3.UP * 2.0 + out).normalized(), molten, 2, 0.9,
					0.9, 1.0, 30.0)
			cfg["chunks"] = int(cfg["chunks"]) + 1
	# Braises et fumée chaude le long de la crevasse, à des distances qui tournent (sans tirage)
	cfg["ember_t"] = float(cfg["ember_t"]) - delta
	if float(cfg["ember_t"]) > 0.0:
		return
	cfg["ember_t"] = float(cfg["ember_every"])
	var k := int(cfg["ember_k"])
	cfg["ember_k"] = k + 1
	var z2 := fposmod(float(k) * 0.618034, 1.0) * length * reach
	var at2 := root.to_global(Vector3(axis_at(offs, z2, length), 0.1, z2))
	FxBursts.emit(root.get_parent(), FxBursts.EMBERS, at2, Vector3.UP, molten.lightened(0.2), 6, 1.2, 1.0, 0.9)
	if k % 4 == 0:
		FxBursts.emit(root.get_parent(), FxBursts.SMOKE, at2 + Vector3(0.0, 0.35, 0.0), Vector3.UP,
				Color(0.1, 0.085, 0.08, 0.55), 2, 0.7, 0.8, 1.0)


## Place les dalles : enfouies avant le front, dressées et inclinées vers l'extérieur après son passage.
static func _place_slabs(root: Node3D, t: float, heat: float, rush: float) -> void:
	var mmi := root.get_node_or_null("Dalles") as MultiMeshInstance3D
	if mmi == null:
		return
	var cfg: Dictionary = root.get_meta(META)
	var length := float(cfg["length"])
	var width := float(cfg["width"])
	var offs: PackedFloat32Array = cfg["offs"]
	var size: Array = cfg["slab_size"]
	var rise_h := float(cfg["slab_rise"])
	var slabs: Array = cfg["slabs"]
	var mm := mmi.multimesh
	for i in slabs.size():
		var s: Dictionary = slabs[i]
		var z := float(s["z"])
		var since := t - rush * z / maxf(length, 0.01)
		var up := slab_rise(since, float(cfg["slab_rise_time"]), heat, float(cfg["sink_from_heat"]))
		var side := float(s["side"])
		var sc := float(s["scale"])
		# Plaque à plat (taille [long, large, épaisse]) posée au bord de la crevasse ouverte (≈ 0,36 demi-largeur de
		# zone, comme le shader) ; le front la soulève par son bord intérieur (côté lave), le bord extérieur reste au sol
		var across := float(size[1]) * sc
		var x := axis_at(offs, z, length) + side * (width * 0.5 * 0.36 + across * 0.5)
		var b := Basis.IDENTITY
		b = b.rotated(Vector3.FORWARD, side * float(s["tilt"]) * maxf(up, 0.0))
		b = b.rotated(Vector3.UP, float(s["yaw"]))
		b = b.scaled_local(Vector3(across, float(size[2]) * sc, float(size[0]) * sc))
		var y := -float(size[2]) * sc + rise_h * up * sc
		mm.set_instance_transform(i, Transform3D(b, Vector3(x, y, z)))
		mm.set_instance_custom_data(i, Color(clampf(up, 0.0, 1.0), 0.0, 0.0, 0.0))
	var rm := mmi.material_override as ShaderMaterial
	if rm != null:
		rm.set_shader_parameter("heat", heat)


static func _scar(root: Node3D) -> ShaderMaterial:
	if not is_instance_valid(root):
		return null
	var scar := root.get_node_or_null("Cicatrice") as MeshInstance3D
	return scar.material_override as ShaderMaterial if scar != null else null


## Matière de roche des dalles : pierre de l'arène en triplanaire, dessous qui rougeoit (`glow`).
static func rock_material(tint: Color, glow: Color) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = ROCK_SHADER
	m.set_shader_parameter("stone_tex", STONE_TEX)
	m.set_shader_parameter("tint", tint)
	m.set_shader_parameter("glow", glow)
	m.set_shader_parameter("heat_from_custom", 1.0)
	return m


## Dalle de roche : un bloc aux coins décalés et aux faces planes (cube unité, coins hachés), partagé par toutes.
static func slab_mesh() -> ArrayMesh:
	if _slab_mesh == null:
		_slab_mesh = RockMesh.box(0.18, 41.0)
	return _slab_mesh
