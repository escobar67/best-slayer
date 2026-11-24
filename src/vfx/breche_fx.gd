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
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxTrail := preload("res://src/vfx/aaa/fx_trail.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const STONE_SHADER := preload("res://assets/shaders/fx_rampart_stone.gdshader")
const VOLUME_SHADER := preload("res://assets/shaders/fx_energy_volume.gdshader")
const TRAIL_SHADER := preload("res://assets/shaders/fx_energy_trail.gdshader")
const FLOW_SHADER := preload("res://assets/shaders/fx_fire_volume.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")

const VIOLET := Color(0.7, 0.39, 1.0)
const IVORY := Color(0.78, 0.74, 0.66)
## Rampe AAA de Brèche (2026-11-24, langage noble) : frange améthyste sombre → lumière ivoire → cœur blanc chaud
const DEEP := Color(0.24, 0.17, 0.36)
const LIGHT := Color("#EDE3CF")
const CORE := Color(1.0, 0.98, 0.94)
## Reflet de ses gemmes (frange des joints, poussière lumineuse) : seule touche de violet du rendu AAA
const GEM := Color(0.72, 0.45, 1.0)
## Poussière de marbre (liseré des ondes de choc, fumée)
const DUST := Color(0.62, 0.57, 0.5)

static var _count := 0
static var _quad: QuadMesh
static var _spike_meshes: Array[CylinderMesh] = []
static var _stone_mat: StandardMaterial3D
static var _chip: BoxMesh
## Pierres taillées AAA vivantes (plafond `vfx > aaa > max_stones`, moitié en qualité d'effets basse)
static var _stones_alive := 0
static var _flow_mat: ShaderMaterial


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
	if aaa():
		# AAA (langage noble) : plus de déchirure, un merlon de marbre sort du sol
		pillar(parent, pos, height * 0.45, width * 0.6, life)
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
	if aaa():
		float_blocks(parent, center, count, radius, life)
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
	if aaa():
		quake(parent, center, radius, duration, power)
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
	if aaa():
		wall_line(parent, start, flat, length, duration)
		return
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
		push_front(parent, origin, dir, reach, half_deg)
		return
	for k in 3:
		var d := dir.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, float(k) / 2.0) * 0.7))
		spike_line(parent, origin + d * 0.6, d, reach, 0.22)
	HitImpact.flash_light(parent, origin + dir * reach * 0.5 + Vector3.UP, VIOLET, 2.5, reach * 1.5, 0.25)


## Touche du Bélier (dash) : déchirure sur la cible et éclats.
static func ram_hit(parent: Node, pos: Vector3, dir := Vector3.ZERO) -> void:
	if aaa():
		rempart_hit(parent, pos, dir, true)
		return
	rift(parent, pos, 1.8, 0.8, 0.4)
	float_chips(parent, pos, 5, 0.5, 0.8)
	ImpactSparks.spawn(parent, pos + Vector3.UP * 0.9, Vector3.UP, VIOLET.lightened(0.4), 8, 6.0, 0.3, 1.0)


## Coup de rempart (combo) : la pierre frappe, éclats et poussière au point de frappe.
static func swing(parent: Node, at: Vector3, dir: Vector3, finisher: bool) -> void:
	if aaa():
		swing_arc(parent, at - dir * 1.5 + Vector3.UP * float(_a().get("arc", {}).get("height", 1.15)), dir, finisher)
		return
	FantassinFx.dust(parent, at, 2 if not finisher else 4, 0.5, 0.7, 0.5)
	float_chips(parent, at, 4 if not finisher else 8, 0.6, 0.7)


## Traînée du rempart lancé : sillage violet et poussière de pierre (appelée à chaque pas de vol).
static func rempart_trail(parent: Node, from: Vector3, to: Vector3) -> void:
	if aaa():
		return   # la traîne en tube (rempart_launch) suit déjà le rempart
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
	if aaa():
		# AAA : plus de voile quadrillé (il lisait comme une boîte de collision) ; le créneau de merlons fait la garde
		mat.set_shader_parameter("color", LIGHT)
		mat.set_shader_parameter("energy", float(_a().get("guard", {}).get("veil_energy", 0.0)))
		_guard_stones(mi, facing)
	return mi


## Oriente le mur de garde vers `facing` (appelé quand le héros tourne).
static func face_guard(wall: MeshInstance3D, facing: Vector3) -> void:
	if wall != null and is_instance_valid(wall):
		(wall.material_override as ShaderMaterial).set_shader_parameter("facing", facing)
		var stones := wall.get_node_or_null("RempartPierre") as Node3D
		if stones != null:
			_orient(stones, facing)


