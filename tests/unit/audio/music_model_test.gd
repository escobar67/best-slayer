# Musique adaptative (GDD Sons & musique R9, F1, CA-05 ; story sons-et-musique-004).
extends GdUnitTestSuite

const M := preload("res://src/core/music_model.gd")


func before_test() -> void:
	M.configure({})


func after() -> void:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	M.configure(cfg.get("music", {}))


func test_ca05_intensity_20_of_30_half_hp_wave_10_is_058_with_base_and_drums() -> void:
	var i := M.intensity(20, 30, 0.5, 10)
	assert_float(i).is_equal_approx(0.583, 0.001)
	assert_array(M.layers_for(i)).is_equal([1.0, 1.0, 0.0])
	assert_array(M.targets("WAVE", i)["layers"]).is_equal([1.0, 1.0, 0.0])


func test_intensity_is_clamped_and_thresholds_open_layers() -> void:
	assert_float(M.intensity(0, 30, 1.0, 0)).is_equal(0.0)
	assert_float(M.intensity(90, 30, 0.0, 99)).is_equal(1.0)
	assert_float(M.intensity(5, 0, 1.0, 0)).is_equal(0.0)
	assert_array(M.layers_for(0.34)).is_equal([1.0, 0.0, 0.0])
	assert_array(M.layers_for(0.35)).is_equal([1.0, 1.0, 0.0])
	assert_array(M.layers_for(0.7)).is_equal([1.0, 1.0, 1.0])


func test_intensity_smoothing_takes_about_two_seconds() -> void:
	var i := 0.0
	for f in 60:
		i = M.smooth(i, 1.0, 1.0 / 60.0)
	assert_float(i).is_between(0.35, 0.45)  # 1 s ≈ 1 − e^(−0,5)
	for f in 300:
		i = M.smooth(i, 1.0, 1.0 / 60.0)
	assert_float(i).is_greater(0.9)


func test_each_boss_has_its_theme_and_menu_uses_hub_base_only() -> void:
	for id in ["contremaitre", "grand_recycleur", "mere_crachat"]:
		var t := M.targets("BOSS", 0.0, id)
		assert_str(t["theme"]).is_equal("boss_" + id)
		assert_array(t["layers"]).is_equal([1.0, 1.0, 1.0])
	assert_str(M.targets("BOSS", 0.0, "inconnu")["theme"]).is_equal("arena")
	var menu := M.targets("MENU", 1.0)
	assert_str(menu["theme"]).is_equal("hub")
	assert_array(menu["layers"]).is_equal([0.8, 0.0, 0.0])


func test_over_is_silent_and_dead_hero_drops_brass() -> void:
	assert_array(M.targets("OVER", 1.0)["layers"]).is_equal([0.0, 0.0, 0.0])
	var d := M.targets("WAVE", 1.0, "", true)
	assert_float(d["layers"][2]).is_equal(0.0)
	assert_float(d["layers"][1]).is_less_equal(0.4)


func test_layer_fade_lasts_one_and_a_half_seconds_and_theme_fade_two() -> void:
	assert_float(M.step_volume(0.0, 1.0, 0.75)).is_equal_approx(0.5, 0.001)
	assert_float(M.step_volume(1.0, 0.0, 1.5)).is_equal(0.0)
	assert_float(M.step_volume(1.0, 0.0, 1.0, 2.0)).is_equal_approx(0.5, 0.001)
	assert_float(M.step_volume(0.95, 1.0, 1.0)).is_equal(1.0)


func test_resolve_prefers_three_layers_then_single_track_then_none() -> void:
	var have := {}
	var exists := func(p: String) -> bool: return have.has(p)
	assert_str(M.resolve_files("hub", exists)["mode"]).is_equal("none")
	have[M.MUSIC_DIR + "hub.ogg"] = true
	var single := M.resolve_files("hub", exists)
	assert_str(single["mode"]).is_equal("single")
	assert_array(single["files"]).is_equal([M.MUSIC_DIR + "hub.ogg"])
	for i in 3:
		have[M.layer_path("hub", i, "ogg" if i == 0 else "wav")] = true
	var layers := M.resolve_files("hub", exists)
	assert_str(layers["mode"]).is_equal("layers")
	assert_str(str(layers["files"][0])).ends_with("hub_0.ogg")
	assert_float(M.single_volume([0.2, 0.9, 0.0])).is_equal(0.9)


