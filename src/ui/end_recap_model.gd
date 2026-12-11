extends RefCounted
## Récapitulatif de fin de partie, logique pure (idée retenue le 2026-12-02 : « comprendre pourquoi son build a marché ou
## échoué ») : d'où viennent les dégâts du joueur et quels objets ont décidé de la partie. Aucune dépendance à la scène :
## tout arrive en paramètres, le texte passe par les clés `recap.*` (ADR-0014).
##
## Entrées :
## - `by_tag` : dégâts finaux par étiquette de coup ({tag: int}, `MatchServer.damage_sources(slot)`) ;
## - `cfg` : bloc `hud.json > end_recap` (étiquette → pièce du kit, étiquette → effet d'objet, plafonds) ;
## - `hero` : fiche du héros (`heroes/<id>.json`) pour nommer les pièces du kit (« Lame boomerang ») ;
## - `picked` : objets ramassés dans l'ordre (`player.picked_items`, dictionnaires de `loot_items.json`).
## Exemple : `Recap.build(server.damage_sources(1), hud_cfg["end_recap"], hero_data, player.picked_items, rarities)`

const PIECES := ["attack", "combos", "skill", "ultimate", "passive", "reflect"]
const EndScreenModel := preload("res://src/ui/end_screen_model.gd")
const RARITY_ORDER := ["unique", "legendaire", "epique", "super_rare", "rare", "commun"]


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Pièce du kit d'une étiquette de coup : "attack", "combos", "skill", "ultimate", "passive", "reflect",
## "item:<effet spécial>" ou "other" (étiquette inconnue des données).
static func classify(tag: String, cfg: Dictionary) -> String:
	var item_tags: Dictionary = cfg.get("item_tags", {})
	if item_tags.has(tag):
		return "item:" + str(item_tags[tag])
	var pieces: Dictionary = cfg.get("pieces", {})
	for piece: String in PIECES:
		if (pieces.get(piece, []) as Array).has(tag):
			return piece
	return "other"


## Dégâts regroupés par pièce du kit ou par effet d'objet : {clé de `classify`: int}. Les valeurs nulles ou négatives
## sont ignorées (un coup absorbé ne compte pas).
static func by_piece(by_tag: Dictionary, cfg: Dictionary) -> Dictionary:
	var out := {}
	for tag: Variant in by_tag:
		var dealt := int(by_tag[tag])
		if dealt <= 0:
			continue
		var key := classify(str(tag), cfg)
		out[key] = int(out.get(key, 0)) + dealt
	return out


## Nom affiché d'une pièce (nom du kit du héros quand il existe, sinon libellé générique).
static func piece_label(key: String, hero: Dictionary) -> String:
	match key:
		"attack", "skill", "ultimate", "passive":
			var piece_name := str((hero.get(key, {}) as Dictionary).get("name", ""))
			return piece_name if piece_name != "" else _t("recap.piece." + key)
		"combos", "reflect":
			return _t("recap.piece." + key)
	return _t("recap.piece.other")


## Premier objet ramassé qui porte l'effet spécial `special` ({} s'il n'y en a pas).
static func item_with_special(picked: Array, special: String) -> Dictionary:
	for item: Variant in picked:
		if item is Dictionary and str((item as Dictionary).get("special", "")) == special:
			return item
	return {}


## Lignes « d'où viennent tes dégâts », de la plus forte à la plus faible :
## [{key, label, damage, share (0-1), kind ("piece" | "item" | "other"), rarity}].
## Au plus `cfg.max_sources` lignes : au-delà, le reste rejoint « Autres coups ». Vide si aucun dégât.
static func sources(by_tag: Dictionary, cfg: Dictionary, hero: Dictionary, picked: Array) -> Array:
	var grouped := by_piece(by_tag, cfg)
	var total := 0
	for key: String in grouped:
		total += int(grouped[key])
	if total <= 0:
		return []
	var rows: Array = []
	for key: String in grouped:
		var row := {"key": key, "damage": int(grouped[key]), "kind": "piece", "rarity": ""}
		if key.begins_with("item:"):
			var item := item_with_special(picked, key.substr(5))
			row["kind"] = "item"
			# « (objet) » : une source d'objet se distingue d'une pièce du kit sans la couleur (accessibilité)
			row["label"] = _t("recap.source_item") % str(item.get("name", _t("recap.piece.item")))
			row["rarity"] = str(item.get("rarity", ""))
		elif key == "other":
			row["kind"] = "other"
			row["label"] = piece_label(key, hero)
		else:
			row["label"] = piece_label(key, hero)
		rows.append(row)
	# « Autres coups » (étiquettes inconnues) est mis de côté : il ferme toujours la liste, une seule fois
	var rest := 0
	for i in range(rows.size() - 1, -1, -1):
		if str(rows[i]["key"]) == "other":
			rest += int(rows[i]["damage"])
			rows.remove_at(i)
	rows.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if int(a["damage"]) != int(b["damage"]):
			return int(a["damage"]) > int(b["damage"])
		return str(a["key"]) < str(b["key"]))   # égalité : ordre stable, indépendant du parcours du dictionnaire
	var limit := maxi(int(cfg.get("max_sources", 6)), 1)
	var room := limit if rest == 0 else limit - 1
	if rows.size() > room:
		room = limit - 1   # le dépassement ouvre la ligne « Autres coups »
		for i in range(room, rows.size()):
			rest += int(rows[i]["damage"])
		rows.resize(room)
	if rest > 0:
		rows.append({"key": "other", "label": _t("recap.piece.other"), "damage": rest, "kind": "other", "rarity": ""})
	for row: Dictionary in rows:
		row["share"] = float(row["damage"]) / float(total)
	return rows


