extends GdUnitTestSuite
## Couvre : audit point 40 — jauge de déséquilibre du boss lisible : au moins 10 px de haut, ivoire (jamais l'or
## réservé aux récompenses), libellé « DÉSÉQUILIBRE » et état « ÉTOURDI ! » affiché pendant l'étourdissement.
## Réglages : assets/data/hud.json > boss_stagger.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

## Hauteur minimale exigée par l'audit (point 40), en px à 1080p.
const MIN_HEIGHT_PX := 10.0

var arena: Node
var wm: Node
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _hud_extra() -> Control:
	var script := load("res://src/ui/hud_extra.gd")
	for n in arena.find_children("*", "Control", true, false):
		if n.get_script() == script:
			return n as Control
	return null


func _spawn_boss() -> Node3D:
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "grand_recycleur", 1.0, 1.0, 1)
	await get_tree().physics_frame
	await get_tree().process_frame
	return wm.get("boss") as Node3D


func _fill_color(bar: ProgressBar) -> Color:
	return (bar.get_theme_stylebox("fill") as StyleBoxFlat).bg_color


## Écart maximal par composante (RVB) entre deux couleurs.
func _distance(a: Color, b: Color) -> float:
	return maxf(absf(a.r - b.r), maxf(absf(a.g - b.g), absf(a.b - b.b)))


func test_stagger_gauge_is_tall_and_ivory_not_gold() -> void:
	# Arrange
	var hud := _hud_extra()
	await _spawn_boss()
	var bar := hud.get("_stagger_bar") as ProgressBar
	# Assert : hauteur, réglage hud.json, couleur ivoire et non or
	assert_float(bar.get_combined_minimum_size().y).is_greater_equal(MIN_HEIGHT_PX)
	assert_float(bar.size.y).is_greater_equal(MIN_HEIGHT_PX)
	var cfg: Dictionary = GameData.get_domain("hud").get("boss_stagger", {})
	assert_float(float(cfg.get("height_px", 0.0))).is_greater_equal(MIN_HEIGHT_PX)
	var fill := _fill_color(bar)
	assert_float(_distance(fill, UiTheme.GOLD)).is_greater(0.2)
	assert_float(_distance(fill, UiTheme.IVORY)).is_less(0.05)


func test_stagger_gauge_has_translated_label() -> void:
	var hud := _hud_extra()
	await _spawn_boss()
	var caption := hud.get("_stagger_caption") as Label
	assert_object(caption).is_not_null()
	assert_bool(caption.is_visible_in_tree()).is_true()
	assert_str(caption.text).is_equal(tr("hud.desequilibre"))
	assert_str(tr("hud.desequilibre")).is_not_equal("hud.desequilibre")


func test_stunned_state_shows_label_and_never_turns_gold() -> void:
	# Arrange
	var hud := _hud_extra()
	var boss := await _spawn_boss()
	var stun_label := hud.get("_stun_label") as Label
	var bar := hud.get("_stagger_bar") as ProgressBar
	# Act : jauge pleine
	boss.call("_enter", 1)
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	# Assert : « ÉTOURDI ! » affiché (clé traduite), jauge toujours hors de l'or
	assert_bool(stun_label.is_visible_in_tree()).is_true()
	assert_str(tr("hud.etourdi")).is_not_equal("hud.etourdi")
	assert_str(stun_label.text).is_equal(tr("hud.etourdi"))
	assert_float(_distance(_fill_color(bar), UiTheme.GOLD)).is_greater(0.2)
	# Assert : l'état disparaît à la fin de l'étourdissement
	var stun_ticks := BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"]))
	for i in stun_ticks + 3:
		await get_tree().physics_frame
	assert_bool(stun_label.visible).is_false()
