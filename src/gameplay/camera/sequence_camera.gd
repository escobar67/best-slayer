extends Node
## Caméra cinématique des séquences du héros LOCAL : arrivée, mort, réapparition, relève (2026-11-25, demande de Juan
## David ; GDD Feedback & juice R-F8, ADR-0017). Elle prend la main sur l'image pendant une séquence de `HeroEntrance`
## avec sa propre `Camera3D`, puis la rend par un raccord exact sur la caméra de jeu, qui continue de se mettre à jour
## derrière : le raccord vise sa pose COURANTE (bras à ressort, épaule, souris du joueur), et au moment de la remise la
## caméra de jeu redevient courante sans le moindre saut.
##
## Règles tenues ici :
## - Arrivée : la remise est terminée PILE quand le verrou de commandes s'achève (`Player.entrance_lock_ticks`), jamais
##   avant ni après ; passer l'arrivée raccourcit le verrou et le raccord accélère d'autant.
## - Mort : grue au-dessus du corps puis tenue (dérive lente) jusqu'à la réapparition ou la relève ; en coop, plan court
##   et vue large qui garde le corps et l'allié le plus proche dans le cadre. Étalonnage désaturé local, sans ralenti.
## - Réapparition / relève : la caméra redescend vers la caméra de jeu ; le joueur peut bouger tout de suite (pas de
##   verrou) : dès qu'il bouge ou frappe, le raccord se termine en `input_return_s`.
## - Options > Jeu > « Plans cinématiques » : complet / réduit (mouvements courts, ni orbite, ni roulis, ni secousse) /
##   désactivé (la caméra de jeu reste en place). Secousse × réglage de secousse de l'écran.
## - Jamais à travers le décor : rayon de la cible vers la caméra (calques du bras à ressort), hauteur minimale.
## - Seul le héros local en possède une (`Player._ready`) : un allié ne déclenche aucun plan chez les autres.
## Valeurs : `heroes/<id>.json > entrance > camera` (plans) et `feedback.json > sequence_camera` (réglages communs).
##
## Exemple (Player._ready, héros local) :
##   var sc := SequenceCamera.new(); add_child(sc); sc.setup(self, camera, body, entrance)

