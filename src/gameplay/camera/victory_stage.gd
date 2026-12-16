extends Node
## Moment héros de la victoire (2026-12-11, retour de Juan David sur l'écran de victoire : « pas digne d'un jeu AAA »).
## Présentation locale seule (ADR-0005) : la partie est déjà finie et figée (`MatchServer._freeze_combat`), rien ici
## ne touche la simulation, aucun hasard de jeu.
##
## Déroulé (réglages : `feedback.json > victory_stage`) :
## - les ennemis restants se dissolvent en vague partie du héros (`enemy_dissolve.gd`), puis sont cachés ;
## - une caméra de cinéma part de la caméra de jeu et vient cadrer le héros de face, en légère contre-plongée, puis
##   tourne lentement autour de lui (plan décrit comme ceux des séquences : `shot_rules.gd`) ;
## - lumière de contre-jour dorée derrière le héros, lumière d'appoint douce devant, braises qui montent ;
## - étalonnage chaud et vignette (calque sous l'interface) ;
## - le héros reste animé : son animateur et ses lecteurs d'animation repassent en traitement (pose d'attente, puis
##   la variante de victoire du héros si ses données en donnent une : `heroes/<id>.json > poses > victory_variant`).
## Options > Jeu > « Plans cinématiques » : « réduit » garde la caméra proche de la caméra de jeu (pas d'orbite),
## « désactivé » laisse la caméra de jeu ; dissolution, lumière et braises restent.
##
## Défaite (2026-12-11, retour de Juan David : « trop brutal, je ne vois même pas mon personnage mourir ») : même
## moment avec les réglages `feedback.json > defeat_stage` (`start(..., "defeat_stage")`) : pas de dissolution (les
## ennemis restent figés autour du corps), pas de variante de victoire (le clip de mort du héros continue), lumière
## froide, cendres qui tombent (`embers > rise` négatif, `blend` "mix"), étalonnage désaturé, plongée sur le corps.
##
## Exemple (HUD, à la victoire) :
##   var stage := VictoryStage.new(); hero.get_parent().add_child(stage); stage.start(hero, camera)

