extends GdUnitTestSuite
## Audit AAA 2026-12-09, constat 9 (« animations du héros pauvres »), suite du Fantassin (`fantassin_kit_clips_test`) :
## sur les modèles Tripo de Sévère, Demain-9 et Brèche, chaque pièce du kit a son clip dédié, aucun clip n'est joué à
## une vitesse hors [0,9 ; 1,15] pour tenir la durée d'une action (la course seule suit la vitesse au sol), l'impact
## des coups est calé sur le jeu, réaction au coup par direction et gros coup, aucun geste ne passe sous le sol pour
## les héros qui marchent.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const SPEED_MIN := 0.9
const SPEED_MAX := 1.15
const HEROES := ["severe", "demain_9", "breche"]
## Clips de locomotion partagés par nature (repos, course) : hors de la règle « un clip par pièce ».
const SHARED_OK := ["air"]
## Héros qui marchent : aucun sommet sous le sol (m) dans les clips du kit.
const WALKERS := ["demain_9", "breche"]
const SINK_MAX := 0.03
const VERTEX_STEP := 24


## Héros minimal : les signaux et l'état que lit l'animateur, données `heroes/<id>.json`.
class FakeHero extends CharacterBody3D:
	signal attacked(combo_step: int)
	signal special_attack(kind: String)
	signal plunge_landed(hits: int)
	signal skill_used
	signal ultimate_windup(duration: float)
	signal ultimate_used
	signal dashed(direction: Vector3)
	signal jumped
	signal landed
	signal died
	signal respawned
	signal health_changed(current: float, maximum: float)
	signal hurt(origin: Vector3, knockback: float)
	var hero := {}
	var _attack_runner := FakeRunner.new()
	var _ult_windup_left := 0.6
	var _dead := false

	func is_charging() -> bool:
		return false

	func simulates_locally() -> bool:
		return true


class FakeRunner extends RefCounted:
	var phases := [5, 3, 8]


class FakeKit extends RefCounted:
	var id := ""
	var guard_left := 0.0
	var return_left := 0.0
	var ultimate_data := {}

	func rempart_in_flight(_wall: Node3D) -> bool:
		return false

	func ultimate_travelling() -> bool:
		return false


var _hero: FakeHero
var _kit: FakeKit
var _model: Node3D
var _anim: Node
var _player: AnimationPlayer


func _setup(id: String) -> void:
	if _hero != null:
		_hero.free()
	_hero = FakeHero.new()
	_hero.hero = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/%s.json" % id))
	_hero._attack_runner.phases = _hero.hero["attack"]["phases"]
	add_child(_hero)
	_kit = FakeKit.new()
	_kit.id = id
	_kit.ultimate_data = _hero.hero["ultimate"]
	_model = (Roster.MODELS[id] as PackedScene).instantiate() as Node3D
	_hero.add_child(_model)
	_anim = RosterAnimator.new()
	_hero.add_child(_anim)
	_anim.setup(_hero, _model, _kit)
	_player = _anim.anim_player()


func after_test() -> void:
	if _hero != null:
		_hero.free()
		_hero = null


func _clip(key: String) -> String:
	return str(RosterAnimator.KIT_CLIPS[_kit.id][key])


func _assert_dedicated(key: String) -> void:
	var what := "%s, %s" % [_kit.id, key]
	assert_str(_player.assigned_animation).override_failure_message("%s joue %s" % [what, _player.assigned_animation]) \
		.is_equal(_clip(key))
	assert_float(_player.speed_scale).override_failure_message("%s à la vitesse %f" % [what, _player.speed_scale]) \
		.is_between(SPEED_MIN, SPEED_MAX)


## Libère l'animateur entre deux gestes (sans attendre la fin du précédent).
func _free_hands() -> void:
	_anim.resume()


func test_tripo_models_install_the_kit_library() -> void:
	for id: String in HEROES:
		# Arrange / Act
		_setup(id)
		# Assert
		assert_bool(_anim.kit_ready).override_failure_message(id).is_true()
		assert_object(_anim.flinch).override_failure_message(id).is_not_null()


func test_every_kit_moment_has_its_clip() -> void:
	for id: String in HEROES:
		_setup(id)
		for key: String in RosterAnimator.KIT_CLIPS[id]:
			# Assert
			assert_str(_anim.kit_clip(key)).override_failure_message("%s : clip absent pour %s" % [id, key]) \
				.is_not_empty()


