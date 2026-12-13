extends RefCounted
## Occlusion caméra en mêlée (audit visuel du 2026-12-03, axe 5 : « dans la mêlée, le premier plan bouche la vue »).
## Présentation locale seulement (ADR-0005) : ne lit que des positions, n'écrit jamais dans la simulation, ne touche ni
## aux collisions ni au bras de caméra (le bras ne heurte toujours que le décor, GDD Contrôleur R5).
##   1. Ennemis devant le héros : un ennemi plus proche de la caméra que le héros et qui le recouvre à l'écran devient
##      translucide (`GeometryInstance3D.transparency`, par instance, aucun matériau modifié), puis revient opaque.
##      Les boss restent opaques (lecture de leurs attaques), sauf réglage contraire.
##   2. Décor devant le héros : les matériaux du décor (`occlusion_cutout.gdshaderinc`) percent un trou tramé et doux
##      autour du héros, seulement pour ce qui est entre la caméra et lui ; le même trou efface ce qui frôle l'objectif.
##      Ce script pose les paramètres globaux de shader (`occl_*`), lus par tous ces matériaux.
## Réglages : `feedback.json > hero_readability > occlusion`. Piloté par `hero_readability.gd` (scan à 10 Hz, lissage à
## chaque image) ; `enabled: false` rend l'ancien comportement.
##
## Exemple : `HeroOcclusion.enemy_fade_target(4.0, 6.0, 0.4, cfg)` -> transparence visée (0 à 1).

## Paramètres globaux de shader déclarés dans project.godot (`[shader_globals]`).
const G_HERO := &"occl_hero"     # xy : centre du héros à l'écran (UV), z : profondeur du héros (m), w : force 0..1
const G_SHAPE := &"occl_shape"   # x : rayon (part de la hauteur d'écran), y : allongement vertical, z : marge (m), w : fondu
const G_CAM := &"occl_cam"       # position monde de la caméra de jeu (les autres passes, ombres comprises, l'ignorent)
const G_NEAR := &"occl_near"     # x, y : distance à l'objectif (m) où le décor est effacé puis entier

## Transparence courante par ennemi (instance_id -> float) et visée.
var _current := {}
var _target := {}
## Maillages d'un ennemi (instance_id -> Array[GeometryInstance3D]), cherchés une fois.
var _meshes := {}
## Ennemis suivis (instance_id -> Node3D) pour lire `is_dead` et libérer.
var _nodes := {}
var _strength := 0.0
var _cfg := {}
## Les paramètres globaux n'existent que si project.godot les déclare (tests sans projet : rien n'est posé).
var _globals_ok := -1


## Transparence visée pour un ennemi : 0 s'il est derrière le héros (`enemy_depth` ≥ `hero_depth` − marge) ; sinon
## `max` × part du héros recouverte (amplifiée par `coverage_gain`, bornée à 1). Pure.
## Un ennemi devant le héros et tout près de l'objectif (`enemy_near_camera_m` : [entièrement, pas du tout], en m de
## profondeur) s'efface aussi sans recouvrir le héros : au premier plan, il bouche une grande part de l'écran.
## `winding` (ennemi en préparation d'attaque, audit AAA 2026-12-09 constat 3c) : fondu plafonné à
## `windup_max_transparency`, pour que la pose de l'attaque se lise ; son liseré (passe additive `rim_flash`, jamais
## touchée par le fondu) reste à pleine force.
static func enemy_fade_target(enemy_depth: float, hero_depth: float, coverage: float, cfg: Dictionary,
		winding := false) -> float:
	if enemy_depth >= hero_depth - float(cfg.get("enemy_depth_margin_m", 0.4)):
		return 0.0
	var part := clampf(coverage * float(cfg.get("coverage_gain", 2.5)), 0.0, 1.0)
	var near: Array = cfg.get("enemy_near_camera_m", [0.0, 0.0])
	if near.size() == 2 and float(near[1]) > float(near[0]):
		part = maxf(part, 1.0 - smoothstep(float(near[0]), float(near[1]), enemy_depth))
	var cap := clampf(float(cfg.get("enemy_max_transparency", 0.65)), 0.0, 0.95)
	if winding:
		cap = minf(cap, clampf(float(cfg.get("windup_max_transparency", cap)), 0.0, 0.95))
	return cap * part


