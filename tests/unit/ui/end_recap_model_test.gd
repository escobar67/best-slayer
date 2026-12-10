extends GdUnitTestSuite
## Récapitulatif de fin de partie (idée retenue le 2026-12-02) : classement des coups par pièce du kit, parts,
## objets décisifs. Logique pure (`src/ui/end_recap_model.gd`), données de `hud.json > end_recap`.

const Recap := preload("res://src/ui/end_recap_model.gd")
const GameData := preload("res://src/core/game_data.gd")

## Fiche minimale d'un héros : seuls les noms des pièces servent au récapitulatif.
const HERO := {"attack": {"name": "Combo d'épée"}, "skill": {"name": "Lame boomerang"},
	"ultimate": {"name": "Tempête dévorante"}, "passive": {"name": "Emprise"}}


func _cfg() -> Dictionary:
	return (GameData.get_domain("hud").get("end_recap", {}) as Dictionary).duplicate(true)


func _item(id: String, rarity: String, extra := {}) -> Dictionary:
	var d := {"id": id, "name": id.capitalize(), "rarity": rarity, "description": "desc " + id}
	d.merge(extra, true)
	return d


func test_classify_maps_kit_tags_items_and_unknown_tags() -> void:
	# Arrange
	var cfg := _cfg()
	# Act / Assert
	assert_str(Recap.classify("finisher", cfg)).is_equal("attack")
	assert_str(Recap.classify("plunge", cfg)).is_equal("combos")
	assert_str(Recap.classify("blade", cfg)).is_equal("skill")
	assert_str(Recap.classify("blade_ult", cfg)).is_equal("ultimate")
	assert_str(Recap.classify("rust_burst", cfg)).is_equal("passive")
	assert_str(Recap.classify("chain", cfg)).is_equal("item:overcharge_chain")
	assert_str(Recap.classify("", cfg)).is_equal("other")
	assert_str(Recap.classify("coup_inconnu", cfg)).is_equal("other")


func test_sources_are_sorted_named_after_the_kit_and_shares_sum_to_one() -> void:
	# Arrange : 60 attaque (combo + finisher), 30 lame, 10 éclair d'objet
	var by_tag := {"combo": 20, "finisher": 40, "blade": 30, "chain": 10}
	var picked := [_item("gant_surcharge", "rare", {"special": "overcharge_chain", "name": "Gant de surcharge"})]
	# Act
	var rows := Recap.sources(by_tag, _cfg(), HERO, picked)
	# Assert
	assert_int(rows.size()).is_equal(3)
	assert_str(str(rows[0]["label"])).is_equal("Combo d'épée")
	assert_float(float(rows[0]["share"])).is_equal_approx(0.6, 0.0001)
	assert_str(str(rows[1]["label"])).is_equal("Lame boomerang")
	assert_str(str(rows[2]["label"])).is_equal("Gant de surcharge (objet)")
	assert_str(str(rows[2]["kind"])).is_equal("item")
	assert_str(str(rows[2]["rarity"])).is_equal("rare")
	var sum := 0.0
	for r: Dictionary in rows:
		sum += float(r["share"])
	assert_float(sum).is_equal_approx(1.0, 0.0001)


func test_sources_beyond_the_limit_are_merged_into_other_hits() -> void:
	# Arrange : 7 sources pour 3 lignes au plus
	var cfg := _cfg()
	cfg["max_sources"] = 3
	var by_tag := {"combo": 50, "blade": 40, "blade_ult": 30, "rust_burst": 20, "plunge": 10, "reflect": 5, "x": 5}
	# Act
	var rows := Recap.sources(by_tag, cfg, HERO, [])
	# Assert : les deux plus fortes, puis le reste regroupé
	assert_int(rows.size()).is_equal(3)
	assert_str(str(rows[0]["key"])).is_equal("attack")
	assert_str(str(rows[1]["key"])).is_equal("skill")
	assert_str(str(rows[2]["key"])).is_equal("other")
	assert_int(int(rows[2]["damage"])).is_equal(70)


