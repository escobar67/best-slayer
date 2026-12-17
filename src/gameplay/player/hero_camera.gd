extends Node
## Caméra du héros : bras à ressort, vue à l'épaule, champ de vision (dash, plan d'ultime), secousse et coup de caméra
## (« kick »), aide de caméra en mêlée et visée au centre de l'écran. Présentation locale (ADR-0005), sauf la visée
## (`aimed`) qui pose sur la trame d'entrées la direction du viseur.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : le héros garde ses
## nœuds (`CameraPivot`, `SpringArm3D`, `Camera3D`), ses réglages exportés (`pitch_min_deg`, `shake_strength`,
## `fov_lerp_k`, `dash_fov_kick`…) et des relais fins (`add_shake`, `add_kick`, `set_camera_assist`, `_update_camera`,
## `camera_extra_distance`, `_shake`…) : les autres fichiers continuent de passer par le héros.
##
## Exemple (fait par `player.gd`) :
##   var rig := HeroCamera.new(hero)   # dès la création du héros (les relais marchent avant `_ready`)
##   hero.add_child(rig)               # dans `_ready`
##   rig.setup_shake(); rig.setup_view()
##   rig.update(delta)                 # à chaque pas du héros, aux mêmes endroits qu'avant

const GameData := preload("res://src/core/game_data.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const AimAssistRules := preload("res://src/gameplay/player/aim_assist_rules.gd")
const CastCamera := preload("res://src/gameplay/player/cast_camera.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const CameraKickModel := preload("res://src/core/feedback/camera_kick_model.gd")
const ScreenPunch := preload("res://src/vfx/screen_punch.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")

## Le héros (`player.gd`) : ses nœuds de caméra, ses réglages et son état (dash, visée) sont lus à chaque appel.
var _h: CharacterBody3D
## Champ de vision de base du joueur (Options > Vidéo), sans kick de dash ni plan d'ultime.
var base_fov := 75.0
## Champ de vision du gros plan d'une entrée de boss mise en scène (0 = aucun) et sa vitesse d'approche (/s)
var focus_fov := 0.0
var focus_zoom_k := 2.5
## Traumatisme de secousse en cours (0 à 1), lu par `Feedback._apply_roll` (via le relais `_shake` du héros).
var shake := 0.0
## Secousse (bruit lisse, F2) et coup de caméra directionnel des coups du héros, lus dans feedback.json (2026-12-03).
var shake_model: RefCounted = null
var kick: RefCounted = null
## Plan d'ultime (2026-11-25) : zoom pendant la préparation, éjection et coup de lentille à la frappe ; réglages par
## héros dans `heroes/<héros>.json > vfx > aaa > ult_camera` (absent = pas de plan). Caméra locale seulement.
var cast_cam := CastCamera.new()
var screen_punch: CanvasLayer
## Recul et tangage ajoutés à la caméra par les aides de lisibilité (mêlée, `hero_readability.gd`), présentation
## seulement : le tangage choisi par le joueur reste `spring_arm.rotation.x - pitch_offset`.
var extra_distance := 0.0
var pitch_offset := 0.0
## Distance du bras lue dans `hero_controller.json > camera > distance` (−1 : pas encore lue).
var distance := -1.0
## Vue à l'épaule (2026-11-23) : part du décalage voulu, de 1 (à l'épaule) à 0 (héros centré, mêlée).
var shoulder_scale := 1.0
var shoulder_offset := 0.0
var shoulder_margin := 0.3
## Rayon (m) de la sonde du bras de caméra et garde de la secousse devant le décor (`camera.probe_radius`).
var probe_radius := 0.25
var shoulder_k := 6.0
## Verrou de la caméra sur un boss pendant son apparition (`boss_focus.gd`, `feedback.json > boss_focus`), créé au
## premier pas du héros local.
var boss_focus: RefCounted = null
## Recul du combat de boss (`feedback.json > boss_fight_camera`, audit AAA point 14) : part de 0 à 1, lissée.
var boss_fight_share := 0.0
var _fight_cfg := {}


func _init(host: CharacterBody3D = null) -> void:
	name = "HeroCamera"
	_h = host


## Dans `_ready` du héros : modèles de secousse et force de la secousse selon l'option « Secousse de l'écran ».
func setup_shake() -> void:
	build_shake_models()
	_h.shake_strength = float(shake_model.max_offset) * float(_h._setting_gameplay("screen_shake", 1.0))


## Dans `_ready` du héros : bras à ressort qui ignore le héros, tangage de départ (scène ou données), réglages de la
## caméra, rechargés quand les options vidéo changent.
func setup_view() -> void:
	var spring_arm: SpringArm3D = _h.spring_arm
	spring_arm.add_excluded_object(_h.get_rid())
	var cam_cfg: Dictionary = GameData.get_domain("hero_controller").get("camera", {})
	var start: float = _h.start_pitch_deg
	var pitch := start if not is_nan(start) else float(cam_cfg.get("pitch_deg", -10.0))
	spring_arm.rotation.x = deg_to_rad(clampf(pitch, _h.pitch_min_deg, _h.pitch_max_deg))
	apply_settings()
	var settings := _h.get_node_or_null("/root/Settings")
	if settings != null:
		settings.video_changed.connect(apply_settings)


## Caméra : distance et hauteur depuis hero_controller.json > camera, champ de vision depuis Options > Vidéo.
func apply_settings() -> void:
	var spring_arm: SpringArm3D = _h.spring_arm
	var camera: Camera3D = _h.camera
	var cam_cfg: Dictionary = GameData.get_domain("hero_controller").get("camera", {})
	distance = float(cam_cfg.get("distance", spring_arm.spring_length))
	spring_arm.spring_length = arm_length()
	_h.pivot.position.y = float(cam_cfg.get("pivot_height", _h.pivot.position.y))
	shoulder_offset = float(cam_cfg.get("shoulder_offset", 0.0))
	shoulder_margin = float(cam_cfg.get("shoulder_wall_margin", 0.3))
	shoulder_k = float(cam_cfg.get("shoulder_k", 6.0))
	# Sonde du bras : une sphère, pas un rayon (lot 4) ; l'objectif garde `probe_radius` m devant murs et parapets
	probe_radius = float(cam_cfg.get("probe_radius", 0.25))
	if probe_radius > 0.0:
		var probe := SphereShape3D.new()
		probe.radius = probe_radius
		spring_arm.shape = probe
	else:
		spring_arm.shape = null
	var settings := _h.get_node_or_null("/root/Settings")
	base_fov = float(settings.video.get("fov", camera.fov)) if settings != null else camera.fov
	camera.fov = base_fov


# --- Visée --------------------------------------------------------------------

## Héros local : pose sur la trame la visée du viseur fixe (centre de l'écran). Le rayon de la caméra touche le décor
## ou un ennemi (sinon il s'arrête à `max_range_m`) ; le héros vise ce point depuis sa poitrine (`AimRules.aim_from`).
func aimed(frame: RefCounted) -> RefCounted:
	var camera: Camera3D = _h.camera
	if camera == null or not camera.is_inside_tree():
		return frame
	var cfg: Dictionary = _h._aim_cfg()
	var from := camera.global_position
	var dir := -camera.global_basis.z
	var reach := float(cfg.get("max_range_m", 80.0))
	var point := from + dir * reach
	var ray := PhysicsRayQueryParameters3D.create(from, point, 1 | HitQuery.LAYER_ENEMY, [_h.get_rid()])
	var hit := _h.get_world_3d().direct_space_state.intersect_ray(ray)
	if not hit.is_empty():
		point = hit["position"]
	var aim := AimRules.aim_from(_h.global_position + Vector3.UP * float(cfg.get("origin_height", 1.2)), point, dir,
		float(cfg.get("min_point_m", 2.0)))
	return frame.call("with_aim", aim.x, aim.y)


## Aide à la visée à la manette (viseur fixe, morceau 2 ; `AimAssistRules`, `aim > assist`) pour ce tick de stick droit
## appuyé à `stick` (0 à 1) : `{"slow": facteur de vitesse de la caméra, "pull": Vector2(lacet, tangage) de collage}`.
## Rien (`{}`) sans caméra, option coupée ou aucun ennemi visible près du centre de l'écran.
func gamepad_aim_assist(stick: float, delta: float) -> Dictionary:
	var camera: Camera3D = _h.camera
	if camera == null or not camera.is_inside_tree() or not bool(_h._setting_gameplay("aim_assist", true)):
		return {}
	var cfg: Dictionary = (_h._aim_cfg() as Dictionary).get("assist", {})
	if cfg.is_empty():
		return {}
	var cam_pos := camera.global_position
	var cam_dir := -camera.global_basis.z
	var reach := float(cfg.get("max_range_m", 30.0))
	var points: Array = []
	for enemy: Node in _h.get_tree().get_nodes_in_group("enemy"):
		var e := enemy as Node3D
		if e == null or not e.is_inside_tree() or e.get("is_dead") == true \
				or e.global_position.distance_to(_h.global_position) > reach:
			continue
		points.append(e.global_position + Vector3.UP * float(cfg.get("target_height", 1.0)))
	var cone := float(cfg.get("cone_deg", 6.0))
	var i := AimAssistRules.pick(cam_pos, cam_dir, points, cone, reach + (_h.spring_arm as SpringArm3D).spring_length + 2.0)
	if i < 0:
		return {}
	var target: Vector3 = points[i]
	# Pas d'aide à travers un mur : la cible doit être vue depuis la caméra
	var ray := PhysicsRayQueryParameters3D.create(cam_pos, target, 1, [_h.get_rid()])
	if not _h.get_world_3d().direct_space_state.intersect_ray(ray).is_empty():
		return {}
	var angle := rad_to_deg(cam_dir.angle_to(target - cam_pos))
	return {"slow": AimAssistRules.slowdown(angle, cone, float(cfg.get("slow_factor", 0.55))),
		"pull": AimAssistRules.pull(AimAssistRules.error_to(cam_pos, cam_dir, target), stick,
			float(cfg.get("pull_deg_s", 14.0)), delta)}


# --- Gestes du joueur et aides --------------------------------------------------

## Tourne la caméra de `yaw` et `pitch` radians (positif = gauche, haut) sans l'inversion de l'axe vertical des options :
## sert aux corrections automatiques (aide à la visée), pas aux gestes du joueur.
func nudge(yaw: float, pitch: float) -> void:
	turn(yaw, -pitch if bool(_h._setting_gameplay("invert_y", false)) else pitch)


## Geste du joueur (souris, stick droit) : lacet du pivot et tangage borné à [`pitch_min_deg`, `pitch_max_deg`], axe
## vertical inversé si l'option le demande.
func turn(yaw_delta: float, pitch_delta: float) -> void:
	if focus_locked():
		return   # apparition d'un boss : la caméra le regarde, le joueur reprend la main dès qu'il est apparu
	if bool(_h._setting_gameplay("invert_y", false)):
		pitch_delta = -pitch_delta
	_h.pivot.rotation.y += yaw_delta
	var spring_arm: SpringArm3D = _h.spring_arm
	var user_pitch := clampf(spring_arm.rotation.x - pitch_offset + pitch_delta,
		deg_to_rad(_h.pitch_min_deg), deg_to_rad(_h.pitch_max_deg))
	set_assist(extra_distance, pitch_offset, user_pitch)


## Aide de caméra en mêlée (`hero_readability.gd`) : `extra` m ajoutés au bras, `pitch_add` rad ajoutés au tangage
## du joueur, sans jamais sortir de [pitch_min_deg, pitch_max_deg] ; 0, 0 rend la caméra du joueur.
## `user_pitch` (interne) : tangage du joueur, par défaut celui du moment.
func set_assist(extra: float, pitch_add: float, user_pitch := NAN) -> void:
	var spring_arm: SpringArm3D = _h.spring_arm
	if is_nan(user_pitch):
		user_pitch = spring_arm.rotation.x - pitch_offset
	var total := clampf(user_pitch + pitch_add, deg_to_rad(_h.pitch_min_deg), deg_to_rad(_h.pitch_max_deg))
	pitch_offset = total - user_pitch
	spring_arm.rotation.x = total
	extra_distance = maxf(extra, 0.0)
	if distance >= 0.0:
		spring_arm.spring_length = arm_length()


# --- Mise à jour par pas ----------------------------------------------------------

## Part de mouvement d'écran voulue par le joueur (Options > secousse de l'écran, 0..1).
func motion_scale() -> float:
	return clampf(float(_h._setting_gameplay("screen_shake", 1.0)), 0.0, 1.0)


## FOV visé hors caméra d'ultime : base du joueur, plus le kick du dash réduit par l'option « Secousse de l'écran »
## (audit 2026-12-04, point 34 : à 0, le dash n'élargit plus le champ de vision).
func dash_fov_target(dashing: bool) -> float:
	return base_fov + (float(_h.dash_fov_kick) * motion_scale() if dashing else 0.0)


## Un pas de caméra : épaule, champ de vision (dash, plan d'ultime), secousse et kick.
func update(delta: float) -> void:
	var camera: Camera3D = _h.camera
	var spring_arm: SpringArm3D = _h.spring_arm
	update_shoulder(delta)
	update_boss_focus(delta)
	update_boss_fight(delta)
	var target_fov := dash_fov_target(bool(_h.is_dashing)) + float(_fight_cfg.get("fov_add_deg", 0.0)) * boss_fight_share
	var fov_rate: float = _h.fov_lerp_k
	if focus_fov > 0.0:
		target_fov = minf(target_fov, focus_fov)   # gros plan d'une entrée de boss (porte de forge)
		fov_rate = focus_zoom_k
	if cast_cam.active():
		var o := cast_cam.tick(delta) * motion_scale()
		target_fov += o.x
		fov_rate = 40.0   # l'éjection doit être franche
		spring_arm.spring_length = arm_length() + o.y
		if screen_punch != null and screen_punch.visible and camera.is_inside_tree():
			var vp := _h.get_viewport().get_visible_rect().size
			screen_punch.call("set_center", camera.unproject_position(_h.global_position + Vector3.UP * 1.2) / vp)
		if not cast_cam.active():
			spring_arm.spring_length = arm_length()
	camera.fov = lerpf(camera.fov, target_fov, 1.0 - exp(-fov_rate * delta))
	# Secousse F2 (2026-12-03) : décroissance et bruit lisse du ShakeModel (même horloge que le roulis de
	# Feedback._apply_roll), plus le kick directionnel ; horloge réelle : la caméra bouge pendant l'arrêt sur image.
	if shake_model == null:
		build_shake_models()
	shake = maxf(shake - delta * float(shake_model.decay), 0.0)
	shake_model.trauma = shake
	var now_s := Time.get_ticks_msec() / 1000.0
	var o: Vector3 = shake_model.offset(now_s, float(_h.shake_strength) / maxf(float(shake_model.max_offset), 0.001))
	var k: Vector2 = kick.offset(now_s, motion_scale())
	# Après le bras à ressort : il replace la caméra à chaque pas physique APRÈS ce pas du héros (enfant traité ensuite) ;
	# appelé tout de suite, le garde-fou était effacé avant l'image (objectif derrière le muret, 2026-12-17)
	_settle_lens.call_deferred(Vector2(o.x + k.x, o.y + k.y))


## Garde-fou du mur puis décalage d'écran borné, une fois le bras à ressort posé (appel différé de `update`).
func _settle_lens(raw: Vector2) -> void:
	var camera: Camera3D = _h.camera
	if not is_instance_valid(camera):
		return
	guard_walls()
	var off := clear_offset(raw)
	camera.h_offset = off.x
	camera.v_offset = off.y


## Décalage d'écran (secousse + kick) raccourci pour garder `clearance` m devant un obstacle à `free` m dans sa
## direction (INF = rien) : la secousse ne pousse jamais l'objectif dans un mur. Pure.
## Exemple : `limit_offset(Vector2(0.35, 0.0), 0.3, 0.25)` → (0,05 ; 0).
static func limit_offset(off: Vector2, free: float, clearance: float) -> Vector2:
	var length := off.length()
	if length <= 0.0001 or free >= length + clearance:
		return off
	return off * (maxf(free - clearance, 0.0) / length)


## Décalage d'écran permis autour de la caméra : une petite sphère poussée dans le décor (masque du bras à ressort)
## le raccourcit devant un mur, un parapet, un mât ou le sol.
func clear_offset(off: Vector2) -> Vector2:
	var camera: Camera3D = _h.camera
	if off.length() <= 0.0001 or probe_radius <= 0.0 or not camera.is_inside_tree() or not _h.is_inside_tree():
		return off
	var lens := SphereShape3D.new()
	lens.radius = probe_radius * 0.6
	var q := PhysicsShapeQueryParameters3D.new()
	q.shape = lens
	q.transform = Transform3D(Basis.IDENTITY, camera.global_position)
	q.motion = camera.global_basis.x * off.x + camera.global_basis.y * off.y
	q.collision_mask = (_h.spring_arm as SpringArm3D).collision_mask
	q.exclude = [_h.get_rid()]
	var safe: PackedFloat32Array = _h.get_world_3d().direct_space_state.cast_motion(q)
	return off * (safe[0] if safe.size() > 0 else 1.0)


## Dernier garde-fou : si un obstacle sépare le pivot (dans le héros, toujours en zone libre) de l'objectif (angle de
## deux murs, sonde partie d'un mur), l'objectif est ramené devant l'obstacle. Sans effet le reste du temps.
func guard_walls() -> void:
	var camera: Camera3D = _h.camera
	if probe_radius <= 0.0 or not camera.is_inside_tree() or not _h.is_inside_tree():
		return
	var from: Vector3 = (_h.pivot as Node3D).global_position
	var to := camera.global_position
	var span := from.distance_to(to)
	if span <= 0.01:
		return
	var dir := (to - from) / span
	var q := PhysicsRayQueryParameters3D.create(from, to + dir * probe_radius,
		(_h.spring_arm as SpringArm3D).collision_mask, [_h.get_rid()])
	var hit := _h.get_world_3d().direct_space_state.intersect_ray(q)
	if not hit.is_empty():
		camera.global_position = from + dir * maxf(from.distance_to(hit["position"]) - probe_radius, 0.0)


## Décalage d'épaule voulu (m) : `offset × part` (part bornée à [0, 1]), réduit pour garder `margin` m devant un
## obstacle à `free_distance` m à droite du héros (INF = rien). Jamais négatif. Pure.
## Exemple : `shoulder_target(0.75, 1.0, 0.6, 0.3)` → 0,3.
static func shoulder_target(offset: float, part: float, free_distance: float, margin: float) -> float:
	var want := offset * clampf(part, 0.0, 1.0)
	if want <= 0.0:
		return 0.0
	return clampf(minf(want, free_distance - margin), 0.0, want)


## Vue à l'épaule : glisse le bras de caméra à droite du pivot (le héros passe à gauche de l'écran). Un rayon depuis le
## pivot vers la droite réduit le décalage devant un mur, pour que la caméra ne le traverse pas. Affichage seulement.
func update_shoulder(delta: float) -> void:
	var spring_arm: SpringArm3D = _h.spring_arm
	var free := INF
	var want := shoulder_offset * clampf(shoulder_scale, 0.0, 1.0)
	if want > 0.0 and _h.is_inside_tree():
		var pivot: Node3D = _h.pivot
		var from := pivot.global_position
		var reach := want + shoulder_margin
		if probe_radius > 0.0:
			# sphère de la sonde, pas un rayon : en biais contre un mur, un rayon laissait l'origine du bras à moins de
			# `probe_radius` du mur ; la sonde du bras, partie dans le mur, l'ignorait et l'objectif passait derrière
			var ball := SphereShape3D.new()
			ball.radius = probe_radius
			var sq := PhysicsShapeQueryParameters3D.new()
			sq.shape = ball
			sq.transform = Transform3D(Basis.IDENTITY, from)
			sq.motion = pivot.global_basis.x * reach
			sq.collision_mask = spring_arm.collision_mask
			sq.exclude = [_h.get_rid()]
			var safe: PackedFloat32Array = _h.get_world_3d().direct_space_state.cast_motion(sq)
			if safe.size() > 0 and safe[0] < 1.0:
				free = reach * safe[0]
		else:
			var q := PhysicsRayQueryParameters3D.create(from, from + pivot.global_basis.x * reach,
				spring_arm.collision_mask, [_h.get_rid()])
			var hit := _h.get_world_3d().direct_space_state.intersect_ray(q)
			if not hit.is_empty():
				free = from.distance_to(hit["position"])
	var target := shoulder_target(shoulder_offset, shoulder_scale, free, shoulder_margin)
	# Devant un mur on rentre tout de suite ; sinon glissement doux
	var x := target if target < spring_arm.position.x else \
		lerpf(spring_arm.position.x, target, 1.0 - exp(-shoulder_k * delta))
	spring_arm.position.x = x


# --- Combat de boss --------------------------------------------------------------------

## Longueur du bras : distance des données + aide de mêlée + recul du combat de boss.
func arm_length() -> float:
	return distance + extra_distance + float(_fight_cfg.get("extra_distance", 0.0)) * boss_fight_share


## Héros local : recule la caméra et ouvre le champ tant qu'un boss se bat près de lui, pour le garder dans le cadre
## (boss ×1,5, 2026-12-11). Revient en douceur quand le boss meurt.
func update_boss_fight(delta: float) -> void:
	if not bool(_h.is_local) or bool(_h.puppet) or not _h.is_inside_tree():
		return
	if _fight_cfg.is_empty():
		_fight_cfg = GameData.get_domain("feedback").get("boss_fight_camera", {"enabled": false})
	var want := 0.0
	if bool(_fight_cfg.get("enabled", false)):
		for b: Node in _h.get_tree().get_nodes_in_group("boss"):
			if BossFocus.fighting(b, _h.global_position, float(_fight_cfg.get("range_m", 45.0))):
				want = 1.0
				break
	var before := boss_fight_share
	boss_fight_share = BossFocus.ease_share(boss_fight_share, want, float(_fight_cfg.get("k", 1.2)), delta)
	if absf(boss_fight_share - want) < 0.001:
		boss_fight_share = want
	if boss_fight_share != before and distance >= 0.0 and not cast_cam.active():
		(_h.spring_arm as SpringArm3D).spring_length = arm_length()


# --- Apparition d'un boss ------------------------------------------------------------

## Vrai pendant l'apparition d'un boss : la caméra est tenue sur lui et les gestes du joueur sont ignorés.
func focus_locked() -> bool:
	return boss_focus != null and boss_focus.call("locked")


## Héros local seulement : suit les boss qui apparaissent (groupe « boss », tous modes) et tourne la caméra vers celui
## qui joue son entrée (lacet du pivot, tangage du bras, bornés à [pitch_min_deg, pitch_max_deg]).
func update_boss_focus(delta: float) -> void:
	if not bool(_h.is_local) or bool(_h.puppet) or not _h.is_inside_tree():
		return
	if boss_focus == null:
		boss_focus = BossFocus.new(GameData.get_domain("feedback").get("boss_focus", {}))
	var target: Node3D = boss_focus.call("tick", _h.get_tree().get_nodes_in_group("boss"), delta)
	focus_fov = 0.0
	if target == null:
		return
	var c: Dictionary = boss_focus.get("cfg")
	var size := BossFocus.staged_size(target)
	if size > 0.0:
		var cam: Camera3D = _h.camera
		focus_fov = BossFocus.zoom_fov(size, cam.global_position.distance_to(BossFocus.aim_point(target, c)),
				float(c.get("frame_share", 0.42)), float(c.get("min_fov_deg", 34.0)), base_fov)
		focus_zoom_k = float(c.get("zoom_k", 2.5))
	var pivot: Node3D = _h.pivot
	var ang: Vector2 = BossFocus.look_angles(pivot.global_position, BossFocus.aim_point(target, c))
	if is_nan(ang.x):
		return
	var k := float(c.get("turn_k", 6.0))
	# Le pivot ne tourne qu'en lacet sous le héros : lacet voulu = lacet monde − lacet du héros
	var yaw := ang.x - _h.global_rotation.y
	pivot.rotation.y = BossFocus.approach(pivot.rotation.y, yaw, k, delta)
	var spring_arm: SpringArm3D = _h.spring_arm
	var want := clampf(ang.y + deg_to_rad(float(c.get("pitch_bias_deg", -6.0))), deg_to_rad(_h.pitch_min_deg),
		deg_to_rad(_h.pitch_max_deg))
	var user_pitch := BossFocus.approach(spring_arm.rotation.x - pitch_offset, want - pitch_offset, k, delta)
	set_assist(extra_distance, pitch_offset, user_pitch)


# --- Secousse et kick -------------------------------------------------------------

## Ajoute `amount` de traumatisme à la secousse (plafonné à 1). Le héros local fait aussi vibrer sa manette de la
## même force (`Feedback.rumble`, Options > Vibrations) : jamais pour un coéquipier ni un bot.
func add_shake(amount: float) -> void:
	shake = minf(shake + amount, 1.0)
	if _h != null and bool(_h.get("is_local")):
		Feedback.rumble(amount)


## Secousse PLANCHER : le trauma monte à `amount` s'il était plus bas, sans s'additionner (impacts de boss, audit des
## ondes de choc 2026-12-13 P1-14 : trois pilons d'affilée ne saturent plus l'écran au maximum).
func raise_shake(amount: float) -> void:
	if amount <= shake:
		return
	var added := amount - shake
	shake = minf(amount, 1.0)
	if _h != null and bool(_h.get("is_local")):
		Feedback.rumble(added)


## Coup de caméra directionnel (« kick ») d'un coup du héros : `kind` = "light", "crit" ou "finisher"
## (`feedback.json > shake > kick > <kind>_m`), `world_dir` = sens du coup. Réduit ou coupé par Options > Secousse de
## l'écran (appliqué dans `update`). Présentation locale seulement (ADR-0005).
func add_kick(kind: String, world_dir: Vector3) -> void:
	var camera: Camera3D = _h.camera
	if not bool(_h.is_local) or camera == null:
		return
	if kick == null:
		build_shake_models()
	var amount := float(kick_cfg().get(kind + "_m", 0.0))
	kick.kick(Time.get_ticks_msec() / 1000.0, amount, CameraKickModel.screen_dir(world_dir, camera.global_basis))


## Coup de caméra directionnel d'amplitude libre (`amount_m` m), pour un choc du monde (coups du Contremaître dans la
## porte de forge, boss_door_arrival.gd) : même modèle et même réglage d'options que `add_kick`.
##   add_kick_m(0.16, hero.global_position - porte)
func add_kick_m(amount_m: float, world_dir: Vector3) -> void:
	var camera: Camera3D = _h.camera
	if not bool(_h.is_local) or camera == null or amount_m <= 0.0:
		return
	if kick == null:
		build_shake_models()
	kick.kick(Time.get_ticks_msec() / 1000.0, amount_m, CameraKickModel.screen_dir(world_dir, camera.global_basis))


## Réglages du kick : `feedback.json > shake > kick` ({} si absent : pas de kick).
func kick_cfg() -> Dictionary:
	var sh: Variant = Feedback.cfg.get("shake", {})
	var kc: Variant = (sh as Dictionary).get("kick", {}) if sh is Dictionary else {}
	return kc if kc is Dictionary else {}


## Modèles de secousse et de kick, lus dans `feedback.json` (shake_max_offset, shake_max_roll_deg, shake_decay_per_s,
## shake > kick > in_s / out_s).
func build_shake_models() -> void:
	var fb: Dictionary = Feedback.cfg
	shake_model = ShakeModel.new(float(fb.get("shake_max_offset", 0.35)), float(fb.get("shake_max_roll_deg", 2.0)),
			float(fb.get("shake_decay_per_s", 2.5)))
	var kc := kick_cfg()
	kick = CameraKickModel.new(float(kc.get("in_s", 0.03)), float(kc.get("out_s", 0.12)))


# --- Plan d'ultime ----------------------------------------------------------------

## Réglages du plan d'ultime du héros (vide = aucun) : `heroes/<héros>.json > vfx > aaa > ult_camera`, seulement en
## rendu AAA du héros, sur la caméra de CE poste (jamais pour un héros distant ou un bot) et si la secousse n'est pas
## coupée dans les options.
func cast_cfg() -> Dictionary:
	if not (_h.camera as Camera3D).current or motion_scale() <= 0.0:
		return {}
	var v: Dictionary = (_h.hero as Dictionary).get("vfx", {})
	if str(v.get("style", "aaa")) != "aaa":
		return {}
	return (v.get("aaa", {}) as Dictionary).get("ult_camera", {})


## Préparation de l'ultime (`windup` s) : la caméra se resserre et l'écran se charge. Rien pour une marionnette.
func start_cast(windup: float) -> void:
	var c := cast_cfg()
	if c.is_empty() or bool(_h.puppet):
		return   # marionnette : l'ultime d'un autre joueur ne prend ni la caméra ni l'écran de ce poste
	cast_cam.begin(windup, c)
	if screen_punch == null:
		screen_punch = ScreenPunch.attach(_h)
	screen_punch.call("charge", windup, c, motion_scale())


## Frappe de l'ultime : éjection de la caméra et coup de lentille.
func release_cast() -> void:
	if not cast_cam.active():
		return
	var c := cast_cfg()
	cast_cam.release(c)
	if screen_punch != null:
		screen_punch.call("release", c, motion_scale())


## Coupe le plan d'ultime (mort, ultime refusé par l'hôte). `reset_arm` : remet aussi le bras à sa longueur.
func cancel_cast(reset_arm := false) -> void:
	cast_cam.cancel()
	if reset_arm:
		(_h.spring_arm as SpringArm3D).spring_length = arm_length()
	if screen_punch != null:
		screen_punch.call("stop")