## Coup encaissé en garde : le mur s'illumine ; `perfect` : parade parfaite (plus fort, déchirure).
static func guard_hit(wall: MeshInstance3D, perfect: bool) -> void:
	if wall == null or not is_instance_valid(wall):
		return
	var mat := wall.material_override as ShaderMaterial
	var tw := wall.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("hit", v), 1.5 if perfect else 1.0, 0.0, 0.3)
	var stones := wall.get_node_or_null("RempartPierre") as Node3D
	if stones != null:
		# AAA : les joints des merlons se rallument, étincelles sur le front ; parade parfaite : éclat, onde, reflets
		if stones.get_child_count() > 0:
			var sm := (stones.get_child(0) as MeshInstance3D).material_override as ShaderMaterial
			wall.create_tween().tween_method(func(v: float) -> void: sm.set_shader_parameter("heat", v),
				1.8 if perfect else 1.2, float(_a().get("guard", {}).get("rest_heat", 0.35)), 0.35)
		var front := stones.global_position - stones.global_basis.z * float(_a().get("guard", {}).get("radius", 1.15)) \
			+ Vector3.UP * 0.6
		var scene := wall.get_parent().get_parent()
		FxBursts.emit(scene, FxBursts.SPARKS, front, -stones.global_basis.z + Vector3.UP * 0.3, LIGHT,
			14 if perfect else 7, 1.0)
		if perfect:
			FxBursts.emit(scene, FxBursts.FLARE, front, Vector3.UP, CORE, 1, 1.0, 2.0)
			FxBursts.emit(scene, FxBursts.EMBERS, front, Vector3.UP, GEM, 8, 1.0)
			FxShock.spawn(scene, stones.global_position, 2.4, 0.35, 0.8, DUST)
		return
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
static func citadel_windup(parent: Node, center: Vector3, duration: float, facing := Vector3.FORWARD) -> void:
	if aaa():
		citadel_rise(parent, center, duration, facing)
		return
	for i in 4:
		var a := TAU * (float(i) + 0.125) / 4.0
		rift(parent, center + Vector3(cos(a), 0.0, sin(a)) * 1.6, 2.8, 1.0, duration + 0.3)
	float_chips(parent, center, 14, 1.8, duration + 0.6)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.4, VIOLET, 2.0, 5.0, duration)


# --- Briques AAA (2026-11-24) ------------------------------------------------------------------------------------
# Langage NOBLE (demande de Juan David, 2026-11-24 : « un kit plus noble », la Faille brute étant réservée à un futur
# héros) : **la pierre de taille qui se lève à son commandement**. Dalles du sol qui se soulèvent et basculent en
# vague, merlons et piliers de marbre ivoire qui sortent du sol, joints de la maçonnerie qui s'allument d'une lumière
# ivoire à frange améthyste (les gemmes de ses remparts) ; poings et remparts portés par cette lumière (traînes en
# tube, fronts de force en volume). Formes droites, ordonnées, symétriques ; jamais d'anneau ni de fente au sol.
# Pas d'or (réservé aux récompenses) ; le violet ne reste qu'en frange et en reflets de gemme.

## Vrai quand le rendu AAA est choisi (`heroes/breche.json > vfx > style`, "aaa" par défaut ; "peint" = 2026-11-22).
static func aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


static func _a() -> Dictionary:
	return cfg().get("aaa", {})


## Plafond de pierres vivantes, divisé par deux en qualité d'effets basse (budget ADR-0012).
static func _cap(parent: Node) -> int:
	var cap := int(_a().get("max_stones", 56))
	return cap / 2 if FxShock.quality(parent) < 1 else cap


## Bloc de pierre de taille (sans placement) : null au-delà du plafond. Le compteur se libère avec le nœud.
## Les dalles des ondes (`essential`) ont tout le plafond ; les autres pierres (tours, merlons, pierres qui flottent)
## laissent toujours `stone_reserve` places aux ondes : la vague de la Citadelle ne perd jamais ses dalles à cause
## des tours levées pendant sa préparation.
static func _stone(parent: Node, mat: ShaderMaterial, shadow: bool, essential := false) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	var cap := _cap(parent)
	if not essential:
		var reserve := int(_a().get("stone_reserve", 40))
		cap -= reserve / 2 if FxShock.quality(parent) < 1 else reserve
	if _stones_alive >= cap:
		return null
	_count += 1
	_stones_alive += 1
	var mi := MeshInstance3D.new()
	mi.tree_exited.connect(func() -> void: _stones_alive = maxi(_stones_alive - 1, 0), CONNECT_ONE_SHOT)
	mi.mesh = FxMeshes.ashlar(float(_a().get("stone", {}).get("chamfer", 0.08)))
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if shadow else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	return mi


## Dalle du sol qui se soulève et bascule vers l'extérieur (`out`) autour de son bord extérieur, joints allumés, puis
## retombe à sa place et se fond dans le sol. `size` = côté (m), `tilt_deg` = bascule, `delay` = départ.
static func slab(parent: Node, pos: Vector3, out: Vector3, size: float, tilt_deg: float, hold := 0.22,
		delay := 0.0) -> MeshInstance3D:
	var k: Dictionary = _a().get("slab", {})
	var mat := _stone_material("floor")
	var mi := _stone(parent, mat, size >= float(k.get("shadow_min_size", 1.0)), true)
	if mi == null:
		return null
	var flat := Vector3(out.x, 0.0, out.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var axis := flat.cross(Vector3.UP).normalized()
	var thick := size * float(k.get("thickness", 0.22))
	var side := size * float(k.get("fill", 0.94))
	# Dalle alignée sur la grille du sol ; enfoncée, son dessus dépasse de quelques centimètres
	var rest := pos - Vector3.UP * (thick - float(k.get("proud", 0.03)))
	var hinge := pos + flat * side * 0.5 - Vector3.UP * thick
	var dims := Basis.from_scale(Vector3(side, thick, side))
	var tilt := deg_to_rad(tilt_deg)
	var lift := minf(float(k.get("lift", 0.18)) * size, float(k.get("lift_max", 0.28)))
	var place := func(v: float) -> void:
		var r := Basis(axis, -tilt * v)
		mi.global_transform = Transform3D(r * dims, hinge + r * (rest - hinge) + Vector3.UP * lift * v)
	place.call(0.0)
	var tw := mi.create_tween()
	if delay > 0.0:
		# Cachée jusqu'à son départ : la grille ne doit pas apparaître d'un coup avant que la vague l'atteigne
		mi.visible = false
		tw.tween_interval(delay)
		tw.tween_callback(func() -> void: mi.visible = true)
	tw.tween_method(place, 0.0, 1.0, float(k.get("rise_s", 0.1))).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tw.tween_interval(maxf(hold, 0.0))
	tw.tween_method(place, 1.0, 0.0, float(k.get("fall_s", 0.16))).set_ease(Tween.EASE_IN)
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("crumble", v), 0.0, 1.0, float(k.get("fade_s", 0.2)))
	tw.tween_callback(mi.queue_free)
	_cool(mat, mi, delay, float(k.get("rise_s", 0.1)) + hold + float(k.get("fall_s", 0.16)))
	return mi


