extends RefCounted
## Effets de Brèche, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très différents entre
## chaque personnage », plus de cercles ni d'éclairs génériques au sol). Langage visuel propre : **la Faille et la pierre**.
## L'espace se déchire à la verticale (fentes au cœur noir, bords violets), le sol se soulève en pics de pierre ivoire
## veinés de violet, des éclats flottent un instant comme privés de pesanteur, la garde est un mur de blocs de lumière.
## Formes : verticales, anguleuses, massives (le rempart), à l'opposé des courbes de Sévère et des coupes du Fantassin.
## Présentation seulement (ADR-0005). Réglages : `assets/data/heroes/breche.json` > `vfx`.
##
## Exemple :
##   BrecheFx.wave(get_parent(), centre, 3.0, 0.3)       # onde de convergence des remparts
##   var mur := BrecheFx.guard(joueur, sens)             # garde (à fermer avec close_guard)

const RIFT_SHADER := preload("res://assets/shaders/fx_rift_tear.gdshader")
const BARRIER_SHADER := preload("res://assets/shaders/fx_barrier.gdshader")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")

const VIOLET := Color(0.7, 0.39, 1.0)
const IVORY := Color(0.78, 0.74, 0.66)

static var _count := 0
static var _quad: QuadMesh
static var _spike_meshes: Array[CylinderMesh] = []
static var _stone_mat: StandardMaterial3D
static var _chip: BoxMesh


## Rendu « peint » actif (options vidéo) : sinon le jeu garde les anciens effets, pour comparer.
static func enabled(tree_node: Node) -> bool:
	if tree_node == null or not tree_node.is_inside_tree():
		return true
	var settings := tree_node.get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return not (v is Dictionary and int((v as Dictionary).get("render_look", 1)) == 0)


static func cfg() -> Dictionary:
	return GameData.get_domain("hero_breche").get("vfx", {})


# --- Briques -------------------------------------------------------------------------------------------------------

