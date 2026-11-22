extends RefCounted
## Effets du Fantassin Rouillé, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très
## différents entre chaque personnage », plus de cercles génériques au sol). Langage visuel propre au héros :
## énergie turquoise + acier blanc + ferraille rouillée. Formes tranchantes : entailles qui se tracent, dalles fendues,
## éclats de métal, poussière de pierre. Jamais d'anneau au sol (réservé aux télégraphes des ennemis).
## Présentation seulement (ADR-0005) : aucune lecture de hasard de jeu, aucune écriture dans la simulation. La variété
## vient d'un compteur. Réglages : `assets/data/heroes/fantassin.json` > `vfx`.
##
## Exemple :
##   FantassinFx.slash(get_parent(), origine, sens, 2.8, 70.0, 1.0, 20.0, FantassinFx.COMBO)
##   FantassinFx.ground_gash(get_parent(), pied, sens, 4.0)

const SLASH_SHADER := preload("res://assets/shaders/fx_fantassin_slash.gdshader")
const GASH_SHADER := preload("res://assets/shaders/fx_ground_gash.gdshader")
const DUST_SHADER := preload("res://assets/shaders/fx_dust.gdshader")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")

const ENERGY := Color(0.25, 0.95, 0.85)
const STEEL := Color(0.85, 1.0, 1.0)
const RUST := Color(0.62, 0.32, 0.17)

## Nature d'une entaille : coup de combo, finisher (vertical, plus large), coup de dash, moulinet (tour complet)
const COMBO := 0
const FINISHER := 1
const DASH := 2
const SPIN := 3

static var _count := 0
static var _arcs := {}
static var _quad: QuadMesh
static var _plane: PlaneMesh
static var _chunk: BoxMesh
static var _stone_mat: StandardMaterial3D
static var _iron_mat: StandardMaterial3D
const _ARC_CACHE_MAX := 32


## Rendu « peint » actif (options vidéo) : sinon le jeu garde les anciens effets, pour comparer.
static func enabled(tree_node: Node) -> bool:
	if tree_node == null or not tree_node.is_inside_tree():
		return true
	var settings := tree_node.get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return not (v is Dictionary and int((v as Dictionary).get("render_look", 1)) == 0)


static func cfg() -> Dictionary:
	return GameData.get_domain("hero_fantassin").get("vfx", {})


# --- Entaille d'épée -------------------------------------------------------------------------------------------------

## Entaille qui se trace pendant le coup. `side` : sens du balayage (+1 / −1) ; `tilt_deg` : inclinaison du plan du coup
## (le finisher tombe presque à la verticale). Deux couches : l'entaille vive et sa traîne, plus des éclats d'acier.
static func slash(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, side: float,
		tilt_deg: float, kind := COMBO) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var c: Dictionary = cfg().get("slash", {})
	var k: Dictionary = c.get(["combo", "finisher", "dash", "spin"][kind], {})
	var width := float(k.get("width", 0.8))
	var life := float(k.get("life_s", 0.26))
	_count += 1
	var mesh := _arc(radius, half_deg, width, side)
	for ghost in [1.0, 0.0]:
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var mat := ShaderMaterial.new()
		mat.shader = SLASH_SHADER
		mat.set_shader_parameter("energy_color", ENERGY)
		mat.set_shader_parameter("edge_color", STEEL)
		mat.set_shader_parameter("energy", float(k.get("energy", 2.4)) * (0.6 if ghost > 0.5 else 1.0))
		mat.set_shader_parameter("ghost", ghost)
		mat.set_shader_parameter("sweep_part", float(k.get("sweep_part", 0.32)))
		mat.set_shader_parameter("seed", float(_count % 17) * 3.7)
		mi.material_override = mat
		parent.add_child(mi)
		mi.global_position = origin
		mi.global_rotation = Vector3(0.0, atan2(-dir.x, -dir.z), 0.0)
		mi.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
		var l := life * (1.35 if ghost > 0.5 else 1.0)
		var tw := mi.create_tween().set_parallel()
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, l)
		if ghost > 0.5:
			mi.scale = Vector3(0.96, 1.0, 0.96)
			tw.tween_property(mi, "scale", Vector3(1.1, 1.0, 1.1), l).set_ease(Tween.EASE_OUT)
		tw.chain().tween_callback(mi.queue_free)
	# Éclats d'acier arrachés au bout de la lame, dans le sens du balayage
	var sweep := Vector3(dir.z, 0.0, -dir.x) * side
	ImpactSparks.spawn(parent, origin + dir * radius * 0.8, (dir * 0.6 + sweep).normalized(), STEEL,
		int(k.get("sparks", 6)), 7.5, 0.22, 0.7)


