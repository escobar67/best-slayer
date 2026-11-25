extends RefCounted
## Effets de Brèche, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très différents entre
## chaque personnage », plus de cercles ni d'éclairs génériques au sol). Langage visuel propre : **la Faille et la pierre**.
## L'espace se déchire à la verticale (fentes au cœur noir, bords violets), le sol se soulève en pics de pierre ivoire
## veinés de violet, des éclats flottent un instant comme privés de pesanteur, la garde est un mur de blocs de lumière.
## Formes : verticales, anguleuses, massives (le rempart), à l'opposé des courbes de Sévère et des coupes du Fantassin.
## Présentation seulement (ADR-0005). Réglages : `assets/data/heroes/breche.json` > `vfx`.
##
## **Attaques AAA (2026-11-25, `vfx > style` = "aaa", valeur par défaut)** : la pierre qui se soulève EN VOLUME.
## Éclats de basalte facettés aux veines violettes qui jaillissent le long de fissures rayonnantes (jamais en anneau),
## dalles du sol qui basculent, déchirures de Faille en fuseau plein au cœur de vide, traînes de vide en tube derrière
## les remparts lancés et le Bélier, front d'énergie violette en volume (croissant plein) au coup, à la poussée et à
## la ruée, onde de choc qui déforme l'image, poussière, débris, éclats qui flottent. Garde : un mur de dalles de
## pierre qui sort du sol devant elle. Citadelle : six piliers de basalte se dressent autour d'elle, puis la terre
## se fend jusqu'au bord de la vague. "peint" rend les effets du 2026-11-22 pour comparer.
##
## Exemple :
##   BrecheFx.wave(get_parent(), centre, 3.0, 0.3)       # onde de convergence des remparts
##   var mur := BrecheFx.guard(joueur, sens)             # garde (à fermer avec close_guard)

const RIFT_SHADER := preload("res://assets/shaders/fx_rift_tear.gdshader")
const STONE_SHADER := preload("res://assets/shaders/fx_faille_stone.gdshader")
const VOID_SHADER := preload("res://assets/shaders/fx_faille_void.gdshader")
const VOLUME_SHADER := preload("res://assets/shaders/fx_energy_volume.gdshader")
const TRAIL_SHADER := preload("res://assets/shaders/fx_energy_trail.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxTrail := preload("res://src/vfx/aaa/fx_trail.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const BARRIER_SHADER := preload("res://assets/shaders/fx_barrier.gdshader")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")

const VIOLET := Color(0.7, 0.39, 1.0)
const IVORY := Color(0.78, 0.74, 0.66)
## Rampe AAA de Brèche (2026-11-25) : fond violet profond → violet de la Faille (VIOLET) → lilas pâle (cœur)
const DEEP := Color(0.16, 0.02, 0.34)
const LILAC := Color(0.93, 0.84, 1.0)
## Poussière de pierre (gris froid, à peine violet) et teinte des débris
const DUST := Color(0.46, 0.43, 0.5)
const ROCK := Color(0.2, 0.19, 0.22)

static var _count := 0
static var _quad: QuadMesh
static var _spike_meshes: Array[CylinderMesh] = []
static var _stone_mat: StandardMaterial3D
static var _chip: BoxMesh
static var _stone_aaa: ShaderMaterial
static var _void_trail: ShaderMaterial
static var _energy_trail: ShaderMaterial
## Blocs de pierre AAA vivants (plafond `vfx > aaa > max_stones`, divisé par deux en qualité d'effets basse)
static var _stones_alive := 0
static var _spur_window_ms := -100000
static var _spurs_in_window := 0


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
	if aaa():
		rift_aaa(parent, pos, height, width, life)
		return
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
	if aaa():
		stone_chips(parent, center, count, radius, life)
		return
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
	if aaa():
		erupt(parent, center, radius, duration, power)
		return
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
	if aaa():
		fracture(parent, start, dir, length, duration, 1.0, true)
		return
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
	if aaa():
		_push_aaa(parent, origin, dir, reach, half_deg)
		return
	for k in 3:
		var d := dir.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, float(k) / 2.0) * 0.7))
		spike_line(parent, origin + d * 0.6, d, reach, 0.22)
	HitImpact.flash_light(parent, origin + dir * reach * 0.5 + Vector3.UP, VIOLET, 2.5, reach * 1.5, 0.25)


## Touche du Bélier (dash) : déchirure sur la cible et éclats.
static func ram_hit(parent: Node, pos: Vector3) -> void:
	if aaa():
		rempart_hit(parent, pos, Vector3.ZERO, true)
		return
	rift(parent, pos, 1.8, 0.8, 0.4)
	float_chips(parent, pos, 5, 0.5, 0.8)
	ImpactSparks.spawn(parent, pos + Vector3.UP * 0.9, Vector3.UP, VIOLET.lightened(0.4), 8, 6.0, 0.3, 1.0)


## Coup de rempart (combo) : la pierre frappe, éclats et poussière au point de frappe.
static func swing(parent: Node, at: Vector3, dir: Vector3, finisher: bool) -> void:
	if aaa():
		_swing_aaa(parent, at, dir, finisher)
		return
	FantassinFx.dust(parent, at, 2 if not finisher else 4, 0.5, 0.7, 0.5)
	float_chips(parent, at, 4 if not finisher else 8, 0.6, 0.7)


## Traînée du rempart lancé : sillage violet et poussière de pierre (appelée à chaque pas de vol).
static func rempart_trail(parent: Node, from: Vector3, to: Vector3) -> void:
	if aaa():
		return   # la traîne de vide en tube suit le rempart (rempart_launch)
	Fx.streak(parent, from, to, Color(VIOLET, 0.55), 0.18, 0.22)


## Garde posée : mur de blocs de lumière en arc devant Brèche (suit le héros). Renvoie le mur (à fermer).
static func guard(holder: Node3D, facing: Vector3) -> MeshInstance3D:
	if aaa():
		return _guard_aaa(holder, facing)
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
	if wall != null and is_instance_valid(wall) and wall.has_meta(&"aaa_guard"):
		_face(wall, facing)
		return
	if wall != null and is_instance_valid(wall):
		(wall.material_override as ShaderMaterial).set_shader_parameter("facing", facing)


