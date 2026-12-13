# Illustration des cartes d'amélioration (audit visuel 2026-12-03, axe 8 ; GDD Écran d'amélioration, Visual/Audio).
extends GdUnitTestSuite

const CardArt := preload("res://src/ui/levelup_card_art.gd")
const LevelupCard := preload("res://src/ui/levelup_card.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

const ART := {
	"unique": "unique", "fallback": "defaut",
	"items": {"bottes_legeres": "mobilite"},
	"heroes": {"severe": "severe"},
	"families": {"puissance": "puissance"},
}


func test_key_order_unique_then_item_then_hero_then_family_then_fallback() -> void:
	assert_str(CardArt.art_key({"rarity": "unique", "id": "bottes_legeres"}, ART)).is_equal("unique")
	assert_str(CardArt.art_key({"rarity": "commun", "id": "bottes_legeres", "family": "puissance"}, ART)).is_equal("mobilite")
	assert_str(CardArt.art_key({"rarity": "rare", "id": "x", "hero": "severe", "family": "puissance"}, ART)).is_equal("severe")
	assert_str(CardArt.art_key({"rarity": "rare", "id": "x", "family": "puissance"}, ART)).is_equal("puissance")
	assert_str(CardArt.art_key({"rarity": "rare", "id": "x", "family": "inconnue"}, ART)).is_equal("defaut")


## Chaque objet du catalogue (et un Unique généré) a un emblème qui existe vraiment.
func test_every_catalog_item_resolves_to_an_existing_emblem() -> void:
	var art := CardArt.data()
	assert_bool(ResourceLoader.exists(str(art["background"]))).is_true()
	var items: Array = (ItemDB.data()["items"] as Array).duplicate()
	items.append({"id": "unique_genere", "rarity": "unique"})
	for item: Dictionary in items:
		var key := CardArt.art_key(item, art)
		var path := str(art["emblem_path"]) % key
		assert_bool(ResourceLoader.exists(path)).override_failure_message("%s → %s" % [item.get("id"), path]).is_true()


## Audit AAA 2026-12-09 constat 21 : deux objets du même héros sur deux pièces différentes du kit (« Boomerang
## Jumeau », compétence ; « Tempête d'Emprise », ultime) n'ont plus la même icône.
func test_same_hero_different_kit_pieces_get_different_emblems() -> void:
	var art := {"heroes": {"fantassin": "fantassin"}, "hero_kits": ["attack", "skill", "ultimate", "passive"]}
	var skill: String = CardArt.art_key({"rarity": "super_rare", "id": "a", "hero": "fantassin", "kit": "skill"}, art)
	var ult: String = CardArt.art_key({"rarity": "legendaire", "id": "b", "hero": "fantassin", "kit": "ultimate"}, art)
	assert_str(skill).is_equal("fantassin_skill")
	assert_str(ult).is_equal("fantassin_ultimate")
	# Pièce inconnue : emblème du héros seul.
	assert_str(CardArt.art_key({"rarity": "rare", "id": "c", "hero": "fantassin", "kit": "autre"}, art)).is_equal("fantassin")


## Dans le catalogue réel : pour un même héros, aucune icône n'est partagée entre deux pièces du kit.
func test_catalog_kit_pieces_of_a_hero_never_share_an_emblem() -> void:
	var art := CardArt.data()
	var seen := {}   # clé d'emblème → "héros/pièce"
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item.get("hero", "")) == "" or str(item.get("kit", "")) == "":
			continue
		var piece := "%s/%s" % [item["hero"], item["kit"]]
		var key := CardArt.art_key(item, art)
		if seen.has(key):
			assert_str(str(seen[key])).override_failure_message("%s partagé par %s et %s" % [key, seen[key], piece]) \
				.is_equal(piece)
		else:
			seen[key] = piece


## Audit AAA 2026-12-09 constat 21 (« aucun objet à effet spécial ne partage son icône ») : un objet qui change le jeu
## (champ `special`) a son propre emblème, qui existe vraiment ; avant, « Lame du Carnage » portait l'épée de
## « Puissance brute » et les trois objets de l'ultime du Fantassin le même médaillon.
func test_special_items_never_share_their_emblem() -> void:
	var art := CardArt.data()
	var owners := {}   # clé d'emblème → ids des objets qui la portent
	for item: Dictionary in ItemDB.data()["items"]:
		var key := CardArt.art_key(item, art)
		if not owners.has(key):
			owners[key] = []
		(owners[key] as Array).append(str(item["id"]))
	var specials := 0
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item.get("special", "")) == "":
			continue
		specials += 1
		var key := CardArt.art_key(item, art)
		assert_array(owners[key] as Array).override_failure_message("%s partage l'emblème « %s » avec %s" % [
			item["id"], key, owners[key]]).has_size(1)
		assert_str(CardArt.emblem_path(key, art)).override_failure_message("%s : emblème %s absent" % [item["id"], key]) \
			.is_equal(str(art["emblem_path"]) % key)
	assert_int(specials).is_greater(0)


## Seuls les objets sans famille ni héros tombent sur la gemme de repli : un nouvel objet doit recevoir un emblème.
func test_only_unknown_items_fall_back() -> void:
	var art := CardArt.data()
	for item: Dictionary in ItemDB.data()["items"]:
		assert_str(CardArt.art_key(item, art)).override_failure_message(str(item.get("id"))).is_not_equal("defaut")


func test_solo_card_has_art_above_the_text_band_card_has_none() -> void:
	var item: Dictionary = (ItemDB.data()["items"] as Array)[0]
	var card: Button = auto_free(LevelupCard.build(item, 0, null, func(_i: int) -> void: pass))
	var art := card.get_node_or_null("Art") as Control
	assert_object(art).is_not_null()
	assert_object(art.get_node_or_null("Emblem")).is_not_null()
	assert_object(card.find_child("ArtSpace", true, false)).is_not_null()
	# L'illustration passe sous le cadre de rareté (dessiné par-dessus)
	assert_int(art.get_index()).is_less(card.get_node("Frame").get_index())
	var band: Button = auto_free(LevelupCard.build(item, 0, null, func(_i: int) -> void: pass, true))
	assert_object(band.get_node_or_null("Art")).is_null()


func test_highlight_strengthens_the_rarity_halo() -> void:
	var item: Dictionary = (ItemDB.data()["items"] as Array)[0]
	var art: Control = auto_free(CardArt.build(item, Color.GOLD))
	var halo := art.get_node("Halo") as CanvasItem
	var rest := halo.modulate.a
	CardArt.set_highlight(art, true)
	assert_float(halo.modulate.a).is_greater(rest)
	CardArt.set_highlight(art, false)
	assert_float(halo.modulate.a).is_equal_approx(rest, 0.001)