func test_no_two_kit_moments_share_a_clip() -> void:
	for id: String in HEROES:
		# Arrange
		var seen := {}
		var clips: Dictionary = RosterAnimator.KIT_CLIPS[id]
		for key: String in clips:
			if key in SHARED_OK:
				continue
			var clip := str(clips[key])
			# Assert
			assert_bool(seen.has(clip)).override_failure_message("%s : %s et %s jouent %s" % [id, key,
				seen.get(clip, ""), clip]).is_false()
			seen[clip] = key
			# Le geste dédié n'est ni le repos ni la course du héros
			assert_str(clip).override_failure_message("%s : %s joue le repos" % [id, key]) \
				.is_not_equal(str(RosterAnimator.PROFILES[id].idle))
			assert_str(clip).override_failure_message("%s : %s joue la course" % [id, key]) \
				.is_not_equal(str(RosterAnimator.PROFILES[id].run))


func test_strike_clips_carry_their_impact_time() -> void:
	var strikes := {
		"severe": ["attack_1", "attack_2", "attack_3", "charge_release", "jump_cancel", "dash_attack", "plunge", "skill"],
		"demain_9": ["attack_1", "attack_2", "attack_3", "pause_finisher", "charge_release", "dash_attack", "ult_step"],
		"breche": ["attack_1", "attack_2", "attack_3", "charge_release", "dash_attack", "plunge_land", "skill_alt",
			"ultimate"],
	}
	for id: String in HEROES:
		_setup(id)
		for key: String in strikes[id]:
			var anim := _player.get_animation(_clip(key))
			# Assert
			assert_float(float(anim.get_meta("impact", -1.0))).override_failure_message("%s, %s" % [id, key]) \
				.is_between(0.0, anim.length)


func test_combo_hits_play_their_own_clip_at_normal_speed_with_impact_on_the_first_active_tick() -> void:
	for id: String in HEROES:
		_setup(id)
		var windup := float(_hero._attack_runner.phases[0]) / 60.0
		for step in 3:
			_free_hands()
			# Act
			_hero.attacked.emit(step)
			# Assert : dédié, vitesse 1, et l'impact du clip arrive à la fin de l'armement
			var key := "attack_%d" % (step + 1)
			_assert_dedicated(key)
			var impact := float(_player.get_animation(_clip(key)).get_meta("impact"))
			var to_impact := impact - _player.current_animation_position
			assert_float(to_impact).override_failure_message("%s, %s : impact dans %.3f s" % [id, key, to_impact]) \
				.is_between(0.0, windup + 0.001)


func test_special_moves_play_their_own_clip_at_normal_speed() -> void:
	var cases := {
		"severe": {"charge": "charge", "charge_release": "charge_release", "ember_rise": "jump_cancel",
			"dash": "dash_attack", "plunge": "plunge"},
		"demain_9": {"charge": "charge", "charge_release": "charge_release", "dash": "dash_attack", "dive": "dive",
			"dive_bounce": "dive_bounce", "dive_land": "dive_land", "heel_echo": "pause_finisher",
			"echo_step": "ult_step", "demain_ultimate_windup": "ult_windup"},
		"breche": {"charge": "charge", "charge_release": "charge_release", "leap": "jump_cancel",
			"dash": "dash_attack", "plunge": "plunge", "ram_impact": "plunge_land"},
	}
	for id: String in HEROES:
		_setup(id)
		for kind: String in cases[id]:
			_free_hands()
			# Act
			_hero.special_attack.emit(kind)
			# Assert
			_assert_dedicated(str(cases[id][kind]))


func test_skill_and_its_recast_play_two_different_clips_at_normal_speed() -> void:
	for id: String in ["demain_9", "breche"]:
		_setup(id)
		# Act : première pression (Brèche : garde posée ; Demain-9 : ancre posée)
		if id == "breche":
			_kit.guard_left = 1.0
		else:
			_kit.return_left = 1.0
		_hero.skill_used.emit()
		# Assert
		_assert_dedicated("skill")
		# Act : relance (remparts lancés ; retour à l'ancre)
		_free_hands()
		_kit.guard_left = 0.0
		_kit.return_left = 0.0
		_hero.skill_used.emit()
		# Assert
		_assert_dedicated("skill_alt")
	_setup("severe")
	_hero.skill_used.emit()
	_assert_dedicated("skill")