## Coup encaissé en garde : le mur s'illumine ; `perfect` : parade parfaite (plus fort, déchirure).
static func guard_hit(wall: MeshInstance3D, perfect: bool) -> void:
	if wall != null and is_instance_valid(wall) and wall.has_meta(&"aaa_guard"):
		_guard_hit_aaa(wall, perfect)
		return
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
	if wall != null and is_instance_valid(wall) and wall.has_meta(&"aaa_guard"):
		_close_guard_aaa(wall)
		return
	if wall == null or not is_instance_valid(wall):
		return
	var mat := wall.material_override as ShaderMaterial
	var tw := wall.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("open", v), 1.0, 0.0, 0.16)
	tw.tween_callback(wall.queue_free)


## Ultime « Citadelle de Faille », préparation : déchirures autour de lui, éclats qui s'élèvent.
static func citadel_windup(parent: Node, center: Vector3, duration: float) -> void:
	if aaa():
		_citadel_aaa(parent, center, duration)
		return
	for i in 4:
		var a := TAU * (float(i) + 0.125) / 4.0
		rift(parent, center + Vector3(cos(a), 0.0, sin(a)) * 1.6, 2.8, 1.0, duration + 0.3)
	float_chips(parent, center, 14, 1.8, duration + 0.6)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.4, VIOLET, 2.0, 5.0, duration)


# --- Attaques AAA (2026-11-25) --------------------------------------------------------------------------------------

## Rendu AAA (`vfx > style` = "aaa", valeur par défaut) ; "peint" rend les effets du 2026-11-22 pour comparer.
static func aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


static func _a() -> Dictionary:
	return cfg().get("aaa", {})


## Éclat de basalte EN VOLUME qui jaillit du sol à `pos`, penché vers `out`, haut de `height` m : il surgit avec un
## léger dépassement, ses veines violettes brûlent puis refroidissent, il tient `hold` s puis s'enfonce. Plafonné
## (`max_stones`) : au-delà, l'éclat est omis. Renvoie le nœud (null si omis).
static func shard(parent: Node, pos: Vector3, out: Vector3, height: float, hold := 0.35, delay := 0.0,
		tilt_deg := -1.0) -> MeshInstance3D:
	var mi := _stone_node(parent)
	if mi == null:
		return null
	mi.mesh = FxMeshes.rock_shard(1.0, 1.0, 5 + _count % 3, _count % 6)
	var flat := Vector3(out.x, 0.0, out.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var axis := flat.cross(Vector3.UP).normalized()
	var tilt := deg_to_rad(tilt_deg if tilt_deg >= 0.0 else lerpf(10.0, 30.0, _h(_count, 0)))
	var radius := height * float(_a().get("shard_girth", 0.24)) * lerpf(0.8, 1.2, _h(_count, 1))
	var rot := Basis(axis, -tilt) * Basis(Vector3.UP, _h(_count, 2) * TAU)
	var basis := Basis(rot.x * radius, rot.y * height, rot.z * radius)
	var up := pos
	var buried := pos - (basis * Vector3.UP).normalized() * height * 1.05
	mi.global_transform = Transform3D(basis, buried)
	mi.visible = delay <= 0.0
	var tw := mi.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
		tw.tween_callback(mi.show)
	tw.tween_property(mi, "global_position", up, float(_a().get("rise_s", 0.085))).set_trans(Tween.TRANS_BACK) \
		.set_ease(Tween.EASE_OUT)
	tw.parallel().tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("glow", v), 1.3,
		float(_a().get("glow_rest", 0.5)), hold + 0.25)
	tw.tween_interval(hold)
	tw.tween_property(mi, "global_position", buried, float(_a().get("sink_s", 0.32))).set_ease(Tween.EASE_IN) \
		.set_trans(Tween.TRANS_QUAD)
	tw.tween_callback(mi.queue_free)
	return mi


## Dalle du sol qui se soulève et bascule (penchée vers `out`) autour d'un impact, puis retombe et s'enfonce.
static func slab(parent: Node, pos: Vector3, out: Vector3, size: float, hold := 0.4, delay := 0.0) -> MeshInstance3D:
	var mi := _stone_node(parent)
	if mi == null:
		return null
	mi.mesh = FxMeshes.rock_slab(1.0, 0.22, _count % 4)
	var flat := Vector3(out.x, 0.0, out.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var axis := flat.cross(Vector3.UP).normalized()
	var tilt := deg_to_rad(lerpf(22.0, 48.0, _h(_count, 3)))
	var basis := (Basis(axis, tilt) * Basis(Vector3.UP, _h(_count, 4) * TAU)).scaled(Vector3.ONE * size)
	var low := pos - Vector3.UP * size * 0.3
	var lifted := pos + Vector3.UP * size * lerpf(0.12, 0.28, _h(_count, 5)) + flat * size * 0.15
	mi.global_transform = Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * size), low)
	mi.visible = delay <= 0.0
	var tw := mi.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
		tw.tween_callback(mi.show)
	var t_rise := float(_a().get("rise_s", 0.085)) * 1.4
	tw.tween_property(mi, "global_transform", Transform3D(basis, lifted), t_rise).set_trans(Tween.TRANS_BACK) \
		.set_ease(Tween.EASE_OUT)
	tw.parallel().tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("glow", v), 1.1, 0.15,
		hold + 0.2)
	tw.tween_interval(hold)
	tw.tween_property(mi, "global_transform", Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * size), low),
		float(_a().get("sink_s", 0.32))).set_ease(Tween.EASE_IN)
	tw.tween_callback(mi.queue_free)
	return mi


