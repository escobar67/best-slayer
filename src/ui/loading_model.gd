extends RefCounted
## Écran de chargement du lancement de partie (GDD Menus & hub R11) : la logique, sans nœud ni écran.
## Étapes : « load » (la scène de l'arène se charge en arrière-plan, progression réelle du moteur), « build » (la scène
## est posée et construit son décor : pas de mesure possible, la barre avance par paliers), « wait » (partie en ligne :
## on attend les autres joueurs), « ready » (terminé, l'écran s'efface). Réglages : `hud.json` > `loading_screen`.
##
## Exemple : LoadingModel.shown_progress("load", 0.5, 0.8) → 0.4 ; LoadingModel.can_close(2.0, 1.6, 4, 4) → true.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")

const STAGE_LOAD := "load"
const STAGE_BUILD := "build"
const STAGE_WAIT := "wait"
const STAGE_READY := "ready"
const STAGES := [STAGE_LOAD, STAGE_BUILD, STAGE_WAIT, STAGE_READY]

## Part de la barre pour la mise en place du décor, une fois la scène chargée (le reste de la part de chargement).
const BUILD_FRACTION := 0.55


## Réglages par défaut si `hud.json` ne les donne pas (jamais utilisés avec les données du jeu).
static func defaults() -> Dictionary:
	return {"min_show_s": 1.6, "fade_in_s": 0.2, "fade_out_s": 0.45, "settle_frames": 4, "load_share": 0.8,
			"tip_seconds": 5.0, "tip_count": 9, "max_show_s": 120.0}


## Réglages lus dans le domaine `hud` (`GameData.get_domain("hud")`), complétés par les valeurs par défaut.
static func config(hud: Dictionary) -> Dictionary:
	var out := defaults()
	var cfg: Dictionary = hud.get("loading_screen", {})
	for key: String in out:
		if cfg.has(key):
			out[key] = cfg[key]
	return out


## Part de la barre (0 à 1) montrée à l'étape `stage`. `raw` = progression du moteur (0 à 1) pendant « load » ;
## `load_share` = part de la barre réservée au chargement (le reste est la mise en place). Jamais en arrière quand
## on passe d'une étape à la suivante.
static func shown_progress(stage: String, raw: float, load_share: float) -> float:
	var share := clampf(load_share, 0.05, 0.95)
	match stage:
		STAGE_LOAD:
			return clampf(raw, 0.0, 1.0) * share
		STAGE_BUILD, STAGE_WAIT:
			return share + (1.0 - share) * BUILD_FRACTION
		STAGE_READY:
			return 1.0
	return 0.0


## Clé de traduction du texte de l'étape.
static func stage_key(stage: String) -> String:
	return "loading.stage.%s" % (stage if STAGES.has(stage) else STAGE_LOAD)


## L'écran peut s'effacer : la partie est prête, il est resté assez longtemps pour se lire, et la scène a eu quelques
## images pour s'installer (le premier rendu de l'arène est le plus lourd).
static func can_close(elapsed: float, min_show: float, settled_frames: int, settle_needed: int) -> bool:
	return elapsed >= min_show and settled_frames >= settle_needed


## Astuce suivante (1 à `count`), en tournant. `current` = 0 : première astuce tirée par `start` (pur : le hasard
## cosmétique est choisi par l'appelant).
static func next_tip(current: int, count: int, start := 1) -> int:
	if count <= 0:
		return 0
	if current < 1:
		return clampi(start, 1, count)
	return current % count + 1


## Clés de l'astuce et de la phrase qui l'accompagne (même numéro).
static func tip_keys(index: int) -> Dictionary:
	return {"tip": "loading.tip.%d" % index, "quip": "loading.quip.%d" % index}


## Joueurs à montrer : `players` = [{slot, hero_id, ...}] (partie en ligne) ; vide = solo, un seul joueur au héros
## `solo_hero`. Chaque entrée : {slot, hero_id, name, role, color, me}. `my_slot` = 0 : personne n'est « toi » marqué.
static func cards(players: Array, solo_hero: String, my_slot: int, waves: Dictionary) -> Array[Dictionary]:
	var source: Array = players
	if source.is_empty():
		source = [{"slot": 1, "hero_id": solo_hero}]
	var out: Array[Dictionary] = []
	for p: Variant in source:
		if typeof(p) != TYPE_DICTIONARY:
			continue
		var slot := int((p as Dictionary).get("slot", out.size() + 1))
		var hero_id := Roster.valid_id(str((p as Dictionary).get("hero_id", "fantassin")))
		var data := Roster.data(hero_id)
		out.append({"slot": slot, "hero_id": hero_id, "name": str(data.get("name", hero_id)),
				"role": str(data.get("role", "")), "color": Roster.COLORS.get(hero_id, Color.WHITE),
				"slot_color": PlayerColors.of(slot, waves), "me": my_slot > 0 and slot == my_slot})
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
	return out