## Vrai si un ennemi est « devant » le héros vu de la caméra (audit AAA 2026-12-09, constat 3c) : sa face la plus
## proche (`front_depth`, coin le plus proche de sa boîte) passe devant le héros de plus de `enemy_depth_margin_m`, et
## son centre (`center_depth`) n'est pas plus de `enemy_center_behind_m` derrière lui. Avant, seul le centre comptait :
## un Tank large collé au héros, centre à sa hauteur, le cachait sans jamais s'effacer (visible 28 %). Pure.
## Exemple : `is_occluder(4.1, 5.2, 5.0, cfg)` -> vrai (Tank d'1 m de demi-largeur, centre 0,2 m derrière le héros).
static func is_occluder(front_depth: float, center_depth: float, hero_depth: float, cfg: Dictionary) -> bool:
	if front_depth <= 0.0:
		return false
	if center_depth > hero_depth + float(cfg.get("enemy_center_behind_m", 0.5)):
		return false
	return front_depth < hero_depth - float(cfg.get("enemy_depth_margin_m", 0.4))


## Part de `hero` (rectangle à l'écran) recouverte par `other` (0 à 1). Pure.
static func coverage(hero: Rect2, other: Rect2) -> float:
	if not hero.has_area():
		return 0.0
	var inter := hero.intersection(other)
	return inter.get_area() / hero.get_area() if inter.has_area() else 0.0


## Rapproche `current` de `target` : apparition rapide (`in_k`), retour plus lent (`out_k`). Indépendant de la cadence.
static func approach(current: float, target: float, in_k: float, out_k: float, delta: float) -> float:
	var k := in_k if target > current else out_k
	return lerpf(current, target, 1.0 - exp(-k * delta))


## Paramètres du trou de décor : `Vector4(u, v, profondeur, force)` et `Vector4(rayon, allongement, marge, fondu)`.
## `hero_rect` : héros à l'écran (px), `screen` : taille de l'écran (px). Rayon en part de la hauteur d'écran, borné.
## Pure. Exemple : `cutout_params(Rect2(780, 300, 60, 160), Vector2(1600, 900), 5.2, 1.0, cfg)`.
static func cutout_params(hero_rect: Rect2, screen: Vector2, hero_depth: float, strength: float,
		cfg: Dictionary) -> Array[Vector4]:
	var c := hero_rect.get_center() / screen
	var r := hero_rect.size.y * 0.5 * float(cfg.get("decor_radius_scale", 1.35)) / maxf(screen.y, 1.0)
	r = clampf(r, float(cfg.get("decor_radius_min", 0.08)), float(cfg.get("decor_radius_max", 0.3)))
	return [Vector4(c.x, c.y, hero_depth, clampf(strength, 0.0, 1.0)),
		Vector4(r, float(cfg.get("decor_aspect", 1.3)), float(cfg.get("decor_depth_margin_m", 0.7)),
			clampf(float(cfg.get("decor_feather", 0.35)), 0.01, 1.0))]


## Rectangle à l'écran d'une boîte monde (8 coins projetés). Vide si un coin passe derrière la caméra.
static func aabb_screen_rect(cam: Camera3D, box: AABB) -> Rect2:
	var r := Rect2()
	for i in 8:
		var p := box.get_endpoint(i)
		if cam.is_position_behind(p):
			return Rect2()
		var s := cam.unproject_position(p)
		r = Rect2(s, Vector2.ZERO) if i == 0 else r.expand(s)
	return r


## Profondeur d'un point vue de la caméra (m, devant = positif).
static func view_depth(cam: Camera3D, at: Vector3) -> float:
	return -(cam.global_transform.affine_inverse() * at).z


## Scan (10 Hz) : transparence visée de chaque ennemi devant le héros. `hero_rect` : héros à l'écran (px).
## Coût borné pour 60 ennemis : un ennemi dont le centre est franchement derrière le héros est écarté sur une seule
## projection, avant de chercher la boîte de ses maillages.
func scan(cam: Camera3D, hero: Node3D, hero_rect: Rect2, enemies: Array, cfg: Dictionary) -> void:
	_cfg = cfg
	for id in _target:
		_target[id] = 0.0
	if not bool(cfg.get("enemies", true)) or not hero_rect.has_area():
		return
	var hero_depth := view_depth(cam, hero.global_position + Vector3.UP)
	var behind := float(cfg.get("enemy_center_behind_m", 0.5))
	var bosses := bool(cfg.get("include_bosses", false))
	var wide := hero_rect.grow(hero_rect.size.x * 0.25)
	for e in enemies:
		var en := e as Node3D
		if en == null or en.get("is_dead") == true:
			continue
		if not bosses and en.is_in_group(&"boss"):
			# Un boss reste opaque, sauf si la caméra est entrée dans son volume (audit des ondes 2026-12-13, P1-22)
			var bt := boss_inside_target(cam.global_position, _box_of(en), cfg)
			if bt > 0.0:
				_track(en, bt)
			continue
		var depth := view_depth(cam, en.global_position + Vector3.UP)
		if depth > hero_depth + behind or depth <= 0.0:
			continue
		var box := _box_of(en)
		if box.size == Vector3.ZERO:
			continue
		var front := aabb_near_depth(cam, box)
		if not is_occluder(front, depth, hero_depth, cfg):
			continue
		var winding := en.has_method("is_winding_up") and bool(en.call("is_winding_up"))
		var t := enemy_fade_target(front, hero_depth, coverage(wide, aabb_screen_rect(cam, box)), cfg, winding)
		if t > 0.0:
			_track(en, t)