## Éclats de pierre facettés qui montent lentement en tournant et flottent (la Faille annule la pesanteur).
static func stone_chips(parent: Node, center: Vector3, count: int, radius: float, life := 1.0) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	for i in count:
		var mi := _stone_node(parent)
		if mi == null:
			return
		mi.mesh = FxMeshes.rock_shard(1.0, 1.0, 5, _count % 6)
		var a := TAU * (float(i) + _h(_count, 0)) / float(count)
		var p0 := center + Vector3(cos(a), 0.1, sin(a)) * radius * lerpf(0.3, 1.0, _h(_count, 1))
		var sz := lerpf(0.07, 0.16, _h(_count, 2))
		mi.global_position = p0
		mi.scale = Vector3(sz, sz * 1.5, sz)
		mi.set_instance_shader_parameter("glow", 1.2)
		var rise := Vector3.UP * lerpf(0.7, 1.6, _h(_count, 3))
		var spin := Vector3(_h(_count, 4), _h(_count, 5), _h(_count, 6)) * 4.0
		var l := life * lerpf(0.8, 1.2, _h(_count, 7))
		var tw := mi.create_tween().set_parallel()
		tw.tween_property(mi, "global_position", p0 + rise, l).set_trans(Tween.TRANS_QUINT).set_ease(Tween.EASE_OUT)
		tw.tween_property(mi, "rotation", spin, l)
		tw.tween_property(mi, "scale", Vector3.ZERO, l * 0.3).set_delay(l * 0.7)
		tw.chain().tween_callback(mi.queue_free)


## Déchirure de Faille EN VOLUME : fuseau vertical brisé au cœur de vide et aux lèvres violettes, pied à `pos`.
static func rift_aaa(parent: Node, pos: Vector3, height: float, width: float, life: float) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	_count += 1
	var mi := MeshInstance3D.new()
	mi.mesh = FxMeshes.rift_volume(1.0, 1.0, _count % 5)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = VOID_SHADER
	mat.set_shader_parameter("noise_tex", NOISE_TEX)
	mat.set_shader_parameter("energy", float(_a().get("rift_energy", 3.2)))
	mat.set_shader_parameter("seed", float(_count % 19) * 1.9)
	mat.set_shader_parameter("void_opacity", float(_a().get("rift_void_opacity", 0.6)))
	mi.material_override = mat
	parent.add_child(mi)
	var w := width * float(_a().get("rift_width_scale", 0.7))
	mi.global_transform = Transform3D(Basis(Vector3.UP, _h(_count, 8) * TAU).scaled(Vector3(w, height, w)),
		pos - Vector3.UP * 0.05)
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.1))
	tw.tween_callback(mi.queue_free)
	return mi


## Fissure qui court au sol de `start` sur `length` m dans `dir` : un fil de Faille incandescent couché au ras du sol
## et des éclats de basalte qui jaillissent l'un après l'autre (`duration` s pour toute la longueur), plus grands au
## départ. `line` : poussière et dalles le long du trajet (chute du rempart).
static func fracture(parent: Node, start: Vector3, dir: Vector3, length: float, duration := 0.25, scale := 1.0,
		line := false, min_spacing := 0.0, delay := 0.0) -> void:
	if parent == null or not parent.is_inside_tree() or length <= 0.05:
		return
	var k: Dictionary = _a().get("fracture", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var side := flat.cross(Vector3.UP)
	_crack(parent, start, flat, length, duration, delay)
	var spacing := maxf(float(k.get("spacing", 0.55)), min_spacing)
	var n := maxi(int(length / spacing), 1)
	var h0 := float(k.get("height", 1.0)) * scale
	for i in n:
		_count += 1
		var t := (float(i) + 0.5) / float(n)
		var jitter := side * (_h(_count, 0) - 0.5) * 0.7
		var p := start + flat * length * (t + (_h(_count, 3) - 0.5) * 0.6 / float(n)) + jitter
		var lean := (flat + side * (_h(_count, 1) - 0.5) * 0.8).normalized()
		# Hauteurs très inégales (0,4 à 1,6 × la base) : une rangée régulière relirait comme une couronne
		shard(parent, p, lean, h0 * lerpf(1.0, 0.6, t) * lerpf(0.4, 1.6, _h(_count, 2) * _h(_count, 2)),
			float(k.get("hold_s", 0.32)), delay + duration * t)
	if line:
		for i in 2:
			slab(parent, start + flat * length * (0.35 + 0.4 * float(i)) + side * (0.7 if i == 0 else -0.7),
				side * (1.0 if i == 0 else -1.0), 0.7, 0.4, duration * (0.35 + 0.4 * float(i)))
		FxBursts.emit(parent, FxBursts.SMOKE, start + flat * length * 0.5, Vector3.UP, DUST, 4, 0.8, 1.0)
		FxBursts.emit(parent, FxBursts.DEBRIS, start + flat * length * 0.3, flat + Vector3.UP, ROCK, 8, 0.8)


## Éruption de la Faille (convergence des remparts, attaque en dash, chute du rempart, Citadelle) : la terre se fend
## en 5 à 8 fissures RAYONNANTES (jamais un anneau) le long desquelles les éclats jaillissent du centre vers le bord
## en `duration` s, dalles qui basculent entre les fissures, déchirure au centre (coups lourds), onde de choc qui
## déforme l'image, poussière, débris, éclats qui flottent et éclat de lumière. `power` 0..1 règle la taille.
static func erupt(parent: Node, center: Vector3, radius: float, duration: float, power := 0.5) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("erupt", {})
	var rays := int(lerpf(float(k.get("rays_min", 5)), float(k.get("rays_max", 8)), clampf(power, 0.0, 1.0)))
	var h := float(k.get("shard_height", 0.95)) * lerpf(0.8, 1.35, power)
	var r0 := float(k.get("inner_gap", 0.45))
	_count += 1
	var turn := _h(_count, 3) * TAU
	# Budget : les éclats de toutes les fissures tiennent dans les deux tiers des blocs encore libres (la Citadelle
	# couvre 8 m) ; on espace les éclats plutôt que de laisser les dernières fissures vides
	var free_stones := maxi(_stone_cap(parent) - _stones_alive, 8)
	# Grandes ondes : les fissures tournées vers la caméra s'arrêtent à mi-course (des blocs au premier plan
	# masqueraient l'héroïne et la mêlée ; caméra locale, présentation seulement)
	var to_cam := Vector3.ZERO
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	var big := radius > float(k.get("near_camera_radius", 4.0))
	if cam != null:
		to_cam = Vector3(cam.global_position.x - center.x, 0.0, cam.global_position.z - center.z).normalized()
	var min_spacing := float(rays) * maxf(radius - r0, 0.3) / (float(free_stones) * 0.66)
	for i in rays:
		_count += 1
		var a := turn + TAU * (float(i) + (_h(_count, 0) - 0.5) * 0.55) / float(rays)
		var d := Vector3(cos(a), 0.0, sin(a))
		# Longueur et départ propres à chaque fissure : le front des éclats n'avance jamais en cercle
		var reach := radius * lerpf(0.55, 1.0, _h(_count, 1))
		var ray_h := h
		if big and to_cam != Vector3.ZERO and d.dot(to_cam) > float(k.get("near_camera_dot", 0.2)):
			reach *= float(k.get("near_camera_reach", 0.45))
			ray_h = minf(h, float(k.get("near_camera_height", 0.8)))
		var lag := duration * float(k.get("ray_lag", 0.5)) * _h(_count, 4)
		fracture(parent, center + d * r0, d, maxf(reach - r0, 0.3), duration * lerpf(0.7, 1.3, _h(_count, 5)),
			ray_h / float(_a().get("fracture", {}).get("height", 1.0)), false, min_spacing, lag)
		# Dalle soulevée entre deux fissures
		if i % 2 == 0 or power >= 0.9:
			var b := a + PI / float(rays)
			var e := Vector3(cos(b), 0.0, sin(b))
			slab(parent, center + e * radius * lerpf(0.4, 0.65, _h(_count, 2)), e, lerpf(0.6, 0.95, power),
				0.42, duration * 0.45)
	if power >= float(k.get("rift_min_power", 0.25)):
		# Déchirure décalée à l'opposé de la caméra : elle ne se plante jamais entre la caméra et la mêlée
		var rift_at := center - to_cam * minf(radius * 0.3, 1.4) if to_cam != Vector3.ZERO else center
		rift_aaa(parent, rift_at, float(k.get("rift_height", 2.3)) * lerpf(0.8, 1.2, power), 1.0,
			float(k.get("rift_life_s", 0.55)))
	FxShock.spawn(parent, center, radius * float(k.get("shock_scale", 1.15)), float(k.get("shock_life_s", 0.45)),
		lerpf(0.7, 1.4, power), DUST)
	FxBursts.emit(parent, FxBursts.SMOKE, center + Vector3.UP * 0.2, Vector3.UP, DUST, int(k.get("dust", 6)),
		1.0 + power, 1.0 + power * 0.6)
	FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3.UP * 0.2, Vector3.UP, ROCK, int(k.get("debris", 12)),
		0.9 + power * 0.5, 1.4)
	FxBursts.emit(parent, FxBursts.SPARKS, center + Vector3.UP * 0.5, Vector3.UP, VIOLET.lerp(LILAC, 0.35),
		int(k.get("sparks", 14)), 0.8, 1.0)
	stone_chips(parent, center, int(k.get("chips", 8)) + int(power * 4.0), radius * 0.7, 1.1)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.0, VIOLET, float(k.get("light_energy", 3.2)) \
		* lerpf(0.7, 1.3, power), radius * 2.2, 0.32)


