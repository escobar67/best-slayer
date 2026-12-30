extends RefCounted
## Effets du Fantassin Consumé, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très
## différents entre chaque personnage », plus de cercles génériques au sol). Langage visuel propre au héros :
## énergie turquoise qui le consume (façon Viego, 2026-11-25 : la rouille est abandonnée) + acier blanc. Formes
## tranchantes : entailles qui se tracent, dalles fendues, éclats d'énergie, poussière de pierre. Jamais d'anneau au sol (réservé aux télégraphes des ennemis).
## Présentation seulement (ADR-0005) : aucune lecture de hasard de jeu, aucune écriture dans la simulation. La variété
## vient d'un compteur. Réglages : `assets/data/heroes/fantassin.json` > `vfx`.
##
## Exemple :
##   FantassinFx.slash(get_parent(), origine, sens, 2.8, 70.0, 1.0, 20.0, FantassinFx.COMBO)
##   FantassinFx.ground_gash(get_parent(), pied, sens, 4.0)

const SLASH_SHADER := preload("res://assets/shaders/fx_fantassin_slash.gdshader")
const DUST_SHADER := preload("res://assets/shaders/fx_dust.gdshader")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const VOLUME_SHADER := preload("res://assets/shaders/fx_energy_volume.gdshader")
const TRAIL_SHADER := preload("res://assets/shaders/fx_energy_trail.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
const SHOCK_SHADER := preload("res://assets/shaders/fx_shockwave.gdshader")
## Rampe d'énergie AAA : fond bleu profond → turquoise → blanc chaud (cœur du tranchant)
const DEEP := Color(0.02, 0.3, 0.55)

const ENERGY := Color(0.25, 0.95, 0.85)
const STEEL := Color(0.85, 1.0, 1.0)
## Brume de l'Emprise : turquoise sombre, entre le fond bleu et le corps de l'énergie
const MIST := Color(0.08, 0.55, 0.62)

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
static var _wisp_mat: StandardMaterial3D
static var _wisp_quad: QuadMesh
## Volutes de l'Emprise encore en vol (plafond `vfx > emprise > wisps_max` : une lame qui traverse un groupe marqué
## ne doit pas noyer l'écran ni le budget).
static var _wisps_live := 0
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
		tilt_deg: float, kind := COMBO, reach_mult := 1.0, power := 1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	if str(cfg().get("style", "aaa")) == "aaa":
		slash_aaa(parent, origin, dir, radius, half_deg, side, tilt_deg, kind, reach_mult, power)
	else:
		_slash_painted(parent, origin, dir, radius, half_deg, side, tilt_deg, kind)


## Entaille AAA (chantier « attaques AAA », 2026-11-23) : lame d'énergie EN VOLUME (croissant plein, lisible sous tous
## les angles), traîne lumineuse, distorsion de l'air derrière la lame (qualité moyenne et haute), étincelles d'acier
## arrachées le long du geste, braises qui restent, lumière brève sur la tête. Réglages :
## `assets/data/heroes/fantassin.json > vfx > slash_aaa`.
## `reach_mult` = portée actuelle / portée de base du héros (augments de portée) : l'entaille grossit avec elle.
## `power` = place dans le combo (`vfx > blade_heat > build_up`) : énergie, largeur, étincelles et braises montent avec lui.
static func slash_aaa(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, side: float,
		tilt_deg: float, kind := COMBO, reach_mult := 1.0, power := 1.0) -> void:
	var all: Dictionary = cfg().get("slash_aaa", {})
	var k: Dictionary = all.get(["combo", "finisher", "dash", "spin"][kind], {})
	var grow := slash_growth(reach_mult, float(all.get("reach_growth", 0.7)), float(all.get("reach_growth_max", 1.8)))
	grow *= lerpf(1.0, power, 0.5)
	var life := float(k.get("life_s", 0.3))
	var sweep := float(k.get("sweep_part", 0.3))
	var quality := _quality(parent)
	_count += 1
	var seed := float(_count % 17) * 3.7
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = origin
	pivot.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
	pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var mats: Array[ShaderMaterial] = []
	# 1. Lame d'énergie en volume
	var vol := MeshInstance3D.new()
	vol.mesh = FxMeshes.crescent_volume(radius, half_deg, float(k.get("width", 1.0)) * grow,
		float(k.get("thickness", 0.22)) * grow, side)
	vol.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", DEEP)
	vm.set_shader_parameter("body_color", ENERGY)
	vm.set_shader_parameter("core_color", STEEL)
	vm.set_shader_parameter("energy", float(k.get("energy", 1.8)) * power)
	vm.set_shader_parameter("core_energy", float(k.get("core_energy", 4.0)) * lerpf(1.0, power, 0.6))
	vm.set_shader_parameter("sweep_part", sweep)
	vm.set_shader_parameter("seed", seed)
	vol.material_override = vm
	pivot.add_child(vol)
	mats.append(vm)
	# 2. Traîne lumineuse, plus large et en léger retard ; 3. distorsion de l'air (qualité moyenne et haute)
	var trail_w := float(k.get("trail_width", 1.6)) * grow
	for mode in ([0, 1] if quality >= 1 else [0]):
		var tr := MeshInstance3D.new()
		tr.mesh = FxMeshes.ribbon(radius * 1.04, half_deg * 1.05, trail_w * (1.15 if mode == 1 else 1.0), side)
		tr.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var tm := ShaderMaterial.new()
		tm.shader = TRAIL_SHADER
		tm.set_shader_parameter("noise_tex", NOISE_TEX)
		tm.set_shader_parameter("mode", mode)
		tm.set_shader_parameter("color", ENERGY)
		tm.set_shader_parameter("energy", float(k.get("trail_energy", 1.6)) * power)
		tm.set_shader_parameter("opacity", float(k.get("trail_opacity", 0.55)))
		tm.set_shader_parameter("distortion", float(k.get("distortion", 0.02)))
		tm.set_shader_parameter("sweep_part", sweep)
		tm.set_shader_parameter("lag", 0.08 if mode == 0 else 0.12)
		tm.set_shader_parameter("seed", seed + 1.3)
		tr.material_override = tm
		pivot.add_child(tr)
		mats.append(tm)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(pivot.queue_free)
	# 4. Étincelles d'acier arrachées le long du geste, puis braises qui restent sur l'arc
	var sparks := roundi(float(k.get("sparks", 10)) * power * power)
	var embers := roundi(float(k.get("embers", 8)) * power * power) if quality >= 1 else 0
	var sweep_s := life * sweep
	var xf := pivot.global_transform
	for j in 3:
		var t := (float(j) + 1.0) / 3.0
		var a := lerpf(deg_to_rad(half_deg), -deg_to_rad(half_deg), t) * side
		var local := Vector3(-sin(a), 0.0, -cos(a)) * radius
		var ahead := Vector3(-sin(a - 0.15 * side), 0.0, -cos(a - 0.15 * side)) * radius
		var at := xf * local
		var tangent := ((xf * ahead) - at).normalized()
		var delay := sweep_s * t
		# Minuterie portée par le pivot (enfant de `parent`) : si la scène est libérée avant, elle meurt avec lui
		# et la gerbe n'est jamais lancée sur un nœud libéré
		pivot.create_tween().tween_callback(func() -> void:
			FxBursts.emit(parent, FxBursts.SPARKS, at, (tangent + Vector3.UP * 0.35).normalized(), STEEL.lerp(ENERGY, 0.35),
				sparks / 3 + (sparks % 3 if j == 2 else 0), 1.0, 1.0)
			if embers > 0:
				FxBursts.emit(parent, FxBursts.EMBERS, at, Vector3.UP, ENERGY, embers / 3, 1.0, 1.0)
			if j == 2:
				HitImpact.flash_light(parent, at, ENERGY, float(k.get("light_energy", 1.4)), radius * 1.6, 0.14)).set_delay(delay)


## Facteur de taille d'une entaille pour une portée multipliée par `reach_mult` : seule la part `growth` du gain de
## portée est reportée sur la largeur et l'épaisseur, jamais au-delà de `cap` ni en dessous de 1.
## Exemple : slash_growth(1.5, 0.7, 1.8) -> 1.35
static func slash_growth(reach_mult: float, growth: float, cap: float) -> float:
	return clampf(1.0 + (reach_mult - 1.0) * growth, 1.0, maxf(cap, 1.0))


## Qualité d'effets des options vidéo (0 basse, 1 moyenne, 2 haute) ; haute hors partie (captures, tests).
static func _quality(node: Node) -> int:
	var fb := node.get_node_or_null("/root/Feedback") if node != null and node.is_inside_tree() else null
	return int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2


## Étincelles : gerbe GPU étirée dans le sens de la vitesse en style AAA, traits du 2026-11-22 sinon.
static func _spark(parent: Node, pos: Vector3, dir: Vector3, color: Color, count := 8, speed := 7.0, life := 0.26,
		size := 1.0) -> void:
	if _aaa():
		FxBursts.emit(parent, FxBursts.SPARKS, pos, dir, color, count, speed / 9.0, size)
	else:
		ImpactSparks.spawn(parent, pos, dir, color, count, speed, life, size)


## Rendu AAA des effets (`vfx > style` = "aaa", valeur par défaut) ; "peint" rend les effets du 2026-11-22.
static func _aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


## Onde de choc au ras du sol : l'air se déforme sur un anneau qui s'élargit jusqu'à `radius` (m). Qualité moyenne et
## haute seulement (elle relit l'image de l'écran). Aucun anneau coloré (réservé aux télégraphes des ennemis).
static func shockwave(parent: Node, center: Vector3, radius: float, life := 0.45, strength := 1.0) -> void:
	if parent == null or not parent.is_inside_tree() or _quality(parent) < 1:
		return
	if _plane == null:
		_plane = PlaneMesh.new()
		_plane.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _plane
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = SHOCK_SHADER
	mat.set_shader_parameter("noise_tex", NOISE_TEX)
	mat.set_shader_parameter("distortion", 0.03 * strength)
	mi.material_override = mat
	parent.add_child(mi)
	mi.global_position = center + Vector3.UP * 0.06
	mi.scale = Vector3(radius, 1.0, radius)
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(mi.queue_free)


## Entaille « peinte » du 2026-11-22 (ruban plat), gardée pour comparer : `vfx > style` = "peint".
static func _slash_painted(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, side: float,
		tilt_deg: float, kind := COMBO) -> void:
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
	_spark(parent, origin + dir * radius * 0.8, (dir * 0.6 + sweep).normalized(), STEEL,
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

## Trace du coup au sol, de `start` dans le sens `dir` (`rays` = 1), ou en étoile de `rays` branches autour de
## `start`. Depuis le 2026-12-10 (Juan David : « les éclairs au sol en forme de racine d'arbre, à bannir ») plus aucune
## fente lumineuse peinte au sol : le long de chaque branche, la pierre souffle (poussière), des braises d'énergie
## jaillissent et l'air se déforme ; une lumière brève à la couleur du héros éclaire la scène. `width` et `energy`
## dosent la quantité. Mêmes appelants qu'avant.
static func ground_gash(parent: Node, start: Vector3, dir: Vector3, length: float, width := 1.2, life := 0.9,
		rays := 1, energy := -1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var g: Dictionary = cfg().get("gash", {})
	var power := clampf((energy if energy > 0.0 else float(g.get("energy", 3.0))) / 3.0, 0.4, 1.5)
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var branches: Array[Vector3] = []
	if rays > 1:
		for i in rays:
			branches.append(flat.rotated(Vector3.UP, TAU * float(i) / float(rays)))
	else:
		branches.append(flat)
	var steps := clampi(int(length / maxf(float(g.get("puff_spacing_m", 1.1)), 0.3)), 1, 5)
	for d: Vector3 in branches:
		for k in steps:
			_count += 1
			var t := (float(k) + 0.5) / float(steps)
			var at := start + d * length * t
			var delay_life := life * lerpf(0.5, 0.8, t)
			FxBursts.emit(parent, FxBursts.SMOKE, at + Vector3.UP * 0.2, (Vector3.UP + d * 0.6).normalized(),
				Color(0.62, 0.65, 0.7, 0.55), 1, 1.2, clampf(width * 0.6, 0.5, 1.2), delay_life)
			FxBursts.emit(parent, FxBursts.EMBERS, at + Vector3.UP * 0.15, (Vector3.UP + d * 0.4).normalized(), ENERGY,
				roundi(3.0 * power), 2.6, 0.9)
	var mid := start if rays > 1 else start + flat * length * 0.5
	shockwave(parent, mid, maxf(length * (0.6 if rays > 1 else 0.5), 1.0), life * 0.6, 0.7 * power)
	HitImpact.flash_light(parent, mid + Vector3.UP * 0.8, ENERGY, 2.2 * power, maxf(length * 1.4, 3.0), 0.18)


## Bouffées de poussière de pierre réparties autour de `center` (rayon `radius`), qui gonflent et montent un peu.
## `glow` > 0 : cœur teinté de turquoise au tout début (coups chargés d'énergie).
static func dust(parent: Node, center: Vector3, count: int, radius: float, size := 1.0, life := 0.7, glow := 0.0) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if _aaa():
		# Fumée animée qui gonfle et se déchire (planche fx_smoke.png), poussée vers l'extérieur ; cœur d'énergie
		# au tout début quand `glow` > 0
		var tint := Color(str((cfg().get("dust", {}) as Dictionary).get("smoke_tint", "#A3A9B8")))
		for i in count:
			_count += 1
			var a := TAU * (float(i) + _h(_count, 0) * 0.6) / float(count)
			var out := Vector3(cos(a), 0.0, sin(a))
			FxBursts.emit(parent, FxBursts.SMOKE, center + out * radius * lerpf(0.4, 0.9, _h(_count, 1)) + Vector3.UP * 0.25,
				(out + Vector3.UP * 0.5).normalized(), tint, 2, 1.0 + radius * 0.3, size, life / 0.85)
		if glow > 0.0:
			FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.3, Vector3.UP, ENERGY, roundi(6.0 * glow) + 2)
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


## Éclats de dalle (pierre) projetés en cloche depuis `center`, éclairés par la scène. `iron` = vrai : éclats
## d'énergie turquoise à la place (l'ancienne ferraille rouillée, abandonnée le 2026-11-25).
static func debris(parent: Node, center: Vector3, count: int, speed := 6.0, size := 0.12, iron := false, dir := Vector3.ZERO) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if iron:
		_spark(parent, center + Vector3.UP * 0.2, (Vector3(dir.x, 0.0, dir.z) * 0.5 + Vector3.UP).normalized(),
			ENERGY.lerp(STEEL, 0.25), count * 2, speed * 1.2, 0.35, 1.1)
		return
	if _aaa():
		# Éclats éclairés par la scène, projetés en cloche (particules GPU réutilisées)
		var up := Vector3.UP
		if dir.length() > 0.01:
			up = (Vector3(dir.x, 0.0, dir.z).normalized() * 0.6 + Vector3.UP).normalized()
		FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3.UP * 0.15, up, Color.WHITE, count, speed / 6.5, size / 0.11)
		return
	if _chunk == null:
		_chunk = BoxMesh.new()
		_chunk.size = Vector3(1.0, 0.6, 0.8)
		_stone_mat = StandardMaterial3D.new()
		_stone_mat.albedo_color = Color(0.2, 0.21, 0.24)
		_stone_mat.roughness = 0.9
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0)) / float(count)
		var out := Vector3(cos(a), 0.0, sin(a))
		if dir.length() > 0.01:
			out = (out * 0.6 + Vector3(dir.x, 0.0, dir.z).normalized()).normalized()
		var v0 := out * speed * lerpf(0.5, 1.0, _h(_count, 1)) + Vector3.UP * speed * lerpf(0.6, 1.1, _h(_count, 2))
		var mi := MeshInstance3D.new()
		mi.mesh = _chunk
		mi.material_override = _stone_mat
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
	GroundScars.cut(parent, feet + dir * 0.7, dir, "fantassin_finisher", reach * float(f.get("gash_reach", 1.5)) * 0.85)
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
	if _aaa():
		shockwave(parent, hit, float(f.get("shock_radius", 3.2)), float(f.get("shock_life_s", 0.42)))
		FxBursts.emit(parent, FxBursts.SPARKS, hit + Vector3.UP * 0.2, (dir + Vector3.UP * 0.9).normalized(),
			STEEL.lerp(ENERGY, 0.3), int(f.get("sparks", 20)), 1.3)
		FxBursts.emit(parent, FxBursts.EMBERS, hit + Vector3.UP * 0.3, Vector3.UP, ENERGY, int(f.get("embers", 14)), 1.4)