## Relecture du 2026-12-02 : une étiquette inconnue déjà dans le haut du classement ne donne pas deux « Autres coups ».
func test_unknown_tags_in_the_top_rows_share_one_other_line() -> void:
	# Arrange : l'inconnue est la 2e source ; 3 lignes au plus
	var cfg := _cfg()
	cfg["max_sources"] = 3
	var by_tag := {"combo": 50, "inconnue": 45, "blade": 40, "blade_ult": 30, "rust_burst": 20}
	# Act
	var rows := Recap.sources(by_tag, cfg, HERO, [])
	# Assert : attaque, compétence, puis une seule ligne « Autres coups » en dernier (45 + 30 + 20)
	var keys: Array = rows.map(func(r: Dictionary) -> String: return str(r["key"]))
	assert_array(keys).is_equal(["attack", "skill", "other"])
	assert_int(int(rows[2]["damage"])).is_equal(95)


## Égalité de dégâts : ordre fixe par clé, quel que soit l'ordre d'insertion du dictionnaire.
func test_equal_sources_keep_a_stable_order() -> void:
	# Act
	var a := Recap.sources({"blade": 10, "combo": 10}, _cfg(), HERO, [])
	var b := Recap.sources({"combo": 10, "blade": 10}, _cfg(), HERO, [])
	# Assert
	assert_str(str(a[0]["key"])).is_equal(str(b[0]["key"]))
	assert_str(str(a[0]["key"])).is_equal("attack")


func test_other_hits_close_the_list_even_without_overflow() -> void:
	# Act : l'inconnue pèse le plus, mais ferme la liste
	var rows := Recap.sources({"inconnue": 90, "combo": 10}, _cfg(), HERO, [])
	# Assert
	assert_str(str(rows[0]["key"])).is_equal("attack")
	assert_str(str(rows[1]["key"])).is_equal("other")
	assert_float(float(rows[1]["share"])).is_equal_approx(0.9, 0.0001)


func test_no_damage_hides_the_recap() -> void:
	# Act
	var recap := Recap.build({"combo": 0}, _cfg(), HERO, [_item("a", "commun")])
	# Assert
	assert_bool(bool(recap["visible"])).is_false()
	assert_array(recap["sources"] as Array).is_empty()


func test_percent_text_rounds_and_never_shows_zero_for_a_real_share() -> void:
	assert_str(Recap.percent_text(0.346)).is_equal("35 %")
	assert_str(Recap.percent_text(0.003)).is_equal("< 1 %")
	assert_str(Recap.percent_text(0.0)).is_equal("0 %")


## Un objet dont l'apport est mesuré passe devant un légendaire de stats ; sous le seuil, la rareté décide.
func test_decisive_items_put_measured_contributions_first_then_rarity() -> void:
	# Arrange : éclair 20 % des dégâts, augment de lame (40 %), légendaire de stats, commun en double
	var by_tag := {"combo": 400, "blade": 400, "chain": 200}
	var picked := [
		_item("puissance", "commun"),
		_item("legendaire_stats", "legendaire"),
		_item("gant_surcharge", "rare", {"special": "overcharge_chain"}),
		_item("blade_count_epique", "epique", {"kit": "skill"}),
		_item("puissance", "commun"),
	]
	# Act
	var items := Recap.decisive_items(by_tag, _cfg(), HERO, picked)
	# Assert
	assert_int(items.size()).is_equal(3)
	assert_str(str(items[0]["id"])).is_equal("blade_count_epique")
	assert_float(float(items[0]["share"])).is_equal_approx(0.4, 0.0001)
	assert_str(str(items[0]["reason"])).contains("Lame boomerang")
	assert_str(str(items[1]["id"])).is_equal("gant_surcharge")
	assert_str(str(items[1]["reason"])).contains("200")
	assert_str(str(items[2]["id"])).is_equal("legendaire_stats")
	assert_str(str(items[2]["reason"])).is_equal("desc legendaire_stats")


func test_decisive_items_count_duplicates_and_break_ties_by_pick_order() -> void:
	# Arrange : aucun apport mesuré, même rareté
	var picked := [_item("b", "rare"), _item("a", "rare"), _item("c", "commun"), _item("c", "commun"), _item("c", "commun")]
	var cfg := _cfg()
	cfg["max_items"] = 5
	# Act
	var items := Recap.decisive_items({"combo": 10}, cfg, HERO, picked)
	# Assert : rares d'abord (ordre de ramassage), puis le commun ×3
	assert_array(items.map(func(i: Dictionary) -> String: return str(i["id"]))).is_equal(["b", "a", "c"])
	assert_int(int(items[2]["count"])).is_equal(3)
	assert_str(str(items[2]["name"])).is_equal(tr("recap.item_count") % ["C", 3])


