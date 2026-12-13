extends RefCounted
## Effets visuels réutilisables : souffles lumineux au sol, éclairs, chiffres de dégâts (aucun anneau plat).

const Rng := preload("res://src/core/rng.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const PILLAR_SHADER := preload("res://assets/shaders/fx_pillar.gdshader")
const GameData := preload("res://src/core/game_data.gd")
const FxShockScript := preload("res://src/vfx/aaa/fx_shock.gd")
const FxBurstsScript := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxFlipbooksScript := preload("res://src/vfx/aaa/fx_flipbooks.gd")

static func glow_material(color: Color) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = color
	return mat



## Matériau lumineux partagé pour `color` (à ne pas modifier : faire varier l'instance, p. ex. `transparency`).
## Cache borné à GLOW_CACHE_MAX couleurs ; au-delà, un matériau neuf est rendu (comportement d'avant).
static func shared_glow_material(color: Color) -> StandardMaterial3D:
	var mat: StandardMaterial3D = _glow_cache.get(color)
	if mat == null:
		mat = glow_material(color)
		if _glow_cache.size() < GLOW_CACHE_MAX:
			_glow_cache[color] = mat
	return mat


## Souffle lumineux au sol (explosions, écho de dash, montée de niveau, onde d'un boss…). Depuis le 2026-12-10 (Juan
## David : « je ne veux plus voir ces cercles […] nulle part ») il n'y a plus d'anneau plat : une flaque de lumière
## douce, sans bord, s'étend jusqu'à `radius` et s'éteint, éclairée par une vraie lumière (OmniLight3D) qui teinte le
## sol, les ennemis et le héros ; l'air se déforme sur une onde (FxShock, sans couleur). Bref (≤ 0,36 s) : éclat
## d'impact et lumière d'impact en plus. Même signature qu'avant pour tous les appelants.
##
## Exemple : `Fx.ring(get_parent(), global_position, 3.0, Color(1.0, 0.55, 0.12, 0.95))`
static func ring(parent: Node, pos: Vector3, radius: float, color: Color, duration := 0.3) -> void:
	# Souffle bref = effet d'ambiance (coupé au-delà du plafond) ; souffle long = annonce, toujours affiché
	if duration <= 0.36 and _over_cap():
		return
	var glow := MeshInstance3D.new()
	glow.mesh = _shared_ground_quad()
	# Matériau partagé par couleur ; le fondu passe par la transparence de l'instance (audit point 48)
	glow.material_override = _shared_pool_material(color)
	glow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Réseau (ADR-0005, plan multijoueur E13c) : un souffle posé par un boss chez l'hôte est rejoué ICI chez l'invité par
	# ses paramètres, jamais envoyé comme nœud ; le groupe « fx » est posé avant l'entrée dans l'arbre
	glow.set_meta(&"fx_ring", [pos, radius, color, duration])
	_track(glow)
	parent.add_child(glow)
	glow.global_position = pos + Vector3(0.0, 0.06, 0.0)
	glow.scale = Vector3.ONE * maxf(radius, 0.3) * 0.9
	# Vraie lumière : elle monte vite puis s'éteint avec la flaque (couleur réservée de l'attaque)
	var lamp := OmniLight3D.new()
	lamp.light_color = Color(color.r, color.g, color.b)
	lamp.light_energy = 0.0
	lamp.omni_range = maxf(radius, 0.5) * 1.6
	lamp.shadow_enabled = false
	glow.add_child(lamp)
	lamp.position.y = 0.35   # repère de la flaque (mis à l'échelle avec elle) : ≈ 0,3 à 0,8 × rayon au-dessus du sol
	var tween := glow.create_tween().set_parallel()
	tween.tween_property(glow, "scale", Vector3.ONE * maxf(radius, 0.3) * 2.3, duration) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tween.tween_property(glow, "transparency", 1.0, duration).from(0.0).set_ease(Tween.EASE_IN)
	tween.tween_property(lamp, "light_energy", 1.6 * color.a, duration * 0.2)
	tween.chain().tween_property(lamp, "light_energy", 0.0, duration * 0.8)
	tween.chain().tween_callback(glow.queue_free)
	# Souffle bref = impact : éclat au sol, onde d'air et lumière d'impact
	if duration <= 0.36 and radius >= 0.5:
		impact(parent, pos, radius, color, duration)
		_ground_light(parent, pos, radius, color)
		FxShockScript.spawn(parent, pos, radius * 1.1, duration + 0.1, 0.6, Color(color.r, color.g, color.b), 0.04)


## Matériau de flaque lumineuse partagé pour `color` (additif, dégradé radial sans bord). Ne pas le modifier : faire
## varier l'instance (`transparency`). Cache borné comme celui des matériaux lumineux.
static func _shared_pool_material(color: Color) -> StandardMaterial3D:
	var mat: StandardMaterial3D = _pool_cache.get(color)
	if mat == null:
		mat = _additive_material()
		mat.vertex_color_use_as_albedo = false
		mat.albedo_texture = _radial_texture()
		mat.albedo_color = Color(color.r, color.g, color.b, 0.75 * color.a)
		if _pool_cache.size() < GLOW_CACHE_MAX:
			_pool_cache[color] = mat
	return mat


## Impact au sol d'une attaque de HÉROS (2026-11-25, retour de Juan David : « cette espèce de cercle avec des fissures,
## c'est pas beau ») : plus d'anneau ni de fissures. L'air se déforme sur une onde qui s'élargit au ras du sol (FxShock,
## qualité d'effets moyenne et haute), une bouffée de poussière légère se soulève, et une lueur douce, désaturée,
## s'éteint au sol (seule trace en qualité basse). Même signature que `ring()` pour remplacer ses appels côté héros ;
## `ring()` reste le langage des télégraphes et des explosions ENNEMIES. Réglages : feedback.json > ground_hit.
##
## Exemple : `Fx.ground_hit(get_parent(), global_position, 2.6, Color(accent, 0.9))`
static func ground_hit(parent: Node, pos: Vector3, radius: float, color: Color, duration := 0.3) -> void:
	if parent == null or not parent.is_inside_tree() or _over_cap():
		return
	var c: Dictionary = GameData.get_domain("feedback").get("ground_hit", {})
	var life := clampf(duration, float(c.get("min_s", 0.22)), float(c.get("max_s", 0.45)))
	var scale := _budget(parent, life)
	if scale <= 0.0:
		return
	var tint := Color(color.r, color.g, color.b).lerp(Color(0.82, 0.84, 0.88), float(c.get("desaturate", 0.55)))
	var dust := tint.lerp(Color(0.55, 0.55, 0.58), 0.5)
	# Onde d'air (l'image se déforme) ; nulle en qualité basse
	FxShockScript.spawn(parent, pos, radius * float(c.get("shock_ratio", 1.15)), life + 0.08,
		clampf(float(c.get("shock_strength", 0.45)) + float(c.get("shock_per_m", 0.12)) * radius, 0.3, 1.3), dust,
		float(c.get("shock_dust", 0.05)))
	# Bouffée de poussière au ras du sol (réservoir partagé, omise si tous les émetteurs sont pris)
	if FxShockScript.quality(parent) > 0 and radius >= float(c.get("dust_min_radius", 0.7)):
		FxBurstsScript.emit(parent, FxBurstsScript.SMOKE, pos + Vector3.UP * 0.12, Vector3.UP,
			Color(dust, float(c.get("dust_alpha", 0.35))), roundi(clampf(2.0 + radius, 3.0, 7.0) * scale),
			float(c.get("dust_speed", 0.7)), clampf(0.35 + 0.12 * radius, 0.4, 1.0), 0.6)
	# Lueur douce au sol
	var glow := MeshInstance3D.new()
	glow.mesh = _shared_ground_quad()
	var gm := _additive_material()
	gm.vertex_color_use_as_albedo = false
	gm.albedo_texture = _radial_texture()
	gm.albedo_color = Color(tint, float(c.get("glow_alpha", 0.3)) * color.a * scale)
	glow.material_override = gm
	glow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_track(glow)
	parent.add_child(glow)
	glow.global_position = pos + Vector3(0.0, 0.06, 0.0)
	glow.scale = Vector3.ONE * maxf(radius, 0.4) * 0.9
	var gt := glow.create_tween().set_parallel()
	gt.tween_property(glow, "scale", Vector3.ONE * maxf(radius, 0.4) * 1.7, life * 0.8) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	gt.tween_property(gm, "albedo_color:a", 0.0, life * 0.8)
	gt.chain().tween_callback(glow.queue_free)


## Éclair bref entre deux points : trait brisé à cœur blanc et halo coloré, visible sous tous les angles.
## `jag` règle la brisure : 1 = éclair (énergie, Faille), proche de 0 = trait de braise ou de lumière.
static func beam(parent: Node, from: Vector3, to: Vector3, color: Color, duration := 0.18, jag := 1.0) -> void:
	if from.distance_to(to) < 0.05 or parent == null or not parent.is_inside_tree() or _over_cap():
		return
	# Budget de lisibilité (audit point 49, 2026-12-04) : l'éclair était seulement plafonné, jamais réduit en mêlée
	if _budget(parent, duration) <= 0.0:
		return
	_beam(parent, from, to, color, duration, jag)


## Tracé de l'éclair sans passer par le budget (déjà accordé par `beam` ou `nova`) ; plafonné et suivi.
static func _beam(parent: Node, from: Vector3, to: Vector3, color: Color, duration: float, jag: float) -> void:
	var length := from.distance_to(to)
	if length < 0.05 or parent == null or not parent.is_inside_tree() or _over_cap():
		return
	_n += 1
	var dir := (to - from) / length
	var a := dir.cross(Vector3.UP if absf(dir.y) < 0.99 else Vector3.FORWARD).normalized()
	var b := dir.cross(a).normalized()
	var steps := clampi(roundi(length * 2.5), 3, 16)
	var amp := 0.11 * sqrt(length) * jag
	var pts := PackedVector3Array()
	for i in steps + 1:
		var t := float(i) / float(steps)
		var env := sin(t * PI)
		pts.append(from.lerp(to, t) + (a * (_h(i, 0) - 0.5) + b * (_h(i, 1) - 0.5)) * 2.0 * amp * env)
	var im := ImmediateMesh.new()
	for layer: Array in [[0.15, Color(color.r, color.g, color.b, 0.45 * color.a)],
			[0.045, Color(1.0, 1.0, 1.0, color.a).lerp(color, 0.25)]]:
		for axis: Vector3 in [a, b]:
			im.surface_begin(Mesh.PRIMITIVE_TRIANGLE_STRIP)
			for i in pts.size():
				var w: float = float(layer[0]) * (0.45 + 0.55 * sin(float(i) / float(steps) * PI))
				im.surface_set_color(layer[1])
				im.surface_add_vertex(pts[i] - axis * w)
				im.surface_set_color(layer[1])
				im.surface_add_vertex(pts[i] + axis * w)
			im.surface_end()
	var node := _additive_node(parent, im)
	var mat := node.material_override as StandardMaterial3D
	var tween := node.create_tween()
	tween.tween_property(mat, "albedo_color:a", 0.0, duration).set_ease(Tween.EASE_IN)
	tween.tween_callback(node.queue_free)


## Filet de lumière droit et fin entre `from` et `to` (traîne d'un projectile), effilé aux deux bouts.
## Croix de deux rubans : lisible sous tous les angles de caméra.
static func streak(parent: Node, from: Vector3, to: Vector3, color: Color, width := 0.03, duration := 0.16) -> void:
	var length := from.distance_to(to)
	if length < 0.02 or parent == null or not parent.is_inside_tree() or _over_cap():
		return
	_n += 1
	var dir := (to - from) / length
	var a := dir.cross(Vector3.UP if absf(dir.y) < 0.99 else Vector3.FORWARD).normalized()
	var b := dir.cross(a).normalized()
	var im := ImmediateMesh.new()
	for axis: Vector3 in [a, b]:
		im.surface_begin(Mesh.PRIMITIVE_TRIANGLE_STRIP)
		for t: float in [0.0, 0.5, 1.0]:
			var w := width * sin(t * PI) + width * 0.15
			var c := Color(1.0, 1.0, 1.0, color.a).lerp(color, 0.35 + 0.65 * absf(t - 0.5) * 2.0)
			im.surface_set_color(c)
			im.surface_add_vertex(from.lerp(to, t) - axis * w)
			im.surface_set_color(c)
			im.surface_add_vertex(from.lerp(to, t) + axis * w)
		im.surface_end()
	var node := _additive_node(parent, im)
	var mat := node.material_override as StandardMaterial3D
	var tween := node.create_tween()
	tween.tween_property(mat, "albedo_color:a", 0.0, duration).set_ease(Tween.EASE_IN)
	tween.tween_callback(node.queue_free)


## Éclat d'impact au sol : halo bref + braises qui jaillissent (plus de fissures lumineuses depuis le 2026-12-10).
## Effet d'ambiance (priorité 4) : réduit ou coupé par le budget de lisibilité.
static func impact(parent: Node, pos: Vector3, radius: float, color: Color, duration := 0.3) -> void:
	if parent == null or not parent.is_inside_tree() or _over_cap():
		return
	var scale := _budget(parent, duration * 2.0)
	if scale <= 0.0:
		return
	_n += 1
	# Halo
	var glow := MeshInstance3D.new()
	glow.mesh = _shared_ground_quad()
	var gm := _additive_material()
	gm.albedo_texture = _radial_texture()
	gm.albedo_color = Color(color.r, color.g, color.b, 0.55 * scale)
	glow.material_override = gm
	glow.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_track(glow)
	parent.add_child(glow)
	glow.global_position = pos + Vector3(0.0, 0.07, 0.0)
	glow.scale = Vector3.ONE * radius * 1.2
	var gt := glow.create_tween().set_parallel()
	gt.tween_property(glow, "scale", Vector3.ONE * radius * 2.6, duration * 0.7).set_ease(Tween.EASE_OUT)
	gt.tween_property(gm, "albedo_color:a", 0.0, duration * 0.7)
	gt.chain().tween_callback(glow.queue_free)
	# Plus de fissures rayonnantes « en racine » (2026-12-10, Juan David : à bannir) : des braises jaillissent du point
	# d'impact (réservoir partagé, omises si tous les émetteurs sont pris)
	FxBurstsScript.emit(parent, FxBurstsScript.EMBERS, pos + Vector3.UP * 0.2, Vector3.UP, Color(color.r, color.g, color.b),
		maxi(roundi((3.0 + radius) * scale), 2), 2.2, 0.8, duration * 3.0)


## Colonne de lumière (ultimes, montée de niveau, réapparition) : jaillit, s'affine et s'éteint.
static func pillar(parent: Node, pos: Vector3, color: Color, radius := 1.0, height := 7.0, duration := 0.55) -> void:
	# Compté au plafond et au budget de lisibilité comme les autres effets (audit point 49, 2026-12-04)
	if parent == null or not parent.is_inside_tree() or _over_cap():
		return
	if _budget(parent, duration) <= 0.0:
		return
	var node := MeshInstance3D.new()
	node.mesh = _shared_pillar()
	var mat := ShaderMaterial.new()
	mat.shader = PILLAR_SHADER
	mat.set_shader_parameter("color", Color(color.r, color.g, color.b, 0.6 * color.a))
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_track(node)   # groupe « fx » (effet local, jamais répliqué, ADR-0005) et compte du plafond
	parent.add_child(node)
	node.global_position = pos + Vector3(0.0, height * 0.5, 0.0)
	node.scale = Vector3(radius * 0.3, height, radius * 0.3)
	var tween := node.create_tween().set_parallel()
	tween.tween_property(node, "scale", Vector3(radius, height, radius), duration * 0.25).set_ease(Tween.EASE_OUT)
	tween.tween_property(node, "scale", Vector3(radius * 0.15, height * 1.25, radius * 0.15), duration * 0.75) \
		.set_delay(duration * 0.25).set_ease(Tween.EASE_IN)
	tween.tween_method(func(v: float) -> void: mat.set_shader_parameter("fade", v), 1.0, 0.0, duration * 0.6) \
		.set_delay(duration * 0.4)
	tween.chain().tween_callback(node.queue_free)


## Gerbe d'éclairs qui jaillissent vers le haut autour d'un point (libération d'ultime, explosion d'énergie) ; plus
## aucun éclair rampant au sol (2026-12-10).
## Un seul passage au budget pour toute la nova (audit point 49) : à demi-budget, moitié moins d'éclairs ; chaque
## éclair reste compté au plafond (`_beam`).
static func nova(parent: Node, pos: Vector3, radius: float, color: Color, bolts := 7, duration := 0.28) -> void:
	if parent == null or not parent.is_inside_tree() or bolts <= 0 or _over_cap():
		return
	var scale := _budget(parent, duration)
	if scale <= 0.0:
		return
	# 2026-12-10 (Juan David : « les éclairs au sol en forme de racine d'arbre, à bannir ») : les arcs ne rampent plus
	# au ras du sol, ils jaillissent en gerbe vers le haut (moitié moins nombreux) ; une gerbe d'étincelles et une
	# lumière brève donnent l'impact
	var shown := maxi(roundi(float(bolts) * scale * 0.5), 1)
	for i in shown:
		var angle := TAU * (float(i) + 0.5 * _h(i, 5)) / float(shown)
		var dir := Vector3(cos(angle), 0.0, sin(angle))
		var top := pos + dir * radius * lerpf(0.35, 0.6, _h(i, 6)) + Vector3.UP * lerpf(1.1, 2.0, _h(i, 7))
		_beam(parent, pos + Vector3(0.0, 0.5, 0.0) + dir * 0.3, top, color, duration, 0.7)
	FxBurstsScript.emit(parent, FxBurstsScript.SPARKS, pos + Vector3.UP * 0.6, Vector3.UP, Color(color.r, color.g, color.b),
		maxi(roundi(float(bolts) * 2.0 * scale), 4), clampf(radius * 1.5, 3.0, 9.0), 1.0, duration * 2.0)
	_ground_light(parent, pos, radius, color)


## Bouffée de flamme : halo additif qui monte, rétrécit et s'éteint (traînée des croissants de Sévère).
static func flame(parent: Node, pos: Vector3, color: Color, size := 0.4, duration := 0.32) -> void:
	if parent == null or not parent.is_inside_tree() or _over_cap():
		return
	_n += 1
	var puff := MeshInstance3D.new()
	puff.mesh = _shared_quad()
	var mat := _additive_material()
	mat.albedo_texture = _radial_texture()
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	mat.albedo_color = color
	puff.material_override = mat
	puff.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_track(puff)
	parent.add_child(puff)
	puff.global_position = pos + Vector3((_h(_n, 6) - 0.5) * 0.12, 0.0, (_h(_n, 7) - 0.5) * 0.12)
	puff.scale = Vector3.ONE * size * (0.8 + 0.5 * _h(_n, 8))
	var tween := puff.create_tween().set_parallel()
	tween.tween_property(puff, "global_position:y", puff.global_position.y + 0.35 + 0.25 * _h(_n, 9), duration)
	tween.tween_property(puff, "scale", Vector3.ONE * size * 0.15, duration).set_ease(Tween.EASE_IN)
	tween.tween_property(mat, "albedo_color:a", 0.0, duration).set_ease(Tween.EASE_IN)
	tween.chain().tween_callback(puff.queue_free)


## Effet de planches animées `effect` (`feedback.json > flipbooks > effects`, audit AAA 2026-12-09, constat 16) :
## qualité des effets et mode photosensible lus sur le service Feedback (sans lui : qualité haute, sans restriction).
## Renvoie le nombre de particules lancées.
##   Fx.flipbook(get_parent(), "dash", pieds, sens, Color("#40F2D9"))
static func flipbook(parent: Node, effect: String, pos: Vector3, dir: Vector3, color: Color, size_mult := 1.0) -> int:
	if parent == null or not parent.is_inside_tree():
		return 0
	var fb := parent.get_tree().root.get_node_or_null("Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var photo := bool(fb.get("photosensitive")) if fb != null else false
	return FxFlipbooksScript.play(parent, effect, pos, dir, color, 1.0, quality, photo, size_mult)


## Explosion (Pétard, tirs explosifs) : boule de feu orange, fumée sombre, onde au sol, étincelles, poussière et
## braises en planches animées, à l'échelle du rayon `radius` (m) rapporté à `flipbooks > explosion_ref_radius`.
## Couleur : orange des explosions (`flipbooks > explosion_color`) sauf `color` donnée. L'anneau du rayon de dégâts
## (`ring`) reste à la charge de l'appelant : c'est le langage des zones de danger.
##   Fx.explosion(get_parent(), centre, 3.0)
static func explosion(parent: Node, pos: Vector3, radius: float, color := Color(0, 0, 0, 0)) -> int:
	var c := FxFlipbooksScript.cfg()
	var tint := color if color.a > 0.0 else Color(str(c.get("explosion_color", "#FF8A1F")))
	var k := clampf(radius / maxf(float(c.get("explosion_ref_radius", 3.0)), 0.1), 0.4, 2.5)
	return flipbook(parent, "explosion", pos, Vector3.UP, tint, k)


# --- Outils internes ----------------------------------------------------------------------

static var _n := 0
const HitImpactScript := preload("res://src/vfx/hit_impact.gd")


## Lumière de l'impact au sol (lumières des attaques, 2026-12-08) : qualité des effets et mode photosensible lus sur le
## service Feedback ; sans lui (tests, outils), qualité haute et sans restriction.
static func _ground_light(parent: Node, pos: Vector3, radius: float, color: Color) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var fb := parent.get_tree().root.get_node_or_null("Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var photo := bool(fb.get("photosensitive")) if fb != null else false
	HitImpactScript.ground_light(parent, pos, radius, Color(color.r, color.g, color.b), quality, photo)
const GLOW_CACHE_MAX := 64
static var _glow_cache := {}  # Color -> StandardMaterial3D (matériaux lumineux)
static var _pool_cache := {}  # Color -> StandardMaterial3D (flaques de `ring`)
static var _radial: GradientTexture2D
## Effets d'ambiance vivants et plafond (`feedback.json` > `readability.fx_max_alive`), audit du 2026-11-13 : sans
## plafond, une grosse mêlée empilait des centaines de nœuds transparents (coût GPU et lisibilité).
static var _alive := 0
static var _cap := -1
## Maillages partagés : la forme ne change jamais, seule l'échelle du nœud varie (avant : un maillage neuf par effet).
static var _ground_quad: QuadMesh
static var _quad: QuadMesh
static var _pillar_mesh: CylinderMesh


## Nombre d'effets d'ambiance vivants (tests, banc de mesure).
static func alive_count() -> int:
	return _alive


static func _max_alive() -> int:
	if _cap < 0:
		_cap = int((GameData.get_domain("feedback").get("readability", {}) as Dictionary).get("fx_max_alive", 240))
	return _cap


static func _over_cap() -> bool:
	return _alive >= _max_alive()


## Compte l'effet (plafond de lisibilité) et le range dans le groupe « fx » : un effet visuel local n'est jamais
## répliqué comme décor (ADR-0005). À appeler AVANT l'ajout à l'arbre.
static func _track(node: Node) -> void:
	node.add_to_group(&"fx")
	_alive += 1
	node.tree_exited.connect(func() -> void: _alive = maxi(_alive - 1, 0), CONNECT_ONE_SHOT)


static func _shared_ground_quad() -> QuadMesh:
	if _ground_quad == null:
		_ground_quad = QuadMesh.new()
		_ground_quad.orientation = PlaneMesh.FACE_Y
	return _ground_quad


static func _shared_quad() -> QuadMesh:
	if _quad == null:
		_quad = QuadMesh.new()
	return _quad


static func _shared_pillar() -> CylinderMesh:
	if _pillar_mesh == null:
		_pillar_mesh = CylinderMesh.new()
		_pillar_mesh.top_radius = 0.85
		_pillar_mesh.bottom_radius = 1.0
		_pillar_mesh.height = 1.0
		_pillar_mesh.cap_top = false
		_pillar_mesh.cap_bottom = false
		_pillar_mesh.radial_segments = 20
	return _pillar_mesh


## Valeur pseudo-aléatoire stable dans [0, 1[ (hachage : aucun flux de hasard, ADR-0007).
static func _h(i: int, k: int) -> float:
	return fposmod(sin(float(_n * 131 + i * 17 + k * 7)) * 43758.5453, 1.0)


static func _additive_material() -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.vertex_color_use_as_albedo = true
	return mat


static func _additive_node(parent: Node, mesh: Mesh) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = _additive_material()
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.top_level = true
	_track(node)
	parent.add_child(node)
	node.global_transform = Transform3D.IDENTITY
	return node


static func _radial_texture() -> GradientTexture2D:
	if _radial == null:
		var g := Gradient.new()
		g.set_color(0, Color(1, 1, 1, 1))
		g.set_color(1, Color(1, 1, 1, 0))
		_radial = GradientTexture2D.new()
		_radial.gradient = g
		_radial.fill = GradientTexture2D.FILL_RADIAL
		_radial.fill_from = Vector2(0.5, 0.5)
		_radial.fill_to = Vector2(1.0, 0.5)
		_radial.width = 128
		_radial.height = 128
	return _radial


## Échelle accordée par le budget de lisibilité (1, 0,5 ou 0) ; 1 si le service Feedback est absent (tests).
static func _budget(parent: Node, duration: float) -> float:
	var feedback := parent.get_tree().root.get_node_or_null("Feedback")
	if feedback != null and feedback.has_method("register_effect"):
		return float(feedback.call("register_effect", 4, duration))
	return 1.0


## Chiffre de dégâts qui saute au-dessus de la cible (jaune et plus gros en critique)
static func damage_number(parent: Node, pos: Vector3, amount: float, crit: bool) -> void:
	var label := Label3D.new()
	label.font = UiFonts.number()
	label.text = ("%d!" if crit else "%d") % roundi(amount)
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.pixel_size = 0.012
	label.font_size = 64 if crit else 42
	label.outline_size = 10
	label.modulate = Color(1.0, 0.85, 0.2) if crit else Color(1.0, 1.0, 1.0)
	label.outline_modulate = Color(0.0, 0.0, 0.0)
	label.render_priority = 20
	label.outline_render_priority = 19
	label.add_to_group(&"fx")
	parent.add_child(label)
	label.global_position = pos + Vector3(Rng.cosmetic().randf_range(-0.3, 0.3), 0.0, Rng.cosmetic().randf_range(-0.3, 0.3))
	var tween := label.create_tween().set_parallel()
	tween.tween_property(label, "position:y", label.position.y + 1.0, 0.6) \
		.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "modulate:a", 0.0, 0.3).set_delay(0.3)
	tween.tween_property(label, "outline_modulate:a", 0.0, 0.3).set_delay(0.3)
	tween.chain().tween_callback(label.queue_free)
