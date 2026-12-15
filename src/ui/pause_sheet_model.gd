extends RefCounted
## Fiche du héros dans l'écran de pause v3 (maquette validée par Juan David le 2026-12-14), logique pure : bandeau
## des stats clés (vie, dégâts, vitesse, recharge des compétences), objets et augments de kit séparés, bilan de la
## partie. Aucune dépendance à la scène : tout arrive en paramètres ; les libellés passent par tr (ADR-0014).
## Exemple : `PauseSheetModel.stat_band(player.stat_block, 54.0, 100.0)` →
##   [{key: "health", value: "54", max: "100", ratio: 0.54}, {key: "damage", value: "+24 %"}, …]

const HudModel := preload("res://src/ui/hud_model.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const Loc := preload("res://src/core/loc.gd")


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Écart en pourcentage signé d'un multiplicateur : 1,24 → « +24 % », 0,92 → « −8 % », 1 → « 0 % ».
static func signed_percent(mult: float) -> String:
	var p := roundi((mult - 1.0) * 100.0)
	var sign := "+" if p > 0 else ("−" if p < 0 else "")
	return sign + str(absi(p)) + Loc.percent_sign()


## Bandeau des stats clés. `block` : bloc de stats du héros (`get_stat`, `has_stat`) ; null → multiplicateurs neutres.
## La recharge affiche l'écart de durée : un multiplicateur de recharge 0,92 se lit « −8 % ».
static func stat_band(block: Object, health: float, max_health: float) -> Array:
	var out: Array = [{"key": "health", "label": _t("pause.sheet.health"), "value": str(roundi(health)), "max": str(roundi(max_health)),
		"ratio": clampf(health / maxf(max_health, 1.0), 0.0, 1.0)}]
	for row: Array in [["damage", "pause.sheet.damage", &"damage_mult"], ["speed", "pause.sheet.speed", &"move_speed_mult"],
			["cooldown", "pause.sheet.cooldown", &"skill_cooldown_mult"]]:
		var v := 1.0
		if block != null and block.call("has_stat", row[2]):
			v = float(block.call("get_stat", row[2]))
		out.append({"key": row[0], "label": _t(str(row[1])), "value": signed_percent(v)})
	return out


## Objets ramassés regroupés (voir `HudModel.group_items`), séparés en {"items": objets, "augments": augments de
## kit}. Chaque entrée garde {id, name, rarity, count, description} et ajoute `item` (fiche brute, pour l'emblème).
static func split_items(picked: Array) -> Dictionary:
	var kit_ids := {}
	var raw := {}
	for item: Dictionary in picked:
		var id := str(item.get("id", ""))
		raw[id] = item
		if LootOffer.is_kit_item(item):
			kit_ids[id] = true
	var items: Array = []
	var augments: Array = []
	for it: Dictionary in HudModel.group_items(picked):
		it["item"] = raw.get(it["id"], {})
		(augments if kit_ids.has(it["id"]) else items).append(it)
	return {"items": items, "augments": augments}


## Bilan de la partie en quatre tuiles : éliminations, or gagné, dégâts subis, dégâts infligés (nombres groupés).
static func run_tiles(kills: int, gold: int, taken: int, dealt: int) -> Array:
	return [{"label": _t("pause.sheet.kills"), "value": group_digits(kills)},
		{"label": _t("pause.sheet.gold"), "value": group_digits(gold)},
		{"label": _t("pause.sheet.taken"), "value": group_digits(taken)},
		{"label": _t("pause.sheet.dealt"), "value": group_digits(dealt)}]


## 18420 → « 18 420 » (espace fine insécable en français).
static func group_digits(n: int) -> String:
	var s := str(absi(n))
	var out := ""
	while s.length() > 3:
		out = " " + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return ("-" if n < 0 else "") + s + out