## Coup du combo (AAA) : lumière brève du geste ; le coup de poing d'énergie et le sillage de pierre partent avec
## chaque rempart (`rempart_launch`), sur ses côtés, là où la caméra les voit.
static func _swing_aaa(parent: Node, at: Vector3, dir: Vector3, finisher: bool) -> void:
	# Le coup de poing d'énergie part avec chaque rempart (rempart_launch) ; ici, la lumière brève du geste
	var k: Dictionary = _a().get("swing", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var hand := at - flat * float(k.get("back", 0.9)) + Vector3.UP * float(k.get("height", 1.2))
	HitImpact.flash_light(parent, hand, VIOLET, float(k.get("light_energy", 1.4)) * (1.4 if finisher else 1.0), 3.5, 0.14)
	if finisher:
		FxBursts.emit(parent, FxBursts.EMBERS, hand, Vector3.UP, VIOLET, 10, 1.2)


## Rempart lancé (combo, compétence) : il **laboure le sol** — une fissure court sous lui de `start` à `end` en
## `outbound` s et la pierre se soulève dans son sillage (lisible depuis la caméra : les remparts partent sur ses
## côtés) ; traîne violette en tube accrochée au rempart pour l'aller et le retour, coup de poing d'énergie (croissant
## plein) à son départ et front d'énergie debout qui le précède. `skill` : compétence, plus large. `floor_y` : hauteur
## du sol sous elle.
static func rempart_launch(parent: Node, wall: Node3D, start: Vector3, end: Vector3, outbound: float,
		skill := false, floor_y := -INF) -> void:
	if not aaa() or parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("rempart", {})
	if wall != null and wall.is_inside_tree():
		var t := FxTrail.make(_energy_material(), float(k.get("skill_trail_radius" if skill else "trail_radius",
			0.34 if skill else 0.28)), int(k.get("trail_points", 12)), float(k.get("trail_full_speed", 9.0)))
		wall.add_child(t)
		t.create_tween().tween_callback(func() -> void: t.call("expire", 0.16)).set_delay(float(k.get("trail_s", 0.4)))
	var travel := end - start
	var flat := Vector3(travel.x, 0.0, travel.z)
	if flat.length() < 0.3:
		return
	var dir := flat.normalized()
	var scale := 1.3 if skill else 1.0
	var ground := Vector3(start.x, floor_y if floor_y > -INF else start.y - 0.9, start.z)
	# Le sillage : fissure et éclats bas derrière le rempart
	fracture(parent, ground + dir * 0.6, dir, flat.length() - 0.4, outbound, float(k.get("plow_height", 0.6)) * scale,
		false, float(k.get("plow_spacing", 0.8)))
	# Coup de poing d'énergie au départ, du côté du rempart
	energy_crescent(parent, start - dir * 0.35, dir, float(k.get("punch_radius", 0.95)) * scale,
		float(k.get("punch_half_deg", 46.0)), float(k.get("punch_width", 0.3)) * scale, 0.18 * scale,
		1.0 if _count % 2 == 0 else -1.0, float(k.get("punch_tilt_deg", 24.0)), float(k.get("punch_life_s", 0.26)))
	FxBursts.emit(parent, FxBursts.SPARKS, start + dir * 0.4, dir + Vector3.UP * 0.2, VIOLET.lerp(LILAC, 0.3), 6, 0.9)
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = start
	pivot.global_rotation = Vector3(0.0, atan2(-dir.x, -dir.z), 0.0)
	# Front debout (bascule vers l'avant de `tilt_deg`) : un bouclier d'énergie qui précède le rempart
	energy_crescent(pivot, start, dir, float(k.get("front_radius", 0.9)) * scale, float(k.get("front_half_deg", 60.0)),
		float(k.get("front_width", 0.28)) * scale, float(k.get("front_thickness", 0.2)) * scale, 1.0,
		float(k.get("tilt_deg", 64.0)), outbound + 0.18, 0.4, true)
	var tw := pivot.create_tween()
	tw.tween_property(pivot, "global_position", start + travel, outbound)
	tw.tween_interval(0.2)
	tw.tween_callback(pivot.queue_free)


## Touche d'un rempart (ou du Bélier) sur un ennemi : éclat violet en étoile, étincelles, débris de pierre, et un
## éperon de basalte qui jaillit à côté de la cible (jamais devant : il ne la cache pas). `heavy` : plus fort.
static func rempart_hit(parent: Node, pos: Vector3, dir: Vector3, heavy := false) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("hit", {})
	var d := Vector3(dir.x, 0.0, dir.z)
	d = d.normalized() if d.length() > 0.01 else Vector3.FORWARD
	var mid := pos + Vector3.UP * 0.9
	FxBursts.emit(parent, FxBursts.FLARE, mid, d, VIOLET.lerp(LILAC, 0.2), 1, 1.0, 0.95 if heavy else 0.75)
	FxBursts.emit(parent, FxBursts.SPARKS, mid, d + Vector3.UP * 0.25, VIOLET.lerp(LILAC, 0.3),
		int(k.get("sparks", 10)) + (4 if heavy else 0), 1.0)
	FxBursts.emit(parent, FxBursts.DEBRIS, pos + Vector3.UP * 0.15, d + Vector3.UP, ROCK, int(k.get("debris", 7)), 0.8)
	# Au plus `spurs_per_burst` éperons par quart de seconde (une vague qui touche 30 ennemis garderait sinon
	# tout le budget de pierre pour elle)
	var now := Time.get_ticks_msec()
	if now - _spur_window_ms > 250:
		_spur_window_ms = now
		_spurs_in_window = 0
	if _spurs_in_window >= int(k.get("spurs_per_burst", 4)):
		return
	_spurs_in_window += 1
	_count += 1
	var side := d.cross(Vector3.UP) * (1.0 if _count % 2 == 0 else -1.0)
	shard(parent, pos + side * float(k.get("spur_offset", 0.75)) + d * 0.2, side + d * 0.5,
		float(k.get("spur_height", 0.7)) * (1.25 if heavy else 1.0), 0.22)


## Croissant d'énergie violette EN VOLUME (rampe violet profond → violet → lilas), avec traîne lumineuse et distorsion
## de l'air en qualité moyenne et haute. `tilt_deg` : bascule autour de l'axe du coup (90 = debout). `follow` : le
## croissant est rattaché à `parent` (un pivot qui se déplace) au lieu d'être posé dans la scène.
static func energy_crescent(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, width: float,
		thickness: float, side: float, tilt_deg: float, life: float, sweep := 0.3, follow := false) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	if follow:
		# Le porteur donne déjà le cap : le croissant se dresse devant lui (bascule autour de son axe latéral)
		pivot.position = Vector3.ZERO
		pivot.rotation = Vector3(deg_to_rad(tilt_deg), 0.0, 0.0)
	else:
		pivot.global_position = origin
		pivot.global_rotation = Vector3(0.0, atan2(-dir.x, -dir.z), 0.0)
		pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var vol := MeshInstance3D.new()
	vol.mesh = FxMeshes.crescent_volume(radius, half_deg, width, thickness, side)
	vol.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", DEEP)
	vm.set_shader_parameter("body_color", VIOLET)
	vm.set_shader_parameter("core_color", LILAC)
	vm.set_shader_parameter("energy", float(_a().get("volume_energy", 1.9)))
	vm.set_shader_parameter("core_energy", float(_a().get("volume_core_energy", 3.8)))
	vm.set_shader_parameter("sweep_part", sweep)
	vm.set_shader_parameter("seed", float(_count % 17) * 3.1)
	vol.material_override = vm
	pivot.add_child(vol)
	var mats: Array[ShaderMaterial] = [vm]
	var trail := MeshInstance3D.new()
	trail.mesh = FxMeshes.ribbon(radius * 0.98, half_deg, width * 2.2, side)
	trail.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var tm := ShaderMaterial.new()
	tm.shader = TRAIL_SHADER
	tm.set_shader_parameter("noise_tex", NOISE_TEX)
	tm.set_shader_parameter("color", VIOLET)
	tm.set_shader_parameter("energy", 1.4)
	tm.set_shader_parameter("opacity", 0.5)
	tm.set_shader_parameter("sweep_part", sweep)
	trail.material_override = tm
	pivot.add_child(trail)
	mats.append(tm)
	if FxShock.quality(parent) >= 1:
		var haze := MeshInstance3D.new()
		haze.mesh = trail.mesh
		haze.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var hm := ShaderMaterial.new()
		hm.shader = TRAIL_SHADER
		hm.render_priority = -1
		hm.set_shader_parameter("noise_tex", NOISE_TEX)
		hm.set_shader_parameter("mode", 1)
		hm.set_shader_parameter("sweep_part", sweep)
		hm.set_shader_parameter("distortion", float(_a().get("distortion", 0.016)))
		haze.material_override = hm
		pivot.add_child(haze)
		mats.append(hm)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.08))
	tw.tween_callback(pivot.queue_free)