## Croissant dans le plan XZ, centré sur −Z ; UV.x : 0 = queue → 1 = tête (côté d'arrivée), UV.y : 0 = bord → 1 = dedans.
static func _arc(radius: float, half_deg: float, width: float, side: float) -> ArrayMesh:
	var key := "%.2f|%.1f|%.2f|%d" % [radius, half_deg, width, signi(roundi(side))]
	if _arcs.has(key):
		return _arcs[key]
	if _arcs.size() >= _ARC_CACHE_MAX:
		_arcs.clear()
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n := 32
	var rows := 4
	var half := deg_to_rad(half_deg)
	var grid: Array = []
	for i in n + 1:
		var t := float(i) / n
		var a := lerpf(half, -half, t) * side
		var d := Vector3(-sin(a), 0.0, -cos(a))
		# Plus épais vers la tête : la matière fraîche est la plus large
		var w := width * (0.25 + 0.75 * sin(t * PI * 0.5))
		var col: Array = []
		for r in rows + 1:
			var v := float(r) / rows
			col.append([d * maxf(radius - w * v, 0.1), Vector2(t, v)])
		grid.append(col)
	for i in n:
		for r in rows:
			var q := [grid[i][r], grid[i + 1][r], grid[i + 1][r + 1], grid[i][r + 1]]
			for j in [0, 1, 2, 0, 2, 3]:
				st.set_uv(q[j][1])
				st.add_vertex(q[j][0])
	var mesh := st.commit()
	_arcs[key] = mesh
	return mesh


# --- Sol fendu, poussière, débris ------------------------------------------------------------------------------------

## Fente au sol qui part de `start` dans le sens `dir` (`rays` = 1), ou étoile de `rays` fentes centrée sur `start`.
static func ground_gash(parent: Node, start: Vector3, dir: Vector3, length: float, width := 1.2, life := 0.9,
		rays := 1, energy := -1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_count += 1
	if _plane == null:
		_plane = PlaneMesh.new()
		_plane.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _plane
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = GASH_SHADER
	mat.set_shader_parameter("energy_color", ENERGY)
	mat.set_shader_parameter("rays", float(rays))
	mat.set_shader_parameter("seed", float(_count % 23) * 1.9)
	var g: Dictionary = cfg().get("gash", {})
	mat.set_shader_parameter("energy", energy if energy > 0.0 else float(g.get("energy", 3.0)))
	# Étoile : le panneau est bien plus grand, la fente doit rester fine (largeurs en proportion du panneau)
	mat.set_shader_parameter("core_width", float(g.get("core_width", 0.13)) * (0.6 if rays > 1 else 1.0))
	mat.set_shader_parameter("scorch_width", float(g.get("scorch_width", 0.5)) * (0.45 if rays > 1 else 1.0))
	mi.material_override = mat
	mi.extra_cull_margin = length
	parent.add_child(mi)
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var lift := Vector3.UP * float(g.get("lift", 0.04))
	if rays > 1:
		mi.global_position = start + lift
		mi.scale = Vector3(length, 1.0, length)
		mi.global_rotation.y = atan2(flat.x, flat.z)
	else:
		# Le plan est en XZ, x = le long de la fente : on l'aligne sur `dir`
		mi.global_position = start + flat * length * 0.5 + lift
		mi.global_rotation.y = atan2(-flat.z, flat.x)
		mi.scale = Vector3(length * 0.5, 1.0, width * 0.5)
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(mi.queue_free)


## Bouffées de poussière de pierre réparties autour de `center` (rayon `radius`), qui gonflent et montent un peu.
## `glow` > 0 : cœur teinté de turquoise au tout début (coups chargés d'énergie).
static func dust(parent: Node, center: Vector3, count: int, radius: float, size := 1.0, life := 0.7, glow := 0.0) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(2.0, 2.0)
	var d: Dictionary = cfg().get("dust", {})
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0) * 0.6) / float(count)
		var off := Vector3(cos(a), 0.0, sin(a)) * radius * lerpf(0.5, 1.0, _h(_count, 1))
		var mi := MeshInstance3D.new()
		mi.mesh = _quad
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.extra_cull_margin = size * 2.0
		var mat := ShaderMaterial.new()
		mat.shader = DUST_SHADER
		mat.set_shader_parameter("tint", Color(str(d.get("tint", "#6B707C"))))
		mat.set_shader_parameter("glow_color", ENERGY)
		mat.set_shader_parameter("glow", glow)
		mat.set_shader_parameter("size", size * lerpf(0.7, 1.15, _h(_count, 2)))
		mat.set_shader_parameter("seed", float(_count % 31) * 1.3)
		mat.set_shader_parameter("opacity", float(d.get("opacity", 0.5)))
		mi.material_override = mat
		parent.add_child(mi)
		var p0 := center + off + Vector3.UP * size * 0.45
		mi.global_position = p0
		var drift := off.normalized() * radius * 0.4 + Vector3.UP * size * 0.5
		var l := life * lerpf(0.8, 1.2, _h(_count, 3))
		var tw := mi.create_tween().set_parallel()
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, l)
		tw.tween_property(mi, "global_position", p0 + drift, l).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
		tw.chain().tween_callback(mi.queue_free)


