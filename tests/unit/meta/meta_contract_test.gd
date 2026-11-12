extends GdUnitTestSuite
## Couvre : GDD Méta-progression Core Rule 1, CA-01 — aucun déblocage de meta.json ne porte de modificateur de
## stat ni de clé de puissance ; ADR-0008 (source `meta:` refusée par le StatBlock, testée dans stat_block_test).
## Story : production/epics/meta-progression/story-002.

const GameData := preload("res://src/core/game_data.gd")
const M := preload("res://src/core/meta_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func test_real_unlocks_carry_no_power() -> void:  # CA-01
	var errors := M.contract_errors(GameData.get_domain("meta"))
	assert_array(errors).override_failure_message(str(errors)).is_empty()


func test_contract_detects_modifier_power_key_and_unknown_kind() -> void:
	var bad := {"unlocks": [
		{"id": "x", "kind": "hero", "modifiers": [{"stat": "damage", "layer": "add", "value": 5}]},
		{"id": "y", "kind": "title", "challenges": [{"metric": "won", "op": ">=", "value": 1, "bonus": 2}]},
		{"id": "z", "kind": "relic"},
	]}
	var errors := M.contract_errors(bad)
	assert_bool(errors.any(func(e: String) -> bool: return e.contains("x") and e.contains("modifiers"))).is_true()
	assert_bool(errors.any(func(e: String) -> bool: return e.contains("y") and e.contains("bonus"))).is_true()
	assert_bool(errors.any(func(e: String) -> bool: return e.contains("z") and e.contains("relic"))).is_true()


func test_every_roster_hero_has_an_unlock_entry_and_one_is_default() -> void:
	var cfg := GameData.get_domain("meta")
	var defaults := 0
	for id: String in Roster.IDS:
		var entry := M.unlock_entry(id, cfg)
		assert_str(str(entry.get("kind", ""))).override_failure_message("héros sans déblocage : " + id).is_equal("hero")
		if bool(entry.get("default", false)):
			defaults += 1
		else:
			# Sans mur : chaque héros a un défi unique (Core Rule 4), jamais seulement un rang
			assert_bool((entry.get("challenges", []) as Array).size() > 0).is_true()
			assert_str(str(entry.get("label", ""))).is_not_empty()
	assert_int(defaults).is_greater_equal(1)
	for u in M.unlocks_of("hero", cfg):
		assert_bool(Roster.IDS.has(str(u["id"]))).is_true()


func test_unlock_ids_are_unique() -> void:
	var seen := {}
	for u: Dictionary in GameData.get_domain("meta")["unlocks"]:
		assert_bool(seen.has(u["id"])).is_false()
		seen[u["id"]] = true