## Poussée des remparts (coup chargé relâché) : un mur d'énergie violette EN VOLUME, debout, part devant elle sur toute
## la portée, trois fissures en éventail font jaillir la pierre, onde de choc, poussière.
static func _push_aaa(parent: Node, origin: Vector3, dir: Vector3, reach: float, half_deg: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("push", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = origin + Vector3.UP * float(k.get("height", 0.9)) - flat * 0.4
	pivot.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
	var life := float(k.get("life_s", 0.34))
	energy_crescent(pivot, pivot.global_position, flat, float(k.get("front_radius", 1.3)), float(k.get("front_half_deg", 62.0)),
		float(k.get("front_width", 0.36)), float(k.get("front_thickness", 0.26)), 1.0, float(k.get("tilt_deg", 74.0)),
		life, 0.4, true)
	var tw := pivot.create_tween()
	tw.tween_property(pivot, "global_position", pivot.global_position + flat * reach * 0.85, life * 0.8) \
		.set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	tw.tween_interval(life * 0.3)
	tw.tween_callback(pivot.queue_free)
	for j in 3:
		var d := flat.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, float(j) / 2.0) * 0.6))
		fracture(parent, origin + d * 0.7, d, reach - 0.5, float(k.get("duration_s", 0.24)), float(k.get("shard_scale", 1.3)))
	rift_aaa(parent, origin + flat * (reach - 0.3), float(k.get("rift_height", 2.0)), 0.8, 0.45)
	FxShock.spawn(parent, origin + flat * reach * 0.4, reach * 0.8, 0.4, 0.9, DUST)
	FxBursts.emit(parent, FxBursts.SMOKE, origin + flat * reach * 0.5, Vector3.UP, DUST, 5, 1.2, 1.2)
	HitImpact.flash_light(parent, origin + flat * reach * 0.5 + Vector3.UP, VIOLET, float(k.get("light_energy", 2.6)),
		reach * 1.5, 0.25)