## Éclats de dalle (pierre) ou de ferraille (`iron` = vrai) projetés en cloche depuis `center`, éclairés par la scène.
static func debris(parent: Node, center: Vector3, count: int, speed := 6.0, size := 0.12, iron := false, dir := Vector3.ZERO) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if _chunk == null:
		_chunk = BoxMesh.new()
		_chunk.size = Vector3(1.0, 0.6, 0.8)
		_stone_mat = StandardMaterial3D.new()
		_stone_mat.albedo_color = Color(0.2, 0.21, 0.24)
		_stone_mat.roughness = 0.9
		_iron_mat = StandardMaterial3D.new()
		_iron_mat.albedo_color = RUST
		_iron_mat.metallic = 0.7
		_iron_mat.roughness = 0.45
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0)) / float(count)
		var out := Vector3(cos(a), 0.0, sin(a))
		if dir.length() > 0.01:
			out = (out * 0.6 + Vector3(dir.x, 0.0, dir.z).normalized()).normalized()
		var v0 := out * speed * lerpf(0.5, 1.0, _h(_count, 1)) + Vector3.UP * speed * lerpf(0.6, 1.1, _h(_count, 2))
		var mi := MeshInstance3D.new()
		mi.mesh = _chunk
		mi.material_override = _iron_mat if iron else _stone_mat
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		parent.add_child(mi)
		var p0 := center + Vector3.UP * 0.15
		mi.global_position = p0
		mi.scale = Vector3.ONE * size * lerpf(0.6, 1.4, _h(_count, 3))
		var spin := Vector3(_h(_count, 4), _h(_count, 5), _h(_count, 6)) * 14.0
		var life := lerpf(0.45, 0.75, _h(_count, 7))
		var fly := func(t: float) -> void:
			if is_instance_valid(mi):
				mi.global_position = p0 + v0 * t + Vector3.DOWN * 9.0 * t * t
				mi.rotation = spin * t
		var tw := mi.create_tween().set_parallel()
		tw.tween_method(fly, 0.0, life, life)
		tw.tween_property(mi, "scale", Vector3.ZERO, life * 0.4).set_delay(life * 0.6)
		tw.chain().tween_callback(mi.queue_free)


# --- Pièces du kit ---------------------------------------------------------------------------------------------------