## Pilier (ou merlon) de marbre qui sort du sol à `pos` : `drums` tambours empilés, joints lumineux, haut de `height`
## m, large de `width` m ; il tient `hold` s, puis redescend et se défait. Renvoie son pivot (null au plafond).
## `drum` : hauteur d'un tambour (0 = celle des données) ; un merlon est un seul bloc (`drum` ≥ `height`).
## `essential` : pierre d'une onde (prioritaire sur le plafond, voir `_stone`).
static func pillar(parent: Node, pos: Vector3, height: float, width: float, hold := 0.4, delay := 0.0,
		facing := Vector3.ZERO, drum := 0.0, essential := false) -> Node3D:
	if parent == null or not parent.is_inside_tree() or height <= 0.0:
		return null
	var k: Dictionary = _a().get("pillar", {})
	var mat := _stone_material()
	var pivot := Node3D.new()
	parent.add_child(pivot)
	var drum_h := drum if drum > 0.0 else float(k.get("drum_height", 0.55))
	var n := maxi(int(round(height / drum_h)), 1)
	var dh := height / float(n)
	for i in n:
		var mi := _stone(pivot, mat, i == 0 and height >= float(k.get("shadow_min_h", 0.9)), essential)
		if mi == null:
			break
		var w := width * lerpf(0.97, 1.03, _h(_count, 0))
		mi.transform = Transform3D(Basis(Vector3.UP, deg_to_rad(lerpf(-3.0, 3.0, _h(_count, 1)))).scaled(
			Vector3(w, dh * 0.97, w)), Vector3.UP * dh * float(i))
	# Pilier (plusieurs tambours) : base et chapiteau plus larges, fins — une colonne, pas une pile de caisses
	if n > 1:
		for end in 2:
			var ring := _stone(pivot, mat, false, essential)
			if ring == null:
				break
			var rw := width * float(k.get("base_ratio", 1.22) if end == 0 else k.get("capital_ratio", 1.3))
			var rh := dh * float(k.get("ring_height", 0.28))
			ring.transform = Transform3D(Basis.from_scale(Vector3(rw, rh, rw)),
				Vector3.UP * (0.0 if end == 0 else height - rh))
	if pivot.get_child_count() == 0:
		pivot.queue_free()
		return null
	var flat := Vector3(facing.x, 0.0, facing.z)
	if flat.length() > 0.01:
		pivot.global_basis = Basis.looking_at(flat.normalized(), Vector3.UP)
	var low := pos - Vector3.UP * height * 1.02
	var top := pos - Vector3.UP * height * float(k.get("buried", 0.04))
	pivot.global_position = low
	var tw := pivot.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
	tw.tween_property(pivot, "global_position", top, float(k.get("rise_s", 0.12))).set_trans(Tween.TRANS_BACK) \
		.set_ease(Tween.EASE_OUT)
	tw.tween_interval(maxf(hold, 0.0))
	tw.tween_property(pivot, "global_position", top.lerp(low, 0.45), float(k.get("sink_s", 0.3))).set_ease(Tween.EASE_IN)
	tw.parallel().tween_method(func(v: float) -> void: mat.set_shader_parameter("crumble", v), 0.0, 1.0,
		float(k.get("sink_s", 0.3)))
	tw.tween_callback(pivot.queue_free)
	_cool(mat, pivot, delay, float(k.get("rise_s", 0.12)) + hold)
	return pivot


## Pierres taillées qui s'élèvent et tournent lentement autour d'elle (la citadelle qui s'assemble), puis se défont.
## AAA de `float_chips`.
static func float_blocks(parent: Node, center: Vector3, count: int, radius: float, life := 1.0, size := 1.0) -> void:
	var k: Dictionary = _a().get("float", {})
	for i in count:
		var mat := _stone_material()
		var mi := _stone(parent, mat, false)
		if mi == null:
			return
		var a := TAU * (float(i) + _h(_count, 0)) / float(maxi(count, 1))
		var p0 := center + Vector3(cos(a), 0.05, sin(a)) * radius * lerpf(0.5, 1.0, _h(_count, 1))
		mi.global_position = p0
		var sz := lerpf(float(k.get("size_min", 0.14)), float(k.get("size_max", 0.3)), _h(_count, 2)) * size
		mi.scale = Vector3(sz, sz * 0.7, sz * 0.85)
		mi.rotation = Vector3(0.0, _h(_count, 3) * TAU, 0.0)
		var rise := Vector3.UP * lerpf(float(k.get("rise_min", 0.6)), float(k.get("rise_max", 1.5)), _h(_count, 4))
		var spin := mi.rotation + Vector3(0.0, (_h(_count, 5) - 0.5) * 2.0, 0.0)
		var l := life * lerpf(0.85, 1.15, _h(_count, 6))
		var tw := mi.create_tween().set_parallel()
		tw.tween_property(mi, "global_position", p0 + rise, l).set_trans(Tween.TRANS_QUINT).set_ease(Tween.EASE_OUT)
		tw.tween_property(mi, "rotation", spin, l)
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("heat", v), 1.0, 0.3, l)
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("crumble", v), 0.0, 1.0, l * 0.3).set_delay(l * 0.7)
		tw.chain().tween_callback(mi.queue_free)


