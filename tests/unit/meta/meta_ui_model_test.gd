extends GdUnitTestSuite
## Couvre : GDD Méta-progression UI Requirements — textes de l'écran de fin (PM gagnés, objectifs accomplis,
## rang, bandeau « Débloqué ») et du hub (rang, objectifs actifs, déblocages récents, titre).
## Story : production/epics/meta-progression/story-004-ecran-de-fin-hub-vestiaire.md

const V := preload("res://src/ui/meta_ui_model.gd")
const M := preload("res://src/core/meta_model.gd")

const CFG := {"pm_max": 120, "victory_bonus": 30, "rank": {"base": 100, "exponent": 1.5, "max": 50},
	"active_objectives": 2,
	"objectives": [{"id": "a", "label": "Remporter une partie", "metric": "won", "op": ">=", "value": 1, "pm": 30},
		{"id": "b", "label": "Atteindre la vague 10", "metric": "wave", "op": ">=", "value": 10, "pm": 20}],
	"unlocks": [{"id": "title_recrue", "kind": "title", "name": "Recrue de la Cour", "rank": 1}]}


func _report() -> Dictionary:
	return {"pm_gained": 80, "pm_raw": 80, "capped": false, "victory_bonus": 30, "pm_total": 150, "rank_before": 0,
		"rank_after": 1, "progress": M.rank_progress(150, CFG),
		"accomplished": [{"id": "a", "label": "Remporter une partie", "pm": 30}],
		"unlocked": [{"id": "breche", "kind": "hero", "name": "Brèche"}, {"id": "title_recrue", "kind": "title", "name": "Recrue de la Cour"}]}


func test_empty_report_is_hidden() -> void:
	assert_bool(bool(V.end_view({})["visible"])).is_false()


func test_end_view_shows_pm_objectives_rank_and_unlock_banner() -> void:
	var v := V.end_view(_report())
	assert_bool(bool(v["visible"])).is_true()
	assert_str(str(v["headline"])).is_equal("Maîtrise : +80 PM")
	assert_array(v["lines"]).is_equal(["◆ Remporter une partie  (+30 PM)", "◆ Victoire  (+30 PM)"])
	assert_str(str(v["banner"])).is_equal("Débloqué : héros Brèche, titre « Recrue de la Cour »")
	assert_str(str(v["rank_text"])).is_equal("Rang 0  →  Rang 1")
	assert_str(str(v["progress_text"])).is_equal("150 / 283 PM")


func test_end_view_without_objective_or_unlock() -> void:
	var r := _report()
	r.merge({"pm_gained": 0, "victory_bonus": 0, "accomplished": [], "unlocked": [], "rank_before": 1}, true)
	var v := V.end_view(r)
	assert_str(str(v["banner"])).is_empty()
	assert_array(v["lines"]).is_equal(["Aucun objectif de maîtrise accompli cette fois."])
	assert_str(str(v["rank_text"])).is_equal("Rang 1")


func test_end_view_says_when_the_cap_is_reached() -> void:
	var r := _report()
	r.merge({"pm_gained": 120, "capped": true}, true)
	assert_str(str(V.end_view(r)["headline"])).contains("plafond")


func test_hub_view_lists_rank_active_objectives_recent_and_title() -> void:
	var profile := {"profile_id": "p", "titles": ["title_recrue"], "meta": {"pm": 150, "active": ["a", "b"], "completed": [],
		"cursor": 0, "since_rotation": 0, "recent": [{"id": "breche", "kind": "hero", "name": "Brèche"}], "title": "title_recrue"}}
	var v := V.hub_view(profile, CFG)
	assert_str(str(v["rank_text"])).is_equal("Rang de maîtrise 1   ·   150 / 283 PM")
	assert_array(v["objectives"]).is_equal(["◇ Remporter une partie  (+30 PM)", "◇ Atteindre la vague 10  (+20 PM)"])
	assert_str(str(v["recent"])).is_equal("Déblocages récents : héros Brèche")
	assert_str(str(v["title"])).is_equal("Titre : Recrue de la Cour")


func test_hub_view_of_a_profile_without_meta_block() -> void:
	var v := V.hub_view({"profile_id": "p"}, CFG)
	assert_int((v["objectives"] as Array).size()).is_equal(2)
	assert_str(str(v["recent"])).is_equal("Aucun déblocage pour l'instant.")
	assert_str(str(v["title"])).is_equal("Titre : aucun")