## Estoc chargé : la lame perce en ligne droite. Lance d'énergie (cœur blanc, gaine turquoise), sol fendu sur toute la
## trajectoire, poussière arrachée au départ, gerbe d'acier au bout.
static func thrust(parent: Node, feet: Vector3, dir: Vector3, length: float, ratio: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var a := feet + Vector3.UP * 1.0 + flat * 0.6
	var b := a + flat * length
	if _aaa():
		_spear(parent, a, flat, length, ratio)
	else:
		Fx.streak(parent, a, b, Color(ENERGY, 0.9), 0.22 + 0.12 * ratio, 0.3)
		Fx.streak(parent, a, b, Color(STEEL, 1.0), 0.06 + 0.03 * ratio, 0.22)
	ground_gash(parent, feet + flat * 0.4, flat, length + 0.8, 1.0, 0.8)
	GroundScars.cut(parent, feet + flat * 0.7, flat, "fantassin_thrust", length)
	dust(parent, feet, 3, 0.4, 0.7, 0.5, 0.4)
	_spark(parent, b, flat, STEEL, 10, 9.0, 0.3, 1.0)
	HitImpact.flash_light(parent, feet + flat * length * 0.5 + Vector3.UP, ENERGY, 2.5, length, 0.2)


## Lance d'énergie en volume de l'estoc : elle jaillit vers l'avant (la pointe court jusqu'au bout), traîne de
## distorsion dans son axe, étincelles le long du trajet.
static func _spear(parent: Node, from: Vector3, flat: Vector3, length: float, ratio: float, sparks := true,
		key := "thrust_aaa") -> void:
	var t: Dictionary = cfg().get(key, cfg().get("thrust_aaa", {}))
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = from
	# −Z du pivot vers `flat` (qui peut être vertical : estoc plongeant, geyser de la lame plantée)
	pivot.global_basis = Basis.looking_at(flat, Vector3.FORWARD if absf(flat.normalized().y) > 0.9 else Vector3.UP)
	var mi := MeshInstance3D.new()
	mi.mesh = FxMeshes.spear(length + 0.6, float(t.get("width", 0.55)) * (1.0 + 0.4 * ratio),
		float(t.get("thickness", 0.4)) * (1.0 + 0.4 * ratio))
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var m := ShaderMaterial.new()
	m.shader = VOLUME_SHADER
	m.set_shader_parameter("noise_tex", NOISE_TEX)
	m.set_shader_parameter("deep_color", DEEP)
	m.set_shader_parameter("body_color", ENERGY)
	m.set_shader_parameter("core_color", STEEL)
	m.set_shader_parameter("energy", float(t.get("energy", 2.4)))
	m.set_shader_parameter("core_energy", float(t.get("core_energy", 5.0)))
	m.set_shader_parameter("sweep_part", float(t.get("sweep_part", 0.22)))
	m.set_shader_parameter("seed", float(_count % 17) * 3.7)
	mi.material_override = m
	pivot.add_child(mi)
	var life := float(t.get("life_s", 0.36))
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void: m.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(pivot.queue_free)
	if not sparks:
		return
	for j in 3:
		var at := from + flat * length * (float(j) + 1.0) / 3.0
		FxBursts.emit(parent, FxBursts.SPARKS, at, (flat + Vector3.UP * 0.5).normalized(), STEEL.lerp(ENERGY, 0.3),
			int(t.get("sparks", 18)) / 3, 1.2)
	FxBursts.emit(parent, FxBursts.EMBERS, from + flat * length * 0.5, Vector3.UP, ENERGY, int(t.get("embers", 10)))


## Arrachement de l'Emprise (passif du Fantassin Consumé, 2026-11-25) : la lame arrache l'énergie de l'ennemi et le
## Fantassin la dévore. Éclair turquoise et bouffée de brume sur l'ennemi, puis des volutes qui filent vers la poitrine
## de `target` (le Fantassin, suivi pendant le vol) et s'y éteignent. Réglages : `fantassin.json > vfx > emprise`.
static func emprise_rip(parent: Node, pos: Vector3, marks: int, target: Node3D = null) -> void:
	if parent == null or not parent.is_inside_tree() or marks <= 0:
		return
	var e: Dictionary = cfg().get("emprise", {})
	var chest := pos + Vector3.UP * float(e.get("chest_height", 1.0))
	FxBursts.emit(parent, FxBursts.FLARE, chest, Vector3.UP, ENERGY, 1, 1.0, float(e.get("rip_flare", 0.6)) * (0.8 + 0.2 * marks))
	_spark(parent, chest, Vector3.UP, ENERGY.lerp(STEEL, 0.3), int(e.get("sparks_per_mark", 4)) * marks, 5.0, 0.3, 1.0)
	if _quality(parent) >= 1:
		FxBursts.emit(parent, FxBursts.SMOKE, chest, Vector3.UP, MIST, int(e.get("smoke_per_mark", 1)) * marks, 0.6, 0.8)
	if target == null or not is_instance_valid(target):
		return
	var n := mini(int(e.get("wisps_per_mark", 2)) * marks, int(e.get("wisps_max_per_rip", 6)))
	for i in n:
		if _wisps_live >= int(e.get("wisps_max", 40)):
			return
		_wisp(parent, chest, target, i, n, e)


## Une volute de l'Emprise : part de l'ennemi, s'élève en arc puis plonge dans la poitrine du Fantassin. Trois boules
## de brume douce se suivent sur le même chemin (tête et deux traînes plus petites) : elle se lit comme un filet de
## brume aspiré, pas comme une étincelle.
static func _wisp(parent: Node, from: Vector3, target: Node3D, i: int, n: int, e: Dictionary) -> void:
	if _wisp_mat == null:
		var grad := Gradient.new()
		grad.set_color(0, Color(1.0, 1.0, 1.0, 1.0))
		grad.set_color(1, Color(1.0, 1.0, 1.0, 0.0))
		grad.add_point(0.25, Color(1.0, 1.0, 1.0, 0.45))
		var tex := GradientTexture2D.new()
		tex.gradient = grad
		tex.fill = GradientTexture2D.FILL_RADIAL
		tex.fill_from = Vector2(0.5, 0.5)
		tex.fill_to = Vector2(0.5, 0.0)
		tex.width = 64
		tex.height = 64
		_wisp_mat = StandardMaterial3D.new()
		_wisp_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_wisp_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_wisp_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		_wisp_mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		_wisp_mat.albedo_texture = tex
		_wisp_mat.albedo_color = Color(ENERGY.r * 0.7, ENERGY.g * 0.7, ENERGY.b * 0.7, 1.0)
		_wisp_quad = QuadMesh.new()
		_wisp_quad.size = Vector2.ONE
	_count += 1
	var size := float(e.get("wisp_size", 0.2)) * lerpf(0.75, 1.2, _h(_count, 1))
	var a := TAU * (float(i) + _h(_count, 2)) / float(maxi(n, 1))
	var start := from + Vector3(cos(a), lerpf(-0.3, 0.4, _h(_count, 3)), sin(a)) * 0.35
	# Arc : la volute monte et s'écarte avant d'être aspirée
	var lift := Vector3(cos(a) * 0.9, float(e.get("wisp_lift", 1.3)) * lerpf(0.7, 1.2, _h(_count, 4)), sin(a) * 0.9)
	var life := float(e.get("wisp_life_s", 0.42)) * lerpf(0.85, 1.2, _h(_count, 5))
	var delay := float(i) * float(e.get("wisp_stagger_s", 0.025))
	var lag := float(e.get("wisp_trail_s", 0.035))
	# Référence faible : le Fantassin peut disparaître pendant le vol (une capture libérée ferait échouer l'appel)
	var tref: WeakRef = weakref(target)
	for part in 3:
		_wisp_part(parent, start, lift, tref, life, delay + lag * part, size * [1.0, 0.75, 0.5][part],
			part == 0 and i == n - 1, e)


static func _wisp_part(parent: Node, start: Vector3, lift: Vector3, tref: WeakRef, life: float, delay: float,
		size: float, last: bool, e: Dictionary) -> void:
	if _wisps_live >= int(e.get("wisps_max", 40)) * 3:
		return
	var mi := MeshInstance3D.new()
	mi.mesh = _wisp_quad
	mi.material_override = _wisp_mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	_wisps_live += 1
	# Décompte au départ de l'arbre : juste même si la scène est libérée en plein vol
	mi.tree_exiting.connect(func() -> void: _wisps_live = maxi(_wisps_live - 1, 0))
	var chest_h := float(e.get("chest_height", 1.0))
	mi.global_position = start
	mi.scale = Vector3.ONE * 0.001
	var fly := func(t: float) -> void:
		if not is_instance_valid(mi):
			return
		var end := start
		var tgt: Node3D = tref.get_ref() as Node3D
		if tgt != null and tgt.is_inside_tree():
			end = tgt.global_position + Vector3.UP * chest_h
		var u := t * t * (3.0 - 2.0 * t)
		var ctrl := start + lift
		mi.global_position = start.lerp(ctrl, u).lerp(ctrl.lerp(end, u), u)
		# Gonfle à l'arrachement, s'affine en approchant du Fantassin
		mi.scale = Vector3.ONE * size * (0.5 + 0.7 * sin(PI * minf(t * 1.4, 1.0)) * (1.0 - 0.5 * t))
	var tw := mi.create_tween()
	tw.tween_interval(delay)
	tw.tween_method(fly, 0.0, 1.0, life)
	tw.tween_callback(func() -> void:
		var tgt: Node3D = tref.get_ref() as Node3D
		if last and tgt != null and tgt.is_inside_tree() and mi.get_parent() != null:
			FxBursts.emit(mi.get_parent(), FxBursts.FLARE, tgt.global_position + Vector3.UP * chest_h, Vector3.UP, ENERGY, 1,
				1.0, float(e.get("absorb_flare", 0.7)))
		mi.queue_free())


## L'Emprise éclate (3 marques arrachées d'un coup) : l'énergie accumulée dans l'ennemi explose en turquoise. Onde
## d'air, éclair, gerbe d'éclats d'énergie, brume, lumière brève, sans anneau au sol.
static func emprise_burst(parent: Node, pos: Vector3, radius: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var e: Dictionary = cfg().get("emprise", {})
	var mid := pos + Vector3.UP * 0.8
	FxBursts.emit(parent, FxBursts.FLARE, mid, Vector3.UP, STEEL.lerp(ENERGY, 0.4), 1, 1.0, float(e.get("burst_flare", 2.2)))
	_spark(parent, mid, Vector3.UP, ENERGY.lerp(STEEL, 0.2), int(e.get("burst_sparks", 26)), 9.0, 0.5, 1.4)
	if _aaa():
		FxBursts.emit(parent, FxBursts.EMBERS, mid, Vector3.UP, ENERGY, int(e.get("burst_embers", 14)), 1.3)
	if _quality(parent) >= 1:
		FxBursts.emit(parent, FxBursts.SMOKE, pos + Vector3.UP * 0.4, Vector3.UP, MIST, int(e.get("burst_smoke", 4)), 1.2, 1.3)
	HitImpact.flash_light(parent, mid, ENERGY, float(e.get("burst_light", 2.4)), radius * 2.0, 0.16)
	if _aaa():
		shockwave(parent, pos, radius * 1.4, 0.38, 0.8)


## Dash : départ arraché au sol (poussière) et quelques étincelles d'acier vers l'arrière.
static func dash_start(parent: Node, feet: Vector3, dir: Vector3) -> void:
	dust(parent, feet - dir * 0.3, 2, 0.35, 0.55, 0.45, 0.0)
	_spark(parent, feet + Vector3.UP * 0.25, -dir, STEEL, 5, 6.0, 0.22, 0.6)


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
	_spark(parent, sword_pos, Vector3.UP, ENERGY.lightened(0.3), 3 + int(ratio * 6.0), 3.0, 0.3, 0.7)
	if full:
		_spark(parent, sword_pos, Vector3.UP, STEEL, 12, 5.0, 0.35, 0.9)
		# Plus de lumière à l'épée quand la charge est pleine (2026-12-08) : aucun coup n'est encore parti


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
		# Revue AAA (2026-11-25) : les traits plats convergents dessinaient une étoile blanche au sol ; en AAA,
		# seules les lames en volume tournent autour de lui
		if not _aaa():
			Fx.streak(parent, center + Vector3(cos(a), 0.4, sin(a)) * radius * 2.2, center + Vector3.UP * 1.1, ENERGY, 0.04, life)
	var tw := pivot.create_tween().set_parallel()
	tw.tween_property(pivot, "rotation:y", TAU * 0.6, life).set_ease(Tween.EASE_IN)
	tw.chain().tween_callback(pivot.queue_free)
	# Plus de lumière sur le héros pendant la préparation (2026-12-08) : elle éclairait son buste alors qu'aucun coup
	# n'est parti ; les lames émissives se voient seules, l'impact éclaire au déclenchement (`ult_release`)


## Ultime, déclenchement : étoile de fentes au sol, souffle de poussière, éclats de pierre, lumière forte.
static func ult_release(parent: Node, center: Vector3, count: int) -> void:
	var u: Dictionary = cfg().get("ultimate", {})
	ground_gash(parent, center, Vector3.FORWARD, float(u.get("star_radius", 3.2)), 1.0, float(u.get("star_life_s", 1.1)), count,
		float(u.get("star_energy", 1.6)))
	dust(parent, center, int(u.get("dust", 10)), float(u.get("dust_radius", 2.4)), 1.1, 0.9, 0.0)
	debris(parent, center, int(u.get("debris", 12)), 8.0, 0.13)
	_spark(parent, center + Vector3.UP * 1.0, Vector3.UP, STEEL, int(u.get("sparks", 24)), 11.0, 0.4, 1.3)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.5, ENERGY, float(u.get("light_energy", 6.0)), 9.0, 0.35, 6)
	if _aaa():
		shockwave(parent, center, float(u.get("shock_radius", 7.0)), 0.6, 1.4)
		FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP, Vector3.UP, ENERGY, 20, 2.0, 1.3)
		FxBursts.emit(parent, FxBursts.FLARE, center + Vector3.UP * 1.1, Vector3.UP, STEEL, 1, 1.0,
			float(u.get("flare_size", 4.5)))
		# Une lance d'énergie en volume jaillit dans l'axe de chaque lame (mêmes directions que player.gd) : l'ultime
		# prend de la hauteur au lieu de n'exister qu'au sol. Au plus `lances_max` (objets qui ajoutent des lames).
		var lances := mini(count, int(u.get("lances_max", 12)))
		for i in lances:
			var d := Vector3.FORWARD.rotated(Vector3.UP, TAU * float(i) / float(count))
			_spear(parent, center + Vector3.UP * 1.0 + d * 0.8, d, float(u.get("lance_length", 5.5)), 0.6, false)


