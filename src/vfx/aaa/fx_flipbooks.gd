extends RefCounted
## Bibliothèque de planches animées des effets (audit AAA 2026-12-09, constat 16) : fumées, flammes, éclairs,
## étincelles, impacts, poussière, orbes — 17 planches 8×8 en niveaux de gris (`assets/vfx/flipbooks/`, refaites par
## `python3 tools/vfx/gen_flipbooks.py`), teintées et dissoutes par un shader commun (`fx_flipbook.gdshaderinc`).
## Tout est lu dans `feedback.json > flipbooks` :
##   sheets  : id → {file, blend ("add" | "mix"), billboard (0 face caméra, 1 suit la vitesse, 2 au sol), loops, amount}
##   effects : nom → liste de couches {sheet, count, life_s, size [min, max] (m), speed [min, max] (m/s), spread (°),
##             gravity (m/s²), up (m), back (m, à l'opposé de `dir`), dir ("up" | "hit" | "back"), color (hex, sinon
##             celle de l'appelant), white (part de blanc), alpha, energy, cold, core_white, erode [début, fin],
##             grow [taille au début, à la fin], rot (rotation aléatoire), min_quality (0-2), flash (réduit en mode
##             photosensible), ring [rayon intérieur, rayon extérieur] (m : naissance sur un anneau au sol au lieu
##             d'une sphère de rayon `radius`), underglow (hex : lueur du feu sous une fumée en début de vie),
##             underglow_energy, underglow_until (âge 0..1 où elle s'éteint)}
##   element_effects : type de dégâts → effet ajouté à l'impact d'un coup du héros (foudre, feu, Faille)
##   zone_effects    : rôle de danger (`DangerPalette.role_of` de la couleur d'une zone) → effet d'une zone au sol,
##             relancé toutes les `zone_refresh_s` tant qu'elle brûle ; taille × rayon ÷ `zone_ref_radius`
##   loops   : nom → couche jouée en boucle par `attach_loop` (vortex du portail de la Faille)
## Les émetteurs sont RÉUTILISÉS (un réservoir par planche, au plus `pool_max` émetteurs) : une couche demandée quand
## tous sont occupés est omise. Chaque relance est inscrite au gel des particules (`FxFreeze`) : elle suit l'arrêt sur
## image. Présentation seulement (ADR-0005) : hasard du GPU, jamais un flux de hasard de jeu.
##
## Exemple : `FxFlipbooks.play(get_parent(), "death", pos, Vector3.UP, Color("#FF8A1F"), 1.0, 2, false)`

