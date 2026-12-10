extends Node
## Prédiction du héros local d'un invité réseau (plan multijoueur E19, ADR-0015 point 6) : pas prédits au rythme de la
## dilatation d'horloge, enregistrement de chaque pas pour le rejeu, accusés de l'hôte (réconciliation de la position,
## recalage du combo, des recharges, des blocages et de l'ultime), correction douce du corps et de la caméra, et
## contact prédit avec les répliques d'ennemis. Les dégâts restent décidés par l'hôte.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : même ordre des appels
## dans le pas, mêmes valeurs. Le héros garde ses drapeaux (`predicted`, `prediction`, `net_motion_stats`) et des relais
## fins (`enable_prediction`, `queue_net_ack`, `predicted_contact`, `_slide_and_record`, `_record_step`,
## `_combo_as_host`, `_tick_budget`) pour NetSession, le kit et les tests.
##
## Exemple (fait par `player.gd` et NetSession) :
##   var pred := HeroPrediction.new(hero)   # dès la création du héros
##   hero.add_child(pred)                    # dans `_ready`
##   pred.enable(net_cfg)                    # invité : le héros local passe en prédiction
##   pred.physics_step(delta)                # à la place du pas simple, dans `_physics_process`

const Prediction := preload("res://src/net/prediction.gd")

## Le héros (`player.gd`) : son état est lu et recalé ici.
var _h: CharacterBody3D
## Accusés de l'hôte reçus, appliqués au début du prochain tick.
var acks: Array = []
## Pas en réserve (dilatation d'horloge) : 0, 1 ou 2 pas par tick d'affichage.
var tick_budget := 0.0
## Part de l'écart visuel gardée à chaque tick (net.json > prediction_smooth_keep).
var smooth_keep := 0.8
## Écart visuel restant (correction douce) et part déjà appliquée au corps et à la caméra.
var offset := Vector3.ZERO
var offset_applied := Vector3.ZERO
## Pas en cours du héros prédit : position au début du pas, vitesse donnée au glissement, sol avant, déplacement hors
## glissement avant lui, position juste après lui.
var rec_from := Vector3.ZERO
var rec_vel_in := Vector3.ZERO
var rec_floor := false
var rec_pre := Vector3.ZERO
var rec_after := Vector3.ZERO
## Décalage du coup du combo reçu de l'hôte, en attente de la fin du coup en cours (0 : aucun).
var combo_resync := 0
## Marge ajoutée au rayon d'un geste pour prédire son contact avec une réplique d'ennemi (net.json >
## prediction_contact_margin_m, environ le rayon d'un ennemi).
var contact_margin := 0.45
## Avance (s) de la position d'une réplique d'ennemi pour prédire un contact : son retard d'affichage plus l'avance de
## l'invité (net.json > prediction_contact_lookahead_s).
var contact_lookahead := 0.18


func _init(host: CharacterBody3D = null) -> void:
	name = "HeroPrediction"
	_h = host


## Invité réseau (plan multijoueur E19) : le héros LOCAL passe en prédiction (voir `player.gd > predicted`). `cfg` :
## net.json (réglages prediction_*). Crée le corps fantôme du rejeu : mêmes formes de collision, calque 0 (rien ne le
## heurte), même masque que le héros. Sans effet hors réplique ou déjà fait.
func enable(cfg: Dictionary) -> void:
	if not _h.replica or _h.predicted:
		return
	var prediction: RefCounted = Prediction.new()
	_h.prediction = prediction
	prediction.call("configure", cfg)
	var ghost := CharacterBody3D.new()
	ghost.name = "PredictionGhost"
	ghost.top_level = true
	ghost.collision_layer = 0
	ghost.collision_mask = _h.collision_mask
	for prop in ["floor_snap_length", "floor_max_angle", "safe_margin", "max_slides", "floor_stop_on_slope",
			"floor_block_on_wall", "floor_constant_speed", "slide_on_ceiling", "wall_min_slide_angle", "up_direction"]:
		ghost.set(prop, _h.get(prop))
	for child in _h.get_children():
		if child is CollisionShape3D:
			ghost.add_child((child as CollisionShape3D).duplicate())
	_h.add_child(ghost)
	ghost.global_position = _h.global_position
	ghost.add_collision_exception_with(_h)
	prediction.set("ghost", ghost)
	smooth_keep = float(cfg.get("prediction_smooth_keep", smooth_keep))
	_h._ult_grace_ticks = int(cfg.get("prediction_ult_grace_ticks", _h._ult_grace_ticks))
	contact_margin = float(cfg.get("prediction_contact_margin_m", contact_margin))
	contact_lookahead = float(cfg.get("prediction_contact_lookahead_s", contact_lookahead))
	tick_budget = 0.5
	_h.predicted = true


## Héros prédit : accusé de l'hôte (`Prediction.decode_ack`), appliqué au début du prochain tick.
func queue_ack(ack: Dictionary) -> void:
	if _h.predicted:
		acks.append(ack)