func test_ultimate_dash_jump_and_plunge_landing_play_their_own_clip_at_normal_speed() -> void:
	for id: String in HEROES:
		_setup(id)
		if id != "demain_9":
			# Act / Assert
			_hero.ultimate_windup.emit(float(_hero.hero["ultimate"]["windup"]))
			_assert_dedicated("ult_windup")
			_free_hands()
			_hero.ultimate_used.emit()
			_assert_dedicated("ultimate")
		_free_hands()
		_hero.dashed.emit(Vector3.FORWARD)
		_assert_dedicated("dash")
		_free_hands()
		_hero.jumped.emit()
		_assert_dedicated("jump")
	_setup("breche")
	_hero.plunge_landed.emit(1)
	_assert_dedicated("plunge_land")


func test_light_hit_plays_the_front_reaction_and_leans_away_from_the_attacker() -> void:
	for id: String in HEROES:
		_setup(id)
		# Act : coup léger venu de la droite du héros
		_hero.hurt.emit(_hero.global_position + Vector3.RIGHT * 2.0, 4.0)
		# Assert
		_assert_dedicated("hit")
		_anim.flinch.call("_process_modification_with_delta", 0.05)
		assert_float(_anim.flinch.call("amount")).override_failure_message(id).is_greater(0.0)


func test_heavy_hit_plays_the_heavy_reaction() -> void:
	for id: String in HEROES:
		_setup(id)
		var heavy := float(_hero.hero["poses"]["kit"]["heavy_knockback"])
		# Act
		_hero.hurt.emit(_hero.global_position + Vector3.FORWARD, heavy)
		# Assert
		_assert_dedicated("hit_heavy")


func test_death_plays_at_normal_speed() -> void:
	for id: String in HEROES:
		_setup(id)
		# Act
		_hero.died.emit()
		# Assert
		assert_float(_player.speed_scale).override_failure_message(id).is_between(SPEED_MIN, SPEED_MAX)


func test_walkers_kit_clips_never_sink_below_the_floor() -> void:
	for id: String in WALKERS:
		_setup(id)
		var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
		for clip: String in _player.get_animation_library(RosterAnimator.KIT).get_animation_list():
			var full := RosterAnimator.KIT + "/" + clip
			var length := _player.get_animation(full).length
			for step in 5:
				# Act
				_player.play(full)
				_player.seek(length * float(step) / 4.0, true)
				_player.advance(0.0)
				# Assert
				var low := _lowest(_model, sk)
				assert_float(low).override_failure_message("%s, %s %.2f s : %.3f m sous le sol" % [id, clip,
					length * float(step) / 4.0, -low]).is_greater(-SINK_MAX)


func test_every_kit_clip_starts_upright() -> void:
	# Régression : un clip UAL reciblé sur un squelette tourné d'un demi-tour sortait la tête en bas (Demain-9)
	for id: String in HEROES:
		_setup(id)
		var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
		for clip: String in _player.get_animation_library(RosterAnimator.KIT).get_animation_list():
			# Act
			_player.play(RosterAnimator.KIT + "/" + clip)
			_player.seek(0.0, true)
			_player.advance(0.0)
			# Assert
			var head := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_Head"))).origin
			var hips := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_Hips"))).origin
			assert_float(head.y - hips.y).override_failure_message("%s, %s : tête %.2f m au-dessus du bassin" % [id,
				clip, head.y - hips.y]).is_greater(0.1)   # accroupi (coup de pied après la glissade) : 0,15 m


## Hauteur monde du sommet le plus bas des maillages à peau (skinning linéaire, un sommet sur VERTEX_STEP).
func _lowest(model: Node3D, sk: Skeleton3D) -> float:
	var best := INF
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null:
			continue
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(sk.global_transform * sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		for surf in mi.mesh.get_surface_count():
			var arrays := mi.mesh.surface_get_arrays(surf)
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			var per := bones.size() / verts.size()
			var v := 0
			while v < verts.size():
				var y := 0.0
				for k in per:
					var w := weights[v * per + k]
					if w > 0.0:
						y += w * (mats[bones[v * per + k]] * verts[v]).y
				best = minf(best, y)
				v += VERTEX_STEP
	return best