func _track(en: Node3D, t: float) -> void:
	var id := en.get_instance_id()
	_target[id] = t
	_nodes[id] = en
	if not _current.has(id):
		_current[id] = 0.0


## Boîte monde des maillages visibles d'un ennemi (AABB vide s'il n'en a aucun).
func _box_of(en: Node3D) -> AABB:
	var box := AABB()
	var first := true
	for m in _meshes_of(en):
		var gi := m as GeometryInstance3D
		if not is_instance_valid(gi) or not gi.is_visible_in_tree():
			continue
		var b: AABB = gi.global_transform * gi.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


## Transparence visée pour un boss : `boss_inside_transparency` si la caméra `cam` est dans sa boîte élargie de
## `boss_inside_pad_m` (elle filmerait l'intérieur du modèle : grands polygones noirs plein écran), 0 sinon. Pure.
static func boss_inside_target(cam: Vector3, box: AABB, cfg: Dictionary) -> float:
	if box.size == Vector3.ZERO:
		return 0.0
	if not box.grow(maxf(float(cfg.get("boss_inside_pad_m", 0.4)), 0.0)).has_point(cam):
		return 0.0
	return clampf(float(cfg.get("boss_inside_transparency", 0.75)), 0.0, 0.95)


## Profondeur (m, vue de la caméra) du coin le plus proche d'une boîte monde : sa face avant.
static func aabb_near_depth(cam: Camera3D, box: AABB) -> float:
	var inv := cam.global_transform.affine_inverse()
	var d := INF
	for i in 8:
		d = minf(d, -(inv * box.get_endpoint(i)).z)
	return d


## Chaque image : lisse les transparences d'ennemis et pose le trou de décor (`hero_rect` vide = pas de trou).
func tick(cam: Camera3D, hero: Node3D, hero_rect: Rect2, delta: float) -> void:
	var in_k := float(_cfg.get("fade_in_k", 12.0))
	var out_k := float(_cfg.get("fade_out_k", 6.0))
	for id in _current.keys():
		var en: Variant = _nodes.get(id)
		if not is_instance_valid(en) or (en as Node3D).get("is_dead") == true:
			_set_enemy(id, 0.0)
			_forget(id)
			continue
		var v := approach(float(_current[id]), float(_target.get(id, 0.0)), in_k, out_k, delta)
		if v < 0.005 and float(_target.get(id, 0.0)) <= 0.0:
			_set_enemy(id, 0.0)
			_forget(id)
			continue
		_current[id] = v
		_set_enemy(id, v)
	var want := 1.0 if bool(_cfg.get("decor", true)) and hero_rect.has_area() else 0.0
	_strength = approach(_strength, want, in_k, out_k, delta)
	if not _globals_ready():
		return
	var screen := cam.get_viewport().get_visible_rect().size
	var p := cutout_params(hero_rect, screen, view_depth(cam, hero.global_position + Vector3.UP), _strength, _cfg)
	RenderingServer.global_shader_parameter_set(G_HERO, p[0])
	RenderingServer.global_shader_parameter_set(G_SHAPE, p[1])
	RenderingServer.global_shader_parameter_set(G_CAM, cam.global_position)
	var near: Array = _cfg.get("near_camera_m", [0.35, 0.9])
	RenderingServer.global_shader_parameter_set(G_NEAR, Vector2(float(near[0]), float(near[1])))


## Tout redevient opaque et le trou se ferme (aides coupées, caméra de séquence).
func release() -> void:
	for id in _current.keys():
		_set_enemy(id, 0.0)
	_current.clear()
	_target.clear()
	_nodes.clear()
	_meshes.clear()
	_strength = 0.0
	if _globals_ready():
		RenderingServer.global_shader_parameter_set(G_HERO, Vector4(0.5, 0.5, 0.0, 0.0))
		RenderingServer.global_shader_parameter_set(G_NEAR, Vector2.ZERO)


## Transparence courante d'un ennemi (0 s'il n'est pas suivi). Pour les tests et les captures.
func enemy_transparency(enemy: Node3D) -> float:
	return float(_current.get(enemy.get_instance_id(), 0.0))


## Force courante du trou de décor (0 à 1).
func decor_strength() -> float:
	return _strength