## Plongeon (attaque en l'air) : la lame se plante, étoile de 5 fentes courtes et poussière.
static func plunge_impact(parent: Node, center: Vector3, radius: float, tip := Vector3.INF) -> void:
	# `tip` = point où la lame s'est plantée (estoc plongeant, 2026-11-24) : fissures, geyser d'énergie et éclats
	# partent de là ; sans `tip`, tout part de `center`.
	var at := center if tip == Vector3.INF else tip
	var into := Vector3(at.x - center.x, 0.0, at.z - center.z)
	into = into.normalized() if into.length() > 0.05 else Vector3.FORWARD
	GroundScars.cut(parent, at - into * 0.4, into, "fantassin_plunge")   # la lame plantée laisse une seule fente courte
	ground_gash(parent, at, Vector3.FORWARD, radius * 0.9, 1.0, 0.8, 5)
	dust(parent, at, 6, radius * 0.6, 0.9, 0.7, 0.5)
	debris(parent, at, 8, 6.0, 0.11)
	HitImpact.flash_light(parent, at + Vector3.UP * 0.6, ENERGY, 3.0, radius * 2.0, 0.2)
	if _aaa():
		var p: Dictionary = cfg().get("plunge_aaa", {})
		shockwave(parent, center, radius * 1.6, 0.45, 1.2)
		FxBursts.emit(parent, FxBursts.SPARKS, at + Vector3.UP * 0.2, Vector3.UP, STEEL.lerp(ENERGY, 0.3), 20, 1.2)
		# L'énergie de la lame plantée remonte en geyser le long de l'acier
		_spear(parent, at + Vector3.UP * 0.05, Vector3.UP, float(p.get("geyser_height", 2.4)), 0.3, false, "plunge_aaa")
		FxBursts.emit(parent, FxBursts.EMBERS, at + Vector3.UP * 0.4, Vector3.UP, ENERGY, int(p.get("embers", 16)), 1.6)
		FxBursts.emit(parent, FxBursts.FLARE, at + Vector3.UP * 0.25, Vector3.UP, STEEL, 1, 1.0, float(p.get("flare", 2.2)))