## Déchirure verticale de la Faille, pied à `pos`.
static func rift(parent: Node, pos: Vector3, height: float, width: float, life: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_count += 1
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _quad
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.extra_cull_margin = height + width
	var mat := ShaderMaterial.new()
	mat.shader = RIFT_SHADER
	mat.set_shader_parameter("height", height)
	mat.set_shader_parameter("width", width)
	mat.set_shader_parameter("seed", float(_count % 23) * 2.7)
	mat.set_shader_parameter("energy", float(cfg().get("rift_energy", 3.0)))
	mi.material_override = mat
	parent.add_child(mi)
	mi.global_position = pos
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(mi.queue_free)


## Pic de pierre qui jaillit du sol à `pos`, incliné vers `out`, haut de `height` m ; il retombe après `hold` s.
## Vrai volume éclairé par la scène (ivoire veiné de violet).
static func spike(parent: Node, pos: Vector3, out: Vector3, height: float, hold := 0.35, delay := 0.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_prepare()
	_count += 1
	var mi := MeshInstance3D.new()
	mi.mesh = _spike_meshes[_count % _spike_meshes.size()]
	mi.material_override = _stone_mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	parent.add_child(mi)
	var flat := Vector3(out.x, 0.0, out.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var axis := flat.cross(Vector3.UP).normalized()
	var tilt := deg_to_rad(lerpf(12.0, 32.0, _h(_count, 0)))
	var spin := _h(_count, 1) * TAU
	var basis := Basis(axis, -tilt) * Basis(Vector3.UP, spin)
	var s := height / 1.2
	var buried := pos - Vector3.UP * height * 0.55
	var up := pos + Vector3.UP * height * 0.12
	mi.global_transform = Transform3D(basis.scaled(Vector3(s, s, s)), buried)
	mi.scale = Vector3(s, s * 0.05, s)
	var tw := mi.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
	tw.set_parallel()
	tw.tween_property(mi, "global_position", up, 0.09).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tw.tween_property(mi, "scale", Vector3(s, s, s), 0.09).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tw.chain().tween_interval(hold)
	tw.chain().tween_property(mi, "global_position", buried, 0.3).set_ease(Tween.EASE_IN)
	tw.chain().tween_callback(mi.queue_free)


## Éclats de pierre ivoire qui montent lentement et flottent (la Faille annule la pesanteur), puis s'effacent.
static func float_chips(parent: Node, center: Vector3, count: int, radius: float, life := 1.0) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	_prepare()
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0)) / float(count)
		var p0 := center + Vector3(cos(a), 0.05, sin(a)) * radius * lerpf(0.3, 1.0, _h(_count, 1))
		var mi := MeshInstance3D.new()
		mi.mesh = _chip
		mi.material_override = _stone_mat
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		parent.add_child(mi)
		mi.global_position = p0
		var sz := lerpf(0.06, 0.16, _h(_count, 2))
		mi.scale = Vector3.ONE * sz
		var rise := Vector3.UP * lerpf(0.8, 1.8, _h(_count, 3))
		var spin := Vector3(_h(_count, 4), _h(_count, 5), _h(_count, 6)) * 3.0
		var l := life * lerpf(0.8, 1.2, _h(_count, 7))
		var tw := mi.create_tween().set_parallel()
		tw.tween_property(mi, "global_position", p0 + rise, l).set_trans(Tween.TRANS_QUINT).set_ease(Tween.EASE_OUT)
		tw.tween_property(mi, "rotation", spin, l)
		tw.tween_property(mi, "scale", Vector3.ZERO, l * 0.3).set_delay(l * 0.7)
		tw.chain().tween_callback(mi.queue_free)


# --- Pièces du kit -------------------------------------------------------------------------------------------------

## Onde de Faille (convergence des remparts, Bélier, chute du rempart, Citadelle) : couronnes successives de pics
## de pierre qui sortent du centre vers le bord pendant `duration`, déchirures, poussière, éclats flottants.
## `power` 0..1 (part de fractures de l'ancien effet) règle la taille.
static func wave(parent: Node, center: Vector3, radius: float, duration: float, power := 0.5) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var w: Dictionary = cfg().get("wave", {})
	var rings := maxi(int(ceil(radius / float(w.get("ring_spacing", 1.0)))), 1)
	var h := float(w.get("spike_height", 1.1)) * lerpf(0.8, 1.4, power)
	# Plafond de pics par onde (la Citadelle couvre plusieurs mètres) : on espace les pics plutôt que d'en ajouter
	var spacing := maxf(float(w.get("spike_spacing", 0.9)), TAU * radius * (float(rings) + 1.0) * 0.5 / float(w.get("max_spikes", 56)))
	for r in rings:
		var rr := radius * (float(r) + 1.0) / float(rings)
		var n := maxi(int(TAU * rr / spacing), 4)
		for i in n:
			_count += 1
			var a := TAU * (float(i) + _h(_count, 0) * 0.6) / float(n)
			var dir := Vector3(cos(a), 0.0, sin(a))
			spike(parent, center + dir * rr, dir, h * lerpf(0.7, 1.1, _h(_count, 1)) * lerpf(1.0, 0.7, float(r) / float(rings)),
				float(w.get("hold_s", 0.3)), duration * float(r) / float(rings))
	var tears := int(w.get("rifts", 3)) + int(power * 3.0)
	for i in tears:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 2)) / float(tears)
		rift(parent, center + Vector3(cos(a), 0.0, sin(a)) * radius * 0.5, h * 2.0, 0.9, 0.55)
	FantassinFx.dust(parent, center, int(w.get("dust", 6)), radius * 0.7, 1.0, 0.8)
	float_chips(parent, center, int(w.get("chips", 10)), radius * 0.8, 1.1)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.0, VIOLET, float(w.get("light_energy", 3.0)) * lerpf(0.7, 1.3, power),
		radius * 2.2, 0.3)


## Pics en ligne (chute du rempart, poussée chargée) de `start` sur `length` m.
static func spike_line(parent: Node, start: Vector3, dir: Vector3, length: float, duration := 0.25) -> void:
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var side := flat.cross(Vector3.UP)
	var n := maxi(int(length / 0.7), 2)
	for i in n:
		_count += 1
		var t := (float(i) + 0.5) / float(n)
		var p := start + flat * length * t + side * (_h(_count, 0) - 0.5) * 0.6
		spike(parent, p, (flat + side * (_h(_count, 1) - 0.5)).normalized(), lerpf(0.9, 1.4, _h(_count, 2)), 0.3, duration * t)
	rift(parent, start + flat * length * 0.6, 2.2, 0.9, 0.5)
	FantassinFx.dust(parent, start + flat * length * 0.5, 4, length * 0.4, 0.9, 0.7)


## Poussée chargée : éventail de pics devant lui.
static func push_cone(parent: Node, origin: Vector3, dir: Vector3, reach: float, half_deg: float) -> void:
	for k in 3:
		var d := dir.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, float(k) / 2.0) * 0.7))
		spike_line(parent, origin + d * 0.6, d, reach, 0.22)
	HitImpact.flash_light(parent, origin + dir * reach * 0.5 + Vector3.UP, VIOLET, 2.5, reach * 1.5, 0.25)


## Touche du Bélier (dash) : déchirure sur la cible et éclats.
static func ram_hit(parent: Node, pos: Vector3) -> void:
	rift(parent, pos, 1.8, 0.8, 0.4)
	float_chips(parent, pos, 5, 0.5, 0.8)
	ImpactSparks.spawn(parent, pos + Vector3.UP * 0.9, Vector3.UP, VIOLET.lightened(0.4), 8, 6.0, 0.3, 1.0)


