extends RefCounted
## Pas de simulation du héros (un tick, ADR-0006 : 60 Hz fixes) : trame d'entrées (clavier, réseau, bot ou rejeu),
## mémoire d'entrée (F7), verrou de l'arrivée, attaque, compétence, ultime, dash et ruées, déplacement et plongée,
## glissement, sol, clignotement, orientation du corps et caméra. Une réplique non prédite envoie seulement sa trame.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 4) : même ordre
## dans le pas ; l'état reste sur le héros, lu et écrit ici par `_h`. Le héros garde le relais `_step` (prédiction,
## rejeu, tests et outils).
##
## Exemple (fait par `player.gd > _physics_process`) :
##   var tick := HeroTick.new(hero)
##   tick.step(1.0 / 60.0)

const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const HeroMovement := preload("res://src/gameplay/player/hero_movement.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Un pas de simulation du héros (un tick).
func step(delta: float) -> void:
	_h._sim_tick += 1
	_h._net_pred.rec_from = _h.global_position
	_h._stealth.tick()   # Cape de fumée : une attaque rompt la furtivité (hôte)
	_h._stealth.update_look(Feedback.local_hero())   # P-Furtif : silhouette vue par l'écran de cette machine
	if _h._local_input != null:
		_h._local_input.gamepad_look(delta)
	if _h.replica and not _h.predicted and not _h.puppet:
		# Invité réseau : la trame locale part vers l'hôte, rien n'est simulé ici (la position vient de l'hôte)
		if _h._local_input != null:
			_h.replica_frame.emit(_h._aimed(_h._local_input.build_frame(_h._sim_tick, _h.pivot.rotation.y)))
		# Sol détecté par un petit pas vers le bas (la position vient de l'hôte) : l'animateur ne joue pas « saut » sans fin
		var shown := _h.velocity
		_h.velocity = Vector3(0.0, -1.0, 0.0)
		_h.move_and_slide()
		_h.velocity = shown
		# Même clignotement que chez l'hôte ; un héros à terre reste visible (affalé)
		_h.body.visible = _h._dead or not _h._net_blink or (_h._sim_tick / 3) % 2 == 0 or _h._sequence_playing()
		_h._update_camera(delta)
		return
	var frame: RefCounted = _h._next_frame()
	if _h.predicted:
		if not bool(_h.prediction.call("is_aligned")):
			# Départ : tant que le premier accusé n'a pas posé le héros au point de l'hôte, il attend sans geste (un coup
			# lancé ici pendant que le héros de l'hôte tombe encore de son point d'apparition deviendrait une plongée là-bas)
			frame = InputFrame.make(frame.tick, Vector2.ZERO, frame.yaw, 0).call("with_aim", frame.aim_yaw, frame.aim_pitch)
		frame = InputChannel.as_received(frame)   # mêmes valeurs que celles que l'hôte appliquera
	_h.last_frame = frame
	if not _h.is_local or (_h.predicted and _h.frame_source.is_valid()):
		# Héros piloté par des trames (invité chez l'hôte, bot) : le lacet de la trame oriente aussi les attaques, les
		# ruées et les plongées (lues sur le pivot), comme la caméra du joueur chez lui. Sans cela, l'hôte frappait dans la
		# direction du pivot immobile et le héros prédit de l'invité divergeait à chaque coup (E19).
		_h.pivot.rotation.y = frame.yaw
	# Visée du viseur fixe ; trame sans visée (bot, rejeu) : à l'horizontale dans l'axe du pivot, comme avant
	_h.aim_yaw = frame.aim_yaw if bool(frame.call("has_aim")) else _h.pivot.rotation.y
	_h.aim_pitch = frame.aim_pitch if bool(frame.call("has_aim")) else 0.0
	if _h.predicted:
		frame.tick = _h._sim_tick
		_h.replica_frame.emit(frame)   # la trame simulée ici est celle qui part vers l'hôte
	if _h._dead:
		_h._pvp_fx.tick_dead()   # objets PvP : les ralentissements posés sur les monstres expirent quand même
		_h.velocity.x = move_toward(_h.velocity.x, 0.0, 20.0 * delta)
		_h.velocity.z = move_toward(_h.velocity.z, 0.0, 20.0 * delta)
		_h.velocity.y -= _h.gravity * _h.gravity_multiplier * _h.stat("gravity_mult") * delta
		_h._slide_and_record()
		_h._update_camera(delta)
		_h._record_step()
		return

	_h.stat_block.tick()
	_h._pvp_fx.tick(delta)   # objets PvP (Dernier élan, Écorce vive…)
	if _h._roster_kit:
		_h._roster_kit.tick(delta)
	_h._life_part.tick_entrance_lock(frame)
	_h._dash_cd_ticks = maxi(_h._dash_cd_ticks - 1, 0)
	_h._dash_age_ticks = mini(_h._dash_age_ticks + 1, 999)
	_h._hurt_ticks = maxi(_h._hurt_ticks - 1, 0)
	_h._duel_invuln_ticks = maxi(_h._duel_invuln_ticks - 1, 0)
	_h._spawn_guard_ticks = maxi(_h._spawn_guard_ticks - 1, 0)
	_h._pvp_wound_ticks = maxi(_h._pvp_wound_ticks - 1, 0)
	if _h._breath_pvp_ready_tick >= 0:
		_h._hurt_part.tick_second_wind()
	_h._stagger_ticks = maxi(_h._stagger_ticks - 1, 0)
	_h._plunge_recover = maxi(_h._plunge_recover - 1, 0)
	_h._return_cut_ticks = maxi(_h._return_cut_ticks - 1, 0)
	_h._dash_catch_ticks = maxi(_h._dash_catch_ticks - 1, 0)
	_h._rupture_ticks = maxi(_h._rupture_ticks - 1, 0)
	_h._burst_gain_lock_ticks = maxi(_h._burst_gain_lock_ticks - 1, 0)
	_h._riposte_ticks = maxi(_h._riposte_ticks - 1, 0)
	if _h._read_spent:
		_h._read_spent = false
		_h._read_ticks = 0
	else:
		_h._read_ticks = maxi(_h._read_ticks - 1, 0)
	if not _h.is_dashing:
		_h._ticks_since_dash += 1
	_h._skill_cd_ticks = maxi(_h._skill_cd_ticks - 1, 0)
	if _h._ult_windup_ticks >= 0:
		_h._ult_windup_ticks -= 1
		if _h._ult_windup_ticks < 0:
			_h._release_ultimate()
	if not _h._demain_casting():
		_h._moves.tick_input(frame)
	_h._moves.tick_echoes()
	tick_input_buffers(frame)
	var dash_pressed: bool = _h._dash_buffer > 0
	var jump_pressed: bool = _h._jump_buffer > 0
	var ram_input: bool = (_h.hero_id == "breche" and not _h.is_dashing and frame.has(InputFrame.DASH)
		and _h._dash_cd_ticks <= 0 and _h._stagger_ticks <= 0 and not _h._breche_locked()
		and (_h.is_on_floor() or not _h._air_dash_used))
	if frame.has(InputFrame.ATTACK) and not ram_input:
		_h._attack_part.request()
	if frame.has(InputFrame.SKILL):
		_h._use_skill()
	if frame.has(InputFrame.ULTIMATE):
		_h._use_ultimate()
	var input_dir := HeroMovement.camera_relative_direction(frame.move, frame.yaw)
	_h._last_input_dir = input_dir

	if _h._strike_ticks_left > 0 and _h._special_kind == "charge" and dash_pressed and _h._rush_part.dash_ready():
		# Audit 2026-12-04, point 56 (GDD Contrôleur règle 3, « Annule une attaque en cours » ; GDD Héros & compétences >
		# Règles communes) : le dash annule aussi la ruée d'un coup chargé (Estoc, Élan), pas seulement sa charge
		_h._strike_ticks_left = 0
		_h._attack_part.cancel()
		_h._dash_buffer = 0
		_h._rush_part.start_dash(input_dir)
		if ram_input and frame.has(InputFrame.ATTACK):
			_h._attack_part.request()
	elif _h._strike_ticks_left > 0:
		_h._rush_part.process_strike()
	elif _h.is_dashing:
		if jump_pressed and _h._can_jump() and not _h._ram_armed:
			_h._rush_part.end_dash()          # saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			_h._jump_buffer = 0
			_h._do_jump()
		else:
			_h._rush_part.process_dash(delta)
	else:
		_h._attack_part.process(delta)
		_h._rush_part.process_strike_recover()
		_h._process_movement(delta, input_dir, jump_pressed)
		if _h._plunging:
			if _h._plunge_windup > 0:
				# Suspension : il arme l'estoc au sommet du saut, lame pointée vers le sol, puis tombe
				_h._plunge_windup -= 1
				_h.velocity = Vector3(0.0, float(_h._plunge_cfg.get("windup_rise", 0.0)), 0.0)
				if _h._plunge_windup == 0 and _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
					FantassinFx.plunge_dive(_h, _h._plunge_dir)
			else:
				_h.velocity.y = -float(_h._plunge_cfg["fall_speed"])
		if _h._moves.diving:
			_h._moves.tick_dive()
		if _h._air_cast_left > 0:
			_h._plunge_part.process_air_cast()
		if dash_pressed and _h._rush_part.dash_ready():
			_h._attack_part.cancel()  # dash-cancel : on garde le combo en cours (technique avancée)
			_h._dash_buffer = 0
			_h._rush_part.start_dash(input_dir)
			if ram_input and frame.has(InputFrame.ATTACK):
				_h._attack_part.request()

	var dash_start := _h.global_position
	_h._slide_and_record()
	if _h.is_dashing and _h.hero_id == "breche":
		_h._rush_part.finish_ram_tick(dash_start)

	if _h._plunging and _h.is_on_floor():
		_h._plunge_part.land()
	if _h._moves.diving and _h.is_on_floor():
		_h._moves.dive_land()
	if _h.is_on_floor():
		_h._moves.on_floor()
		_h._ticks_since_floor = 0
		_h._jumped_since_floor = false
		_h._air_dash_used = false
		_h._air_cast_used = false
	else:
		_h._ticks_since_floor += 1
	if _h.is_on_floor() and not _h._was_on_floor:
		if _h.levitates():
			Audio.play("severe_pose", _h.global_position)  # elle se pose : pas d'écrasement
			_h._roster_kit.severe_lift_fx(true)
		else:
			_h._squash(Vector3(1.2, 0.8, 1.2))
		_h.landed.emit()
	_h._was_on_floor = _h.is_on_floor()

	# Clignotement pendant l'invulnérabilité après un coup reçu ; pas pendant une relève ou une réapparition jouée par le
	# squelette (HeroEntrance, 2026-11-25) : le clignotement cachait la moitié des images du relevé
	var blink: int = _h.blink_ticks()   # en PvP : invulnérabilité face aux héros (juge du lot 9, P6)
	_h.body.visible = blink <= 0 or (blink / 3) % 2 == 0 or _h._sequence_playing()
	if (_h.predicted or _h.puppet) and _h._net_blink and not _h._dead and not _h._sequence_playing():
		_h.body.visible = (_h._sim_tick / 3) % 2 == 0   # invulnérabilité décidée chez l'hôte (coup reçu, réapparition)

	update_body_rotation(delta, input_dir)
	_h._update_camera(delta)
	_h._record_step()


## Saut (règle « à la Smash ») : au sol, ou en l'air tant que le saut n'a pas été consommé depuis le dernier
## contact avec le sol — tomber d'une plateforme sans sauter garde le saut, même après un dash.
## Mémoire d'entrée (F7) : un appui recharge sa mémoire, qui s'use d'un tick à chaque tick sans appui. Les ticks de
## simulation sont fixes (60 Hz) : la durée est la même chez l'hôte et l'invité qui rejouent les mêmes trames.
func tick_input_buffers(frame: RefCounted) -> void:
	var keep: int = _h._input_buffer_ticks() + 1
	_h._dash_buffer = keep if frame.has(InputFrame.DASH) else maxi(_h._dash_buffer - 1, 0)
	_h._jump_buffer = keep if frame.has(InputFrame.JUMP) else maxi(_h._jump_buffer - 1, 0)


## Oriente le corps vers la direction voulue (entrée, charge, piqué, dash, coup), lissé par `turn_speed`.
func update_body_rotation(delta: float, input_dir: Vector3) -> void:
	if _h._severe_casting():
		_h.body.rotation.y = _h.aim_yaw
		return
	var look_dir := input_dir
	if _h.is_charging():
		look_dir = _h.aim_forward()   # la charge vise le viseur
	elif _h._moves != null and _h._moves.diving:
		look_dir = _h._moves.dive_dir
	elif _h.is_dashing:
		look_dir = _h._dash_direction
	elif _h.is_attacking:
		look_dir = _h._attack_dir
	if look_dir.length() > 0.1:
		var target_yaw := atan2(-look_dir.x, -look_dir.z)
		_h.body.rotation.y = lerp_angle(_h.body.rotation.y, target_yaw, 1.0 - exp(-_h.turn_speed * delta))
