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
const WAVE_SHADER := preload("res://assets/shaders/fx_energy_wave.gdshader")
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
## Poussière de pierre (liseré des ondes de choc, fumée)
const DUST := Color(0.62, 0.57, 0.5)

static var _count := 0
static var _quad: QuadMesh
static var _spike_meshes: Array[CylinderMesh] = []
static var _stone_mat: StandardMaterial3D
static var _chip: BoxMesh
## Vagues d'énergie AAA vivantes (plafond `vfx > aaa > wave > max_waves`, moitié en qualité d'effets basse)
static var _waves_alive := 0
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
		# AAA (langage noble) : plus de déchirure de la Faille, un éclat de lumière ivoire
		FxBursts.emit(parent, FxBursts.FLARE, pos + Vector3.UP * height * 0.4, Vector3.UP, CORE, 1, 1.0, width * 1.6)
		FxBursts.emit(parent, FxBursts.SPARKS, pos + Vector3.UP * 0.4, Vector3.UP, LIGHT, 8, 0.8)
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
		# AAA : poussière lumineuse ivoire qui monte (plus d'éclats de pierre qui flottent)
		FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.3, Vector3.UP, LIGHT.lerp(GEM, 0.3), count, 0.8)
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
## `hero` : position du héros qui frappe (rendu AAA : une vague loin de lui part à l'opposé de lui ; une vague sous
## ses pieds part à l'opposé de la caméra). Ignorée par le rendu « peint ».
static func wave(parent: Node, center: Vector3, radius: float, duration: float, power := 0.5,
		hero := Vector3.INF) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	if aaa():
		var away := Vector3.ZERO
		var half := -1.0
		var shown := radius
		if hero != Vector3.INF and Vector2(center.x - hero.x, center.z - hero.z).length() > 1.5:
			away = Vector3(center.x - hero.x, 0.0, center.z - hero.z)
			half = float(_a().get("wave", {}).get("spread_far_deg", 150.0))
			# Le front ne revient jamais jusqu'à lui (il lui entourerait les jambes) : il s'arrête à `hero_gap` m de lui
			shown = clampf(away.length() - float(_a().get("wave", {}).get("hero_gap", 1.0)), radius * 0.5, radius)
		wave_burst(parent, center, shown, duration, power, away, half)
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
		line_wave(parent, start, flat, length, duration)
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
		# AAA : bouclier d'énergie en ogive devant lui, voile de lumière ivoire discret en fond
		mat.set_shader_parameter("color", LIGHT)
		mat.set_shader_parameter("energy", float(_a().get("guard", {}).get("veil_energy", 0.5)))
		_guard_shield(mi, facing)
	return mi


## Oriente le mur de garde vers `facing` (appelé quand le héros tourne).
static func face_guard(wall: MeshInstance3D, facing: Vector3) -> void:
	if wall != null and is_instance_valid(wall):
		(wall.material_override as ShaderMaterial).set_shader_parameter("facing", facing)
		var shield := wall.get_node_or_null("Bouclier") as Node3D
		if shield != null:
			_orient(shield, facing)


## Coup encaissé en garde : le mur s'illumine ; `perfect` : parade parfaite (plus fort, déchirure).
static func guard_hit(wall: MeshInstance3D, perfect: bool) -> void:
	if wall == null or not is_instance_valid(wall):
		return
	var mat := wall.material_override as ShaderMaterial
	var tw := wall.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("hit", v), 1.5 if perfect else 1.0, 0.0, 0.3)
	var shield := wall.get_node_or_null("Bouclier") as Node3D
	if shield != null:
		# AAA : étincelles sur le bouclier ; parade parfaite : éclat, onde, reflets de gemme
		var front := shield.global_position - shield.global_basis.z * float(_a().get("guard", {}).get("shield_ahead", 1.1))
		var scene := wall.get_parent().get_parent()
		FxBursts.emit(scene, FxBursts.SPARKS, front, -shield.global_basis.z + Vector3.UP * 0.3, LIGHT,
			14 if perfect else 7, 1.0)
		if perfect:
			FxBursts.emit(scene, FxBursts.FLARE, front, Vector3.UP, CORE, 1, 1.0, 2.0)
			FxBursts.emit(scene, FxBursts.EMBERS, front, Vector3.UP, GEM, 8, 1.0)
			FxShock.spawn(scene, wall.get_parent().global_position, 2.4, 0.35, 0.8, DUST)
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
	# Lumière au ras du sol, où s'ouvrent les failles (2026-12-08 : à 1,4 m elle éclairait surtout Brèche)
	HitImpact.flash_light(parent, center + Vector3.UP * 0.3, VIOLET, 2.0, 5.0, duration)


