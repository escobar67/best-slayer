extends RefCounted
## Transformations de build (GDD Objets & raretés R14, R15, F5) — logique pure sur `loot_items.json` > `transformations`.
## - Famille : `threshold` exemplaires d'objets d'une même famille (ex. 3 × puissance) → transformation de la famille.
## - Éveil : `awakening_threshold` augments de kit du héros (objets `hero` + `kit`) → transformation propre au héros.
## Une transformation n'est gagnée qu'une fois par partie. Ses stats suivent le format d'un objet (source
## `transfo:<id>`), son `special` ajoute 1 au compteur de l'effet comme un objet.
##
##   Transformations.reached(picked_items, "breche", catalog)  → [{id, kind, family, name, sub, color, stats, special}]
##   Transformations.card_progress(picked_items, "breche", item, catalog) → ligne de carte d'offre (ou {})

const KIND_FAMILY := "family"
const KIND_AWAKENING := "awakening"
## Préfixe de la source des modificateurs d'une transformation (StatBlock).
const SOURCE_PREFIX := "transfo:"


static func config(catalog: Dictionary) -> Dictionary:
	return catalog.get("transformations", {})


static func threshold(catalog: Dictionary) -> int:
	return maxi(int(config(catalog).get("threshold", 3)), 1)


static func awakening_threshold(catalog: Dictionary) -> int:
	return maxi(int(config(catalog).get("awakening_threshold", 3)), 1)


## Exemplaires possédés par famille (les objets sans famille, comme les Uniques, ne comptent pas).
static func family_counts(picked: Array) -> Dictionary:
	var out := {}
	for item: Variant in picked:
		if not item is Dictionary:
			continue
		var family := str((item as Dictionary).get("family", ""))
		if family == "" or is_kit_item(item, ""):
			continue
		out[family] = int(out.get(family, 0)) + 1
	return out


## Vrai pour un augment de kit (`hero` + `kit`) ; si `hero_id` n'est pas vide, seulement ceux de ce héros.
static func is_kit_item(item: Dictionary, hero_id: String) -> bool:
	if not item.has("hero") or str(item.get("kit", "")) == "":
		return false
	return hero_id == "" or str(item["hero"]) == hero_id


## Augments de kit DIFFÉRENTS du héros possédés (R15 : trois augments, pas trois exemplaires du même).
static func kit_count(picked: Array, hero_id: String) -> int:
	var ids := {}
	for item: Variant in picked:
		if item is Dictionary and is_kit_item(item, hero_id):
			ids[str((item as Dictionary).get("id", ""))] = true
	return ids.size()


## Transformation de la famille `family` ({} si aucune), complétée de son type et de sa famille.
static func family_def(catalog: Dictionary, family: String) -> Dictionary:
	var def: Dictionary = (config(catalog).get("families", {}) as Dictionary).get(family, {})
	if def.is_empty():
		return {}
	var out := def.duplicate(true)
	out["kind"] = KIND_FAMILY
	out["family"] = family
	return out


## Éveil du héros ({} si aucun).
static func awakening_def(catalog: Dictionary, hero_id: String) -> Dictionary:
	var def: Dictionary = (config(catalog).get("awakenings", {}) as Dictionary).get(hero_id, {})
	if def.is_empty():
		return {}
	var out := def.duplicate(true)
	out["kind"] = KIND_AWAKENING
	out["family"] = ""
	return out


## Transformations atteintes par l'inventaire `picked`, dans un ordre stable (familles triées, puis Éveil).
static func reached(picked: Array, hero_id: String, catalog: Dictionary) -> Array:
	var out: Array = []
	var counts := family_counts(picked)
	var families: Array = (config(catalog).get("families", {}) as Dictionary).keys()
	families.sort()
	for family: String in families:
		if int(counts.get(family, 0)) >= threshold(catalog):
			out.append(family_def(catalog, family))
	if kit_count(picked, hero_id) >= awakening_threshold(catalog):
		var awakening := awakening_def(catalog, hero_id)
		if not awakening.is_empty():
			out.append(awakening)
	return out


## Transformations atteintes dans `after` mais pas dans `before` (identifiants déjà gagnés).
static func newly_reached(picked: Array, hero_id: String, catalog: Dictionary, gained: Array) -> Array:
	return reached(picked, hero_id, catalog).filter(func(t: Dictionary) -> bool: return not gained.has(str(t.get("id", ""))))


## Source StatBlock des modificateurs de la transformation : `transfo:<id>`.
static func source(t: Dictionary) -> String:
	return SOURCE_PREFIX + str(t.get("id", "?"))


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Ligne de progression d'une carte d'offre (R14) : {text, color, completes} ; {} si l'objet ne mène à rien.
## Exemples : « Puissance 2/3 → Bourreau », « Puissance 3/3 → TRANSFORMATION : Bourreau ! », « Bourreau ✓ ».
static func card_progress(picked: Array, hero_id: String, item: Dictionary, catalog: Dictionary) -> Dictionary:
	var def := {}
	var have := 0
	var need := 1
	var label := ""
	if is_kit_item(item, hero_id):
		def = awakening_def(catalog, hero_id)
		have = kit_count(picked, hero_id)
		need = awakening_threshold(catalog)
		label = _t("Éveil")
	else:
		var family := str(item.get("family", ""))
		if family == "":
			return {}
		def = family_def(catalog, family)
		have = int(family_counts(picked).get(family, 0))
		need = threshold(catalog)
		label = str((catalog.get("family_labels", {}) as Dictionary).get(family, family.capitalize()))
	if def.is_empty():
		return {}
	var name := str(def.get("name", "?"))
	var color := Color(str(def.get("color", "#ffffff")))
	if have >= need:
		return {"text": "%s ✓" % name, "color": color, "completes": false}
	var after := have + 1
	if after >= need:
		return {"text": _t("%s %d/%d → TRANSFORMATION : %s !") % [label, after, need, name], "color": color, "completes": true}
	return {"text": "%s %d/%d → %s" % [label, after, need, name], "color": color, "completes": false}
