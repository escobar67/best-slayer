extends GdUnitTestSuite
## La Faille dans une vraie arène (GDD Événements aléatoires, « La Faille » : R-F2, R-F3, R-F4 ; CA-F3, CA-F4).

const Arena := preload("res://src/levels/arena/arena.tscn")
const Director := preload("res://src/gameplay/waves/wave_manager.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")

var arena: Node3D
var director: Director


func before_test() -> void:
	var previous_mode := MatchSettings.mode
	MatchSettings.mode = "complete"
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	director = arena.get_node("WaveManager")
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _force_rift_after(wave: int) -> void:
	var rift: Node = director.rift
	rift.cfg = (rift.cfg as Dictionary).duplicate()
	rift.cfg["chance"] = 1.0
	director.current_wave = wave
	director._enter(Director.Phase.WAVE)
	director._end_wave()


func test_rift_prompt_announces_real_reward() -> void:
	_force_rift_after(2)
	var prompt := str(director.rift.call("rift_prompt", arena.get_node("Player")))
	assert_str(prompt).contains("40 or")
	assert_str(prompt).contains("1 poussière")
	assert_str(prompt).contains("Rare ou mieux")


func test_rift_portal_appears_and_lengthens_the_break() -> void:
	_force_rift_after(2)
	var rift: Node = director.rift
	assert_bool(bool(rift.call("portal_open"))).is_true()
	assert_object(rift.call("portal")).is_not_null()
	assert_float(director._break_time()).is_equal(float(rift.cfg["decision_time"]))


func test_opened_rift_reinforces_only_the_next_wave() -> void:
	_force_rift_after(2)
	var rift: Node = director.rift
	var hero: Node3D = arena.get_node("Player")
	assert_bool(bool((rift.call("request_open", hero) as Dictionary)["ok"])).is_true()
	assert_float(director._break_time()).is_equal(float(director.cfg["break_time"]))
	director._start_next_wave()
	assert_bool(director._rift_wave).is_true()
	assert_str(director.current_special).is_equal("")
	var mults: Dictionary = rift.call("spawn_mults")
	assert_float(float(mults["health"])).is_equal(float(rift.cfg["health_mult"]))
	var normal := WaveComposer.budget(3, director.cfg)
	var reinforced := WaveComposer.budget(3, preload("res://src/gameplay/events/rift_rules.gd").wave_cfg(director.cfg, rift.cfg))
	assert_float(reinforced).is_equal_approx(normal * float(rift.cfg["budget_mult"]), 0.001)
	# La vague de Faille se termine : la suivante est normale
	director._end_wave()
	assert_bool(director._rift_wave).is_false()
	assert_bool(bool(rift.get("wave_active"))).is_false()


## Offre « rare ou mieux » depuis le 2026-11-22 (GDD Multijoueur PVE, recommandation 5 : frein des offres hors niveau).
func test_cleared_rift_wave_pays_gold_dust_and_a_rare_or_better_offer() -> void:
	_force_rift_after(2)
	var rift: Node = director.rift
	var hero: Node3D = arena.get_node("Player")
	rift.call("request_open", hero)
	director._start_next_wave()
	var wallet: RefCounted = director.server.wallet(1)
	var gold_before := int(wallet.call("amount", "gold"))
	var dust_before := int(wallet.call("amount", "rift_dust"))
	var rewarded: Array = []
	rift.connect("rift_rewarded", func(slot: int, _g: Dictionary, rarity: String) -> void: rewarded.append([slot, rarity]))
	director._end_wave()
	assert_array(rewarded).is_equal([[1, "rare"]])
	assert_int(int(wallet.call("amount", "gold"))).is_equal(gold_before + int(rift.cfg["reward"]["gold"]))
	assert_int(int(wallet.call("amount", "rift_dust"))).is_equal(dust_before + int(rift.cfg["reward"]["rift_dust"]))


func test_ignored_rift_closes_at_wave_start_without_cost() -> void:
	_force_rift_after(2)
	var rift: Node = director.rift
	director._start_next_wave()
	assert_bool(director._rift_wave).is_false()
	assert_bool(bool(rift.call("portal_open"))).is_false()
	await get_tree().process_frame
	assert_object(arena.get_node_or_null("RiftPortal")).is_null()
