# Tireur et Pétard « petites machines de métal » (2026-12-10, demande de Juan David : le Tireur est fait de métal,
# c'est une petite machine, ses animations et ses sons de tir doivent le dire ; les sons du Pétard « c'est pas
# possible »). Outils : tools/blender/rig_ennemis_tripo.py > tireur_clips_meca, tools/audio/build_machines_sfx.py.
extends GdUnitTestSuite

const AudioService := preload("res://src/core/audio_service.gd")
const TIREUR_GLB := "res://assets/models/enemies/enm_tireur_tripo_rig.glb"
const SFX_DIR := "res://assets/audio/sfx/"
const TRIPOD_A := ["leg_FL", "leg_MR", "leg_BL"]
const TRIPOD_B := ["leg_FR", "leg_ML", "leg_BR"]


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _player() -> AnimationPlayer:
	var model: Node = auto_free((load(TIREUR_GLB) as PackedScene).instantiate())
	return model.find_child("AnimationPlayer", true, false) as AnimationPlayer


func _track(anim: Animation, bone: String, type: int) -> int:
	for i in anim.get_track_count():
		if anim.track_get_type(i) == type and str(anim.track_get_path(i)).ends_with(":" + bone):
			return i
	return -1


## Fer rigide : aucun clip ne gonfle ni n'écrase la cuve (avant : +6 à +10 % à la préparation, au tir, à la mort).
func test_no_clip_squashes_the_iron_body() -> void:
	var player := _player()
	for clip: String in ["idle", "move", "attack_windup", "attack", "hit", "death"]:
		var anim := player.get_animation(clip)
		assert_object(anim).override_failure_message("clip absent : " + clip).is_not_null()
		var t := _track(anim, "body", Animation.TYPE_SCALE_3D)
		if t < 0:
			continue
		for k in anim.track_get_key_count(t):
			var s: Vector3 = anim.track_get_key_value(t, k)
			assert_bool(s.is_equal_approx(Vector3.ONE)) \
				.override_failure_message("%s : cuve à l'échelle %s" % [clip, s]).is_true()


## Mouvements de servo : la cuve tient ses poses (arrêts nets) au lieu d'osciller en continu. Au repos, le tangage
## reste figé sur des paliers d'au moins 0,4 s (avant : une seule respiration souple sur 1,8 s).
func test_idle_holds_still_between_servo_steps() -> void:
	var anim := _player().get_animation("idle")
	var t := _track(anim, "body", Animation.TYPE_ROTATION_3D)
	assert_int(t).is_greater_equal(0)
	var a := anim.rotation_track_interpolate(t, 0.70)
	var b := anim.rotation_track_interpolate(t, 1.10)
	assert_float(a.angle_to(b)).is_less(deg_to_rad(0.05))
	assert_float(a.angle_to(Quaternion.IDENTITY)).is_greater(deg_to_rad(1.5))


## Marche en trépied d'un hexapode : les six pattes bougent et les deux trépieds sont en opposition de phase.
func test_move_is_a_tripod_gait_on_six_legs() -> void:
	var anim := _player().get_animation("move")
	var half := anim.length * 0.5
	for leg: String in TRIPOD_A + TRIPOD_B:
		assert_int(_track(anim, leg, Animation.TYPE_ROTATION_3D)).override_failure_message(leg + " immobile") \
			.is_greater_equal(0)
	for i in TRIPOD_A.size():
		var a := anim.rotation_track_interpolate(_track(anim, TRIPOD_A[i], Animation.TYPE_ROTATION_3D), half * 0.5)
		var b := anim.rotation_track_interpolate(_track(anim, TRIPOD_B[i], Animation.TYPE_ROTATION_3D), half * 0.5)
		# au quart du cycle, le trépied A est en l'air et B au sol : les deux poses diffèrent nettement
		assert_float(a.angle_to(b)).is_greater(deg_to_rad(10.0))


## Le tir passe par le canon : l'os `lip` (bout du canon) recule à la préparation puis claque vers l'avant.
func test_attack_recoils_through_the_barrel() -> void:
	var player := _player()
	var windup := player.get_animation("attack_windup")
	var attack := player.get_animation("attack")
	var tw := _track(windup, "lip", Animation.TYPE_POSITION_3D)
	var ta := _track(attack, "lip", Animation.TYPE_POSITION_3D)
	assert_int(tw).is_greater_equal(0)
	assert_int(ta).is_greater_equal(0)
	var rest := windup.position_track_interpolate(tw, 0.0)
	var armed := windup.position_track_interpolate(tw, windup.length)
	assert_float(rest.distance_to(armed)).is_greater(0.05)


## Tireur : son de tir propre (canon métallique), déclaré et branché au départ de l'orbe ; plus de gonflement.
func test_tireur_has_a_metal_shot_and_no_swell() -> void:
	var cfg := _json("res://assets/data/audio.json")
	var ev := AudioService.shot_event(cfg, "tireur")
	assert_str(ev).is_equal("enemy_tireur_shot")
	for f: Variant in (cfg["events"][ev] as Dictionary)["files"]:
		assert_bool(FileAccess.file_exists(SFX_DIR + str(f))).override_failure_message(str(f)).is_true()
	assert_str(AudioService.shot_event(cfg, "faucheur")).is_empty()
	assert_bool(FileAccess.get_file_as_string("res://src/gameplay/enemies/enemy_ranged.gd") \
		.contains("Audio.play_enemy_shot(enemy_id")).is_true()
	var tireur: Dictionary = _json("res://assets/data/enemies.json")["types"]["tireur"]
	assert_float(float(tireur.get("windup_swell", 0.15))).is_equal(0.0)
	var squash: Dictionary = _json("res://assets/data/feedback.json")["hit_common"]["squash"]
	assert_array(squash.get("rigid", []) as Array).contains(["tireur"])


## Pétard : tic de minuterie (plus le bip générique), mèche allumée une seule fois (plus de couinement à chaque bip),
## explosion propre en fer-blanc ; les explosions des objets et des boss gardent la leur.
func test_petard_sounds_like_a_tin_bomb() -> void:
	var cfg := _json("res://assets/data/audio.json")
	var events: Dictionary = cfg["events"]
	assert_str(AudioService.telegraph_event(cfg, "petard")).is_equal("telegraph_petard")
	for ev: String in ["telegraph_petard", "petard_explosion", "enemy_petard_voc"]:
		assert_bool(events.has(ev)).override_failure_message(ev).is_true()
		for f: Variant in (events[ev] as Dictionary)["files"]:
			assert_bool(FileAccess.file_exists(SFX_DIR + str(f))).override_failure_message(str(f)).is_true()
	var src := FileAccess.get_file_as_string("res://src/gameplay/enemies/petard.gd")
	assert_bool(src.contains("Audio.play_telegraph(enemy_id, global_position, _beep_count == 0)")).is_true()
	assert_bool(src.contains("Audio.play(\"petard_explosion\"")).is_true()
	assert_bool(src.contains("Audio.play(\"explosion\"")).is_false()
