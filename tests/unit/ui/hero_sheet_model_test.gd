extends GdUnitTestSuite
## Couvre : fiche de sélection des héros de l'écran de lancement (2026-11-15, `src/ui/hero_sheet_model.gd`) —
## chaque héros a tous ses textes (style, présentation, une ligne par pièce du kit), une prise en main entre 1 et 3,
## des barres de stats rapportées au maximum du roster et les noms de kit de sa fiche JSON.
## GDD : design/gdd/menus-et-hub.md, design/gdd/heros-et-competences.md (Roster jouable en prototype)

const HeroSheet := preload("res://src/ui/hero_sheet_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func test_every_hero_has_all_its_texts() -> void:
	for id: String in Roster.IDS:
		for key: String in HeroSheet.text_keys(id):
			var text := String(TranslationServer.translate(key))
			assert_str(text).override_failure_message("%s : clé %s sans texte" % [id, key]).is_not_equal(key)
			assert_str(text).is_not_empty()


func test_difficulty_stays_between_one_and_three() -> void:
	for id: String in Roster.IDS:
		var sheet := HeroSheet.sheet(id)
		assert_int(int(sheet["difficulty"])).is_between(1, 3)
		assert_str(str(sheet["difficulty_key"])).is_equal("hero.difficulty.%d" % int(sheet["difficulty"]))


func test_stat_bars_are_relative_to_the_roster_maximum() -> void:
	var full := {}
	for id: String in Roster.IDS:
		for row: Dictionary in HeroSheet.sheet(id)["stats"]:
			assert_float(float(row["ratio"])).is_between(0.0, 1.0)
			if is_equal_approx(float(row["ratio"]), 1.0):
				full[row["key"]] = true
	for key: String in HeroSheet.STATS:
		assert_bool(full.has(key)).override_failure_message("aucun héros ne remplit la barre %s" % key).is_true()


func test_sturdiest_hero_fills_health_and_fastest_fills_speed() -> void:
	var health := {}
	var speed := {}
	for id: String in Roster.IDS:
		for row: Dictionary in HeroSheet.sheet(id)["stats"]:
			if row["key"] == "max_health":
				health[id] = float(row["ratio"])
			elif row["key"] == "move_speed":
				speed[id] = float(row["ratio"])
	assert_float(float(health["breche"])).is_equal(1.0)
	assert_float(float(speed["demain_9"])).is_equal(1.0)
	assert_float(float(health["demain_9"])).is_less(float(health["fantassin"]))


func test_kit_names_come_from_the_hero_data() -> void:
	for id: String in Roster.IDS:
		var data := Roster.data(id)
		var sheet := HeroSheet.sheet(id)
		var pieces: Array = []
		for row: Dictionary in sheet["kit"]:
			pieces.append(row["piece"])
			assert_str(str(row["name"])).is_equal(str(data[row["piece"]]["name"]))
		assert_array(pieces).is_equal(HeroSheet.KIT)


func test_unknown_hero_falls_back_to_fantassin() -> void:
	assert_str(str(HeroSheet.sheet("inconnu")["id"])).is_equal("fantassin")