## Bélier (dash) : traîne de vide en tube sur elle, front d'énergie EN VOLUME devant elle pendant la ruée, dalle et
## débris arrachés au départ. Rendu « peint » : déchirure et éclats du 2026-11-22.
static func dash_start(parent: Node, body: Node3D, feet: Vector3, dir: Vector3) -> void:
	if not aaa():
		rift(parent, feet, 2.0, 0.9, 0.35)
		float_chips(parent, feet, 5, 0.6, 0.6)
		return
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("dash", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	if body != null and body.is_inside_tree():
		var t := FxTrail.make(_energy_material(), float(k.get("trail_radius", 0.42)), int(k.get("trail_points", 10)),
			float(k.get("trail_full_speed", 10.0)))
		t.set("offset", Vector3.UP * float(k.get("trail_height", 1.0)))
		body.add_child(t)
		t.create_tween().tween_callback(func() -> void: t.call("expire", 0.2)).set_delay(float(k.get("trail_s", 0.3)))
		var front := Node3D.new()
		body.add_child(front)
		front.top_level = true
		front.global_position = feet + flat * float(k.get("front_ahead", 0.7)) + Vector3.UP * 1.0
		front.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
		energy_crescent(front, front.global_position, flat, float(k.get("front_radius", 0.95)),
			float(k.get("front_half_deg", 60.0)), 0.3, 0.22, 1.0, 76.0, float(k.get("front_life_s", 0.22)), 0.35, true)
		var speed := float(k.get("front_speed", 19.0))
		var tw := front.create_tween()
		tw.tween_property(front, "global_position", front.global_position + flat * speed * 0.1, 0.1)
		tw.tween_interval(0.14)
		tw.tween_callback(front.queue_free)
	slab(parent, feet - flat * 0.5, -flat, 0.7, 0.3)
	FxBursts.emit(parent, FxBursts.DEBRIS, feet + Vector3.UP * 0.1, -flat + Vector3.UP * 0.8, ROCK, 8, 0.8)
	FxBursts.emit(parent, FxBursts.SMOKE, feet, -flat + Vector3.UP * 0.4, DUST, 3, 0.8, 0.8)


## Montée en charge du Mur d'acier (toutes les 12 images) : en AAA, la pierre se soulève en tension sur ses côtés
## (deux éclats bas qui grandissent avec la charge) et des éclats flottent ; « peint » : éclats du 2026-11-22.
static func charge_pulse(parent: Node, feet: Vector3, facing: Vector3, ratio: float) -> void:
	if not aaa():
		float_chips(parent, feet, 3 + int(maxf(ratio, 0.0) * 5.0), 1.0, 0.6)
		return
	var f := Vector3(facing.x, 0.0, facing.z)
	f = f.normalized() if f.length() > 0.01 else Vector3.FORWARD
	var side := f.cross(Vector3.UP)
	var r := clampf(ratio, 0.0, 1.0)
	for s in [-1.0, 1.0]:
		shard(parent, feet + side * s * 1.0 + f * 0.3, side * s, lerpf(0.35, 0.9, r), 0.18)
	stone_chips(parent, feet, 2 + int(r * 4.0), 1.1, 0.6)


## Bond du bélier (saut pendant le combo) : la dalle cède sous son appui, débris et poussière.
static func leap(parent: Node, feet: Vector3, dir: Vector3) -> void:
	if not aaa() or parent == null or not parent.is_inside_tree():
		return
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	slab(parent, feet - flat * 0.2, -flat, 0.8, 0.3)
	FxBursts.emit(parent, FxBursts.DEBRIS, feet + Vector3.UP * 0.1, -flat + Vector3.UP, ROCK, 6, 0.7)
	FxBursts.emit(parent, FxBursts.SMOKE, feet, Vector3.UP, DUST, 3, 0.7, 0.8)


## Convergence des remparts (finisher) : les deux remparts s'entrechoquent — éclat violet et lilas en étoile,
## gerbe d'étincelles en couronne, lumière. L'éruption du sol (`erupt`) suit par l'onde de l'appelant.
static func clash(parent: Node, center: Vector3) -> void:
	if not aaa() or parent == null or not parent.is_inside_tree():
		return
	var mid := center + Vector3.UP * 0.95
	FxBursts.emit(parent, FxBursts.FLARE, mid, Vector3.UP, VIOLET.lerp(LILAC, 0.25), 1, 1.0, 1.1)
	FxBursts.emit(parent, FxBursts.SPARKS, mid, Vector3.UP, VIOLET.lerp(LILAC, 0.4), 20, 1.1, 1.1)
	FxBursts.emit(parent, FxBursts.EMBERS, mid, Vector3.UP, VIOLET, 12, 1.4)


## Garde (AAA) : un mur de dalles de basalte veinées de violet sort du sol en arc devant elle et la suit en tournant
## avec elle. Renvoie la racine du mur (à orienter avec face_guard, à fermer avec close_guard).
static func _guard_aaa(holder: Node3D, facing: Vector3) -> MeshInstance3D:
	if holder == null or not holder.is_inside_tree():
		return null
	var g: Dictionary = _a().get("guard", {})
	var root := MeshInstance3D.new()
	root.name = "GardeFaille"
	root.set_meta(&"aaa_guard", true)
	holder.add_child(root)
	_face(root, facing)
	var n := int(g.get("slabs", 5))
	var arc := deg_to_rad(float(g.get("arc_deg", 116.0)))
	var r := float(g.get("radius", 1.3))
	var size := float(g.get("slab_size", 0.95))
	_prepare_aaa()
	for i in n:
		_count += 1
		var t := (float(i) + 0.5) / float(n) - 0.5
		var radial := Vector3(sin(t * arc), 0.0, -cos(t * arc))
		var tangent := radial.cross(Vector3.UP)
		var mi := MeshInstance3D.new()
		mi.mesh = FxMeshes.rock_slab(1.0, float(g.get("slab_thickness", 0.26)), _count % 4)
		mi.material_override = _stone_aaa
		mi.set_instance_shader_parameter("seed", float(_count % 31))
		mi.set_instance_shader_parameter("glow", 1.2)
		var h := size * lerpf(1.1, 1.4, _h(_count, 1))
		var lean := Basis(tangent, deg_to_rad(lerpf(4.0, 12.0, _h(_count, 2))))
		var rot := lean * Basis(tangent, radial, Vector3.UP).orthonormalized()
		var basis := Basis(rot.x * size * 0.85, rot.y, rot.z * h)
		mi.transform = Transform3D(basis, radial * r - Vector3.UP * h)
		root.add_child(mi)
		var tw := mi.create_tween()
		tw.tween_interval(0.025 * float(i))
		tw.tween_property(mi, "position", radial * r + Vector3.UP * h * 0.42, 0.11).set_trans(Tween.TRANS_BACK) \
			.set_ease(Tween.EASE_OUT)
		tw.parallel().tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("glow", v), 1.3, 0.45, 0.5)
	var parent := holder.get_parent()
	var fwd := Vector3(facing.x, 0.0, facing.z).normalized() if Vector3(facing.x, 0.0, facing.z).length() > 0.01 \
		else Vector3.FORWARD
	FxBursts.emit(parent, FxBursts.DEBRIS, holder.global_position + fwd * r + Vector3.UP * 0.2, Vector3.UP, ROCK, 8, 0.7)
	FxBursts.emit(parent, FxBursts.SMOKE, holder.global_position + fwd * r, Vector3.UP, DUST, 3, 0.7, 0.9)
	HitImpact.flash_light(parent, holder.global_position + fwd * r + Vector3.UP, VIOLET, float(g.get("light_energy", 1.6)),
		4.0, 0.2)
	return root


