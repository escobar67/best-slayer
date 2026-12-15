extends GdUnitTestSuite
## Couvre : série du HUD v3 (maquette validée le 2026-12-14) — légende « SÉRIE · +N % DÉGÂTS », jauge qui se vide
## pendant le délai de série, masquée à 0.

const HudStreak := preload("res://src/ui/hud_streak.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")


func test_caption_shows_bonus_in_capitals() -> void:
	# Arrange / Act
	var text := HudStreak.caption_text("Série", "+%d %% dégâts", 0.01)
	# Assert
	assert_str(text).is_equal("SÉRIE  ·  +1 % DÉGÂTS")


func test_caption_without_bonus_is_series_only() -> void:
	assert_str(HudStreak.caption_text("Série", "+%d %% dégâts", 0.0)).is_equal("SÉRIE")


func test_gauge_refills_on_kill_and_drains_with_time() -> void:
	# Arrange
	var s: Control = auto_free(HudStreak.new())
	add_child(s)
	await await_idle_frame()
	# Act
	s.call("show_streak", 14, 0.01)
	# Assert
	assert_bool(s.visible).is_true()
	assert_float(float(s.call("gauge_ratio"))).is_greater(0.95)
	s.set("time_left", MatchMath.STREAK_GAP * 0.5)
	assert_float(float(s.call("gauge_ratio"))).is_equal_approx(0.5, 0.001)


func test_zero_streak_hides_the_widget() -> void:
	var s: Control = auto_free(HudStreak.new())
	add_child(s)
	await await_idle_frame()
	s.call("show_streak", 3, 0.0)
	s.call("show_streak", 0, 0.0)
	assert_bool(s.visible).is_false()