func test_configuration_comes_from_audio_json() -> void:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	M.configure(cfg["music"])
	assert_array(M.setting("thresholds")).is_equal([0.35, 0.7])
	assert_float(float(M.setting("layer_fade_s"))).is_equal(1.5)


func test_shipped_hub_music_is_the_hub_theme() -> void:
	var exists := func(p: String) -> bool: return FileAccess.file_exists(p)
	var hub := M.resolve_files(M.HUB_THEME, exists)
	assert_array(hub["files"]).is_equal([M.MUSIC_DIR + "hub.ogg"])


## Audit AAA 2026-12-09, constat 1 : le combat a sa propre piste (CC0), plus de repli sur le hub.
func test_combat_arena_has_its_own_shipped_track() -> void:
	var exists := func(p: String) -> bool: return FileAccess.file_exists(p)
	var arena := M.resolve_files(M.ARENA_THEME, exists)
	assert_str(arena["mode"]).is_equal("single")
	assert_array(arena["files"]).is_equal([M.MUSIC_DIR + "arena.ogg"])
	assert_bool(arena["files"] == M.resolve_files(M.HUB_THEME, exists)["files"]).is_false()


# --- Boss épiques (2026-12-03) : couches par moment du combat ----------------------------------------------

func test_boss_layers_intro_plays_the_base_alone() -> void:
	assert_array(M.boss_layers(true, 1, 2)).is_equal([1.0, 0.0, 0.0])


func test_boss_layers_rise_from_first_to_last_phase() -> void:
	assert_array(M.boss_layers(false, 1, 2)).is_equal([1.0, 1.0, 0.0])
	assert_array(M.boss_layers(false, 2, 2)).is_equal([1.0, 1.0, 1.0])
	assert_array(M.boss_layers(false, 2, 3)).is_equal([1.0, 1.0, 0.5])


func test_boss_layers_quiet_down_when_the_local_hero_is_dead() -> void:
	assert_array(M.boss_layers(false, 2, 2, true)).is_equal([1.0, 0.4, 0.0])


func test_boss_phase_is_read_from_health() -> void:
	assert_object(M.boss_phase_of(1.0, [0.5])).is_equal(Vector2i(1, 2))
	assert_object(M.boss_phase_of(0.5, [0.5])).is_equal(Vector2i(2, 2))
	assert_object(M.boss_phase_of(0.4, [0.66, 0.33])).is_equal(Vector2i(2, 3))


## Retour de Juan David (2026-12-10) : un boss sans thème à lui joue une vraie piste de boss, jamais une boucle générée.
func test_boss_local_themes_try_final_then_own_then_fallback() -> void:
	assert_array(M.boss_local_themes("mere_crachat", false)).is_equal(["combat_mere_crachat", "combat_contremaitre"])
	assert_array(M.boss_local_themes("astrarique", true)) \
		.is_equal(["combat_final", "combat_astrarique", "combat_contremaitre"])
	assert_array(M.boss_local_themes("contremaitre", false)).is_equal(["combat_contremaitre"])
	M.configure({"boss_local_fallback": ""})
	assert_array(M.boss_local_themes("grand_recycleur", false)).is_equal(["combat_grand_recycleur"])


## Plus jamais de musique synthétisée par un agent (2026-12-10) : chaque piste publiée est créditée dans
## `assets/audio/CREDITS.md`, et le générateur de boucles provisoires n'existe plus.
func test_every_published_music_track_is_credited_and_no_generator_remains() -> void:
	var credits := FileAccess.get_file_as_string("res://assets/audio/CREDITS.md")
	var dir := DirAccess.open(M.MUSIC_DIR)
	assert_object(dir).is_not_null()
	for f: String in dir.get_files():
		if f.get_extension() in ["ogg", "wav", "mp3"]:
			assert_bool(credits.contains("`%s`" % f)).override_failure_message("%s sans crédit" % f).is_true()
	assert_bool(FileAccess.file_exists("res://tools/gen_music_placeholders.py")).is_false()


func test_end_theme_follows_outcome_victory_defeat_or_nothing() -> void:
	# Arrange : réglages par défaut (before_test)
	# Act / Assert : 1 = victoire, 2 = défaite, 0 = partie en cours
	assert_str(M.end_theme_for(1)).is_equal("victory")
	assert_str(M.end_theme_for(2)).is_equal("defeat")
	assert_str(M.end_theme_for(0)).is_equal("")