static func _face(root: Node3D, facing: Vector3) -> void:
	var f := Vector3(facing.x, 0.0, facing.z)
	if f.length() > 0.01:
		root.global_rotation = Vector3(0.0, atan2(-f.x, -f.z), 0.0)


static func _guard_hit_aaa(root: MeshInstance3D, perfect: bool) -> void:
	for c in root.get_children():
		var mi := c as MeshInstance3D
		if mi == null:
			continue
		mi.create_tween().tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("glow", v),
			1.6 if perfect else 1.15, 0.45, 0.35)
	var holder := root.get_parent() as Node3D
	if holder == null:
		return
	var parent := holder.get_parent()
	var fwd := -root.global_basis.z
	var at := holder.global_position + fwd * 1.3 + Vector3.UP * 0.9
	FxBursts.emit(parent, FxBursts.SPARKS, at, fwd + Vector3.UP * 0.3, VIOLET.lerp(LILAC, 0.4), 16 if perfect else 9, 1.0)
	FxBursts.emit(parent, FxBursts.DEBRIS, at, fwd + Vector3.UP * 0.5, ROCK, 6 if perfect else 3, 0.7)
	if perfect:
		FxBursts.emit(parent, FxBursts.FLARE, at, fwd, LILAC, 1, 1.0, 1.5)
		FxShock.spawn(parent, holder.global_position + fwd * 0.6, 2.6, 0.35, 0.9, DUST)
		rift_aaa(parent, holder.global_position + fwd * 1.5, 2.2, 0.8, 0.45)


static func _close_guard_aaa(root: MeshInstance3D) -> void:
	root.remove_meta(&"aaa_guard")
	var tw := root.create_tween().set_parallel()
	for c in root.get_children():
		var mi := c as Node3D
		if mi != null:
			tw.tween_property(mi, "position", mi.position - Vector3.UP * 1.6, 0.2).set_ease(Tween.EASE_IN)
	tw.chain().tween_callback(root.queue_free)