func _meshes_of(en: Node3D) -> Array:
	var id := en.get_instance_id()
	if _meshes.has(id):
		return _meshes[id]
	var out: Array = []
	var root := en.get_node_or_null(^"Body") as Node3D
	if root == null and en.get("body") is Node3D:
		root = en.get("body")
	_collect(root if root != null else en, out)
	_meshes[id] = out
	return out


## Maillages visibles de l'ennemi, sans sa barre de vie ni ses effets (Label3D, Sprite3D, particules).
static func _collect(n: Node, out: Array) -> void:
	if n is MeshInstance3D and not n.name.begins_with("HealthBar"):
		out.append(n)
	for c in n.get_children():
		if c.name == &"HealthBar3D":
			continue
		_collect(c, out)


func _set_enemy(id: int, v: float) -> void:
	var mode := str(_cfg.get("enemy_fade_mode", "prepass"))
	for gi in _meshes.get(id, []):
		if is_instance_valid(gi):
			if mode == "alpha":
				(gi as GeometryInstance3D).transparency = v
			else:
				set_material_fade(gi as GeometryInstance3D, v, mode)


## Fondu propre d'un maillage (rendu AAA du 2026-12-07). `GeometryInstance3D.transparency` (mode « alpha ») mélange
## TOUTES les faces de l'ennemi : faces arrière, bras derrière le torse, liseré rouge qui bave à travers, tri raté entre
## ennemis — un corps de « verre ». Ici, ses matériaux (propres à l'ennemi : PaintedLook.stylize les duplique) passent en
## `TRANSPARENCY_ALPHA_DEPTH_PRE_PASS` (mode « prepass ») : la profondeur est écrite d'abord, seule la surface la plus
## proche se mélange, l'ennemi s'efface d'un bloc comme un fondu de film. Mode « dither » : `TRANSPARENCY_ALPHA_HASH`
## (reste dans la passe opaque, mais trame fixe visible sans TAA). À `v` = 0, chaque matériau reprend son mode d'origine.
## Exemple : `set_material_fade(mesh, 0.5, "prepass")` -> à moitié effacé ; `set_material_fade(mesh, 0.0)` -> opaque.
static func set_material_fade(gi: GeometryInstance3D, v: float, mode := "prepass") -> void:
	gi.transparency = 0.0
	var faded := BaseMaterial3D.TRANSPARENCY_ALPHA_HASH if mode == "dither" \
		else BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
	for m in _fade_materials(gi):
		if not m.has_meta(&"occl_mode"):
			m.set_meta(&"occl_mode", m.transparency)
			m.set_meta(&"occl_alpha", m.albedo_color.a)
		var base_a := float(m.get_meta(&"occl_alpha"))
		if v <= 0.0:
			m.transparency = int(m.get_meta(&"occl_mode")) as BaseMaterial3D.Transparency
			m.albedo_color.a = base_a
			m.remove_meta(&"occl_mode")
			m.remove_meta(&"occl_alpha")
			continue
		if int(m.get_meta(&"occl_mode")) == BaseMaterial3D.TRANSPARENCY_DISABLED:
			m.transparency = faded
		m.albedo_color.a = base_a * (1.0 - clampf(v, 0.0, 1.0))


## Part effacée d'un maillage (0 opaque à 1 invisible), quel que soit le mode de fondu. Pour les tests et les captures.
static func mesh_fade(gi: GeometryInstance3D) -> float:
	var f := gi.transparency
	for m in _fade_materials(gi):
		if m.has_meta(&"occl_alpha"):
			f = maxf(f, 1.0 - m.albedo_color.a / maxf(float(m.get_meta(&"occl_alpha")), 0.001))
	return f


## Matériaux standard d'un maillage (surcharges de surface, sinon surcharge globale), sans les passes suivantes.
static func _fade_materials(gi: GeometryInstance3D) -> Array[BaseMaterial3D]:
	var out: Array[BaseMaterial3D] = []
	if gi.material_override is BaseMaterial3D:
		out.append(gi.material_override as BaseMaterial3D)
	var mi := gi as MeshInstance3D
	if mi != null and mi.mesh != null:
		for i in mi.get_surface_override_material_count():
			var m := mi.get_surface_override_material(i)
			if m is BaseMaterial3D and not out.has(m):
				out.append(m as BaseMaterial3D)
	return out


func _forget(id: int) -> void:
	_current.erase(id)
	_target.erase(id)
	_nodes.erase(id)
	_meshes.erase(id)


func _globals_ready() -> bool:
	if _globals_ok < 0:
		_globals_ok = 1 if ProjectSettings.has_setting("shader_globals/" + G_HERO) else 0
	return _globals_ok == 1
