extends RefCounted
## Fiche de sélection d'un héros (écran de lancement, 2026-11-15) : ce que l'écran affiche à droite du modèle 3D.
## Données pures, sans nœud : nom et rôle (fiche JSON du héros), style de combat, présentation et une ligne par pièce
## du kit (textes dans `assets/i18n/fr.po`, clés `hero.<id>.*`), prise en main (`selection.difficulty`, 1 à 3) et
## barres de stats rapportées au maximum du roster (le plus robuste remplit sa barre).

const Roster := preload("res://src/gameplay/player/hero_roster.gd")

## Pièces du kit dans l'ordre d'affichage.
const KIT := ["attack", "skill", "passive", "ultimate"]
## Stats montrées en barres : clé dans `stats` de la fiche JSON.
const STATS := ["max_health", "move_speed", "armor"]


## Fiche affichable du héros `id` (id inconnu : le Fantassin, comme partout ailleurs).
## { id, name, role, style_key, pitch_key, difficulty (1..3), difficulty_key,
##   stats: [{key, label_key, value, ratio}], kit: [{piece, label_key, name, desc_key}] }
static func sheet(id: String) -> Dictionary:
	var hero_id := Roster.valid_id(id)
	var data := Roster.data(hero_id)
	var selection: Dictionary = data.get("selection", {})
	var level := clampi(int(selection.get("difficulty", 1)), 1, 3)
	var out := {
		"id": hero_id,
		"name": str(data.get("name", hero_id)),
		"role": str(data.get("role", "")),
		"style_key": "hero.%s.style" % hero_id,
		"pitch_key": "hero.%s.pitch" % hero_id,
		"difficulty": level,
		"difficulty_key": "hero.difficulty.%d" % level,
		"stats": [],
		"kit": [],
	}
	var maxima := roster_maxima()
	var stats: Dictionary = data.get("stats", {})
	for key: String in STATS:
		var value := float(stats.get(key, 0.0))
		var top := float(maxima.get(key, 0.0))
		(out["stats"] as Array).append({"key": key, "label_key": "hero.stat.%s" % key, "value": value,
				"ratio": clampf(value / top, 0.0, 1.0) if top > 0.0 else 0.0})
	for piece: String in KIT:
		var part: Dictionary = data.get(piece, {})
		(out["kit"] as Array).append({"piece": piece, "label_key": "hero.kit.%s" % piece,
				"name": str(part.get("name", "")), "desc_key": "hero.%s.%s" % [hero_id, piece]})
	return out


## Plus grande valeur de chaque stat affichée parmi les héros du roster.
static func roster_maxima() -> Dictionary:
	var out := {}
	for hero_id: String in Roster.IDS:
		var stats: Dictionary = Roster.data(hero_id).get("stats", {})
		for key: String in STATS:
			out[key] = maxf(float(out.get(key, 0.0)), float(stats.get(key, 0.0)))
	return out


## Toutes les clés de traduction qu'utilise la fiche du héros (pour vérifier qu'aucune ne manque).
static func text_keys(id: String) -> Array[String]:
	var s := sheet(id)
	var keys: Array[String] = [s["style_key"], s["pitch_key"], s["difficulty_key"]]
	for row: Dictionary in s["stats"]:
		keys.append(row["label_key"])
	for row: Dictionary in s["kit"]:
		keys.append(row["label_key"])
		keys.append(row["desc_key"])
	return keys