const ShotRules := preload("res://src/gameplay/camera/shot_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const GRADE_SHADER := preload("res://assets/shaders/fx_death_grade.gdshader")

## Un plan commence (phase de `HeroEntrance`).
signal shot_started(phase: String)
## La caméra de jeu est redevenue courante.
signal shot_released(phase: String)

var hero: CharacterBody3D
var game_camera: Camera3D
var body: Node3D
var entrance: Node
## Caméra du plan (enfant du héros, détachée de sa transformation).
var cam: Camera3D

var _common: Dictionary = {}
var _shots: Dictionary = {}
var _shot: Dictionary = {}
var _phase := ""
var _t := 0.0
var _since := 0.0
var _s := 0.0
var _ref_yaw := 0.0
var _from := Transform3D()
var _from_fov := 70.0
var _blend_in := 0.0
var _follow := Vector3.ZERO
var _col_dist := INF
var _deadline := INF
## Séquence lancée avant l'entrée de `cam` dans l'arbre (voir `_on_sequence_started`).
var _pending_phase := ""
## Lacet ajouté (degrés, amorti) qui écarte la caméra de mort d'un allié placé devant l'objectif (coop).
var _ally_yaw := 0.0
var _anchor := Vector3.ZERO
var _game := {}
var _grade_layer: CanvasLayer
var _grade_mat: ShaderMaterial
var _grade := 0.0
var _grade_target := 0.0


## Branche le contrôleur. Sans bloc `entrance > camera` dans les données du héros, il reste inerte (sauf l'étalonnage).
func setup(p_hero: CharacterBody3D, p_game_camera: Camera3D, p_body: Node3D, p_entrance: Node) -> void:
	hero = p_hero
	game_camera = p_game_camera
	body = p_body
	entrance = p_entrance
	name = "SequenceCamera"
	process_priority = 100   # après HeroEntrance (temps de la séquence) et la caméra de jeu
	_common = GameData.get_domain("feedback").get("sequence_camera", {})
	var data: Variant = hero.get("hero")
	var ent: Dictionary = (data as Dictionary).get("entrance", {}) if data is Dictionary else {}
	# Plans communs (`sequence_camera > defaults`), remplacés phase par phase par ceux du héros
	_shots = (_common.get("defaults", {}) as Dictionary).duplicate(true) if not ent.is_empty() else {}
	if ent.get("camera") is Dictionary:
		for phase: String in (ent["camera"] as Dictionary):
			if ent["camera"][phase] is Dictionary:
				_shots[phase] = (ent["camera"][phase] as Dictionary).duplicate(true)
	cam = Camera3D.new()
	cam.name = "SequenceCam"
	cam.top_level = true
	cam.current = false
	hero.add_child.call_deferred(cam)
	if entrance != null and entrance.has_signal("sequence_started"):
		entrance.connect("sequence_started", _on_sequence_started)
	hero.connect("respawned", _on_respawned)
	set_process(false)


## Vrai pendant qu'un plan a la main (la caméra du plan est courante ou va l'être).
func is_active() -> bool:
	return _phase != ""


## Phase du plan en cours (« » sans plan).
func current_phase() -> String:
	return _phase


## Avancement du raccord vers la caméra de jeu (0 = plan, 1 = caméra de jeu).
func handoff() -> float:
	return ShotRules.blend_weight(_s)


## Réglage du joueur : « full », « reduced » ou « off ».
func mode() -> String:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return "full"
	return ShotRules.mode_of((settings.get("gameplay") as Dictionary).get("cinematic_camera", "full"))


func _motion_scale() -> float:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return 1.0
	return clampf(float((settings.get("gameplay") as Dictionary).get("screen_shake", 1.0)), 0.0, 1.0)


func _ally_count() -> int:
	var n := 0
	for h: Node in hero.get_tree().get_nodes_in_group("player"):
		if h != hero and h is Node3D:
			n += 1
	return n


## Allié vivant le plus proche du héros, dans `coop.ally_max_dist` m (null sinon).
func _nearest_ally() -> Node3D:
	var best: Node3D = null
	var best_d := float((_common.get("coop", {}) as Dictionary).get("ally_max_dist", 14.0))
	for h: Node in hero.get_tree().get_nodes_in_group("player"):
		if h == hero or not (h is Node3D) or bool(h.get("_dead")):
			continue
		var d := (h as Node3D).global_position.distance_to(hero.global_position)
		if d < best_d:
			best_d = d
			best = h as Node3D
	return best


func _on_sequence_started(phase: String) -> void:
	if cam != null and not cam.is_inside_tree() and hero.is_inside_tree():
		# Séquence lancée dans l'image où le héros apparaît (arrivée lancée par `MatchServer.start`) : la caméra du
		# plan, ajoutée en différé par `setup`, n'est pas encore dans l'arbre. Le plan démarre dès qu'elle y entre,
		# au temps courant de la séquence (régression du 2026-11-26).
		_pending_phase = phase
		if not cam.tree_entered.is_connected(_on_cam_entered):
			cam.tree_entered.connect(_on_cam_entered, CONNECT_ONE_SHOT)
		return
	if phase == "death":
		_grade_target = 1.0
		_ensure_grade()
		set_process(true)
	elif phase in ["respawn", "revive"]:
		_grade_target = 0.0
	var shot := ShotRules.resolve(_common, _shots, phase, mode(), _ally_count() > 0)
	if shot.is_empty() or not hero.is_inside_tree() or not cam.is_inside_tree() or not _may_take_view():
		if _phase != "" and phase != _phase:
			_begin_return(float(_common.get("input_return_s", 0.3)))
		return
	var was_active := _phase != "" and cam.current
	_from = cam.global_transform if was_active else game_camera.global_transform
	_from_fov = cam.fov if was_active else game_camera.fov
	_blend_in = float(shot.get("blend_in_s", 0.0))
	if was_active and _anchor.distance_to(hero.global_position) > float(_common.get("cut_dist", 6.0)):
		_blend_in = 0.0   # réapparition loin du corps : coupe franche, même cadrage au nouvel endroit
	_anchor = hero.global_position
	_shot = shot
	_phase = phase
	_t = 0.0
	_since = 0.0
	_s = 0.0
	_deadline = INF
	_col_dist = INF
	_ally_yaw = 0.0
	var frame := str(shot.get("frame", "hero"))
	_ref_yaw = _camera_yaw() if frame == "camera" else body.global_rotation.y
	_game = ShotRules.game_pose(GameData.get_domain("hero_controller").get("camera", {}), game_camera.fov)
	var first := ShotRules.sample(_shot, 0.0, _game)
	_follow = _body_offset() * float(first["follow"])
	cam.make_current()
	set_process(true)
	_update(0.0)
	shot_started.emit(phase)


## La caméra du plan vient d'entrer dans l'arbre : lance le plan de la séquence en attente si elle se joue encore.
func _on_cam_entered() -> void:
	var phase := _pending_phase
	_pending_phase = ""
	if phase != "" and entrance != null and str(entrance.call("current_phase")) == phase:
		_on_sequence_started(phase)


## Une caméra de jeu ou de scène autre que la nôtre et celle du héros est courante (écran de fin, cinématique de
## boss…) : le plan ne la vole pas.
func _may_take_view() -> bool:
	var vp := hero.get_viewport()
	if vp == null:
		return false
	var current := vp.get_camera_3d()
	return current == null or current == game_camera or current == cam


func _camera_yaw() -> float:
	return game_camera.global_rotation.y


func _body_offset() -> Vector3:
	return body.global_position - hero.global_position


## Relevé sans séquence de héros (données absentes) pendant la tenue de mort : simple retour à la caméra de jeu.
func _on_respawned() -> void:
	_grade_target = 0.0
	if _phase == "death":
		_begin_return(float(_common.get("input_return_s", 0.3)) * 2.0)


func _begin_return(seconds: float) -> void:
	if _phase == "":
		return
	_deadline = minf(_deadline, _t + maxf(seconds, 0.01))


## Temps (s) avant que la caméra de jeu doive avoir repris l'image ; INF = tenue.
func _remaining() -> float:
	if _phase == "arrival":
		var ticks := int(hero.call("entrance_lock_ticks"))
		if ticks <= 0:
			return 0.0
		return float(ticks) / float(Engine.physics_ticks_per_second)
	var end := _deadline
	if _phase != "death":
		end = minf(end, float(_shot.get("return_at", ShotRules.last_key_time(_shot))) + float(_shot.get("return_s", 0.6)))
	return end - _t


func _process(delta: float) -> void:
	_update_grade(delta)
	if _phase == "":
		if _grade <= 0.0 and _grade_target <= 0.0:
			set_process(false)
		return
	_update(delta)


func _update(delta: float) -> void:
	if entrance != null and str(entrance.call("current_phase")) == _phase:
		_t = float(entrance.call("time"))
	else:
		_t += delta
	_since += delta
	if _phase in ["respawn", "revive"] and _deadline == INF and _player_acts():
		_begin_return(float(_common.get("input_return_s", 0.3)))
	var remaining := _remaining()
	_s = ShotRules.advance_blend(_s, delta, remaining, float(_shot.get("return_s", 0.6)))
	if _phase == "arrival" and int(hero.call("entrance_lock_ticks")) > 0:
		# Jamais rendue avant le tick qui rend les commandes : le raccord peut finir une image plus tôt, la caméra du
		# plan reste alors posée sur la pose de jeu (à 0,1 % près) jusqu'à ce tick
		_s = minf(_s, ShotRules.HOLD_BEFORE_LOCK)
	var shot_xf := _shot_transform(delta)
	var v := ShotRules.sample(_shot, _t, _game)
	var shot_fov := float(v["fov"]) if not is_nan(float(v["fov"])) else game_camera.fov
	if _since < _blend_in:
		var u := ShotRules.blend_weight(_since / _blend_in)
		shot_xf = ShotRules.blend_transform(_from, shot_xf, u)
		shot_fov = lerpf(_from_fov, shot_fov, u)
	var w := ShotRules.blend_weight(_s)
	cam.global_transform = ShotRules.blend_transform(shot_xf, game_camera.global_transform, w)
	cam.fov = lerpf(shot_fov, game_camera.fov, w)
	cam.h_offset = game_camera.h_offset * w
	cam.v_offset = game_camera.v_offset * w
	cam.near = game_camera.near
	cam.far = game_camera.far
	cam.cull_mask = game_camera.cull_mask
	cam.environment = game_camera.environment
	cam.attributes = game_camera.attributes
	if _s >= 1.0:
		_release()


func _player_acts() -> bool:
	return Vector2(hero.velocity.x, hero.velocity.z).length() > 0.6 or bool(hero.get("is_attacking")) \
		or bool(hero.get("is_dashing"))


## Pose du plan seule (sans raccord) : orbite autour de la cible, suivi amorti du corps, cadrage de l'allié en coop,
## collisions, roulis et secousse.
func _shot_transform(delta: float) -> Transform3D:
	var v := ShotRules.sample(_shot, _t, _game)
	var k := float(_common.get("follow_k", 9.0))
	var want := _body_offset() * float(v["follow"])
	_follow = want if delta <= 0.0 else _follow.lerp(want, 1.0 - exp(-k * delta))
	var anchor := hero.global_position
	var dist := float(v["dist"])
	var ref := _ref_yaw
	var ally: Node3D = null
	var coop: Dictionary = _common.get("coop", {})
	if _phase == "death":
		ally = _nearest_ally()
		var turn := 0.0
		if ally != null:
			# Jamais l'allié entre l'objectif et le corps : le repère du plan tourne pour le laisser sur le côté ou
			# derrière ; les décalages de cible (corps cadré sous le décompte du HUD) tournent avec lui
			var a := _ref_yaw + deg_to_rad(float(v["yaw"]))
			turn = ShotRules.ally_clear_yaw(Vector3(sin(a), 0.0, cos(a)), ally.global_position - anchor,
				float(coop.get("ally_clear_deg", 0.0)), _ally_yaw)
		var ky := float(coop.get("ally_yaw_k", 3.0))
		_ally_yaw = turn if delta <= 0.0 else lerpf(_ally_yaw, turn, 1.0 - exp(-ky * delta))
		ref += deg_to_rad(_ally_yaw)
	var aim := ShotRules.aim_point(anchor, ref, v, _follow)
	if ally != null:
		# Vue lisible : corps et allié dans le cadre (le joueur voit qu'on peut venir le relever)
		var mid := (anchor + ally.global_position) * 0.5
		aim = aim.lerp(Vector3(mid.x, aim.y, mid.z), float(coop.get("ally_weight", 0.5)))
		dist = maxf(dist, anchor.distance_to(ally.global_position) * float(coop.get("fit", 0.9)))
	var pos := ShotRules.orbit_position(aim, ref, float(v["yaw"]), float(v["elev"]), dist)
	pos = _avoid_walls(aim, pos, anchor, delta)
	var b := ShotRules.look_basis(pos, aim, float(v["roll"]))
	var shake := ShotRules.shake_offset(_shot.get("shake", []), _t, _motion_scale())
	if shake != Vector2.ZERO:
		b = b * Basis.from_euler(Vector3(deg_to_rad(shake.y), deg_to_rad(shake.x), 0.0))
	return Transform3D(b, pos)


## Garde la caméra hors du décor : rayon de la cible vers la caméra sur les calques du bras à ressort (décor seul),
## distance réduite à la touche moins `wall_margin` ; elle rentre tout de suite et ressort doucement (pas de
## pompage). Jamais sous `min_height` m au-dessus des pieds du héros.
func _avoid_walls(aim: Vector3, pos: Vector3, anchor: Vector3, delta: float) -> Vector3:
	var dir := pos - aim
	var full := dir.length()
	if full < 0.001:
		return pos
	dir /= full
	var allowed := full
	var arm := game_camera.get_parent() as SpringArm3D
	if hero.is_inside_tree():
		var mask := arm.collision_mask if arm != null else 1
		var q := PhysicsRayQueryParameters3D.create(aim, pos + dir * float(_common.get("wall_margin", 0.35)), mask,
			[hero.get_rid()])
		var hit := hero.get_world_3d().direct_space_state.intersect_ray(q)
		if not hit.is_empty():
			allowed = maxf(aim.distance_to(hit["position"]) - float(_common.get("wall_margin", 0.35)), 0.3)
	if allowed < _col_dist or delta <= 0.0:
		_col_dist = allowed
	else:
		_col_dist = lerpf(_col_dist, allowed, 1.0 - exp(-float(_common.get("wall_out_k", 4.0)) * delta))
	var out := aim + dir * minf(full, _col_dist)
	out.y = maxf(out.y, anchor.y + float(_common.get("min_height", 0.3)))
	return out


## Rend l'image à la caméra de jeu (seulement si la nôtre l'avait).
func _release() -> void:
	var was := _phase
	_phase = ""
	_shot = {}
	if cam.current:
		game_camera.make_current()
	cam.current = false
	shot_released.emit(was)


## Coupe tout de suite (retour au hub, tests) : caméra de jeu courante, étalonnage effacé.
func cancel() -> void:
	if _phase != "":
		_release()
	_grade_target = 0.0
	_grade = 0.0
	if _grade_layer != null:
		_grade_layer.visible = false


func _ensure_grade() -> void:
	if _grade_layer != null or not is_inside_tree():
		return
	var g: Dictionary = _common.get("death_grade", {})
	if g.is_empty():
		return
	_grade_layer = CanvasLayer.new()
	_grade_layer.name = "DeathGrade"
	_grade_layer.layer = int(g.get("layer", -4))   # au-dessus de la 3D et de la vignette, sous le HUD
	var rect := ColorRect.new()
	rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_grade_mat = ShaderMaterial.new()
	_grade_mat.shader = GRADE_SHADER
	_grade_mat.set_shader_parameter("saturation", float(g.get("saturation", 0.25)))
	_grade_mat.set_shader_parameter("vignette", float(g.get("vignette", 0.5)))
	_grade_mat.set_shader_parameter("tint", Color(str(g.get("tint", "#1a1421"))))
	_grade_mat.set_shader_parameter("tint_mix", float(g.get("tint_mix", 0.25)))
	rect.material = _grade_mat
	_grade_layer.add_child(rect)
	_grade_layer.visible = false
	add_child(_grade_layer)


func _update_grade(delta: float) -> void:
	if _grade_mat == null:
		return
	var g: Dictionary = _common.get("death_grade", {})
	var rate := 1.0 / maxf(float(g.get("fade_in_s" if _grade_target > _grade else "fade_out_s", 0.8)), 0.01)
	_grade = move_toward(_grade, _grade_target, rate * delta)
	_grade_mat.set_shader_parameter("amount", _grade)
	_grade_layer.visible = _grade > 0.001