const ShotRules := preload("res://src/gameplay/camera/shot_rules.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const GameData := preload("res://src/core/game_data.gd")
const GRADE_SHADER := preload("res://assets/shaders/fx_death_grade.gdshader")

## Vrai entre `start` et la libération de la scène.
var active := false
## Caméra du plan (sœur du héros, transformation propre).
var cam: Camera3D

var _cfg: Dictionary = {}
var _hero: Node3D
## Animateur du héros qui jouera la variante de victoire après `variant_delay_s` (voir `_wake_animation`).
var _variant_animator: Node
var _game_cam: Camera3D
var _shot: Dictionary = {}
var _t := 0.0
var _ref_yaw := 0.0
var _anchor := Vector3.ZERO
var _from := Transform3D()
var _from_fov := 70.0
var _game := {}
## Pose de départ en orbite (celle de la caméra de jeu) : le raccord tourne autour du héros au lieu de le traverser.
var _start := {}
var _fading: Array = []   # [{node: Node3D, mats: Array, at: float}]
var _grade_mat: ShaderMaterial
var _grade_layer: CanvasLayer
var _lights: Array[Light3D] = []
var _light_energy: Array[float] = []


func _init() -> void:
	name = "VictoryStage"
	process_mode = Node.PROCESS_MODE_ALWAYS   # la partie est figée : ce moment, lui, avance


## Réglages complets (`feedback.json > <key>`, `victory_stage` ou `defeat_stage`), vide si absent ou coupé.
static func config(feedback: Dictionary, key := "victory_stage") -> Dictionary:
	var c: Variant = feedback.get(key, {})
	if not (c is Dictionary) or not bool((c as Dictionary).get("enabled", true)):
		return {}
	return c


## Lance le moment sur `hero` (héros local) depuis la caméra de jeu `game_camera`. `enemies` : nœuds à dissoudre
## (par défaut, le groupe « enemy » vivant). `key` : bloc de réglages (`victory_stage`, `defeat_stage`). Faux si rien
## à faire (réglages absents, héros invalide).
func start(hero: Node3D, game_camera: Camera3D, enemies: Array = [], mode := "", key := "victory_stage") -> bool:
	_cfg = config(GameData.get_domain("feedback"), key)
	if _cfg.is_empty() or hero == null or not hero.is_inside_tree():
		return false
	_hero = hero
	_game_cam = game_camera
	_anchor = hero.global_position
	_wake_animation()
	if _cfg.has("dissolve"):
		_dissolve(enemies if not enemies.is_empty() else hero.get_tree().get_nodes_in_group("enemy"))
	_add_lights()
	_add_embers()
	_add_grade()
	var m := ShotRules.mode_of(mode if mode != "" else _setting_mode())
	if m != "off" and game_camera != null and game_camera.is_inside_tree():
		_shot = (_cfg.get("shot", {}) as Dictionary).duplicate(true)
		_shot["mode"] = m
		_shot["common"] = _cfg
		_from = game_camera.global_transform
		_from_fov = game_camera.fov
		# Repère du plan : le héros regarde la caméra de jeu (yaw 180 = de face, côté où le joueur regardait)
		var back := game_camera.global_position - _anchor
		_ref_yaw = atan2(back.x, back.z) if Vector2(back.x, back.z).length() > 0.01 else hero.global_rotation.y
		_game = {"fov": _from_fov}
		_start = _orbit_of(_from, _anchor + Vector3.UP * 1.0)
		cam = Camera3D.new()
		cam.name = "VictoryCam"
		cam.fov = _from_fov
		cam.near = game_camera.near
		cam.far = game_camera.far
		cam.environment = game_camera.environment
		cam.attributes = game_camera.attributes
		hero.get_parent().add_child(cam)
		cam.global_transform = _from
		cam.make_current()
	active = true
	_update(0.0)
	return true


func _setting_mode() -> String:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return "full"
	return str((settings.get("gameplay") as Dictionary).get("cinematic_camera", "full"))


## Le héros figé reprend son souffle : animateur et lecteurs d'animation repassent en traitement, puis la variante de
## victoire de ses données (`poses > victory_variant`) se joue si l'animateur la connaît.
func _wake_animation() -> void:
	for n: Node in _hero.get_children():
		if n.name in [&"HeroAnimator", &"RosterAnimator"]:
			n.process_mode = Node.PROCESS_MODE_ALWAYS
	for n: Node in _hero.find_children("*", "AnimationMixer", true, false):
		n.process_mode = Node.PROCESS_MODE_ALWAYS
	if not bool(_cfg.get("play_variant", true)):
		return   # défaite : le clip de mort en cours continue
	var data: Variant = _hero.get("hero")
	var clip := str(((data as Dictionary).get("poses", {}) as Dictionary).get("victory_variant", "")) \
		if data is Dictionary else ""
	var animator := _hero.get_node_or_null("HeroAnimator")
	if clip != "" and animator != null and animator.has_method("play_rest_variant"):
		# Méthode liée et non lambda : un lambda qui capture l'animateur survit à l'arène (minuterie de l'arbre) et le
		# moteur signale « Lambda capture was freed » quand la partie suivante démarre avant l'échéance
		_variant_animator = animator
		get_tree().create_timer(float(_cfg.get("variant_delay_s", 0.6)), true, false, true).timeout.connect(
			_play_variant.bind(clip))


## Joue la variante de victoire si l'animateur du héros existe encore (la mise en scène libérée, rien n'est appelé).
func _play_variant(clip: String) -> void:
	if is_instance_valid(_variant_animator):
		_variant_animator.call("play_rest_variant", clip)


## Ennemis restants : dissolution en vague depuis le héros (`dissolve > speed_mps`), puis cachés.
func _dissolve(enemies: Array) -> void:
	var d: Dictionary = _cfg.get("dissolve", {})
	var dcfg := EnemyDissolve.config(GameData.get_domain("feedback"))
	var speed := maxf(float(d.get("speed_mps", 14.0)), 0.1)
	var tint := Color(str(d.get("edge_color", dcfg.get("edge_color", "#FFE9C4"))))
	for e: Variant in enemies:
		if not (e is Node3D) or not is_instance_valid(e) or not (e as Node3D).is_visible_in_tree():
			continue
		var node := e as Node3D
		var mats := EnemyDissolve.apply(node, dcfg, tint, EnemyDissolve.seed_for(node.get_instance_id()))
		var at := float(d.get("delay_s", 0.1)) + node.global_position.distance_to(_anchor) / speed
		_fading.append({"node": node, "mats": mats, "at": at})


func _add_lights() -> void:
	for key: String in ["rim_light", "fill_light"]:
		var l: Dictionary = _cfg.get(key, {})
		if l.is_empty():
			continue
		var light := OmniLight3D.new()
		light.name = "Victory" + key.capitalize().replace(" ", "")
		light.light_color = Color(str(l.get("color", "#FFC766")))
		light.light_energy = 0.0
		light.omni_range = float(l.get("range", 6.0))
		light.shadow_enabled = false
		_hero.get_parent().add_child(light)
		_lights.append(light)
		_light_energy.append(float(l.get("energy", 3.0)))


func _place_lights() -> void:
	var view := (cam if cam != null else _game_cam)
	var to_cam := Vector3.BACK
	if view != null:
		to_cam = view.global_position - _anchor
		to_cam.y = 0.0
		to_cam = to_cam.normalized() if to_cam.length() > 0.01 else Vector3.BACK
	var i := 0
	for key: String in ["rim_light", "fill_light"]:
		var l: Dictionary = _cfg.get(key, {})
		if l.is_empty():
			continue
		var off: Array = l.get("offset", [0.0, 2.0, 1.5])   # [côté, hauteur, avant (vers la caméra)]
		var side := to_cam.cross(Vector3.UP)
		_lights[i].global_position = _anchor + side * float(off[0]) + Vector3.UP * float(off[1]) + to_cam * float(off[2])
		i += 1


func _add_embers() -> void:
	var e: Dictionary = _cfg.get("embers", {})
	if e.is_empty():
		return
	var p := CPUParticles3D.new()
	p.name = "VictoryEmbers"
	p.amount = int(e.get("count", 40))
	p.lifetime = float(e.get("lifetime_s", 3.5))
	p.preprocess = p.lifetime * 0.5
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	p.emission_sphere_radius = float(e.get("radius_m", 2.5))
	p.direction = Vector3.UP if float(e.get("rise", 0.6)) >= 0.0 else Vector3.DOWN
	p.spread = 25.0
	p.gravity = Vector3(0.0, float(e.get("rise", 0.6)), 0.0)
	p.initial_velocity_min = float(e.get("speed_min", 0.2))
	p.initial_velocity_max = float(e.get("speed_max", 0.7))
	p.scale_amount_min = float(e.get("scale_min", 0.5))
	p.scale_amount_max = float(e.get("scale_max", 1.2))
	var curve := Curve.new()
	curve.add_point(Vector2(0.0, 0.0))
	curve.add_point(Vector2(0.2, 1.0))
	curve.add_point(Vector2(1.0, 0.0))
	p.scale_amount_curve = curve
	var mesh := QuadMesh.new()
	mesh.size = Vector2.ONE * float(e.get("size_m", 0.05))
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	mat.billboard_keep_scale = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_MIX if str(e.get("blend", "add")) == "mix" else BaseMaterial3D.BLEND_MODE_ADD
	mat.albedo_color = Color(str(e.get("color", "#FFB84D")))
	mat.albedo_texture = _dot_texture()
	mat.vertex_color_use_as_albedo = true
	mesh.material = mat
	p.mesh = mesh
	_hero.get_parent().add_child(p)
	p.global_position = _anchor + Vector3.UP * float(e.get("height_m", 1.0))


static func _dot_texture() -> GradientTexture2D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.35, 1.0])
	g.colors = PackedColorArray([Color.WHITE, Color(1, 1, 1, 0.6), Color(1, 1, 1, 0)])
	var tex := GradientTexture2D.new()
	tex.gradient = g
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(0.5, 0.0)
	tex.width = 32
	tex.height = 32
	return tex


