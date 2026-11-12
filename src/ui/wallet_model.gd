extends RefCounted
## Modèle pur des compteurs de ressources (GDD Monnaies & matériaux n° 20, « UI Requirements ») :
## quelles ressources montrer dans la barre compacte du HUD, et les lignes de détail de la fiche Tab.
## Données : `currencies.json` (libellé, couleur, plafond, usage, `hud_always`).


## Lignes de toutes les ressources, dans l'ordre des données. Chaque ligne :
## {"id", "label", "usage", "icon", "color": Color, "amount": int, "cap": int, "rare": bool, "at_cap": bool,
##  "compact": bool} — `compact` : visible dans la barre compacte (ressource détenue ou listée dans `hud_always`).
static func rows(config: Dictionary, amounts: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var resources: Dictionary = config.get("resources", {})
	var always: Array = config.get("hud_always", [])
	for key: Variant in config.get("order", []):
		var id := str(key)
		if not resources.has(id):
			continue
		var info: Dictionary = resources[id]
		var held := int(amounts.get(id, 0))
		var cap := int(info.get("cap", 0))
		out.append({"id": id, "label": str(info.get("label", id)), "usage": str(info.get("usage", "")),
			"icon": str(info.get("icon", "")), "color": Color(str(info.get("color", "#ffffff"))),
			"amount": held, "cap": cap, "rare": bool(info.get("rare", false)), "at_cap": cap > 0 and held >= cap,
			"compact": held > 0 or always.has(id)})
	return out


## Ressources rares présentes dans un gain (déclenchent le petit effet du HUD).
static func rare_gains(config: Dictionary, gains: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var resources: Dictionary = config.get("resources", {})
	for key: Variant in gains:
		var id := str(key)
		if int(gains[key]) > 0 and bool((resources.get(id, {}) as Dictionary).get("rare", false)):
			out.append(id)
	return out