## Estoc plongeant, pendant la chute : traîne d'énergie sous la lame pointée vers le sol. Accrochée au héros (elle
## tombe avec lui), elle se libère seule.
static func plunge_dive(hero: Node3D, dir: Vector3) -> void:
	if hero == null or not hero.is_inside_tree() or not _aaa():
		return
	var p: Dictionary = cfg().get("plunge_aaa", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	_spear(hero, hero.global_position + Vector3.UP * float(p.get("dive_from_up", 1.5)) + flat * float(p.get("dive_forward", 0.35)),
		Vector3.DOWN, float(p.get("dive_length", 2.6)), 0.2, false, "plunge_aaa")


# --- Lame boomerang et dash (2026-11-24) ---------------------------------------------------------------------------

## Croissants d'énergie EN VOLUME qui tournent avec la lame boomerang (remplacent le disque de vent plat). À accrocher
## au nœud qui tourne ; ils vivent autant que lui. Renvoie le nœud créé, ou null hors style AAA.
static func boomerang_spin(spinner: Node3D, from_ult := false) -> Node3D:
	if spinner == null or not _aaa():
		return null
	var b: Dictionary = cfg().get("boomerang", {})
	var holder := Node3D.new()
	spinner.add_child(holder)
	var arcs := int(b.get("arcs", 2))
	for i in arcs:
		var mi := MeshInstance3D.new()
		mi.mesh = FxMeshes.crescent_volume(float(b.get("radius", 1.0)), float(b.get("half_deg", 62.0)), float(b.get("width", 0.34)),
			float(b.get("thickness", 0.1)), 1.0)
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.rotation.y = TAU * float(i) / float(arcs)
		var m := ShaderMaterial.new()
		m.shader = VOLUME_SHADER
		m.set_shader_parameter("noise_tex", NOISE_TEX)
		m.set_shader_parameter("deep_color", DEEP)
		m.set_shader_parameter("body_color", ENERGY)
		m.set_shader_parameter("core_color", STEEL)
		m.set_shader_parameter("energy", float(b.get("energy", 1.6)) * (0.45 if from_ult else 1.0))
		m.set_shader_parameter("core_energy", float(b.get("core_energy", 3.0)) * (0.45 if from_ult else 1.0))
		# Effet permanent : la « vie » est figée juste après le passage de la tête (comète pleine, queue qui s'éteint)
		m.set_shader_parameter("sweep_part", 0.3)
		m.set_shader_parameter("life", 0.29)
		m.set_shader_parameter("erosion", 0.4)
		m.set_shader_parameter("seed", float(i) * 2.3)
		mi.material_override = m
		holder.add_child(mi)
	return holder


## Traînée de copies fantômes de la lame boomerang (`vfx > boomerang > ghost_trail`, vrai par défaut). Coupée le
## 2026-12-14 : vues de la caméra de jeu, ces copies plates faisaient des plaques et des rubans pâles au ras du sol.
static func boomerang_ghost_trail() -> bool:
	return bool((cfg().get("boomerang", {}) as Dictionary).get("ghost_trail", true))


## Inclinaison de la lame boomerang en vol (radians, autour de son axe de course) ; 0 hors style AAA.
static func boomerang_bank() -> float:
	return deg_to_rad(float((cfg().get("boomerang", {}) as Dictionary).get("bank_deg", 0.0))) if _aaa() else 0.0


## Lancer de la lame boomerang : le bras fauche (courte entaille en volume vers la cible), étincelles et éclat.
static func blade_throw(parent: Node, origin: Vector3, dir: Vector3, reach_mult := 1.0) -> void:
	if parent == null or not parent.is_inside_tree() or not _aaa():
		return
	var b: Dictionary = cfg().get("boomerang", {})
	slash(parent, origin, dir, float(b.get("throw_radius", 1.7)), float(b.get("throw_half_deg", 55.0)), -1.0,
		float(b.get("throw_tilt_deg", -12.0)), DASH, reach_mult)
	FxBursts.emit(parent, FxBursts.FLARE, origin + dir * 0.9, Vector3.UP, STEEL, 1, 1.0, float(b.get("throw_flare", 1.3)))


## Demi-tour de la lame (bout de course ou rappel) : éclat, étincelles arrachées vers l'arrière.
static func blade_turn(parent: Node, pos: Vector3, travel: Vector3) -> void:
	if parent == null or not parent.is_inside_tree() or not _aaa():
		return
	var b: Dictionary = cfg().get("boomerang", {})
	FxBursts.emit(parent, FxBursts.FLARE, pos, Vector3.UP, STEEL.lerp(ENERGY, 0.4), 1, 1.0, float(b.get("turn_flare", 1.6)))
	FxBursts.emit(parent, FxBursts.SPARKS, pos, (travel + Vector3.UP * 0.4).normalized(), STEEL.lerp(ENERGY, 0.35),
		int(b.get("turn_sparks", 10)), 0.9)


## Braises semées par la lame en vol (une petite gerbe par appel ; l'appelant donne le rythme).
static func blade_embers(parent: Node, pos: Vector3) -> void:
	if parent == null or not parent.is_inside_tree() or not _aaa() or _quality(parent) < 1:
		return
	FxBursts.emit(parent, FxBursts.EMBERS, pos, Vector3.UP, ENERGY, int((cfg().get("boomerang", {}) as Dictionary).get("embers", 3)), 0.6, 0.8, 0.7)


## Lame rattrapée : éclat dans la main, braises qui retombent.
static func blade_catch(parent: Node, pos: Vector3) -> void:
	if parent == null or not parent.is_inside_tree() or not _aaa():
		return
	var b: Dictionary = cfg().get("boomerang", {})
	FxBursts.emit(parent, FxBursts.FLARE, pos, Vector3.UP, STEEL, 1, 1.0, float(b.get("catch_flare", 1.5)))
	FxBursts.emit(parent, FxBursts.EMBERS, pos, Vector3.UP, ENERGY, int(b.get("catch_embers", 10)), 1.2)
	# Plus de lumière au rattrapage (2026-12-08) : la lame portait déjà la sienne en vol ; la rattraper n'est pas un coup


## Départ du dash : il fend l'air. Lance d'énergie fine dans l'axe du dash (longueur = distance parcourue), fumée
## arrachée au sol sous les bottes, étincelles d'énergie projetées vers l'arrière.
## Renvoie vrai si l'effet est parti (faux hors style AAA : l'appelant garde alors ses anciennes étincelles).
static func dash_burst(parent: Node, feet: Vector3, dir: Vector3, distance: float) -> bool:
	if parent == null or not parent.is_inside_tree() or not _aaa():
		return false
	var d: Dictionary = cfg().get("dash_aaa", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	# Lance d'énergie dans l'axe : une grande plaque pâle vue de la caméra de jeu, « kitsch » (Juan David, 2026-12-14)
	if bool(d.get("spear", true)):
		_spear(parent, feet + Vector3.UP * float(d.get("height", 0.95)) - flat * 0.3, flat,
			distance + float(d.get("overshoot", 0.8)), 0.0, false, "dash_aaa")
	FxBursts.emit(parent, FxBursts.SPARKS, feet + Vector3.UP * 0.25, (-flat + Vector3.UP * 0.5).normalized(), ENERGY.lerp(STEEL, 0.4),
		int(d.get("sparks", 10)), 0.8)
	if _quality(parent) >= 1:
		FxBursts.emit(parent, FxBursts.SMOKE, feet + Vector3.UP * 0.2, (-flat + Vector3.UP * 0.4).normalized(),
			Color(str((cfg().get("dust", {}) as Dictionary).get("smoke_tint", "#7C8394"))), int(d.get("smoke", 3)), 1.0, 0.7)
		FxBursts.emit(parent, FxBursts.EMBERS, feet + Vector3.UP * 0.8 + flat * distance * 0.5, Vector3.UP, ENERGY, int(d.get("embers", 8)), 1.0)
	return true


## Moulinet (clic, clic, pause, clic) : deux entailles en tour complet, l'une sous l'autre et en sens inverse, puis
## l'onde qui dégage autour du héros. `radius` = portée du tour complet.
static func moulinet(parent: Node, center: Vector3, dir: Vector3, radius: float, reach_mult := 1.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var m: Dictionary = cfg().get("moulinet", {})
	slash(parent, center + Vector3.UP * float(m.get("height", 0.9)), dir, radius, 178.0, 1.0, float(m.get("tilt_deg", 6.0)),
		SPIN, reach_mult)
	dust(parent, center, int(m.get("dust", 5)), radius * 0.6, 0.7, 0.55)
	if not _aaa():
		return
	# Seconde entaille en retard, portée par un nœud du parent : si la scène est libérée avant, elle meurt avec lui
	var late := Node3D.new()
	parent.add_child(late)
	late.global_position = center
	var tw := late.create_tween()
	tw.tween_interval(float(m.get("second_delay_s", 0.1)))
	tw.tween_callback(func() -> void:
		slash(parent, late.global_position + Vector3.UP * float(m.get("second_height", 1.25)), -dir, radius * 0.92, 178.0, -1.0,
			-float(m.get("tilt_deg", 6.0)) * 1.6, SPIN, reach_mult)
		shockwave(parent, late.global_position, radius * float(m.get("shock_mult", 1.25)), 0.4, 1.0)
		late.queue_free())


## Valeur pseudo-aléatoire stable dans [0, 1[ (présentation seulement, jamais un flux de hasard de jeu).
static func _h(n: int, k: int) -> float:
	return fposmod(sin(float(n * 131 + k * 17)) * 43758.5453, 1.0)