## Les joints s'éteignent après la levée (de 1 à `cool_heat`), sur la durée de vie utile de la pierre.
static func _cool(mat: ShaderMaterial, owner: Node, delay: float, span: float) -> void:
	var tw := owner.create_tween()
	if delay > 0.0:
		tw.tween_interval(delay)
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("heat", v), 1.0,
		float(_a().get("stone", {}).get("cool_heat", 0.12)), maxf(span, 0.05)).set_ease(Tween.EASE_IN)


## Matériau de pierre de taille (une instance par pierre ou par pilier : chaleur et effritement animés).
## `kind` : "marble" (merlons, piliers, pierres qui flottent : marbre ivoire de ses remparts) ou "floor" (dalles du
## sol : pierre sombre de l'arène, c'est le sol lui-même qui se soulève). Couleurs : `vfx > aaa > stone > <kind>`.
static func _stone_material(kind := "marble") -> ShaderMaterial:
	var k: Dictionary = _a().get("stone", {})
	var look: Dictionary = k.get(kind, {})
	var m := ShaderMaterial.new()
	m.shader = STONE_SHADER
	m.set_shader_parameter("noise_tex", NOISE_TEX)
	m.set_shader_parameter("stone_color", Color(str(look.get("color", "#8C8274"))))
	m.set_shader_parameter("stone_shade", Color(str(look.get("shade", "#5C544B"))))
	m.set_shader_parameter("vein_color", Color(str(look.get("vein", "#3A332E"))))
	m.set_shader_parameter("roughness", float(look.get("roughness", 0.8)))
	m.set_shader_parameter("light_color", LIGHT)
	m.set_shader_parameter("fringe_color", GEM)
	m.set_shader_parameter("joint_energy", float(look.get("joint_energy", k.get("joint_energy", 2.6))))
	m.set_shader_parameter("seed", _h(_count, 8) * 9.0)
	return m


## Matériau « énergie en volume » à la rampe de Brèche (poings, fronts de force) : frange améthyste → ivoire → blanc.
static func _volume_material(energy: float, core_energy: float, sweep: float) -> ShaderMaterial:
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", DEEP)
	vm.set_shader_parameter("body_color", LIGHT)
	vm.set_shader_parameter("core_color", CORE)
	var scale := float(_a().get("volume_scale", 1.0))
	vm.set_shader_parameter("energy", energy * scale)
	vm.set_shader_parameter("core_energy", core_energy * scale)
	vm.set_shader_parameter("sweep_part", sweep)
	vm.set_shader_parameter("seed", float(_count % 17) * 3.7)
	return vm


## Lumière ivoire qui coule, entretenue (traînes en tube des remparts et du Bélier) : partagée, vie ignorée.
static func _flow() -> ShaderMaterial:
	if _flow_mat == null:
		var k: Dictionary = _a().get("trail", {})
		_flow_mat = ShaderMaterial.new()
		_flow_mat.shader = FLOW_SHADER
		_flow_mat.set_shader_parameter("noise_tex", NOISE_TEX)
		_flow_mat.set_shader_parameter("deep_color", DEEP)
		_flow_mat.set_shader_parameter("body_color", LIGHT)
		_flow_mat.set_shader_parameter("core_color", CORE)
		_flow_mat.set_shader_parameter("energy", float(k.get("energy", 1.3)))
		_flow_mat.set_shader_parameter("core_energy", float(k.get("core_energy", 2.2)))
		_flow_mat.set_shader_parameter("persistent", 1.0)
		_flow_mat.set_shader_parameter("base_fade", 0.0)
		_flow_mat.set_shader_parameter("scroll", float(k.get("scroll", 1.8)))
	return _flow_mat


## Pièce en volume (lance, croissant) posée à `origin` vers `dir`, roulée de `roll_deg`, animée sur `life` s.
static func _energy_piece(parent: Node, mesh: Mesh, origin: Vector3, dir: Vector3, roll_deg: float, life: float,
		energy: float, core: float, sweep: float) -> Node3D:
	if parent == null or not parent.is_inside_tree():
		return null
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	var flat := dir.normalized() if dir.length() > 0.01 else Vector3.FORWARD
	pivot.global_transform = Transform3D(Basis.looking_at(flat, Vector3.UP if absf(flat.y) < 0.95 else Vector3.FORWARD), origin)
	pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(roll_deg))
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := _volume_material(energy, core, sweep)
	mi.material_override = vm
	pivot.add_child(mi)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void: vm.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.05))
	tw.tween_callback(pivot.queue_free)
	return pivot


# --- Pièces du kit AAA ---------------------------------------------------------------------------------------------