## Tick d'affichage du héros prédit (E19) : accusés de l'hôte d'abord, puis 0, 1 ou 2 pas selon la dilatation d'horloge
## (±5 % au plus : un pas de plus ou de moins tous les 20 ticks au pire, jamais Engine.time_scale), puis correction douce.
func physics_step(delta: float) -> void:
	apply_acks()
	tick_budget += float(_h.prediction.get("dilation"))
	var steps := clampi(floori(tick_budget), 0, 2)
	tick_budget -= float(steps)
	for i in steps:
		_h._step(delta)
	if steps == 0:
		_h._update_camera(delta)
	offset = Prediction.decay_offset(offset, smooth_keep)
	apply_offset()


## Glissement du pas ; héros prédit : note avant et après ce qui servira au rejeu (`record_step`).
func slide_and_record() -> void:
	if not _h.predicted:
		_h.move_and_slide()
		return
	rec_vel_in = _h.velocity
	rec_floor = _h.is_on_floor()
	rec_pre = _h.global_position - rec_from   # pas du kit avant le glissement (Aller-retour de Demain-9 : move_and_collide)
	_h.move_and_slide()
	rec_after = _h.global_position


## Héros prédit, fin du pas : note le tick dans l'historique du rejeu (E19), avec ce qui l'a déplacé hors du glissement.
func record_step() -> void:
	if _h.predicted:
		apply_combo_resync()
		_h.prediction.call("record", _h._sim_tick, rec_vel_in, rec_floor, _h.global_position, combo_as_host(),
			_h._dash_cd_ticks, _h._skill_cd_ticks, rec_pre, _h.global_position - rec_after, _h.net_lock_ticks(),
			_h.velocity, _h._ult_windup_ticks)


## Accusés de l'hôte en attente : réconciliation de la position (rejeu), coup reçu chez l'hôte, élan vertical repris.
func apply_acks() -> void:
	var prediction: RefCounted = _h.prediction
	for ack: Dictionary in acks:
		prediction.call("on_depth", float(ack.get("depth", 0.0)), int(ack.get("starved", 0)))
		prediction.set("gravity", _h.gravity * _h.gravity_multiplier * _h.stat("gravity_mult"))
		prediction.set("lock_decel_floor", _h.acceleration)
		prediction.set("lock_decel_air", _h.acceleration * _h.air_control)
		var r: Dictionary = prediction.call("reconcile", ack, _h.global_position)
		resync_discrete(ack)
		if r.is_empty():
			continue
		_h.global_position = r["pos"]
		var stagger := int(r["stagger"])
		if stagger > 0:
			if _h._stagger_ticks <= 0:
				# Coup reçu chez l'hôte, pas encore vu ici : même arrêt que chez l'hôte (attaque et combo coupés)
				_h._cancel_attack()
				_h._moves.cancel()
			_h._stagger_ticks = stagger
			_h.velocity = r["vel"]
		elif bool(r.get("carried", false)):
			# Élan vertical de l'hôte (rebond du piqué, chute) rejoué : le héros le reprend, sinon il retombait de sa vitesse
			# prédite et chaque accusé suivant le recorrigeait (yo-yo de Demain-9 en coop, 2026-12-03). Rebond chez l'hôte
			# seulement : le piqué prédit ici s'arrête (il imposait sa vitesse vers le bas à chaque tick).
			_h.velocity = r["vel"]
			if _h._moves.diving and _h.velocity.y > 0.0:
				_h._moves.diving = false
		# Correction douce : le corps et la caméra restent où ils étaient et rejoignent le héros en quelques ticks
		offset = Vector3.ZERO if bool(r["snap"]) else offset - (r["move"] as Vector3)
	acks.clear()