const GameData := preload("res://src/core/game_data.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const SHADER_ADD := preload("res://assets/shaders/fx_flipbook_add.gdshader")
const SHADER_MIX := preload("res://assets/shaders/fx_flipbook_mix.gdshader")
const POOL_META := &"fx_flipbooks_pool"

static var _textures := {}
static var _materials := {}
static var _quad: QuadMesh
static var _fade: GradientTexture1D
static var _curves := {}
static var _hero_materials: Array[ShaderMaterial] = []
static var _hero_pos := Vector3(0.0, -1000.0, 0.0)
static var _orbs_alive := 0
## Configuration injectée (tests) ; vide = feedback.json > flipbooks
static var override_cfg := {}


## `feedback.json > flipbooks` (vide si les données ne sont pas chargées ou si la clé est absente).
static func cfg() -> Dictionary:
	if not override_cfg.is_empty():
		return override_cfg
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var c: Variant = GameData.get_domain("feedback").get("flipbooks", {})
	return c if c is Dictionary else {}


## Vrai si les planches animées sont actives (`flipbooks > enabled`, et la clé existe).
static func enabled() -> bool:
	var c := cfg()
	return not c.is_empty() and bool(c.get("enabled", true))


## Réglages de la planche `id` ({} si inconnue).
static func sheet(id: String) -> Dictionary:
	var s: Variant = (cfg().get("sheets", {}) as Dictionary).get(id, {})
	return s if s is Dictionary else {}


## Texture de la planche `id`, chargée une fois (null si le fichier manque).
static func texture(id: String) -> Texture2D:
	if _textures.has(id):
		return _textures[id]
	var path := str(sheet(id).get("file", ""))
	var t: Texture2D = load(path) as Texture2D if path != "" and ResourceLoader.exists(path) else null
	if t != null:
		_textures[id] = t
	return t


## Couches de l'effet `effect` ([] si inconnu).
static func layers(effect: String) -> Array:
	var e: Variant = (cfg().get("effects", {}) as Dictionary).get(effect, [])
	return e if e is Array else []


## Nombre de particules d'une couche pour un budget de lisibilité `scale` (0 = rien ; sinon au moins 1). Pure.
##   layer_count({"count": 4}, 0.5) == 2
static func layer_count(layer: Dictionary, scale: float) -> int:
	if scale <= 0.0:
		return 0
	return maxi(roundi(float(layer.get("count", 1)) * scale), 1)


## Particules au plus d'un effet en qualité `quality` (budget, tests). Pure sur la configuration.
static func particles_of(effect: String, quality := 2) -> int:
	var n := 0
	for l: Dictionary in layers(effect):
		if quality >= int(l.get("min_quality", 0)):
			n += layer_count(l, 1.0)
	return n


## Lance l'effet `effect` au point `pos`. `dir` = sens du coup (couches dir "hit" / "back") ; `color` = teinte des
## couches sans couleur propre ; `scale` = budget de lisibilité (multiplie le nombre) ; `size_mult` agrandit tout
## (explosion selon son rayon) ; `quality` 0-2 (couches min_quality) ; `photo` = mode photosensible (couches flash
## réduites à `photosensitive_energy`). Renvoie le nombre de particules lancées.
static func play(parent: Node, effect: String, pos: Vector3, dir: Vector3, color: Color, scale := 1.0, quality := 2,
		photo := false, size_mult := 1.0) -> int:
	if parent == null or not parent.is_inside_tree() or scale <= 0.0 or not enabled():
		return 0
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var total := 0
	var list := layers(effect)
	for i in list.size():
		var l: Dictionary = list[i]
		if quality < int(l.get("min_quality", 0)):
			continue
		var id := str(l.get("sheet", ""))
		var s := sheet(id)
		if s.is_empty() or texture(id) == null:
			continue
		var count := mini(layer_count(l, scale), maxi(int(s.get("amount", 6)), 1))
		var p := _take(parent, id, count)
		if p == null:
			continue
		_setup(p, l, s, flat, size_mult)
		p.material_override = _material(effect, i, l, s, photo)
		var c := Color(str(l["color"])) if l.has("color") else color
		c = c.lerp(Color.WHITE, float(l.get("white", 0.0)))
		c.a = float(l.get("alpha", 1.0))
		(p.process_material as ParticleProcessMaterial).color = c
		p.lifetime = maxf(float(l.get("life_s", 0.4)), 0.02)
		p.global_position = pos + Vector3.UP * float(l.get("up", 0.0)) * size_mult - flat * float(l.get("back", 0.0))
		p.restart()
		# Occupé jusqu'à la mort de ses particules (un émetteur « one_shot » repasse à emitting = false dès qu'il a tout
		# émis : on ne le réutilise pas avant, sinon la relance effacerait la fumée encore visible)
		p.set_meta(&"busy_until", Time.get_ticks_msec() + int(p.lifetime * 1000.0) + 50)
		FxFreeze.mark(p)
		total += count
	return total


## Effet ajouté à l'impact d'un coup de type `type` (`flipbooks > element_effects`, "" si aucun) : éclair bleu de la
## foudre, langues de flamme orange du feu, vortex violet de la Faille. Pure sur la configuration.
##   FxFlipbooks.element_effect("foudre") == "elem_foudre"
static func element_effect(type: String) -> String:
	var m: Variant = cfg().get("element_effects", {})
	return str((m as Dictionary).get(type, "")) if m is Dictionary else ""


## Effet d'une zone au sol de couleur `color` (`flipbooks > zone_effects`, clé = rôle de danger reconnu par
## `DangerPalette.role_of` dans `palette` = feedback.json > colorblind ; "" si la couleur n'en porte pas). La couleur
## suffit (elle est répliquée chez l'invité, le type de dégâts ne l'est pas). Pure.
##   FxFlipbooks.zone_effect(Color("#3FA8FF"), palette) == "zone_foudre"
static func zone_effect(color: Color, palette: Dictionary) -> String:
	var m: Variant = cfg().get("zone_effects", {})
	if not (m is Dictionary):
		return ""
	var role := DangerPalette.role_of(color, palette)
	return str((m as Dictionary).get(role, "")) if role != "" else ""


## Facteur de taille de l'effet d'une zone de rayon `radius` (m) : rayon ÷ `zone_ref_radius`, borné. Pure.
static func zone_size(radius: float) -> float:
	return clampf(radius / maxf(float(cfg().get("zone_ref_radius", 1.5)), 0.1), 0.4, 3.0)


## Émetteur en boucle `loop_name` (`flipbooks > loops`), enfant de `node` (repère local : il suit le nœud), teinté
## `color` et agrandi de `size_mult`. Inscrit au gel des particules. Renvoie l'émetteur (null si absent ou désactivé).
##   FxFlipbooks.attach_loop(voile, "rift_portal", Color("#a45cff"))
static func attach_loop(node: Node3D, loop_name: String, color: Color, size_mult := 1.0) -> GPUParticles3D:
	var loops: Variant = cfg().get("loops", {})
	if node == null or not (loops is Dictionary) or not ((loops as Dictionary).get(loop_name) is Dictionary) \
			or not enabled():
		return null
	var l: Dictionary = (loops as Dictionary)[loop_name]
	var id := str(l.get("sheet", ""))
	var s := sheet(id)
	if s.is_empty() or texture(id) == null:
		return null
	var p := _make(id, clampi(int(l.get("count", 1)), 1, maxi(int(s.get("amount", 6)), 1)))
	p.name = "Flipbook_" + loop_name
	p.one_shot = false
	p.explosiveness = 0.0
	p.local_coords = true
	p.lifetime = maxf(float(l.get("life_s", 1.0)), 0.02)
	_setup(p, l, s, Vector3.FORWARD, size_mult)
	p.material_override = _material("loop_" + loop_name, 0, l, s, false)
	var c := Color(str(l["color"])) if l.has("color") else color
	c = c.lerp(Color.WHITE, float(l.get("white", 0.0)))
	c.a = float(l.get("alpha", 1.0))
	(p.process_material as ParticleProcessMaterial).color = c
	p.position = Vector3.UP * float(l.get("up", 0.0)) * size_mult
	node.add_child(p)
	p.emitting = true
	FxFreeze.mark(p)
	return p


## Orbe des tirs ennemis : cœur animé en boucle (planche `orb > sheet`) et traînée de volutes (`orb > trail_sheet`),
## enfants de `orb`. Au plus `orb > max_alive` orbes en portent (60 ennemis, budget). Renvoie le nœud créé (ou null).
static func attach_orb(orb: Node3D, radius: float, color: Color) -> Node3D:
	var o: Dictionary = cfg().get("orb", {}) if cfg().get("orb") is Dictionary else {}
	if orb == null or o.is_empty() or not enabled() or _orbs_alive >= int(o.get("max_alive", 24)):
		return null
	var root := Node3D.new()
	root.name = "OrbFlipbook"
	var k := radius / maxf(float(o.get("ref_radius", 0.28)), 0.01)
	var core := _orb_emitter(str(o.get("sheet", "energy_orb")), o.get("core", {}), k, true)
	var trail := _orb_emitter(str(o.get("trail_sheet", "energy_wisp")), o.get("trail", {}), k, false)
	for p: GPUParticles3D in [core, trail]:
		if p != null:
			root.add_child(p)
	orb.add_child(root)
	tint_orb(root, color)
	for p: GPUParticles3D in [core, trail]:
		if p != null:
			p.emitting = true
			FxFreeze.mark(p)
	_orbs_alive += 1
	root.tree_exiting.connect(func() -> void: _orbs_alive = maxi(_orbs_alive - 1, 0))
	return root


## Change la teinte d'une orbe (renvoyée par le héros : couleur des récompenses).
static func tint_orb(root: Node3D, color: Color) -> void:
	if root == null or not is_instance_valid(root):
		return
	for n in root.get_children():
		var p := n as GPUParticles3D
		if p != null:
			(p.process_material as ParticleProcessMaterial).color = color


## Position du héros local (pieds), lue par les effets du héros (`flipbooks > hero_effects`) : leurs particules placées
## entre la caméra et lui s'estompent (`hero_cover > fade`). Appelée une fois par image par le service Feedback.
##   FxFlipbooks.set_hero(Feedback.local_hero())
static func set_hero(hero: Node3D) -> void:
	if hero == null or not is_instance_valid(hero) or not hero.is_inside_tree():
		return
	var p := hero.global_position
	if p.is_equal_approx(_hero_pos):
		return
	_hero_pos = p
	for m in _hero_materials:
		m.set_shader_parameter("hero_pos", p)


## Matériaux des effets du héros (tests, diagnostic).
static func hero_materials() -> Array[ShaderMaterial]:
	return _hero_materials


## Nombre d'orbes qui portent une planche (tests, diagnostic).
static func orbs_alive() -> int:
	return _orbs_alive


## Nombre d'émetteurs créés dans la scène de `parent` (tests, diagnostic).
static func pool_size(parent: Node) -> int:
	var holder := _holder(parent, false)
	return holder.get_child_count() if holder != null else 0


static func _orb_emitter(id: String, lc: Variant, k: float, core: bool) -> GPUParticles3D:
	var l: Dictionary = (lc as Dictionary).duplicate() if lc is Dictionary else {}
	l["sheet"] = id
	var s := sheet(id)
	if s.is_empty() or texture(id) == null or l.size() <= 1:
		return null
	var p := _make(id, maxi(int(l.get("count", 1)), 1))
	p.one_shot = false
	p.explosiveness = 0.0
	p.local_coords = core
	p.lifetime = maxf(float(l.get("life_s", 0.5)), 0.02)
	_setup(p, l, s, Vector3.FORWARD, k)
	p.material_override = _material("orb_" + ("core" if core else "trail"), 0, l, s, false)
	if core:
		# Une particule immobile qui renaît à chaque tour de planche : la boucle de l'orbe
		(p.process_material as ParticleProcessMaterial).color_ramp = null
	return p


static func _setup(p: GPUParticles3D, l: Dictionary, s: Dictionary, flat: Vector3, size_mult: float) -> void:
	var pm := p.process_material as ParticleProcessMaterial
	var d := str(l.get("dir", "up"))
	var v := Vector3.UP
	if d == "hit":
		v = (flat + Vector3.UP * 0.35).normalized()
	elif d == "back":
		v = (-flat + Vector3.UP * 0.3).normalized()
	pm.direction = v
	pm.spread = float(l.get("spread", 30.0))
	var sp: Array = l.get("speed", [0.0, 0.0])
	pm.initial_velocity_min = float(sp[0]) * size_mult
	pm.initial_velocity_max = float(sp[1]) * size_mult
	pm.gravity = Vector3(0.0, float(l.get("gravity", 0.0)), 0.0)
	pm.damping_min = float(l.get("damping", 2.0)) * 0.6
	pm.damping_max = float(l.get("damping", 2.0))
	var sz: Array = l.get("size", [1.0, 1.0])
	pm.scale_min = float(sz[0]) * size_mult
	pm.scale_max = float(sz[1]) * size_mult
	var rot := bool(l.get("rot", true))
	pm.angle_min = -180.0 if rot else 0.0
	pm.angle_max = 180.0 if rot else 0.0
	var ring: Variant = l.get("ring")
	if ring is Array and (ring as Array).size() == 2:
		# Naissance sur un anneau au sol (flammes d'une flaque, arcs d'une zone de foudre)
		pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
		pm.emission_ring_axis = Vector3.UP
		pm.emission_ring_height = 0.0
		pm.emission_ring_inner_radius = float(ring[0]) * size_mult
		pm.emission_ring_radius = float(ring[1]) * size_mult
	else:
		pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE
		pm.emission_sphere_radius = float(l.get("radius", 0.1)) * size_mult
	pm.particle_flag_align_y = int(s.get("billboard", 0)) == 1
	var grow: Array = l.get("grow", [1.0, 1.0])
	pm.scale_curve = _curve(float(grow[0]), float(grow[1]))
	pm.color_ramp = _fade_ramp()


static func _material(effect: String, idx: int, l: Dictionary, s: Dictionary, photo: bool) -> ShaderMaterial:
	var key := "%s|%d|%d|%s" % [effect, idx, int(photo), str(l.get("sheet", ""))]
	if _materials.has(key):
		return _materials[key]
	var id := str(l.get("sheet", ""))
	var m := ShaderMaterial.new()
	m.shader = SHADER_ADD if str(s.get("blend", "add")) == "add" else SHADER_MIX
	m.set_shader_parameter("tex", texture(id))
	var e := float(l.get("energy", s.get("energy", 1.0)))
	if photo and bool(l.get("flash", false)):
		e *= float(cfg().get("photosensitive_energy", 0.5))
	m.set_shader_parameter("energy", e)
	m.set_shader_parameter("billboard", int(s.get("billboard", 0)))
	m.set_shader_parameter("loops", float(s.get("loops", 1.0)))
	m.set_shader_parameter("stretch", float(l.get("stretch", 1.0)))
	m.set_shader_parameter("cold", float(l.get("cold", s.get("cold", 0.35))))
	m.set_shader_parameter("core_white", float(l.get("core_white", s.get("core_white", 0.6))))
	var er: Array = l.get("erode", s.get("erode", [0.0, 0.85]))
	m.set_shader_parameter("erode", Vector2(float(er[0]), float(er[1])))
	# Lueur du feu sous la fumée (lot 2 de l'audit AAA) : couches « underglow » (hex), « underglow_energy »,
	# « underglow_until » (âge 0..1 où elle s'éteint) ; réduite comme un flash en mode photosensible
	if l.has("underglow"):
		var ge := float(l.get("underglow_energy", 1.0))
		if photo:
			ge *= float(cfg().get("photosensitive_energy", 0.5))
		m.set_shader_parameter("underglow", Color(str(l["underglow"])))
		m.set_shader_parameter("underglow_energy", ge)
		m.set_shader_parameter("underglow_until", float(l.get("underglow_until", 0.4)))
	var nf: Array = cfg().get("near_fade_m", [0.6, 1.6])
	m.set_shader_parameter("near_fade", Vector2(float(nf[0]), float(nf[1])))
	if effect in (cfg().get("hero_effects", []) as Array):
		var hc: Dictionary = cfg().get("hero_cover", {}) if cfg().get("hero_cover") is Dictionary else {}
		m.set_shader_parameter("hero_fade", float(hc.get("fade", 0.0)))
		m.set_shader_parameter("hero_radius", float(hc.get("radius_m", 0.7)))
		m.set_shader_parameter("hero_chest", float(hc.get("chest_m", 0.9)))
		m.set_shader_parameter("hero_pos", _hero_pos)
		_hero_materials.append(m)
	_materials[key] = m
	return m


static func _holder(parent: Node, create: bool) -> Node3D:
	var host: Node = parent.get_tree().current_scene if parent.get_tree().current_scene != null else parent
	if host.has_meta(POOL_META):
		var kept: Variant = host.get_meta(POOL_META)
		if is_instance_valid(kept) and (kept as Node).get_parent() == host:
			return kept
		if is_instance_valid(kept) and (kept as Node).get_parent() == null:
			(kept as Node).free()
		host.remove_meta(POOL_META)
	if not create or not host.is_node_ready():
		return null
	var holder := Node3D.new()
	holder.name = "FxFlipbooksPool"
	host.add_child(holder)
	host.set_meta(POOL_META, holder)
	return holder


## Émetteur libre de la planche `id` qui lance exactement `count` particules. Un émetteur par (planche, nombre) :
## `amount_ratio` tire les particules au hasard sur le GPU (une gerbe de 3 sur 6 en donnait de 0 à 6, vu le
## 2026-12-09), donc le nombre est fixé par `amount`. Au plus `pool_max` émetteurs par planche.
static func _take(parent: Node, id: String, count: int) -> GPUParticles3D:
	var holder := _holder(parent, true)
	if holder == null:
		return null
	var n := 0
	var now := Time.get_ticks_msec()
	for c in holder.get_children():
		if str(c.get_meta(&"sheet", "")) != id:
			continue
		n += 1
		var p := c as GPUParticles3D
		if p.amount == count and not p.emitting and now >= int(p.get_meta(&"busy_until", 0)) \
				and p.speed_scale > 0.0:
			return p
	if n >= int(cfg().get("pool_max", 8)):
		return null
	var p := _make(id, count)
	holder.add_child(p)
	return p


static func _make(id: String, count: int) -> GPUParticles3D:
	var p := GPUParticles3D.new()
	p.set_meta(&"sheet", id)
	p.amount = maxi(count, 1)
	p.one_shot = true
	p.emitting = false
	p.explosiveness = 1.0
	p.local_coords = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-8, -3, -8), Vector3(16, 11, 16))
	var pm := ParticleProcessMaterial.new()
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE
	p.process_material = pm
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(1.0, 1.0)
	p.draw_pass_1 = _quad
	return p


static func _fade_ramp() -> GradientTexture1D:
	if _fade == null:
		var g := Gradient.new()
		g.set_color(0, Color(1, 1, 1, 0))
		g.add_point(0.06, Color(1, 1, 1, 1))
		g.add_point(0.8, Color(1, 1, 1, 1))
		g.set_color(g.get_point_count() - 1, Color(1, 1, 1, 0))
		_fade = GradientTexture1D.new()
		_fade.gradient = g
	return _fade


static func _curve(a: float, b: float) -> CurveTexture:
	var key := "%.3f|%.3f" % [a, b]
	if _curves.has(key):
		return _curves[key]
	var c := Curve.new()
	# Godot 4 : courbe bornée à [0, 1] par défaut ; on l'élargit pour les tailles > 1
	c.max_value = maxf(maxf(a, b), 1.0)
	c.add_point(Vector2(0.0, a))
	c.add_point(Vector2(1.0, b))
	var t := CurveTexture.new()
	t.curve = c
	_curves[key] = t
	return t