## Le sol se soulève (AAA de `wave`) : les dalles se lèvent et basculent vers l'extérieur, du centre vers le bord,
## pendant `duration`, puis retombent (une grille de dalles de la taille d'un carreau : on lit le sol qui ondule).
## Règle d'occlusion (relecture DA du 2026-11-24) : aucune dalle dans le couloir entre la caméra du joueur local et
## le héros qu'elle regarde, ni sous ses pieds — jamais un cercle fermé, rien qui cache le héros ; `dir` et
## `half_deg` limitent en plus la vague à un éventail (Poussée). Au-delà de `max_tiles`, une dalle sur N se lève (le sol
## se rompt par endroits) au lieu de dalles géantes. Onde de choc, poussière, éclats, étincelles ivoire, reflets
## améthyste, éclat lumineux. `power` 0..1 (1 = Citadelle) règle la taille.
static func quake(parent: Node, center: Vector3, radius: float, duration: float, power := 0.5,
		dir := Vector3.ZERO, half_deg := -1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var q: Dictionary = _a().get("quake", {})
	var size := lerpf(float(q.get("size_min", 0.8)), float(q.get("size_max", 1.2)), power)
	var step := float(q.get("tile", 0.95))
	var flat_dir := Vector3(dir.x, 0.0, dir.z)
	flat_dir = flat_dir.normalized() if flat_dir.length() > 0.01 else Vector3.ZERO
	var cos_half := cos(deg_to_rad(half_deg if half_deg > 0.0 else 180.0))
	# Couloir de la caméra du joueur local : aucune dalle entre la caméra et le héros (qu'elle regarde), ni sous ses
	# pieds. Le héros est pris au point visé par la caméra, au niveau du sol de l'onde.
	var focus := Vector3.INF
	var to_cam := Vector3.ZERO
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	if cam != null:
		var fwd := -cam.global_basis.z
		if fwd.y < -0.05:
			focus = cam.global_position + fwd * ((center.y - cam.global_position.y) / fwd.y)
			to_cam = Vector3(cam.global_position.x - focus.x, 0.0, cam.global_position.z - focus.z).normalized()
	var corridor := float(q.get("camera_corridor", 1.5))
	var clear := float(q.get("hero_clear", 1.0))
	var cells := int(ceil(radius / step))
	var inner := maxf(step * float(q.get("inner", 0.6)), radius * float(q.get("inner_ratio", 0.15)))
	var tiles: Array = []
	for ix in range(-cells, cells + 1):
		for iz in range(-cells, cells + 1):
			var off := Vector3(float(ix), 0.0, float(iz)) * step
			var d := off.length()
			if d > radius or d < inner:
				continue
			if flat_dir != Vector3.ZERO and off.normalized().dot(flat_dir) < cos_half:
				continue
			if focus != Vector3.INF:
				var v := center + off - focus
				v.y = 0.0
				var along := v.dot(to_cam)
				if v.length() < clear or (along > -0.3 and (v - to_cam * along).length() < corridor):
					continue
			tiles.append([d, off])
	# Trop de dalles : on en garde une sur N, régulièrement réparties (pas les plus proches seulement)
	var max_tiles := int(q.get("max_tiles", 34))
	var keep := minf(1.0, float(max_tiles) / maxf(float(tiles.size()), 1.0))
	var kept := 0
	for idx in tiles.size():
		if kept >= max_tiles or float(idx % 997) * 0.618034 - floor(float(idx % 997) * 0.618034) >= keep:
			continue
		kept += 1
		_count += 1
		var t: Array = tiles[idx]
		var d := float(t[0])
		var off: Vector3 = t[1]
		var k := d / maxf(radius, 0.01)
		var tilt := lerpf(float(q.get("tilt_center_deg", 25.0)), float(q.get("tilt_edge_deg", 15.0)), k) * size \
			* lerpf(0.85, 1.15, _h(_count, 0))
		slab(parent, center + off, off, step, tilt, float(q.get("hold_s", 0.2)) * lerpf(0.8, 1.2, _h(_count, 1)),
			duration * k)
	# Le coup se lit devant : éclat ivoire, colonne de poussière, éclats de pierre (rien de plein au centre)
	var front := center + flat_dir * minf(radius * 0.35, 1.2)
	FxShock.spawn(parent, center, radius * float(q.get("shock_ratio", 1.15)), 0.45 + duration, 0.8 + power * 0.6, DUST)
	FxBursts.emit(parent, FxBursts.DEBRIS, front + Vector3.UP * 0.2, (Vector3.UP + flat_dir * 0.4).normalized(),
		Color.WHITE, int(q.get("debris", 14)) + int(power * 6.0), 1.0 + power * 0.3, 1.0 + power * 0.5)
	FxBursts.emit(parent, FxBursts.SMOKE, front, Vector3.UP, DUST, int(q.get("dust", 8)), 1.0 + power, 0.8 + radius * 0.2)
	FxBursts.emit(parent, FxBursts.SPARKS, front + Vector3.UP * 0.3, Vector3.UP, LIGHT, int(q.get("sparks", 14)), 0.9)
	FxBursts.emit(parent, FxBursts.EMBERS, front + Vector3.UP * 0.6, Vector3.UP, GEM, int(q.get("motes", 8)), 1.2)
	FxBursts.emit(parent, FxBursts.FLARE, front + Vector3.UP * 0.8, Vector3.UP, CORE, 1, 1.0,
		float(q.get("flare_size", 2.0)) * (0.8 + power * 0.6))
	HitImpact.flash_light(parent, front + Vector3.UP * 1.0, LIGHT, float(q.get("light_energy", 2.4)) * lerpf(0.7, 1.3, power),
		radius * 2.2, 0.3)


## Rempart lancé (combo, Remparts impériaux) : traîne de lumière en tube qui suit le rempart, front de force en
## volume devant lui, éclat et reflet de gemme au départ. `wall` est le rempart dupliqué qui vole (libéré au retour,
## avec ses effets).
static func rempart_launch(wall: Node3D, dir: Vector3, skill: bool, converges: bool) -> void:
	if wall == null or not wall.is_inside_tree() or not aaa():
		return
	var k: Dictionary = _a().get("rempart", {})
	var trail := FxTrail.make(_flow(), float(k.get("trail_radius", 0.2)) * (1.3 if skill else 1.0),
		int(k.get("trail_points", 10)), float(k.get("trail_full_speed", 12.0)))
	trail.name = "TraineRempart"
	wall.add_child(trail)
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	_count += 1
	var bow := MeshInstance3D.new()
	bow.name = "FrontRempart"
	var scale := 1.25 if skill else (1.1 if converges else 1.0)
	var r := float(k.get("bow_radius", 0.6)) * scale
	bow.mesh = FxMeshes.crescent_volume(r, float(k.get("bow_half_deg", 70.0)),
		float(k.get("bow_width", 0.26)) * scale, float(k.get("bow_thickness", 0.16)) * scale, 1.0)
	bow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := _volume_material(float(k.get("bow_energy", 1.5)), float(k.get("bow_core", 3.0)), 0.12)
	bow.material_override = vm
	wall.add_child(bow)
	var roll := float(k.get("bow_roll_deg", 18.0)) * (1.0 if _count % 2 == 0 else -1.0)
	var basis := Basis.looking_at(flat, Vector3.UP) * Basis(Vector3.FORWARD, deg_to_rad(roll))
	# Le croissant est centré sur −Z à `r` m : on recule son centre pour que l'arc passe juste devant le rempart
	bow.global_transform = Transform3D(basis, wall.global_position + flat * (float(k.get("bow_ahead", 0.05)) - r))
	var tw := bow.create_tween()
	tw.tween_method(func(v: float) -> void: vm.set_shader_parameter("life", v), 0.0, 1.0, float(k.get("bow_life_s", 0.42)))
	var parent := wall.get_parent()
	FxBursts.emit(parent, FxBursts.SPARKS, wall.global_position, flat + Vector3.UP * 0.2, LIGHT,
		int(k.get("launch_sparks", 6)), 0.8)
	FxBursts.emit(parent, FxBursts.FLARE, wall.global_position, flat, GEM.lerp(CORE, 0.5), 1, 1.0,
		float(k.get("launch_flare", 1.0)) * scale)


## Rempart (ou Bélier) qui touche : éclat, étincelles ivoire et éclats de marbre dans le sens du coup, reflets
## améthyste, lueur brève ; coup lourd : petite onde de choc. Rien devant la cible : elle reste lisible.
static func rempart_hit(parent: Node, pos: Vector3, dir: Vector3, heavy := false) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("hit", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var m := 1.4 if heavy else 1.0
	var at := pos + Vector3.UP * float(k.get("height", 0.9))
	FxBursts.emit(parent, FxBursts.FLARE, at, flat, CORE, 1, 1.0, float(k.get("flare_size", 1.2)) * m)
	FxBursts.emit(parent, FxBursts.SPARKS, at, (flat + Vector3.UP * 0.35).normalized(), LIGHT,
		int(float(k.get("sparks", 10)) * m), 1.0)
	FxBursts.emit(parent, FxBursts.DEBRIS, at - Vector3.UP * 0.3, (flat + Vector3.UP).normalized(), Color.WHITE,
		int(float(k.get("debris", 5)) * m), 0.8)
	FxBursts.emit(parent, FxBursts.EMBERS, at, Vector3.UP, GEM, int(k.get("motes", 3)), 0.9)
	FxBursts.emit(parent, FxBursts.SMOKE, pos + Vector3.UP * 0.1, (flat + Vector3.UP).normalized(), DUST,
		int(k.get("dust", 2)), 0.8, 0.6)
	if heavy:
		FxShock.spawn(parent, pos, float(k.get("heavy_shock_radius", 1.6)), 0.3, 0.7, DUST)
	else:
		# Coup du combo : les dalles se soulèvent sous la cible (le sol obéit au rempart), jamais devant elle
		quake(parent, pos, float(k.get("slabs_radius", 1.4)), 0.06, float(k.get("slabs_power", 0.1)), flat, 80.0)
	HitImpact.flash_light(parent, at, LIGHT, float(k.get("light_energy", 1.3)) * m, 3.0, 0.12)


## Geste du lancer (combo) : croissant de lumière EN VOLUME qui balaie du flanc vers l'avant, à hauteur de buste
## (le bras qui envoie le rempart), traîne lumineuse en retard, étincelles au bout du geste. Côté du bras alterné à
## chaque coup ; le finisher balaie des deux bras, qui se rejoignent devant elle. Mêmes règles que l'entaille du
## Fantassin (R-A1, R-A2), sa propre matière : lumière ivoire à frange améthyste.
static func swing_arc(parent: Node, origin: Vector3, dir: Vector3, finisher: bool) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("arc", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	_count += 1
	var sides := [-1.0, 1.0] if finisher else [1.0 if _count % 2 == 0 else -1.0]
	var radius := float(k.get("radius", 1.3)) * (1.15 if finisher else 1.0)
	var half := float(k.get("half_deg", 60.0))
	var life := float(k.get("life_s", 0.24))
	var sweep := float(k.get("sweep_part", 0.32))
	for side: float in sides:
		var pivot := Node3D.new()
		parent.add_child(pivot)
		pivot.global_transform = Transform3D(Basis.looking_at(flat, Vector3.UP), origin)
		# Arc décalé du côté du bras qui lance, incliné comme un revers de bras
		pivot.rotate_object_local(Vector3.UP, deg_to_rad(side * float(k.get("yaw_deg", 25.0))))
		pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(side * float(k.get("tilt_deg", 14.0))))
		var mats: Array[ShaderMaterial] = []
		var vol := MeshInstance3D.new()
		vol.mesh = FxMeshes.crescent_volume(radius, half, float(k.get("width", 0.32)), float(k.get("thickness", 0.2)), side)
		vol.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var vm := _volume_material(float(k.get("energy", 1.4)), float(k.get("core_energy", 2.6)), sweep)
		vol.material_override = vm
		pivot.add_child(vol)
		mats.append(vm)
		for mode in ([0, 1] if FxShock.quality(parent) >= 1 else [0]):
			var tr := MeshInstance3D.new()
			tr.mesh = FxMeshes.ribbon(radius * 1.03, half * 1.05, float(k.get("trail_width", 0.7)) * (1.15 if mode == 1 else 1.0),
				side)
			tr.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			var tm := ShaderMaterial.new()
			tm.shader = TRAIL_SHADER
			tm.set_shader_parameter("noise_tex", NOISE_TEX)
			tm.set_shader_parameter("mode", mode)
			tm.set_shader_parameter("color", LIGHT.lerp(GEM, 0.25))
			tm.set_shader_parameter("energy", float(k.get("trail_energy", 1.1)))
			tm.set_shader_parameter("opacity", float(k.get("trail_opacity", 0.45)))
			tm.set_shader_parameter("distortion", float(k.get("distortion", 0.016)))
			tm.set_shader_parameter("sweep_part", sweep)
			tm.set_shader_parameter("lag", 0.08 if mode == 0 else 0.12)
			tm.set_shader_parameter("seed", float(_count % 17) * 3.7 + 1.3)
			tr.material_override = tm
			pivot.add_child(tr)
			mats.append(tm)
		var tw := pivot.create_tween()
		tw.tween_method(func(v: float) -> void:
			for m in mats:
				m.set_shader_parameter("life", v), 0.0, 1.0, life)
		tw.tween_callback(pivot.queue_free)
		var tip := pivot.global_transform * (Vector3(-sin(-deg_to_rad(half) * side), 0.0, -cos(deg_to_rad(half))) * radius)
		pivot.create_tween().tween_callback(func() -> void:
			FxBursts.emit(parent, FxBursts.SPARKS, tip, flat, LIGHT, int(k.get("sparks", 6)), 1.0)).set_delay(life * sweep)


## Bélier (dash de Brèche) : front de lumière en volume devant son buste, traîne en tube sur son corps, éclats de
## marbre et poussière arrachés au départ.
static func ram_start(parent: Node, body: Node3D, pos: Vector3, dir: Vector3) -> void:
	var k: Dictionary = _a().get("ram", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	if body != null and body.is_inside_tree():
		var t := FxTrail.make(_flow(), float(k.get("trail_radius", 0.34)), int(k.get("trail_points", 10)),
			float(k.get("trail_full_speed", 10.0)))
		t.set("offset", Vector3.UP * float(k.get("trail_height", 1.0)))
		body.add_child(t)
		t.create_tween().tween_callback(func() -> void: t.call("expire", 0.2)).set_delay(float(k.get("trail_s", 0.3)))
		var r := float(k.get("head_radius", 0.75))
		var head := _energy_piece(body, FxMeshes.crescent_volume(r, 75.0, float(k.get("head_width", 0.32)),
			float(k.get("head_thickness", 0.3)), 1.0), Vector3.ZERO, flat, float(k.get("head_roll_deg", 12.0)),
			float(k.get("head_life_s", 0.3)), float(k.get("energy", 1.6)), float(k.get("core_energy", 3.2)), 0.1)
		if head != null:
			# Croissant presque à plat devant le buste, bombé vers l'avant (le front du bélier, lisible de dos)
			head.global_position = body.global_position + Vector3.UP * 1.0 + flat * (float(k.get("head_ahead", 0.5)) - r)
	FxBursts.emit(parent, FxBursts.DEBRIS, pos + Vector3.UP * 0.15, (-flat + Vector3.UP).normalized(), Color.WHITE,
		int(k.get("debris", 6)), 0.8)
	FxBursts.emit(parent, FxBursts.SMOKE, pos, -flat, DUST, int(k.get("dust", 3)), 1.2, 0.8)


## Mur de garde AAA : merlons de marbre dressés en arc devant elle (un créneau, ils la suivent et tournent avec elle)
## devant le voile de lumière. Rangés sous le pivot « RempartPierre » du mur, au ras du sol.
static func _guard_stones(wall: MeshInstance3D, facing: Vector3) -> void:
	var g: Dictionary = _a().get("guard", {})
	var pivot := Node3D.new()
	pivot.name = "RempartPierre"
	wall.add_child(pivot)
	pivot.position = Vector3.DOWN * wall.position.y
	_orient(pivot, facing)
	var mat := _stone_material()
	var n := int(g.get("merlons", 5))
	var arc := deg_to_rad(float(g.get("arc_deg", 110.0)))
	var r := float(g.get("radius", 1.15))
	for i in n:
		var mi := _stone(pivot, mat, false)
		if mi == null:
			return
		var a := lerpf(-arc * 0.5, arc * 0.5, (float(i) + 0.5) / float(n))
		var d := Vector3(sin(a), 0.0, -cos(a))
		# Créneau : merlons hauts et bas en alternance, plus bas sur les côtés
		var h := float(g.get("merlon_height", 0.8)) * (1.0 if i % 2 == 0 else float(g.get("low_ratio", 0.75))) \
			* (1.0 - 0.2 * absf(a) / maxf(arc, 0.01))
		var rot := Basis.looking_at(d, Vector3.UP)
		var dims := Vector3(float(g.get("merlon_width", 0.5)), h, float(g.get("merlon_depth", 0.3)))
		var place := func(v: float) -> void:
			mi.transform = Transform3D(rot * Basis.from_scale(Vector3(dims.x, dims.y * maxf(v, 0.02), dims.z)),
				d * r + Vector3.DOWN * h * (1.0 - v) * 0.9)
		place.call(0.0)
		var tw := mi.create_tween()
		tw.tween_interval(float(i) * 0.025)
		tw.tween_method(place, 0.0, 1.0, 0.1).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	pivot.create_tween().tween_method(func(v: float) -> void: mat.set_shader_parameter("heat", v), 1.0,
		float(g.get("rest_heat", 0.35)), 0.45)


static func _orient(node: Node3D, facing: Vector3) -> void:
	var flat := Vector3(facing.x, 0.0, facing.z)
	if flat.length() > 0.01:
		node.global_basis = Basis.looking_at(flat.normalized(), Vector3.UP)


## Coup chargé en cours (Mur d'acier) : des pierres taillées se lèvent et flottent autour d'elle, plus nombreuses avec
## la charge ; à pleine charge, éclat, reflets de gemme et lueur. Les deux rendus (peint / AAA).
static func charge_pulse(parent: Node, feet: Vector3, ratio: float, full: bool) -> void:
	if not aaa():
		float_chips(parent, feet, 3 + int(maxf(ratio, 0.0) * 5.0), 1.0, 0.6)
		if full:
			rift(parent, feet, 2.2, 0.9, 0.4)
		return
	var k: Dictionary = _a().get("charge", {})
	float_blocks(parent, feet, 2 + int(maxf(ratio, 0.0) * float(k.get("blocks", 3))), float(k.get("radius", 1.1)), 0.7)
	if full:
		FxBursts.emit(parent, FxBursts.FLARE, feet + Vector3.UP * 1.1, Vector3.UP, CORE, 1, 1.0, float(k.get("full_flare", 1.6)))
		FxBursts.emit(parent, FxBursts.EMBERS, feet + Vector3.UP * 1.1, Vector3.UP, GEM, 8, 1.0)
		HitImpact.flash_light(parent, feet + Vector3.UP * 1.2, LIGHT, 2.0, 4.0, 0.2)


## Saut annulé du combo (Bond du bélier) : les dalles se soulèvent sous ses pieds au départ.
static func leap(parent: Node, feet: Vector3) -> void:
	if not aaa():
		float_chips(parent, feet, 5, 0.6, 0.6)
		return
	quake(parent, feet, float(_a().get("leap_radius", 1.6)), 0.08, 0.1)


## Rempart qui sort de terre en ligne droite (Chute du rempart) de `start` sur `length` m : merlons hauts et bas en
## alternance, l'un après l'autre, puis ils redescendent ; éclats et poussière au bout.
static func wall_line(parent: Node, start: Vector3, flat: Vector3, length: float, duration := 0.25) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("line", {})
	var step := float(k.get("step", 0.62))
	var n := maxi(int(length / step), 2)
	for i in n:
		var t := (float(i) + 0.5) / float(n)
		var h := float(k.get("merlon_height", 1.1)) * (1.0 if i % 2 == 0 else float(k.get("low_ratio", 0.7))) \
			* lerpf(0.9, 1.1, t)
		pillar(parent, start + flat * length * t, h, step * float(k.get("fill", 0.9)), float(k.get("hold_s", 0.35)),
			duration * t, flat.cross(Vector3.UP), h, true)
	var end := start + flat * length
	parent.create_tween().tween_callback(func() -> void:
		FxBursts.emit(parent, FxBursts.DEBRIS, end + Vector3.UP * 0.2, (flat + Vector3.UP).normalized(), Color.WHITE, 8, 1.0)
		FxBursts.emit(parent, FxBursts.SMOKE, start + flat * length * 0.5, Vector3.UP, DUST, 4, 1.0, 1.2)
		HitImpact.flash_light(parent, end + Vector3.UP, LIGHT, 1.8, 4.0, 0.2)).set_delay(duration)


## Poussée des remparts (coup chargé relâché) : un front de force en volume part devant elle jusqu'à la portée et
## les dalles se soulèvent dans l'éventail, de près vers loin.
static func push_front(parent: Node, origin: Vector3, dir: Vector3, reach: float, half_deg: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("push", {})
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var r := float(k.get("front_radius", 1.3))
	var front := _energy_piece(parent, FxMeshes.crescent_volume(r, half_deg * 0.85, float(k.get("front_width", 0.45)),
		float(k.get("front_thickness", 0.34)), 1.0), origin + Vector3.UP * float(k.get("front_height", 0.8)),
		flat, 0.0, float(k.get("front_life_s", 0.36)), float(k.get("energy", 1.7)), float(k.get("core_energy", 3.4)), 0.15)
	if front != null:
		front.create_tween().tween_property(front, "global_position", front.global_position + flat * maxf(reach - r, 0.5),
			float(k.get("travel_s", 0.2))).set_ease(Tween.EASE_OUT)
	quake(parent, origin, reach, float(k.get("travel_s", 0.2)), float(k.get("power", 0.4)), flat, half_deg)


## Citadelle de Faille (ultime), préparation : des tours de marbre se lèvent de part et d'autre d'elle (à
## ±`tower_side_deg` de son regard : elles l'encadrent comme une porte de forteresse, sans jamais se placer entre la
## caméra et elle ni devant la cible) et tiennent pendant la vague ; des pierres taillées s'élèvent, lueur ivoire.
static func citadel_rise(parent: Node, center: Vector3, duration: float, facing := Vector3.FORWARD) -> void:
	var c: Dictionary = _a().get("citadel", {})
	var n := int(c.get("towers", 2)) / (2 if FxShock.quality(parent) < 1 and int(c.get("towers", 2)) > 2 else 1)
	var fwd := Vector3(facing.x, 0.0, facing.z)
	fwd = fwd.normalized() if fwd.length() > 0.01 else Vector3.FORWARD
	var side := deg_to_rad(float(c.get("tower_side_deg", 75.0)))
	for i in n:
		# Alternance gauche / droite, en s'écartant vers l'arrière pour les tours suivantes
		var s := 1.0 if i % 2 == 0 else -1.0
		var d := fwd.rotated(Vector3.UP, s * (side + float(i / 2) * deg_to_rad(30.0)))
		pillar(parent, center + d * float(c.get("tower_radius", 1.6)), float(c.get("tower_height", 2.2)),
			float(c.get("tower_width", 0.6)), duration + float(c.get("tower_hold_s", 0.6)), float(i) * 0.04, d)
	float_blocks(parent, center, int(c.get("rising_blocks", 8)), float(c.get("tower_radius", 1.6)) * 1.2,
		duration + 0.7, 1.3)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.4, Vector3.UP, GEM, 10, 1.0)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.4, LIGHT, 2.2, 5.0, duration)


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