func test_end_tracks_are_published_in_the_repo() -> void:
	# Arrange
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	M.configure(cfg.get("music", {}))
	# Act / Assert : chaque piste de fin déclarée existe en piste unique publiée (jamais le dossier local)
	for outcome in [1, 2]:
		var res := M.resolve_files(M.end_theme_for(outcome), func(p: String) -> bool: return ResourceLoader.exists(p))
		assert_str(str(res["mode"])).override_failure_message("piste de fin %d absente" % outcome).is_equal("single")


func test_home_menu_is_quieter_and_combat_louder_from_data() -> void:
	# Arrange : réglages du jeu (retour de Juan David 2026-12-12 : accueil trop fort, combat inaudible)
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	M.configure(cfg.get("music", {}))
	# Act / Assert
	assert_float(M.theme_gain_db("local_home")).is_less(0.0)
	assert_float(M.theme_gain_db("arena")).is_greater(0.0)
	assert_float(M.theme_gain_db("hub")).is_equal(0.0)
	assert_float(M.theme_gain_db("inconnu")).is_equal(0.0)


# --- Débordement (PvP, lot 8) : la musique monte avec la pression et pendant le boss commun ---------

const PVP_CALM := 0.55
const HALF := 0.5


func test_pvp_intensity_rises_with_the_pressure_of_my_half() -> void:
	var calm := M.pvp_intensity(0.0, 0.0, false, 1.0, false)
	var half := M.pvp_intensity(HALF, 0.0, false, 1.0, false)
	var full := M.pvp_intensity(1.0, 0.0, false, 1.0, false)
	assert_float(calm).is_equal(0.0)
	assert_float(half).is_equal_approx(0.3, 0.001)
	assert_float(full).is_equal_approx(0.6, 0.001)
	assert_float(M.pvp_intensity(3.0, 0.0, false, 1.0, false)).is_equal(full)   # pression bornée à 1


func test_pvp_intensity_counts_the_enemy_half_less_than_mine() -> void:
	var mine := M.pvp_intensity(1.0, 0.0, false, 1.0, false)
	var theirs := M.pvp_intensity(0.0, 1.0, false, 1.0, false)
	assert_float(theirs).is_greater(0.0)
	assert_float(theirs).is_less(mine)


func test_pvp_intensity_rises_in_a_breach_and_never_drops_in_sudden_death() -> void:
	var quiet := M.pvp_intensity(HALF, 0.0, false, 1.0, false)
	assert_float(M.pvp_intensity(HALF, 0.0, true, 1.0, false)).is_equal_approx(quiet + 0.25, 0.001)
	assert_float(M.pvp_intensity(1.0, 0.0, true, 1.0, false)).is_equal_approx(0.85, 0.001)
	assert_float(M.pvp_intensity(0.0, 0.0, false, 1.0, true)).is_equal_approx(0.75, 0.001)
	assert_float(M.pvp_intensity(1.0, 1.0, true, 0.0, true)).is_equal(1.0)


func test_pvp_layers_base_volume_follows_the_intensity() -> void:
	assert_array(M.pvp_layers(0.0)).is_equal([PVP_CALM, 0.0, 0.0])
	assert_array(M.pvp_layers(1.0)).is_equal([1.0, 1.0, 1.0])
	var mid := M.pvp_layers(0.5)
	assert_float(float(mid[0])).is_equal_approx(lerpf(PVP_CALM, 1.0, 0.5), 0.001)
	assert_float(float(mid[1])).is_equal(float(mid[0]))   # percussions entrées (seuil 0,35), cuivres pas encore
	assert_float(float(mid[2])).is_equal(0.0)
	# une piste unique suit le volume de base : elle monte aussi avec la pression
	assert_float(M.single_volume(M.pvp_layers(0.0))).is_less(M.single_volume(M.pvp_layers(0.5)))
	assert_float(M.single_volume(M.pvp_layers(0.5))).is_less(M.single_volume(M.pvp_layers(1.0)))


func test_pvp_boss_plays_every_layer_whatever_the_pressure() -> void:
	assert_array(M.pvp_layers(0.0, true)).is_equal([1.0, 1.0, 1.0])
	assert_array(M.pvp_layers(0.0, true, true)).is_equal([1.0, 0.4, 0.0])   # héros à terre : musique en retrait


func test_draw_does_not_play_the_defeat_theme() -> void:
	assert_str(M.end_theme_for(2)).is_equal("defeat")
	assert_str(M.end_theme_for(2, "foreuse")).is_equal("defeat")
	assert_str(M.end_theme_for(2, "draw")).is_equal("")
	assert_str(M.end_theme_for(1, "draw")).is_equal("victory")