func _add_grade() -> void:
	var g: Dictionary = _cfg.get("grade", {})
	if g.is_empty():
		return
	_grade_layer = CanvasLayer.new()
	_grade_layer.name = "VictoryGrade"
	_grade_layer.layer = int(g.get("layer", -4))
	var rect := ColorRect.new()
	rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_grade_mat = ShaderMaterial.new()
	_grade_mat.shader = GRADE_SHADER
	_grade_mat.set_shader_parameter("saturation", float(g.get("saturation", 0.8)))
	_grade_mat.set_shader_parameter("vignette", float(g.get("vignette", 0.55)))
	_grade_mat.set_shader_parameter("tint", Color(str(g.get("tint", "#2a1d0a"))))
	_grade_mat.set_shader_parameter("tint_mix", float(g.get("tint_mix", 0.2)))
	_grade_mat.set_shader_parameter("amount", 0.0)
	rect.material = _grade_mat
	_grade_layer.add_child(rect)
	add_child(_grade_layer)


## Temps réel : le ralenti de la mort du héros ou du boss (Engine.time_scale) ne fige pas le plan.
var _last_us := -1


func _process(_delta: float) -> void:
	if not active:
		return
	var now := Time.get_ticks_usec()
	var dt := 0.0 if _last_us < 0 else minf(float(now - _last_us) / 1_000_000.0, 0.25)
	_last_us = now
	_update(dt)