## Citadelle de Faille, préparation (AAA) : six piliers de basalte se dressent autour d'elle, penchés vers
## l'extérieur, éclats aspirés vers le haut, deux déchirures, lumière violette ; les piliers s'effondrent quand la
## vague part (fin de la préparation).
static func _citadel_aaa(parent: Node, center: Vector3, duration: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("citadel", {})
	var n := int(k.get("pillars", 6))
	var r := float(k.get("pillar_ring", 2.1))
	_count += 1
	var turn := _h(_count, 0) * TAU
	var span := TAU
	# Les piliers se dressent dans l'arc opposé à la caméra : aucun ne passe entre la caméra et l'héroïne
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	if cam != null:
		var to_cam := cam.global_position - center
		var back := atan2(-to_cam.z, -to_cam.x)
		span = deg_to_rad(float(k.get("pillar_arc_deg", 250.0)))
		turn = back - span * 0.5
	for i in n:
		_count += 1
		var a := turn + span * (float(i) + 0.5 + (_h(_count, 1) - 0.5) * 0.3) / float(n)
		var d := Vector3(cos(a), 0.0, sin(a))
		shard(parent, center + d * r * lerpf(0.9, 1.1, _h(_count, 2)), d,
			float(k.get("pillar_height", 2.6)) * lerpf(0.85, 1.1, _h(_count, 3)), duration + 0.05,
			duration * 0.5 * float(i) / float(n), 9.0)
	for i in 2:
		rift_aaa(parent, center + Vector3(cos(turn + PI * float(i) + 0.8), 0.0, sin(turn + PI * float(i) + 0.8)) * r * 0.7,
			2.6, 0.9, duration + 0.3)
	stone_chips(parent, center, int(k.get("chips", 14)), r, duration + 0.6)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.4, Vector3.UP, VIOLET, 16, 1.3, 1.2)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.6, VIOLET, float(k.get("light_energy", 2.4)), 6.0, duration + 0.1)


## Ultime, déclenchement (AAA) : éclat lilas, onde de choc large ; l'éruption (`erupt`) court ensuite jusqu'au bord.
static func citadel_release(parent: Node, center: Vector3, radius: float) -> void:
	if not aaa() or parent == null or not parent.is_inside_tree():
		return
	FxBursts.emit(parent, FxBursts.FLARE, center + Vector3.UP * 1.2, Vector3.UP, LILAC, 2, 1.0, 2.2)
	FxShock.spawn(parent, center, radius * 0.6, 0.35, 1.3, DUST)
	FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3.UP * 0.3, Vector3.UP, ROCK, 14, 1.3, 1.5)


## Nœud de pierre AAA (matériau partagé, chaleur par instance), ou null au-delà du plafond `max_stones`.
static func _stone_node(parent: Node) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	if _stones_alive >= _stone_cap(parent):
		return null   # budget ADR-0012 : au-delà du plafond, le bloc est omis
	_prepare_aaa()
	_count += 1
	_stones_alive += 1
	var mi := MeshInstance3D.new()
	mi.tree_exited.connect(func() -> void: _stones_alive = maxi(_stones_alive - 1, 0), CONNECT_ONE_SHOT)
	mi.material_override = _stone_aaa
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	mi.set_instance_shader_parameter("seed", float(_count % 31))
	return mi


## Plafond de blocs de pierre vivants (moitié en qualité d'effets basse).
static func _stone_cap(parent: Node) -> int:
	var cap := int(_a().get("max_stones", 90))
	return cap / 2 if FxShock.quality(parent) < 1 else cap


## Fil de Faille couché au sol le long d'une fissure : lance d'énergie violette très plate, qui s'allume de la base
## vers le bout en `duration` s.
static func _crack(parent: Node, start: Vector3, flat: Vector3, length: float, duration: float, delay := 0.0) -> void:
	var k: Dictionary = _a().get("fracture", {})
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = start + Vector3.UP * 0.04
	pivot.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
	var mi := MeshInstance3D.new()
	mi.mesh = FxMeshes.spear(length, float(k.get("crack_width", 0.03)), float(k.get("crack_width_flat", 0.16)))
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", DEEP)
	vm.set_shader_parameter("body_color", VIOLET)
	vm.set_shader_parameter("core_color", LILAC)
	vm.set_shader_parameter("energy", float(k.get("crack_energy", 2.2)))
	vm.set_shader_parameter("core_energy", float(k.get("crack_energy", 2.2)) * float(k.get("crack_core_ratio", 1.1)))
	var life := duration + float(k.get("hold_s", 0.32)) + 0.3
	vm.set_shader_parameter("sweep_part", clampf(duration / life, 0.05, 0.9))
	mi.material_override = vm
	pivot.add_child(mi)
	pivot.visible = delay <= 0.0
	var tw := pivot.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
		tw.tween_callback(pivot.show)
	tw.tween_method(func(v: float) -> void: vm.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(pivot.queue_free)


## Traîne d'énergie partagée (remparts, Bélier) : même matière que le vide de la Faille, presque sans cœur sombre
## (une traîne noire disparaît sur le sol sombre de l'arène), silhouette violette vive, queue qui s'éteint.
static func _energy_material() -> ShaderMaterial:
	if _energy_trail == null:
		_energy_trail = _void_material().duplicate() as ShaderMaterial
		_energy_trail.set_shader_parameter("void_opacity", float(_a().get("trail_core_opacity", 0.12)))
		_energy_trail.set_shader_parameter("energy", float(_a().get("trail_energy", 3.4)))
	return _energy_trail


## Traîne de vide partagée : vie ignorée, queue qui s'éteint.
static func _void_material() -> ShaderMaterial:
	if _void_trail == null:
		_void_trail = ShaderMaterial.new()
		_void_trail.shader = VOID_SHADER
		_void_trail.set_shader_parameter("noise_tex", NOISE_TEX)
		_void_trail.set_shader_parameter("persistent", 1.0)
		_void_trail.set_shader_parameter("length_axis", 1)
		_void_trail.set_shader_parameter("tail_fade", 1.0)
		_void_trail.set_shader_parameter("void_opacity", float(_a().get("trail_void_opacity", 0.55)))
		_void_trail.set_shader_parameter("energy", float(_a().get("trail_energy", 2.6)))
	return _void_trail


static func _prepare_aaa() -> void:
	if _stone_aaa != null:
		return
	_stone_aaa = ShaderMaterial.new()
	_stone_aaa.shader = STONE_SHADER
	_stone_aaa.set_shader_parameter("noise_tex", NOISE_TEX)
	_stone_aaa.set_shader_parameter("vein_energy", float(_a().get("vein_energy", 4.0)))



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
