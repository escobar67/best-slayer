extends GdUnitTestSuite
## Première partie guidée du Débordement (lot 8, Story PVP-LOT8) : chaque consigne sort une seule fois, au moment où
## son déclencheur est rempli, une à la fois ; le drapeau du profil l'empêche de revenir aux parties suivantes.

const Guide := preload("res://src/ui/pvp/pvp_guide_model.gd")
const Feed := preload("res://src/ui/pvp/pvp_message_feed.gd")
const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const GameData := preload("res://src/core/game_data.gd")
const ProfileScript := preload("res://src/core/profile_service.gd")

const FRAME := 0.1
const GAP_S := 10.0
const CFG := {
	"enabled": true, "min_gap_s": GAP_S,
	"hints": [
		{"id": "defend", "when": "start", "after_s": 3.0, "text": "pvp.guide.defend", "seconds": 7.0},
		{"id": "pressure", "when": "pressure", "at": 0.6, "text": "pvp.guide.pressure", "seconds": 7.0},
		{"id": "rancune", "when": "rancune", "text": "pvp.guide.rancune", "seconds": 8.0},
		{"id": "breach", "when": "breach_open", "text": "pvp.guide.breach", "seconds": 7.0},
	],
}

var test_dir := ""
var svc: Node


func after_test() -> void:
	if svc != null:
		svc.call("release_lock")
		for f in DirAccess.get_files_at(test_dir):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir.path_join(f)))
		DirAccess.remove_absolute(ProjectSettings.globalize_path(test_dir))
		svc = null


func _profile() -> Node:
	test_dir = "user://test_guide_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(test_dir))
	svc = auto_free(ProfileScript.new())
	svc.set("dir", test_dir)
	svc.call("load_profile")
	return svc


func _wait(guide: RefCounted, seconds: float, ctx: Dictionary) -> Array:
	var shown: Array = []
	for i in roundi(seconds / FRAME):
		var h: Dictionary = guide.tick(FRAME, ctx)
		if not h.is_empty():
			shown.append(str(h["id"]))
	return shown


func test_hint_waits_for_its_trigger() -> void:
	var g := Guide.new(CFG)
	assert_dict(g.tick(FRAME, {"clock": 2.9})).is_empty()
	assert_str(str(g.tick(FRAME, {"clock": 3.0})["id"])).is_equal("defend")


func test_each_hint_is_shown_only_once() -> void:
	var g := Guide.new(CFG)
	var ctx := {"clock": 10.0}
	assert_str(str(g.tick(FRAME, ctx)["id"])).is_equal("defend")
	# le déclencheur reste vrai toute la partie : la consigne ne revient jamais
	assert_array(_wait(g, 60.0, ctx)).is_empty()
	assert_bool(g.seen.has("defend")).is_true()


func test_one_hint_at_a_time_with_a_gap_between_two() -> void:
	var g := Guide.new(CFG)
	var all := {"clock": 10.0, "pressure": 0.9, "affordable": true, "breach_open": true}
	assert_str(str(g.tick(FRAME, all)["id"])).is_equal("defend")
	assert_array(_wait(g, GAP_S - 1.0, all)).is_empty()            # trop tôt : une seule à l'écran
	assert_array(_wait(g, 2.0, all)).is_equal(["pressure"])        # puis la suivante de la liste
	assert_array(_wait(g, GAP_S * 3.0, all)).is_equal(["rancune", "breach"])
	assert_bool(g.done()).is_true()
	assert_array(_wait(g, GAP_S * 3.0, all)).is_empty()


func test_hints_follow_what_happens_not_the_list_order() -> void:
	var g := Guide.new(CFG)
	assert_str(str(g.tick(FRAME, {"clock": 0.0, "breach_open": true})["id"])).is_equal("breach")
	assert_array(g.remaining().map(func(h: Dictionary) -> String: return str(h["id"]))) \
		.is_equal(["defend", "pressure", "rancune"])


func test_triggers_read_the_match_state() -> void:
	assert_bool(Guide.triggered({"when": "pressure", "at": 0.6}, {"pressure": 0.59})).is_false()
	assert_bool(Guide.triggered({"when": "pressure", "at": 0.6}, {"pressure": 0.6})).is_true()
	assert_bool(Guide.triggered({"when": "rancune"}, {"affordable": false})).is_false()
	assert_bool(Guide.triggered({"when": "rancune"}, {"affordable": true})).is_true()
	for when: String in ["breach_open", "miniboss_in", "sudden"]:
		assert_bool(Guide.triggered({"when": when}, {})).is_false()
		assert_bool(Guide.triggered({"when": when}, {when: true})).is_true()
	assert_bool(Guide.triggered({"when": "boss"}, {"boss_on": true})).is_true()
	assert_bool(Guide.triggered({"when": "inconnu"}, {"clock": 999.0})).is_false()


