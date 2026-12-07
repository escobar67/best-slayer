extends GdUnitTestSuite
## Couvre : prototype « banque d'animations pro » de Sévère (retouches du 2026-12-05 : combo gauche / droite / explosion,
## incantation du clic droit, ultime d'origine gardé) (2026-12-03, `heroes/severe.json > animation_bank`,
## `roster_animator.gd > apply_bank`). Verrouille : la banque reciblée se branche sur le lecteur du modèle, chaque clip
## demandé par les données existe, et la section désactivée (ou une bibliothèque absente) rend le profil d'origine.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const SEVERE_JSON := "res://assets/data/heroes/severe.json"


func _playback() -> AnimationPlayer:
	var model := auto_free((Roster.MODELS["severe"] as PackedScene).instantiate()) as Node3D
	add_child(model)
	var player := model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer   # modèle Tripo (2026-12-07)
	return player if player != null else model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer


func _bank_cfg() -> Dictionary:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(SEVERE_JSON))
	return data.get("animation_bank", {})


func test_severe_bank_enabled_points_every_profile_clip_to_an_existing_animation() -> void:
	# Arrange
	var playback := _playback()
	var cfg := _bank_cfg()
	# Act
	var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES["severe"], cfg, playback)
	# Assert
	assert_bool(bool(cfg.get("enabled", false))).is_true()
	assert_str(str(profile.idle)).is_equal("banque/Spell_Simple_Idle_Loop")
	assert_str(str(profile.death)).is_equal("banque/Death01")
	for key in ["skill", "charge_hold", "release"]:
		assert_str(str(profile[key])).override_failure_message("pas branché : " + key).starts_with("banque/")
	for key: String in profile:
		var value: Variant = profile[key]
		for clip: String in (value if value is Array else [value] if value is String else []):
			assert_bool(playback.has_animation(clip)).override_failure_message("clip absent : %s (%s)" % [clip, key]).is_true()
	assert_int(playback.get_animation(str(profile.idle)).loop_mode).is_equal(Animation.LOOP_LINEAR)


func test_severe_bank_combo_alternates_left_right_then_explosion() -> void:
	# Retour de Juan David du 2026-12-05 : lancers gauche, droite, puis un geste du corps entier pour l'explosion.
	var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES["severe"], _bank_cfg(), _playback())
	assert_array(profile.combo).is_equal(["banque/Punch_Cross_Gauche", "banque/Punch_Cross", "banque/Explosion"])
	assert_str(str(profile.charge_hold)).is_equal("banque/Incantation")


func test_severe_bank_keeps_own_clips_for_levitation_moves() -> void:
	var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES["severe"], _bank_cfg(), _playback())
	for key in ["run", "air", "jump", "dash", "plunge", "land", "ultimate"]:
		assert_str(str(profile[key])).is_equal(str(RosterAnimator.PROFILES["severe"][key]))


func test_severe_bank_disabled_returns_original_profile() -> void:
	# Arrange
	var cfg := _bank_cfg().duplicate(true)
	cfg.enabled = false
	# Act
	var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES["severe"], cfg, _playback())
	# Assert
	assert_dict(profile).is_equal(RosterAnimator.PROFILES["severe"])


func test_severe_bank_missing_library_returns_original_profile() -> void:
	var cfg := _bank_cfg().duplicate(true)
	cfg.library = "res://assets/animations/introuvable.res"
	var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES["severe"], cfg, _playback())
	assert_dict(profile).is_equal(RosterAnimator.PROFILES["severe"])