## Finisher : la lame tombe, la dalle se fend devant le héros, poussière et éclats de pierre, lumière turquoise brève.
static func finisher_impact(parent: Node, feet: Vector3, dir: Vector3, reach: float) -> void:
	var f: Dictionary = cfg().get("finisher", {})
	ground_gash(parent, feet + dir * 0.3, dir, reach * float(f.get("gash_reach", 1.5)), float(f.get("gash_width", 1.4)),
		float(f.get("gash_life_s", 0.9)))
	var hit := feet + dir * reach * 0.75
	# Fente transversale au point d'impact : depuis la caméra (derrière le héros), une fente dans l'axe du coup est
	# masquée par le héros et écrasée par la perspective ; celle-ci s'ouvre de part et d'autre, bien visible
	var across := Vector3(dir.z, 0.0, -dir.x)
	var span := float(f.get("cross_length", 2.6))
	ground_gash(parent, hit - across * span * 0.5, across, span, float(f.get("gash_width", 1.4)), float(f.get("gash_life_s", 0.9)))
	dust(parent, hit, int(f.get("dust", 4)), 0.7, float(f.get("dust_size", 0.9)), 0.75, 0.6)
	debris(parent, hit, int(f.get("debris", 7)), 5.5, 0.11, false, dir)
	debris(parent, hit, int(f.get("scrap", 6)), 6.5, 0.07, true, dir)
	HitImpact.flash_light(parent, hit + Vector3.UP * 0.4, ENERGY, float(f.get("light_energy", 3.0)), 5.0, 0.18)


## Estoc chargé : la lame perce en ligne droite. Lance d'énergie (cœur blanc, gaine turquoise), sol fendu sur toute la
## trajectoire, poussière arrachée au départ, gerbe d'acier au bout.
static func thrust(parent: Node, feet: Vector3, dir: Vector3, length: float, ratio: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var a := feet + Vector3.UP * 1.0 + flat * 0.6
	var b := a + flat * length
	Fx.streak(parent, a, b, Color(ENERGY, 0.9), 0.22 + 0.12 * ratio, 0.3)
	Fx.streak(parent, a, b, Color(STEEL, 1.0), 0.06 + 0.03 * ratio, 0.22)
	ground_gash(parent, feet + flat * 0.4, flat, length + 0.8, 1.0, 0.8)
	dust(parent, feet, 3, 0.4, 0.7, 0.5, 0.4)
	ImpactSparks.spawn(parent, b, flat, STEEL, 10, 9.0, 0.3, 1.0)
	HitImpact.flash_light(parent, feet + flat * length * 0.5 + Vector3.UP, ENERGY, 2.5, length, 0.2)


## Arrachement des marques de Rouille : flocons de rouille et éclats de ferraille qui sautent de l'ennemi.
static func rust_rip(parent: Node, pos: Vector3, marks: int) -> void:
	var r: Dictionary = cfg().get("rust", {})
	ImpactSparks.spawn(parent, pos + Vector3.UP * 0.9, Vector3.UP, RUST.lightened(0.25), int(r.get("flakes_per_mark", 5)) * marks,
		6.0, 0.45, 1.2)


## Éclat de ferraille (3 marques arrachées) : la carcasse rouillée explose en éclats de métal, sans anneau.
static func rust_burst(parent: Node, pos: Vector3, radius: float) -> void:
	var r: Dictionary = cfg().get("rust", {})
	debris(parent, pos + Vector3.UP * 0.5, int(r.get("burst_debris", 12)), 7.0, 0.09, true)
	ImpactSparks.spawn(parent, pos + Vector3.UP * 0.8, Vector3.UP, RUST.lightened(0.35), int(r.get("burst_flakes", 18)), 9.0,
		0.5, 1.4)
	dust(parent, pos, 4, radius * 0.5, 0.8, 0.6, 0.0)
	HitImpact.flash_light(parent, pos + Vector3.UP * 0.6, Color(1.0, 0.6, 0.3), 2.0, radius * 2.0, 0.16)


## Dash : départ arraché au sol (poussière) et quelques étincelles d'acier vers l'arrière.
static func dash_start(parent: Node, feet: Vector3, dir: Vector3) -> void:
	dust(parent, feet - dir * 0.3, 2, 0.35, 0.55, 0.45, 0.0)
	ImpactSparks.spawn(parent, feet + Vector3.UP * 0.25, -dir, STEEL, 5, 6.0, 0.22, 0.6)


## Charge du coup chargé : l'énergie est aspirée vers la lame (filets qui convergent) ; pleine charge : la lame flambe.
static func charge_pulse(parent: Node, sword_pos: Vector3, ratio: float, full: bool) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_count += 1
	# Deux lames d'énergie croisées tournent devant la garde et grossissent avec la charge
	var boomerang: GDScript = load("res://src/gameplay/player/boomerang.gd")
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = sword_pos
	for k in 2:
		var b := MeshInstance3D.new()
		b.mesh = boomerang.call("_blade_mesh")
		b.material_override = boomerang.call("_energy_material", 0.45 + 0.4 * ratio)
		b.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		pivot.add_child(b)
		b.rotation = Vector3(PI * 0.5, PI * 0.5 * float(k), 0.0)
	pivot.scale = Vector3.ONE * lerpf(0.45, 0.9, ratio)
	var tw := pivot.create_tween().set_parallel()
	tw.tween_property(pivot, "rotation:y", TAU * 0.5, 0.28)
	tw.tween_property(pivot, "scale", pivot.scale * 1.15, 0.28)
	tw.chain().tween_callback(pivot.queue_free)
	ImpactSparks.spawn(parent, sword_pos, Vector3.UP, ENERGY.lightened(0.3), 3 + int(ratio * 6.0), 3.0, 0.3, 0.7)
	if full:
		ImpactSparks.spawn(parent, sword_pos, Vector3.UP, STEEL, 12, 5.0, 0.35, 0.9)
		HitImpact.flash_light(parent, sword_pos, ENERGY, 2.5, 4.0, 0.25)


## Ultime, préparation : les lames de la Tempête apparaissent en cercle autour du héros et tournent, l'énergie converge.
static func ult_windup(parent: Node, center: Vector3, count: int, radius: float, life: float, blade_mesh: Mesh,
		blade_mat: Material) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = center + Vector3.UP * 1.1
	for i in count:
		var a := TAU * float(i) / float(count)
		var b := MeshInstance3D.new()
		b.mesh = blade_mesh
		b.material_override = blade_mat
		b.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		pivot.add_child(b)
		b.position = Vector3(cos(a), 0.0, sin(a)) * radius
		b.rotation = Vector3(PI * 0.5, -a, 0.0)
		b.scale = Vector3.ZERO
		var tw := b.create_tween()
		tw.tween_property(b, "scale", Vector3.ONE * 0.9, life * 0.6).set_delay(life * 0.05 * float(i % 4)) \
			.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
		Fx.streak(parent, center + Vector3(cos(a), 0.4, sin(a)) * radius * 2.2, center + Vector3.UP * 1.1, ENERGY, 0.04, life)
	var tw := pivot.create_tween().set_parallel()
	tw.tween_property(pivot, "rotation:y", TAU * 0.6, life).set_ease(Tween.EASE_IN)
	tw.chain().tween_callback(pivot.queue_free)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.2, ENERGY, 1.0, 4.0, life)