## Garde-fou : chaque étiquette écrite en clair par un coup de héros (`"tag": "…"`, `_area(…, "…")`, `_hit(…, "…")`)
## est rangée dans une pièce du kit ou un effet d'objet. Une nouvelle attaque ajoutée sans l'inscrire dans
## `hud.json > end_recap` ferait ce test échouer au lieu de finir dans « Autres coups ».
func test_every_literal_hero_hit_tag_is_classified() -> void:
	# Arrange
	var cfg := _cfg()
	var tags := _literal_hero_tags()
	# Act
	var missing: Array[String] = []
	for tag: String in tags:
		if Recap.classify(tag, cfg) == "other":
			missing.append(tag)
	# Assert : la lecture a bien trouvé les étiquettes (sinon le garde-fou ne garderait rien)
	assert_int(tags.size()).is_greater(30)
	assert_array(missing).is_empty()


func _literal_hero_tags() -> Array[String]:
	var files := ["res://src/gameplay/player/player.gd", "res://src/gameplay/player/roster_kit.gd",
		"res://src/gameplay/player/hero_moves.gd", "res://src/gameplay/player/boomerang.gd",
		"res://src/gameplay/enemies/projectile.gd",   # tirs renvoyés par le héros
		# parties sorties de player.gd (audit AAA 2026-12-09, constat 24)
		"res://src/gameplay/player/hero_ultimate.gd", "res://src/gameplay/player/hero_emprise.gd",
		"res://src/gameplay/player/hero_skill.gd", "res://src/gameplay/player/hero_hurt.gd",
		"res://src/gameplay/player/hero_items.gd", "res://src/gameplay/player/hero_attack.gd",
		"res://src/gameplay/player/hero_plunge.gd", "res://src/gameplay/player/hero_rush.gd",
		"res://src/gameplay/player/hero_setup.gd", "res://src/gameplay/player/hero_progress.gd",
		"res://src/gameplay/player/hero_life.gd", "res://src/gameplay/player/hero_tick.gd"]
	# Limite : une étiquette lue dans les données (`cur[2]`, `echo["tag"]`, `bolt["tag"]`, `impact.tag`) n'est vue que si
	# son origine est écrite en clair dans ces fichiers, ce qui est le cas au 2026-12-02.
	# Formes d'écriture d'une étiquette de coup dans ces fichiers (une ligne à la fois)
	var patterns: Array[RegEx] = []
	for p: String in ["\"tag\":\\s*\"([^\"]+)\"", "\"tag\":\\s*\"[^\"]+\"\\s+if[^,]*?else\\s+\"([^\"]+)\"",
			"var tag := \"([^\"]+)\"", "var tag := \"[^\"]+\" if.*?else \"([^\"]+)\"",
			"_(?:area|area_nodes|damage_area|damage_area_nodes|hit)\\(.*,\\s*\"([^\"]+)\"\\)",
			"^\\s*\"([^\"]+)\" if .* else \"[^\"]+\"\\)", "^\\s*\"[^\"]+\" if .* else \"([^\"]+)\"\\)",
			"\\[\"tag\"\\] = \"([^\"]+)\"", "\\.get\\(\"tag\", \"([^\"]+)\"\\)"]:
		var re := RegEx.new()
		assert_int(re.compile(p)).is_equal(OK)
		patterns.append(re)
	var out: Array[String] = []
	for path: String in files:
		var text := FileAccess.get_file_as_string(path)
		assert_str(text).is_not_empty()
		for line: String in text.split("\n"):
			# projectile.gd : seuls les tirs RENVOYÉS par le héros comptent (le tir ennemi « projectile » n'est jamais crédité)
			if path.ends_with("projectile.gd") and not line.contains("var tag :="):
				continue
			for re: RegEx in patterns:
				for m: RegExMatch in re.search_all(line):
					if not out.has(m.get_string(1)):
						out.append(m.get_string(1))
	return out
