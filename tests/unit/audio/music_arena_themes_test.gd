# Thème de combat par arène et rotation entre les vagues (2026-12-18, « une partie ne joue qu'un thème de combat ») ;
# thème de l'Astrarique. GDD Sons & musique R9 ; `audio.json > music > arena_themes`, `arena_rotate_waves`.
extends GdUnitTestSuite

const M := preload("res://src/core/music_model.gd")

## Réglages de test : deux thèmes pour la fonderie, un seul pour la cour, rotation toutes les 2 vagues.
const CFG := {
	"arena_themes": {"fonderie": ["fonderie_a", "fonderie_b"], "cour": ["cour_a"], "vide": []},
	"arena_rotate_waves": 2,
}


func before_test() -> void:
	M.configure(CFG)


func after() -> void:
	M.configure(_shipped())


func _shipped() -> Dictionary:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	return cfg.get("music", {})


func test_each_map_plays_its_own_combat_theme() -> void:
	# Act / Assert
	assert_str(M.arena_theme("fonderie", 1)).is_equal("fonderie_a")
	assert_str(M.arena_theme("cour", 1)).is_equal("cour_a")
	assert_str(M.targets("WAVE", 0.5, "", false, "fonderie", 1)["theme"]).is_equal("fonderie_a")


func test_unknown_map_empty_list_or_no_map_fall_back_to_arena() -> void:
	assert_str(M.arena_theme("inconnue", 3)).is_equal(M.ARENA_THEME)
	assert_str(M.arena_theme("vide", 3)).is_equal(M.ARENA_THEME)
	assert_str(M.arena_theme("", 3)).is_equal(M.ARENA_THEME)
	# Sans réglage du tout (valeurs par défaut) : toujours `arena`
	M.configure({})
	assert_str(M.arena_theme("fonderie", 5)).is_equal(M.ARENA_THEME)
	assert_str(M.targets("WAVE", 0.5)["theme"]).is_equal(M.ARENA_THEME)


func test_rotation_changes_every_two_waves_and_is_deterministic() -> void:
	# Arrange
	var expected := ["fonderie_a", "fonderie_a", "fonderie_b", "fonderie_b", "fonderie_a", "fonderie_a"]
	# Act / Assert : deux passes donnent la même suite (aucun hasard)
	for _pass in 2:
		for w in expected.size():
			assert_str(M.arena_theme("fonderie", w + 1)).is_equal(expected[w])


func test_change_happens_at_the_break_before_the_next_wave() -> void:
	# Pendant la pause après la vague 2, on joue déjà le thème de la vague 3 ; la vague 3 le garde.
	assert_str(M.arena_theme("fonderie", 2, "WAVE")).is_equal("fonderie_a")
	assert_str(M.arena_theme("fonderie", 2, "BREAK")).is_equal("fonderie_b")
	assert_str(M.arena_theme("fonderie", 3, "WAVE")).is_equal("fonderie_b")
	# Préparation (vague 0) : le premier thème
	assert_str(M.arena_theme("fonderie", 0, "PREP")).is_equal("fonderie_a")


func test_boss_without_theme_keeps_the_track_of_the_break_before_it() -> void:
	# Boss après la vague 2 : la pause et le combat de boss jouent la même piste (pas de changement en plein combat)
	var in_break: String = M.targets("BREAK", 0.2, "", false, "fonderie", 2)["theme"]
	var in_boss: String = M.targets("BOSS", 0.9, "sans_theme", false, "fonderie", 2)["theme"]
	assert_str(in_boss).is_equal(in_break)
	# Un boss qui a son thème le garde, quelle que soit la carte
	assert_str(M.targets("BOSS", 0.9, "contremaitre", false, "fonderie", 2)["theme"]).is_equal("boss_contremaitre")


func test_rotate_every_zero_or_less_is_treated_as_one() -> void:
	M.configure({"arena_themes": CFG["arena_themes"], "arena_rotate_waves": 0})
	assert_str(M.arena_theme("fonderie", 1)).is_equal("fonderie_a")
	assert_str(M.arena_theme("fonderie", 2)).is_equal("fonderie_b")


func test_astrarique_has_its_own_boss_theme() -> void:
	assert_str(M.theme_for("BOSS", "astrarique")).is_equal("boss_astrarique")


func test_pvp_without_map_still_plays_arena() -> void:
	# Le Débordement appelle theme_for("WAVE", "") sans carte : inchangé
	M.configure(_shipped())
	assert_str(M.theme_for("WAVE", "")).is_equal(M.ARENA_THEME)


func test_playable_maps_have_two_shipped_themes_each() -> void:
	# Arrange : données publiées
	M.configure(_shipped())
	var table: Dictionary = M.setting("arena_themes")
	# Assert : la Cour, le Radôme et la Fonderie ont chacun deux pistes distinctes
	for map_id in ["cour", "cour_jour", "radome", "fonderie"]:
		var list: Array = table.get(map_id, [])
		assert_int(list.size()).override_failure_message("%s : %d thème(s)" % [map_id, list.size()]).is_equal(2)
		assert_str(str(list[0])).is_not_equal(str(list[1]))
	assert_int(int(M.setting("arena_rotate_waves"))).is_greater(0)


func test_every_declared_theme_is_a_shipped_single_track_with_tempo_and_gain() -> void:
	# Arrange
	M.configure(_shipped())
	var exists := func(p: String) -> bool: return FileAccess.file_exists(p)
	var tempo: Dictionary = M.setting("tempo")
	var gains: Dictionary = M.setting("theme_gain_db")
	# Act / Assert : chaque thème d'arène ou de boss a son fichier publié (jamais le dossier local), son tempo et son gain
	for theme: String in M.all_themes():
		var res := M.resolve_files(theme, exists)
		assert_str(str(res["mode"])).override_failure_message("%s sans fichier publié" % theme).is_not_equal("none")
		for f: String in res["files"]:
			assert_bool(f.contains("/_local/")).is_false()
		assert_bool(tempo.has(theme)).override_failure_message("%s sans tempo" % theme).is_true()
		if theme != M.ARENA_THEME:
			assert_bool(gains.has(theme)).override_failure_message("%s sans theme_gain_db" % theme).is_true()


func test_new_tracks_are_credited_with_their_opengameart_page() -> void:
	# Arrange
	var credits := FileAccess.get_file_as_string("res://assets/audio/CREDITS.md")
	var pages := {
		"arena_cour_b.ogg": "opengameart.org/content/call-to-battle",
		"arena_radome_a.ogg": "opengameart.org/content/qazijamjam-orchestral-battle-theme",
		"arena_radome_b.ogg": "opengameart.org/content/the-final-battle",
		"arena_fonderie_a.ogg": "opengameart.org/content/heavy-battle-1",
		"arena_fonderie_b.ogg": "opengameart.org/content/kohle-und-stahl-kemischer-kriegsproduktion",
		"boss_astrarique.ogg": "opengameart.org/content/fall-of-nightmares-epic-orchestral",
	}
	# Assert : la ligne du fichier nomme sa page d'origine
	for file: String in pages:
		var line := ""
		for l in credits.split("\n"):
			if l.begins_with("| `%s`" % file):
				line = l
				break
		assert_str(line).override_failure_message("%s sans ligne de crédit" % file).is_not_empty()
		assert_str(line).contains(str(pages[file]))
