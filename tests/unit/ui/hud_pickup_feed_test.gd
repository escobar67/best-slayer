# Audit AAA 2026-12-09, constat 11 : objets ramassés dans un fil discret en bas à gauche (hud.json > pickup_feed).
extends GdUnitTestSuite

const Feed := preload("res://src/ui/hud_pickup_feed.gd")
const CFG := {"max_lines": 3, "life_s": 3.0, "fade_s": 0.5}


func test_newest_line_is_last_and_feed_keeps_max_lines() -> void:
	# Arrange
	var feed: Control = auto_free(Feed.new(CFG))
	# Act
	for n in ["A", "B", "C", "D"]:
		feed.push(n, "+10 %", Color.WHITE)
	# Assert : A est parti, D est en bas
	assert_array(feed.titles()).is_equal(["B", "C", "D"])


func test_line_fades_then_leaves_after_life() -> void:
	# Arrange
	var feed: Control = auto_free(Feed.new(CFG))
	feed.push("A", "", Color.WHITE)
	# Act / Assert : pleine jusqu'à la fin de vie, puis s'estompe, puis part
	feed.tick(2.0)
	assert_array(feed.titles()).is_equal(["A"])
	feed.tick(0.75)
	assert_array(feed.titles()).is_equal(["A"])
	feed.tick(0.5)
	assert_array(feed.titles()).is_empty()


func test_feed_is_anchored_bottom_left_from_data() -> void:
	var cfg := (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/hud.json")) as Dictionary)
	var feed: Control = auto_free(Feed.new(cfg["pickup_feed"]))
	assert_float(feed.anchor_left).is_equal(0.0)
	assert_float(feed.anchor_bottom).is_equal(1.0)
	assert_int(int(cfg["pickup_feed"]["max_lines"])).is_less_equal(4)