## Ultime, déclenchement : étoile de fentes au sol, souffle de poussière, éclats de pierre, lumière forte.
static func ult_release(parent: Node, center: Vector3, count: int) -> void:
	var u: Dictionary = cfg().get("ultimate", {})
	ground_gash(parent, center, Vector3.FORWARD, float(u.get("star_radius", 3.2)), 1.0, float(u.get("star_life_s", 1.1)), count,
		float(u.get("star_energy", 1.6)))
	dust(parent, center, int(u.get("dust", 10)), float(u.get("dust_radius", 2.4)), 1.1, 0.9, 0.0)
	debris(parent, center, int(u.get("debris", 12)), 8.0, 0.13)
	ImpactSparks.spawn(parent, center + Vector3.UP * 1.0, Vector3.UP, STEEL, int(u.get("sparks", 24)), 11.0, 0.4, 1.3)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.5, ENERGY, float(u.get("light_energy", 6.0)), 9.0, 0.35, 6)


## Plongeon (attaque en l'air) : la lame se plante, étoile de 5 fentes courtes et poussière.
static func plunge_impact(parent: Node, center: Vector3, radius: float) -> void:
	ground_gash(parent, center, Vector3.FORWARD, radius * 0.9, 1.0, 0.8, 5)
	dust(parent, center, 6, radius * 0.6, 0.9, 0.7, 0.5)
	debris(parent, center, 8, 6.0, 0.11)
	HitImpact.flash_light(parent, center + Vector3.UP * 0.6, ENERGY, 3.0, radius * 2.0, 0.2)


## Valeur pseudo-aléatoire stable dans [0, 1[ (présentation seulement, jamais un flux de hasard de jeu).
static func _h(n: int, k: int) -> float:
	return fposmod(sin(float(n * 131 + k * 17)) * 43758.5453, 1.0)