# --- Briques AAA (2026-11-24) ------------------------------------------------------------------------------------
# Langage NOBLE (Juan David, 2026-11-24 : « un kit plus noble », « un vrai protecteur » à la Galio ; puis « j'aime pas
# les remparts [de pierre qui sortent du sol] ; plutôt une vague d'énergie provoquée par ses remparts volants à lui ») :
# **ses remparts volants libèrent des vagues d'énergie**. Fronts d'énergie EN VOLUME, dressés à mi-hauteur, qui
# s'élargissent depuis le point d'impact (shader `fx_energy_wave`), gestes et traînes de lumière ivoire à frange
# améthyste (ses gemmes). Jamais posé au sol (pas d'anneau, réservé aux télégraphes ennemis), jamais entre la caméra
# du joueur local et le héros. Pas d'or (récompenses) ; le violet ne reste qu'en frange et en reflets de gemme. La
# Faille brute (déchirures, cristaux) est réservée à un futur héros.

## Vrai quand le rendu AAA est choisi (`heroes/breche.json > vfx > style`, "aaa" par défaut ; "peint" = 2026-11-22).
static func aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


static func _a() -> Dictionary:
	return cfg().get("aaa", {})


## Vague d'énergie EN VOLUME : un front en arc dressé à `height` m, centré sur `dir`, qui s'élargit de `r0` à `r1` m
## dans un éventail de ±`half_deg` en `life` s, puis se défait. Plafond `max_waves` vagues vivantes (moitié en qualité
## d'effets basse). Renvoie le pivot (null au plafond ou hors de l'arbre).
static func energy_wave(parent: Node, origin: Vector3, dir: Vector3, r0: float, r1: float, half_deg: float, life: float,
		power := 0.5) -> Node3D:
	if parent == null or not parent.is_inside_tree() or r1 <= 0.05:
		return null
	var w: Dictionary = _a().get("wave", {})
	var cap := int(w.get("max_waves", 12))
	if FxShock.quality(parent) < 1:
		cap /= 2
	if _waves_alive >= cap:
		return null
	_count += 1
	_waves_alive += 1
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var pivot := Node3D.new()
	pivot.tree_exited.connect(func() -> void: _waves_alive = maxi(_waves_alive - 1, 0), CONNECT_ONE_SHOT)
	parent.add_child(pivot)
	var height := float(w.get("height", 0.55)) * lerpf(0.9, 1.2, power)
	pivot.global_transform = Transform3D(Basis.looking_at(flat, Vector3.UP), origin + Vector3.UP * height)
	var mi := MeshInstance3D.new()
	# Maillage de rayon 1 : le pivot est mis à l'échelle en X et Z (le rayon grandit, la hauteur du front reste)
	var width := float(w.get("width", 0.5)) * lerpf(0.8, 1.3, power) / r1
	var thick := float(w.get("thickness", 0.7)) * lerpf(0.8, 1.3, power)
	mi.mesh = FxMeshes.crescent_volume(1.0, half_deg, clampf(width, 0.04, 0.6), thick, 1.0)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.extra_cull_margin = r1
	var m := ShaderMaterial.new()
	m.shader = WAVE_SHADER
	m.set_shader_parameter("noise_tex", NOISE_TEX)
	m.set_shader_parameter("deep_color", DEEP)
	m.set_shader_parameter("body_color", LIGHT)
	m.set_shader_parameter("core_color", CORE)
	var scale := float(_a().get("volume_scale", 1.0))
	m.set_shader_parameter("energy", float(w.get("energy", 1.4)) * scale)
	m.set_shader_parameter("core_energy", float(w.get("core_energy", 2.6)) * scale)
	m.set_shader_parameter("seed", float(_count % 17) * 3.7)
	mi.material_override = m
	pivot.add_child(mi)
	pivot.scale = Vector3(r0, 1.0, r0)
	var tw := pivot.create_tween().set_parallel()
	tw.tween_property(pivot, "scale", Vector3(r1, 1.0, r1), life).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tw.tween_method(func(v: float) -> void: m.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.chain().tween_callback(pivot.queue_free)
	return pivot


## Direction qui fuit la caméra du joueur local depuis `center` (la vague part vers l'écran du fond, jamais vers la
## caméra) ; `fallback` sans caméra (tests, serveur).
static func _away_from_camera(parent: Node, center: Vector3, fallback := Vector3.FORWARD) -> Vector3:
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	if cam == null:
		return fallback
	var d := Vector3(center.x - cam.global_position.x, 0.0, center.z - cam.global_position.z)
	return d.normalized() if d.length() > 0.3 else fallback


## Grande vague (AAA de `wave`) : le front principal part du point d'impact dans un éventail de ±`half_deg` (défaut :
## ±`spread_deg`, tourné à l'opposé de la caméra si `dir` est nul ; loin du héros, `wave` passe ±`spread_far_deg` à
## l'opposé du héros : la moitié proche passe devant les ennemis), un second front plus fin le suit en écho ; onde
## de choc qui déforme l'image, étincelles ivoire, reflets améthyste, éclats de pierre des remparts, éclat lumineux.
## `power` 0..1 (1 = Citadelle) règle la taille.
static func wave_burst(parent: Node, center: Vector3, radius: float, duration: float, power := 0.5,
		dir := Vector3.ZERO, half_deg := -1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var w: Dictionary = _a().get("wave", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else _away_from_camera(parent, center)
	var half := half_deg if half_deg > 0.0 else float(w.get("spread_deg", 110.0))
	var life := duration + float(w.get("linger_s", 0.25))
	energy_wave(parent, center, flat, float(w.get("start_radius", 0.4)), radius, half, life, power)
	var echo := float(w.get("echo_delay_s", 0.08))
	parent.create_tween().tween_callback(func() -> void:
		energy_wave(parent, center, flat, float(w.get("start_radius", 0.4)), radius * float(w.get("echo_ratio", 0.75)),
			half * 0.9, life, power * 0.6)).set_delay(echo)
	FxShock.spawn(parent, center, radius * float(w.get("shock_ratio", 1.1)), 0.4 + duration, 0.8 + power * 0.6, DUST)
	var front := center + flat * minf(radius * 0.3, 1.0)
	FxBursts.emit(parent, FxBursts.SPARKS, front + Vector3.UP * 0.5, (flat + Vector3.UP * 0.6).normalized(), LIGHT,
		int(w.get("sparks", 14)), 1.0)
	FxBursts.emit(parent, FxBursts.EMBERS, front + Vector3.UP * 0.6, Vector3.UP, GEM, int(w.get("motes", 8)), 1.2)
	FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3.UP * 0.3, (Vector3.UP + flat * 0.5).normalized(), Color.WHITE,
		int(w.get("debris", 6)), 0.9)
	FxBursts.emit(parent, FxBursts.SMOKE, center, Vector3.UP, DUST, int(w.get("dust", 4)), 1.0 + power, 0.7 + radius * 0.15)
	FxBursts.emit(parent, FxBursts.FLARE, center + Vector3.UP * 0.8, Vector3.UP, CORE, 1, 1.0,
		float(w.get("flare_size", 2.0)) * (0.8 + power * 0.6))
	HitImpact.flash_light(parent, center + Vector3.UP * 1.0, LIGHT, float(w.get("light_energy", 2.4)) * lerpf(0.7, 1.3, power),
		radius * 2.0, 0.3)


## Matériau « énergie en volume » à la rampe de Brèche (gestes, fronts) : frange améthyste → ivoire → blanc chaud.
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


## Pièce en volume (croissant, lance) posée à `origin` vers `dir`, roulée de `roll_deg`, animée sur `life` s.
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

## Geste du lancer (combo) : croissant de lumière EN VOLUME qui balaie du flanc vers l'avant, à hauteur de buste
## (le bras qui envoie le rempart), traîne lumineuse en retard, étincelles au bout du geste. Côté du bras alterné à
## chaque coup ; le finisher balaie des deux bras, qui se rejoignent devant lui. Mêmes règles que l'entaille du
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


## Rempart (ou Bélier) qui touche : éclat, étincelles ivoire, éclats de pierre et reflets améthyste dans le sens du
## coup, lueur brève ; coup du combo : une petite vague d'énergie part de la cible vers l'avant (jamais devant elle).
## `heavy` (compétence, convergence, Bélier) : petite onde de choc, la grande vague étant jouée par l'onde du coup.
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
	if heavy:
		FxShock.spawn(parent, pos, float(k.get("heavy_shock_radius", 1.6)), 0.3, 0.7, DUST)
	else:
		energy_wave(parent, pos, flat, float(k.get("wave_r0", 0.3)), float(k.get("wave_radius", 1.8)),
			float(k.get("wave_half_deg", 55.0)), float(k.get("wave_life_s", 0.32)), float(k.get("wave_power", 0.2)))
	HitImpact.flash_light(parent, at, LIGHT, float(k.get("light_energy", 1.3)) * m, 3.0, 0.12)


## Bélier (dash de Brèche) : front de lumière en volume devant son buste, traîne en tube sur son corps, éclats de
## pierre et poussière arrachés au départ.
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


## Garde AAA : un bouclier d'énergie dressé devant lui — deux arcs pleins (haut et bas) qui dessinent l'ogive de ses
## remparts joints (planche `vfx_breche_lancer_garde_v1`), voile de lumière ivoire en fond. Rangé sous le pivot
## « Bouclier » du mur : il suit le héros et tourne avec lui.
static func _guard_shield(wall: MeshInstance3D, facing: Vector3) -> void:
	var g: Dictionary = _a().get("guard", {})
	var pivot := Node3D.new()
	pivot.name = "Bouclier"
	wall.add_child(pivot)
	pivot.position = Vector3.DOWN * wall.position.y + Vector3.UP * float(g.get("shield_height", 1.0))
	_orient(pivot, facing)
	var r := float(g.get("shield_radius", 0.95))
	var arc := FxMeshes.crescent_volume(r, float(g.get("shield_half_deg", 80.0)), float(g.get("shield_width", 0.18)),
		float(g.get("shield_thickness", 0.14)), 1.0)
	for half in 2:
		var mi := MeshInstance3D.new()
		mi.mesh = arc
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var vm := _volume_material(float(g.get("energy", 1.3)), float(g.get("core_energy", 2.4)), 0.06)
		vm.set_shader_parameter("erosion", 0.0)
		mi.material_override = vm
		pivot.add_child(mi)
		# Arc dressé dans le plan face au regard, devant lui, bombé vers le haut (puis vers le bas)
		mi.position = Vector3.FORWARD * float(g.get("shield_ahead", 1.1))
		mi.rotate_object_local(Vector3.RIGHT, PI * 0.5 * (1.0 if half == 0 else -1.0))
		mi.scale = Vector3(1.0, 1.0, float(g.get("shield_stretch", 1.25)))
		var tw := mi.create_tween()
		tw.tween_method(func(v: float) -> void: vm.set_shader_parameter("life", v), 0.0,
			float(g.get("hold_life", 0.3)), 0.12)


static func _orient(node: Node3D, facing: Vector3) -> void:
	var flat := Vector3(facing.x, 0.0, facing.z)
	if flat.length() > 0.01:
		node.global_basis = Basis.looking_at(flat.normalized(), Vector3.UP)


## Coup chargé en cours (Mur d'acier) : poussière lumineuse qui monte autour de lui, plus dense avec la charge ; à
## pleine charge, éclat ivoire et reflets de gemme. Les deux rendus (peint / AAA).
static func charge_pulse(parent: Node, feet: Vector3, ratio: float, full: bool) -> void:
	if not aaa():
		float_chips(parent, feet, 3 + int(maxf(ratio, 0.0) * 5.0), 1.0, 0.6)
		if full:
			rift(parent, feet, 2.2, 0.9, 0.4)
		return
	var k: Dictionary = _a().get("charge", {})
	FxBursts.emit(parent, FxBursts.EMBERS, feet + Vector3.UP * 0.3, Vector3.UP, LIGHT.lerp(GEM, 0.3),
		3 + int(maxf(ratio, 0.0) * float(k.get("motes", 6))), 0.8)
	if full:
		FxBursts.emit(parent, FxBursts.FLARE, feet + Vector3.UP * 1.1, Vector3.UP, CORE, 1, 1.0, float(k.get("full_flare", 1.6)))
		FxBursts.emit(parent, FxBursts.EMBERS, feet + Vector3.UP * 1.1, Vector3.UP, GEM, 8, 1.0)
		# Plus de lumière sur son buste quand la charge est pleine (2026-12-08) : aucun coup n'est encore parti


## Saut annulé du combo (Bond du bélier) : petite vague d'énergie sous ses pieds au départ.
static func leap(parent: Node, feet: Vector3) -> void:
	if not aaa():
		float_chips(parent, feet, 5, 0.6, 0.6)
		return
	wave_burst(parent, feet, float(_a().get("leap_radius", 1.6)), 0.12, 0.1)


## Vague en ligne (Chute du rempart) : un front étroit qui court de `start` sur `length` m, avec un écho.
static func line_wave(parent: Node, start: Vector3, flat: Vector3, length: float, duration := 0.25) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("line", {})
	energy_wave(parent, start, flat, 0.3, length, float(k.get("half_deg", 22.0)), duration + float(k.get("linger_s", 0.2)),
		float(k.get("power", 0.5)))
	parent.create_tween().tween_callback(func() -> void:
		FxBursts.emit(parent, FxBursts.SPARKS, start + flat * length + Vector3.UP * 0.5, flat, LIGHT, 10, 1.0)
		FxBursts.emit(parent, FxBursts.SMOKE, start + flat * length * 0.5, Vector3.UP, DUST, 3, 1.0, 1.0)
		HitImpact.flash_light(parent, start + flat * length + Vector3.UP, LIGHT, 1.8, 4.0, 0.2)).set_delay(duration)


## Poussée des remparts (coup chargé relâché) : un front de force en volume part devant lui jusqu'à la portée,
## suivi de la vague d'énergie dans l'éventail du coup.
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
	wave_burst(parent, origin + flat * 0.6, reach, float(k.get("travel_s", 0.2)), float(k.get("power", 0.4)), flat, half_deg)


## Citadelle (ultime), préparation : ses deux remparts d'énergie tournent autour de lui en se resserrant (deux arcs
## pleins), la poussière lumineuse monte, lueur ivoire ; la grande vague part au déclenchement (`wave`, power 1).
static func citadel_rise(parent: Node, center: Vector3, duration: float, facing := Vector3.FORWARD) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var c: Dictionary = _a().get("citadel", {})
	var spin := Node3D.new()
	parent.add_child(spin)
	spin.global_position = center + Vector3.UP * float(c.get("orbit_height", 1.0))
	_orient(spin, facing)
	var r := float(c.get("orbit_radius", 1.5))
	var arc := FxMeshes.crescent_volume(r, float(c.get("orbit_half_deg", 55.0)), float(c.get("orbit_width", 0.3)),
		float(c.get("orbit_thickness", 0.22)), 1.0)
	var mats: Array[ShaderMaterial] = []
	for i in 2:
		var mi := MeshInstance3D.new()
		mi.mesh = arc
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var vm := _volume_material(float(c.get("energy", 1.6)), float(c.get("core_energy", 3.0)), 0.2)
		mi.material_override = vm
		spin.add_child(mi)
		# Les deux arcs sur les flancs, jamais côté caméra au départ
		mi.rotation.y = PI * 0.5 + PI * float(i)
		mats.append(vm)
	var total := duration + float(c.get("orbit_linger_s", 0.25))
	var tw := spin.create_tween().set_parallel()
	tw.tween_property(spin, "rotation:y", spin.rotation.y + TAU * float(c.get("orbit_turns", 0.75)), total)
	tw.tween_property(spin, "scale", Vector3.ONE * float(c.get("orbit_close", 0.55)), total).set_ease(Tween.EASE_IN)
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, total)
	tw.chain().tween_callback(spin.queue_free)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.4, Vector3.UP, GEM, 10, 1.0)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.2, Vector3.UP, LIGHT, 12, 0.8)
	# Plus de lumière au-dessus de Brèche pendant la préparation (2026-12-08) : elle allumait son corps alors qu'aucun
	# coup n'est parti ; les arcs émissifs se voient seuls, la grande vague éclaire au déclenchement (`wave`)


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
