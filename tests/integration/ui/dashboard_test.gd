extends GdUnitTestSuite
## Tableau de bord (Tab maintenu), GDD HUD de combat R4 / CA-06 : 12 objets listés par rareté avec leurs
## exemplaires, graine de la partie, et le jeu n'est pas en pause.

const Rng := preload("res://src/core/rng.gd")
const SeedCode := preload("res://src/core/seed_code.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var player: Node3D
var sheet: Control


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	var script := load("res://src/ui/hud_sheet.gd")
	for n in arena.find_children("*", "Control", true, false):
		if n.get_script() == script:
			sheet = n as Control


func after_test() -> void:
	Input.action_release("sheet")
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _labels(node: Node) -> Array[String]:
	var out: Array[String] = []
	for l in node.find_children("*", "Label", true, false):
		out.append((l as Label).text)
	return out


## CA-06 : 12 objets (dont un en double), regroupés sous des en-têtes de rareté, graine affichée, pas de pause.
func test_dashboard_lists_twelve_items_by_rarity_with_seed_and_no_pause() -> void:
	# Arrange : un objet du catalogue par rareté (jusqu'à 11), plus un exemplaire en double = 12 objets
	assert_object(sheet).is_not_null()
	var seen := {}
	var picked: Array = []
	for it: Dictionary in GameData.get_domain("loot_items")["items"]:
		var rarity := str(it["rarity"])
		if int(seen.get(rarity, 0)) < 3 and picked.size() < 11:
			seen[rarity] = int(seen.get(rarity, 0)) + 1
			picked.append(it.duplicate(true))
	picked.append(picked[0].duplicate(true))
	assert_int(picked.size()).is_equal(12)
	player.set("picked_items", picked)
	# Act : Tab maintenu
	Input.action_press("sheet")
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	assert_bool(sheet.visible).is_true()
	assert_bool(get_tree().paused).is_false()
	var texts := _labels(sheet)
	var first_rarity := str(picked[0]["rarity"])
	var header_count := texts.filter(func(t: String) -> bool: return t.begins_with("—")).size()
	assert_int(header_count).is_equal(seen.size())
	assert_bool(texts.any(func(t: String) -> bool: return t.contains("×2"))).is_true()
	assert_bool(texts.any(func(t: String) -> bool: return t.begins_with("—  ") and t.contains(first_rarity.replace("_", " ").to_upper().left(4)))).is_true()
	assert_bool(texts.has("Graine : %s" % SeedCode.encode(int(Rng.master_seed())))).is_true()


func test_dashboard_is_hidden_when_tab_is_released() -> void:
	Input.action_press("sheet")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_bool(sheet.visible).is_true()
	Input.action_release("sheet")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_bool(sheet.visible).is_false()