## Héros prédit : recale le coup du combo et les recharges du dash et de la compétence sur l'hôte quand ils différaient
## au tick confirmé (geste refusé ou décalé chez lui). Sans ce recalage, un seul coup décalé changeait le coup final de
## toute la série suivante, et donc le pas en avant de chaque coup (mesuré au harnais, 2026-11-22).
func resync_discrete(ack: Dictionary) -> void:
	var prediction: RefCounted = _h.prediction
	var t := int(ack.get("tick", -1))
	var then: Array = prediction.call("discrete_at", t)
	if then.is_empty():
		return
	var n: int = _h.combo_damage.size()
	var combo_delta := 0
	if n > 0 and int(ack.get("combo", -1)) != int(then[0]):
		# −1 (aucun coup) se lit comme le dernier coup du combo : dans les deux cas, le suivant est le premier
		combo_delta = posmod(posmod(int(ack.get("combo", -1)), n) - posmod(int(then[0]), n), n)
		if combo_delta != 0:
			# Jamais au milieu d'un coup : ses phases ont été choisies à son départ (coup final plus long) ; le décalage
			# attend la fin du coup (`apply_combo_resync`)
			combo_resync = posmod(combo_resync + combo_delta, n)
			apply_combo_resync()
	var dash_delta := int(ack.get("dash_cd", int(then[1]))) - int(then[1])
	_h._dash_cd_ticks = maxi(int(_h._dash_cd_ticks) + dash_delta, 0)
	var skill_delta := int(ack.get("skill_cd", int(then[2]))) - int(then[2])
	_h._skill_cd_ticks = maxi(int(_h._skill_cd_ticks) + skill_delta, 0)
	# Blocage (récupération d'une percée, d'un piqué raté, d'une ruée) : sa durée dépend du contact, décidé chez l'hôte
	var lock_delta := int(ack.get("lock", int(then[3]))) - int(then[3])
	if lock_delta != 0:
		if int(ack.get("lock", 0)) > 0:
			_h._dash_strike_connected = int(ack.get("flags", 0)) & Prediction.ACK_CONNECTED != 0
		if int(_h._plunge_recover) > int(_h._strike_recover):
			_h._plunge_recover = maxi(int(_h._plunge_recover) + lock_delta, 0)
		elif int(_h._strike_recover) > 0:
			# jamais 0 d'un coup : la fin de la percée (combo qui suit, fin de l'attaque) doit passer par son dernier tick
			_h._strike_recover = maxi(int(_h._strike_recover) + lock_delta, 1)
		else:
			_h._strike_recover = maxi(lock_delta, 0)
	if combo_delta != 0 or dash_delta != 0 or skill_delta != 0 or lock_delta != 0:
		prediction.call("shift_discrete", t, combo_delta, n, dash_delta, skill_delta, lock_delta)
	# Ultime : lancé chez l'hôte et pas ici (jauge pas encore pleine ici), ou l'inverse (refusé chez l'hôte)
	var host_ult := int(ack.get("ultw", -1))
	if host_ult >= 0 and int(then[4]) == -1 and int(_h._ult_windup_ticks) < 0 and not _h._dead:
		_h._begin_ultimate(maxi(host_ult - (int(_h._sim_tick) - t), 0), false)
		prediction.call("mark_ult", t)
	elif host_ult < 0 and int(then[4]) >= 0 and int(_h._ult_windup_ticks) >= 0:
		_h._ult_windup_ticks = -1   # refusé chez l'hôte : la préparation s'arrête ici aussi
		_h._cam_rig.cancel_cast(true)
		prediction.call("mark_ult", t)


## Héros prédit (E19) : vrai si une réplique d'ennemi vivante touche le segment `from` → `to` élargi de `radius` + la
## marge de contact. Chez l'invité, les répliques n'ont pas de collision (les balayages de coups n'y trouvent rien) : les
## gestes dont le MOUVEMENT dépend du contact (piqué qui rebondit, percée qui touche) le prédisent ainsi. L'hôte décide du
## coup réel ; son accusé corrige la position si la réplique, montrée un peu en retard, n'était plus là.
func predicted_contact(from: Vector3, to: Vector3, radius: float) -> bool:
	var reach := radius + contact_margin
	for n in _h.get_tree().get_nodes_in_group("enemy"):
		var e := n as Node3D
		var dead: Variant = e.get("is_dead") if e != null and is_instance_valid(e) else true
		if e == null or (dead != null and bool(dead)):
			continue
		# La réplique est montrée en retard (interpolation) et l'invité vit en avance : position prolongée par sa vitesse
		var c := e.global_position + Vector3.UP * 0.9
		if e is CharacterBody3D:
			c += (e as CharacterBody3D).velocity * Vector3(1.0, 0.0, 1.0) * contact_lookahead
		if Geometry3D.get_closest_point_to_segment(c, from, to).distance_to(c) <= reach:
			return true
	return false


## Héros prédit : applique le décalage de combo en attente dès qu'aucun coup n'est en cours.
func apply_combo_resync() -> void:
	var n: int = _h.combo_damage.size()
	if combo_resync == 0 or n <= 0 or _h.is_attacking:
		return
	_h._combo_step = posmod(posmod(int(_h._combo_step), n) + combo_resync, n)
	combo_resync = 0


## Coup du combo tel que l'hôte le voit : celui du héros, plus le décalage pas encore appliqué (noté dans l'historique).
func combo_as_host() -> int:
	var n: int = _h.combo_damage.size()
	var step: int = _h._combo_step
	return step if combo_resync == 0 or n <= 0 else posmod(posmod(step, n) + combo_resync, n)


## Décale le corps et la caméra de l'écart visuel restant (correction douce de la prédiction).
func apply_offset() -> void:
	var d := offset - offset_applied
	var body: Node3D = _h.body
	if d == Vector3.ZERO or body.top_level:
		return   # corps figé par un arrêt sur coup (Feedback.hitstop) : l'écart sera posé à sa libération
	var pivot: Node3D = _h.pivot
	body.position += d
	pivot.position += d
	offset_applied = offset