func _update(delta: float) -> void:
	_t += delta
	for f: Dictionary in _fading:
		var node: Node3D = f["node"]
		if not is_instance_valid(node):
			continue
		var k := clampf((_t - float(f["at"])) / maxf(float((_cfg.get("dissolve", {}) as Dictionary).get("duration_s", 0.9)), 0.01), 0.0, 1.0)
		EnemyDissolve.set_progress(f["mats"], k)
		if k >= 1.0 and node.visible:
			node.visible = false
	var light_k := clampf(_t / maxf(float(_cfg.get("light_in_s", 0.8)), 0.01), 0.0, 1.0)
	for i in _lights.size():
		_lights[i].light_energy = _light_energy[i] * light_k
	if _grade_mat != null:
		var g: Dictionary = _cfg.get("grade", {})
		_grade_mat.set_shader_parameter("amount", clampf(_t / maxf(float(g.get("fade_in_s", 1.0)), 0.01), 0.0, 1.0))
	if cam != null and not _shot.is_empty():
		var v := ShotRules.sample(_shot, _t, _game)
		var blend_s := maxf(float(_shot.get("blend_in_s", 1.2)), 0.01)
		var w := clampf(_t / blend_s, 0.0, 1.0)
		w = w * w * (3.0 - 2.0 * w)
		# Raccord en orbite : cible, lacet, élévation et distance glissent de la pose de jeu à celle du plan
		var aim: Vector3 = (_start["aim"] as Vector3).lerp(ShotRules.aim_point(_anchor, _ref_yaw, v), w)
		var yaw := lerpf(float(_start["yaw"]), float(v["yaw"]), w)
		var elev := lerpf(float(_start["elev"]), float(v["elev"]), w)
		var dist := lerpf(float(_start["dist"]), float(v["dist"]), w)
		var pos := ShotRules.orbit_position(aim, _ref_yaw, yaw, elev, dist)
		pos.y = maxf(pos.y, _anchor.y + float(_cfg.get("min_height_m", 0.3)))
		cam.global_transform = Transform3D(ShotRules.look_basis(pos, aim, float(v["roll"]) * w), pos)
		var fov := float(v["fov"]) if not is_nan(float(v["fov"])) else _from_fov
		cam.fov = lerpf(_from_fov, fov, w)
	_place_lights()


## Pose de `from` en orbite autour d'un point de son axe de visée à hauteur de `focus` : {aim, yaw, elev, dist} dans
## le repère du plan (`_ref_yaw`). Reproduit exactement la caméra de jeu au début du raccord (hors roulis).
func _orbit_of(from: Transform3D, focus: Vector3) -> Dictionary:
	var fwd := -from.basis.z.normalized()
	var d := maxf((focus - from.origin).dot(fwd), 0.5)
	var aim := from.origin + fwd * d
	var back := -fwd
	var yaw := rad_to_deg(wrapf(atan2(back.x, back.z) - _ref_yaw, -PI, PI))
	return {"aim": aim, "yaw": yaw, "elev": rad_to_deg(asin(clampf(back.y, -1.0, 1.0))), "dist": d}


## Rend la caméra de jeu et efface lumière, braises et étalonnage (retour au hub, tests).
func stop() -> void:
	active = false
	if cam != null and is_instance_valid(cam):
		if cam.current and _game_cam != null and is_instance_valid(_game_cam):
			_game_cam.make_current()
		cam.queue_free()
	for l: Light3D in _lights:
		if is_instance_valid(l):
			l.queue_free()
	var embers := _hero.get_parent().get_node_or_null("VictoryEmbers") if is_instance_valid(_hero) else null
	if embers != null:
		embers.queue_free()
	if _grade_layer != null:
		_grade_layer.queue_free()


func _exit_tree() -> void:
	if active:
		stop()