func test_nothing_comes_out_when_busy_or_disabled() -> void:
	var g := Guide.new(CFG)
	assert_dict(g.tick(FRAME, {"clock": 10.0, "busy": true})).is_empty()
	assert_bool(g.seen.is_empty()).is_true()   # pas consommée : elle sortira quand l'écran sera libre
	var off := Guide.new({"enabled": false, "hints": CFG["hints"]})
	assert_dict(off.tick(FRAME, {"clock": 10.0})).is_empty()
	assert_bool(off.done()).is_true()


func test_saved_flags_silence_the_hints_of_a_later_match() -> void:
	var first := Guide.new(CFG)
	var id := str(first.tick(FRAME, {"clock": 10.0})["id"])
	# partie suivante : le profil rend le drapeau, la consigne ne sort plus ; les autres restent à montrer
	var second := Guide.new(CFG, [Guide.flag_of(id), "autre.mode.defend"])
	assert_array(_wait(second, 30.0, {"clock": 10.0})).is_empty()
	assert_str(str(second.tick(FRAME, {"clock": 10.0, "pressure": 1.0})["id"])).is_equal("pressure")
	assert_str(Guide.flag_of("defend")).is_equal("pvp.debordement.defend")


func test_profile_keeps_the_flag_across_a_reload() -> void:
	var p := _profile()
	var flag := Guide.flag_of("defend")
	assert_bool(bool(p.call("guide_seen", flag))).is_false()
	assert_array(p.call("guides_seen")).is_empty()   # profil neuf ou ancien : aucune consigne vue
	p.call("mark_guide_seen", flag)
	var saves := int((p.get("profile") as Dictionary)["save_count"])
	p.call("mark_guide_seen", flag)                  # déjà notée : aucune écriture de plus
	assert_int(int((p.get("profile") as Dictionary)["save_count"])).is_equal(saves)
	p.call("release_lock")
	var again: Node = auto_free(ProfileScript.new())
	again.set("dir", test_dir)
	again.call("load_profile")
	assert_bool(bool(again.call("guide_seen", flag))).is_true()
	assert_array(again.call("guides_seen")).is_equal([flag])
	again.call("release_lock")
	# et le modèle d'une nouvelle partie ne la montre plus
	assert_array(_wait(Guide.new(CFG, again.call("guides_seen")), 30.0, {"clock": 10.0})).is_empty()


func test_shipped_hints_are_translated_short_and_have_a_message_zone() -> void:
	var hud: Dictionary = GameData.get_domain("hud")["pvp_hud"]
	var cfg: Dictionary = hud["guide"]
	var hints: Array = cfg["hints"]
	assert_int(hints.size()).is_between(3, 8)   # « quelques consignes »
	var ids := {}
	var font := UiFonts.celeste_tech()
	var zone: Dictionary = hud["messages"]["zones"]["guide"]
	for h: Dictionary in hints:
		var id := str(h["id"])
		assert_bool(ids.has(id)).override_failure_message("consigne en double : " + id).is_false()
		ids[id] = true
		var text := tr(str(h["text"]))
		assert_str(text).override_failure_message("consigne non traduite : " + str(h["text"])).is_not_equal(str(h["text"]))
		# courte : trois lignes au plus dans sa plaque, plus brève que l'écart entre deux consignes
		var rows := Kit.wrap_words(font, text.format({"key": "B"}), int(zone["title_px"]), float(zone["width_px"]) - 38.0)
		assert_int(rows.size()).override_failure_message("consigne trop longue : " + text).is_less_equal(3)
		assert_float(float(h["seconds"])).is_less(float(cfg["min_gap_s"]))
	for needed: String in ["defend", "rancune", "breach"]:
		assert_bool(ids.has(needed)).override_failure_message("consigne manquante : " + needed).is_true()
	assert_str(tr("pvp.guide.rancune")).contains("{key}")
	var feed := Feed.new(hud["messages"])
	assert_str(feed.zone_of("guide")).is_equal("guide")
	assert_dict(feed.push("guide", "x")).is_not_empty()
	var events: Dictionary = GameData.get_domain("audio")["events"]
	assert_bool(events.has(str(cfg["sound"]))).is_true()


func test_wrap_words_cuts_between_words() -> void:
	var font := UiFonts.celeste_tech()
	var text := "Défendez votre Foreuse : tuez les monstres de votre moitié."
	var rows := Kit.wrap_words(font, text, 26, 300.0)
	assert_int(rows.size()).is_greater(1)
	assert_str(" ".join(rows)).is_equal(text)
	for row: String in rows:
		assert_float(Kit.text_width(font, row, 26)).is_less_equal(300.0)
	assert_array(Kit.wrap_words(font, "Court", 26, 300.0)).is_equal(["Court"])
	assert_array(Kit.wrap_words(font, "", 26, 300.0)).is_empty()
