extends RefCounted
## Cartes proposées au lancement d'une partie (`assets/data/arena_maps.json`, 2026-11-25). Logique pure : les données
## entrent, une carte (scène, textes, réglages de l'arène) sort.
##
## Exemple :
##   var maps := GameData.get_domain("arena_maps")
##   MapCatalog.scene(maps, "radome")          # "res://src/levels/radome/radome_arena.tscn"
##   MapCatalog.arena_cfg(waves_cfg, maps, "radome")["arena_radius"]   # 28.5

## Identifiants dans l'ordre d'affichage (`order`, sinon ordre des clés).
static func ids(maps: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var all: Dictionary = maps.get("maps", {})
	for id: Variant in maps.get("order", all.keys()):
		if all.has(str(id)):
			out.append(str(id))
	return out


## Carte connue, sinon la carte par défaut (`default`, sinon la première). Une carte décrite dans `maps` mais absente
## de `order` (carte cachée du menu, ex. « debordement », arène du PvP) reste connue : elle se lance, sans être proposée.
static func resolve(maps: Dictionary, id: String) -> String:
	var known := ids(maps)
	if known.has(id) or (id != "" and (maps.get("maps", {}) as Dictionary).has(id)):
		return id
	var fallback := str(maps.get("default", ""))
	return fallback if known.has(fallback) else (known[0] if not known.is_empty() else "")


static func entry(maps: Dictionary, id: String) -> Dictionary:
	return (maps.get("maps", {}) as Dictionary).get(resolve(maps, id), {})


## Scène de partie de la carte.
static func scene(maps: Dictionary, id: String) -> String:
	return str(entry(maps, id).get("scene", "res://src/levels/arena/arena.tscn"))


## Moment de la journée de la carte : « day », « dusk » (crépuscule, Radôme depuis le 2026-12-14) ou « night »
## (champ `time`, « night » s'il manque ou s'il est inconnu). Il choisit l'éclairage de la Cour (`arena_look.gd`) et
## l'étiquette `map.time.<moment>`. Exemple : `MapCatalog.time_of_day(maps, "cour_jour")` → "day".
static func time_of_day(maps: Dictionary, id: String) -> String:
	var t := str(entry(maps, id).get("time", "night"))
	return t if t in ["day", "dusk"] else "night"


## Carte jouée en coop en ligne : la carte demandée si elle y est proposée, sinon la carte par défaut.
static func online_id(maps: Dictionary, id: String) -> String:
	var wanted := resolve(maps, id)
	return wanted if bool(entry(maps, wanted).get("online", false)) else resolve(maps, str(maps.get("default", "")))


## Réglages de vagues (`arena_waves`, déjà adaptés à la difficulté) avec ceux de l'arène de la carte par-dessus.
## Copie : le dictionnaire des données reste intact.
static func arena_cfg(waves_cfg: Dictionary, maps: Dictionary, id: String) -> Dictionary:
	var out := waves_cfg.duplicate()
	var overrides: Dictionary = entry(maps, id).get("arena_overrides", {})
	for k: String in overrides:
		out[k] = overrides[k]
	out["map"] = resolve(maps, id)
	return out


## Réverbération de la carte (`maps.<id>.reverb`, audit point 65, 2026-12-04) : room_size, damping, wet… recopiés sur
## l'effet du bus Effets par `Audio.set_arena_reverb` au chargement de l'arène. {} si la carte n'en déclare pas (sèche).
## Exemple : `MapCatalog.reverb(maps, "radome")["room_size"]` → 0.8.
static func reverb(maps: Dictionary, id: String) -> Dictionary:
	var r: Variant = entry(maps, id).get("reverb", {})
	return (r as Dictionary).duplicate() if r is Dictionary else {}


## Boucle d'ambiance de la carte (`maps.<id>.ambience`, audit AAA 2026-12-09 constat 15) : nom d'un événement de
## audio.json joué par `Audio.play_ambience` au chargement de l'arène. "" si la carte n'en déclare pas.
## Exemple : `MapCatalog.ambience(maps, "fonderie")` → "amb_fonderie".
static func ambience(maps: Dictionary, id: String) -> String:
	return str(entry(maps, id).get("ambience", ""))


## Couleur des filets du HUD de la carte (`maps.<id>.ui_line`, DA globale du 2026-12-14, choix D) : le froid de la
## paire de lumière de l'arène, pour que l'interface parle la langue du lieu. `fallback` si la carte n'en déclare pas
## ou si la couleur est illisible. Pure. Exemple : `MapCatalog.ui_line(maps, "fonderie", Color.CYAN)` → #D8E4F0.
static func ui_line(maps: Dictionary, id: String, fallback: Color) -> Color:
	var hex := str(entry(maps, id).get("ui_line", ""))
	return Color.html(hex) if hex != "" and Color.html_is_valid(hex) else fallback