## Pourcentage affiché d'une part (0-1) : arrondi, « < 1 % » plutôt que « 0 % » pour une part non nulle.
static func percent_text(share: float) -> String:
	if share > 0.0 and share < 0.005:
		return _t("recap.percent_tiny")
	return _t("recap.percent") % int(roundf(share * 100.0))


## Objets décisifs (au plus `cfg.max_items`) : [{id, name, rarity, count, reason, share}].
## Ordre : d'abord les objets dont l'apport est MESURÉ et pèse au moins `cfg.min_item_share` des dégâts (effet d'objet :
## ses propres coups ; augment de kit : la part de la pièce qu'il renforce), du plus fort au plus faible ; puis les
## autres, par rareté (Unique d'abord), nombre d'exemplaires, puis ordre de ramassage. `share` = −1 si non mesuré.
static func decisive_items(by_tag: Dictionary, cfg: Dictionary, hero: Dictionary, picked: Array) -> Array:
	var grouped := by_piece(by_tag, cfg)
	var total := 0
	for key: String in grouped:
		total += int(grouped[key])
	var min_share := float(cfg.get("min_item_share", 0.05))
	var by_id := {}
	var order: Array[String] = []
	for item: Variant in picked:
		if not (item is Dictionary):
			continue
		var d := item as Dictionary
		var id := str(d.get("id", ""))
		if id == "":
			continue
		if by_id.has(id):
			by_id[id]["count"] = int(by_id[id]["count"]) + 1
			continue
		order.append(id)
		var row := {"id": id, "name": str(d.get("name", id)), "rarity": str(d.get("rarity", "commun")), "count": 1,
			"share": -1.0, "reason": str(d.get("description", "")), "pick": order.size() - 1,
			# Écran de fin refait (2026-12-10) : raison courte sous le nom, et de quoi choisir l'emblème de l'objet
			# (`levelup_card_art.gd > art_key`)
			"short": str(d.get("description", "")), "hero": str(d.get("hero", "")), "kit": str(d.get("kit", "")),
			"family": str(d.get("family", ""))}
		var special := str(d.get("special", ""))
		var kit := str(d.get("kit", ""))
		if special != "" and grouped.has("item:" + special) and total > 0:
			var dealt := int(grouped["item:" + special])
			row["share"] = float(dealt) / float(total)
			row["reason"] = _t("recap.item_effect") % [dealt, percent_text(row["share"])]
			row["short"] = _t("recap.item_effect_short") % EndScreenModel.group_digits(dealt)
		elif kit != "" and PIECES.has(kit) and grouped.has(kit) and total > 0:
			row["share"] = float(grouped[kit]) / float(total)
			row["reason"] = _t("recap.item_kit") % [piece_label(kit, hero), percent_text(row["share"])]
			row["short"] = _t("recap.item_kit_short") % piece_label(kit, hero)
		by_id[id] = row
	var rows: Array = by_id.values()
	rows.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		var ma := float(a["share"]) >= min_share
		var mb := float(b["share"]) >= min_share
		if ma != mb:
			return ma
		if ma and not is_equal_approx(float(a["share"]), float(b["share"])):
			return float(a["share"]) > float(b["share"])
		var ra := rarity_rank(str(a["rarity"]))
		var rb := rarity_rank(str(b["rarity"]))
		if ra != rb:
			return ra < rb
		if int(a["count"]) != int(b["count"]):
			return int(a["count"]) > int(b["count"])
		return int(a["pick"]) < int(b["pick"]))
	rows.resize(mini(rows.size(), maxi(int(cfg.get("max_items", 3)), 0)))
	for row: Dictionary in rows:
		row.erase("pick")
		if int(row["count"]) > 1:
			row["name"] = _t("recap.item_count") % [str(row["name"]), int(row["count"])]
	return rows


## Rang d'affichage d'une rareté (0 = la plus rare) ; inconnue en dernier.
static func rarity_rank(rarity: String) -> int:
	var i := RARITY_ORDER.find(rarity)
	return i if i >= 0 else RARITY_ORDER.size()


## Récapitulatif complet : {"visible", "sources", "items"}. Invisible sans aucun dégât mesuré (invité réseau, partie
## sans coup porté) : l'écran de fin garde alors sa forme d'avant.
static func build(by_tag: Dictionary, cfg: Dictionary, hero: Dictionary, picked: Array) -> Dictionary:
	var rows := sources(by_tag, cfg, hero, picked)
	return {"visible": not rows.is_empty(), "sources": rows,
		"items": decisive_items(by_tag, cfg, hero, picked) if not rows.is_empty() else []}