## Coup de rempart (combo) : la pierre frappe, éclats et poussière au point de frappe.
static func swing(parent: Node, at: Vector3, dir: Vector3, finisher: bool) -> void:
	FantassinFx.dust(parent, at, 2 if not finisher else 4, 0.5, 0.7, 0.5)
	float_chips(parent, at, 4 if not finisher else 8, 0.6, 0.7)


## Traînée du rempart lancé : sillage violet et poussière de pierre (appelée à chaque pas de vol).
static func rempart_trail(parent: Node, from: Vector3, to: Vector3) -> void:
	Fx.streak(parent, from, to, Color(VIOLET, 0.55), 0.18, 0.22)


## Garde posée : mur de blocs de lumière en arc devant Brèche (suit le héros). Renvoie le mur (à fermer).
static func guard(holder: Node3D, facing: Vector3) -> MeshInstance3D:
	if holder == null or not holder.is_inside_tree():
		return null
	var g: Dictionary = cfg().get("guard", {})
	var mesh := CylinderMesh.new()
	mesh.top_radius = float(g.get("radius", 1.25))
	mesh.bottom_radius = mesh.top_radius
	mesh.height = float(g.get("height", 2.1))
	mesh.cap_top = false
	mesh.cap_bottom = false
	mesh.radial_segments = 32
	var mi := MeshInstance3D.new()
	mi.name = "GardeFaille"
	mi.mesh = mesh
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = BARRIER_SHADER
	mat.set_shader_parameter("facing", facing)
	mi.material_override = mat
	holder.add_child(mi)
	mi.position = Vector3.UP * mesh.height * 0.5
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("open", v), 0.0, 1.0, 0.14)
	float_chips(holder.get_parent(), holder.global_position, 6, 1.1, 0.9)
	return mi


## Oriente le mur de garde vers `facing` (appelé quand le héros tourne).
static func face_guard(wall: MeshInstance3D, facing: Vector3) -> void:
	if wall != null and is_instance_valid(wall):
		(wall.material_override as ShaderMaterial).set_shader_parameter("facing", facing)


## Coup encaissé en garde : le mur s'illumine ; `perfect` : parade parfaite (plus fort, déchirure).
static func guard_hit(wall: MeshInstance3D, perfect: bool) -> void:
	if wall == null or not is_instance_valid(wall):
		return
	var mat := wall.material_override as ShaderMaterial
	var tw := wall.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("hit", v), 1.5 if perfect else 1.0, 0.0, 0.3)
	if perfect:
		var holder := wall.get_parent() as Node3D
		rift(holder.get_parent(), holder.global_position + Vector3.UP * 0.1, 2.6, 1.2, 0.45)


## Ferme le mur : il redescend dans le sol.
static func close_guard(wall: MeshInstance3D) -> void:
	if wall == null or not is_instance_valid(wall):
		return
	var mat := wall.material_override as ShaderMaterial
	var tw := wall.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("open", v), 1.0, 0.0, 0.16)
	tw.tween_callback(wall.queue_free)


## Ultime « Citadelle de Faille », préparation : déchirures autour de lui, éclats qui s'élèvent.
static func citadel_windup(parent: Node, center: Vector3, duration: float) -> void:
	for i in 4:
		var a := TAU * (float(i) + 0.125) / 4.0
		rift(parent, center + Vector3(cos(a), 0.0, sin(a)) * 1.6, 2.8, 1.0, duration + 0.3)
	float_chips(parent, center, 14, 1.8, duration + 0.6)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.4, VIOLET, 2.0, 5.0, duration)


static func _prepare() -> void:
	if not _spike_meshes.is_empty():
		return
	for i in 3:
		var m := CylinderMesh.new()
		m.top_radius = 0.0
		m.bottom_radius = [0.22, 0.28, 0.18][i]
		m.height = 1.2
		m.radial_segments = [4, 5, 6][i]
		m.rings = 1
		_spike_meshes.append(m)
	_stone_mat = StandardMaterial3D.new()
	# Pierre de la cour (gris chaud, pas blanc pur) ; la lueur violette vient du liseré, pas de toute la surface
	_stone_mat.albedo_color = Color(0.42, 0.4, 0.38)
	_stone_mat.roughness = 0.9
	_stone_mat.emission_enabled = true
	_stone_mat.emission = VIOLET
	_stone_mat.emission_energy_multiplier = 0.12
	_stone_mat.rim_enabled = true
	_stone_mat.rim = 0.8
	_stone_mat.rim_tint = 0.7
	_chip = BoxMesh.new()
	_chip.size = Vector3(1.0, 0.7, 0.8)


static func _h(n: int, k: int) -> float:
	return fposmod(sin(float(n * 131 + k * 17)) * 43758.5453, 1.0)
