extends RefCounted
## Logique pure de la musique adaptative (GDD Sons & musique R9, F1, CA-05 ; ADR-0013). Aucune dépendance au moteur.
## À partir de l'état de la partie, calcule le thème (hub, arène ou un thème par boss), l'intensité I (F1) et le
## volume cible (0..1) des 3 couches : 0 = base (toujours), 1 = percussions (I ≥ 0,35), 2 = cuivres/chœurs (I ≥ 0,7).
## Réglages : `audio.json` → `music` (valeurs par défaut ci-dessous si absentes).
##
## Exemple :
##   var i := MusicModel.intensity(20, 30, 0.5, 10)          # 0,58 (CA-05)
##   var t := MusicModel.targets("WAVE", i, "", false)        # {"theme": "arena", "layers": [1, 1, 0]}

const ARENA_THEME := "arena"
const HUB_THEME := "hub"
const BOSS_THEMES := {
	"contremaitre": "boss_contremaitre",
	"grand_recycleur": "boss_grand_recycleur",
	"mere_crachat": "boss_mere_crachat",
}
const LAYER_COUNT := 3
const MUSIC_DIR := "res://assets/audio/music/"
const EXTENSIONS: Array[String] = ["ogg", "wav"]

## Réglages par défaut (GDD Tuning Knobs) — remplacés par `audio.json` → `music` via `configure()`.
const DEFAULTS := {
	"weights": [0.5, 0.3, 0.2],      # ennemis vivants, PV manquants, avancée des vagues
	"wave_full": 20,                 # vague à partir de laquelle le terme « vague » est plein
	"thresholds": [0.35, 0.7],       # percussions, cuivres/chœurs
	"smoothing_s": 2.0,              # lissage de I
	"layer_fade_s": 1.5,             # fondu d'une couche
	"theme_fade_s": 2.0,             # fondu d'un thème à l'autre (boss)
	"menu_layers": [0.8, 0.0, 0.0],  # hub / menus : base seule
	"break_layers": [1.0, 0.25, 0.0],
	"match_theme": "",
	"low_health_ratio": 0.2,
	"low_health_db": -27.0,
}

static var _cfg := DEFAULTS.duplicate(true)


## Applique les réglages de `audio.json` → `music` (clés absentes : valeurs par défaut).
static func configure(music_cfg: Dictionary) -> void:
	_cfg = DEFAULTS.duplicate(true)
	for k: String in music_cfg:
		_cfg[k] = music_cfg[k]


static func setting(key: String) -> Variant:
	return _cfg.get(key, DEFAULTS.get(key))


## F1 : I = clamp(w0 × vivants / max_alive + w1 × (1 − PV/PV_max) + w2 × min(vague / wave_full, 1), 0, 1).
static func intensity(alive: int, max_alive: int, hp_ratio: float, wave: int) -> float:
	var w: Array = setting("weights")
	var crowd := float(alive) / float(max_alive) if max_alive > 0 else 0.0
	var hurt := 1.0 - clampf(hp_ratio, 0.0, 1.0)
	var progress := minf(float(wave) / maxf(float(setting("wave_full")), 1.0), 1.0)
	return clampf(float(w[0]) * clampf(crowd, 0.0, 1.0) + float(w[1]) * hurt + float(w[2]) * progress, 0.0, 1.0)


## Lissage de I sur `smoothing_s` (rapprochement exponentiel, indépendant de la cadence d'images).
static func smooth(current: float, target: float, dt: float) -> float:
	var tau := maxf(float(setting("smoothing_s")), 0.001)
	return current + (target - current) * (1.0 - exp(-dt / tau))


## Couches à partir de l'intensité : base toujours, percussions à I ≥ seuil 1, cuivres/chœurs à I ≥ seuil 2.
static func layers_for(i: float) -> Array:
	var t: Array = setting("thresholds")
	return [1.0, 1.0 if i >= float(t[0]) else 0.0, 1.0 if i >= float(t[1]) else 0.0]


static func theme_for(phase: String, boss_id: String) -> String:
	if phase == "BOSS" and BOSS_THEMES.has(boss_id):
		return BOSS_THEMES[boss_id]
	return ARENA_THEME


static func all_themes() -> Array:
	var out: Array = [ARENA_THEME]
	out.append_array(BOSS_THEMES.values())
	return out


## Chemin d'une couche (`<thème>_<couche>.<ext>`), contrat de l'ADR-0013.
static func layer_path(theme: String, layer: int, ext: String = "wav") -> String:
	return "%s%s_%d.%s" % [MUSIC_DIR, theme, layer, ext]


## Fichiers d'un thème : {"mode": "layers"|"single"|"none", "files": Array[String]}.
## « layers » si les 3 couches existent (OGG préféré au WAV) ; sinon « single » si `<thème>.ogg|wav` existe (piste
## unique, jouée seule) ; sinon « none » (le service se replie sur un autre thème ou se tait proprement).
## `exists` : Callable(path) -> bool (ResourceLoader.exists en jeu, injecté pour les tests).
static func resolve_files(theme: String, exists: Callable) -> Dictionary:
	var layers: Array[String] = []
	for i in LAYER_COUNT:
		for ext in EXTENSIONS:
			var p := layer_path(theme, i, ext)
			if exists.call(p):
				layers.append(p)
				break
	if layers.size() == LAYER_COUNT:
		return {"mode": "layers", "files": layers}
	for ext in EXTENSIONS:
		var single := "%s%s.%s" % [MUSIC_DIR, theme, ext]
		if exists.call(single):
			return {"mode": "single", "files": [single]}
	return {"mode": "none", "files": []}


## Volume d'une piste unique : celui de la couche la plus forte (elle porte toute la musique).
static func single_volume(layers: Array) -> float:
	var v := 0.0
	for l in layers:
		v = maxf(v, float(l))
	return v


## phase : "PREP"|"WAVE"|"BREAK"|"BOSS"|"OVER"|"MENU". `i` : intensité lissée (F1).
## Renvoie {"theme": String, "layers": Array[float]}.
static func targets(phase: String, i: float, boss_id: String = "", hero_dead: bool = false) -> Dictionary:
	var l := layers_for(i)
	match phase:
		"MENU":
			return {"theme": HUB_THEME, "layers": (setting("menu_layers") as Array).duplicate()}
		"PREP":
			l = [1.0, 0.0, 0.0]
		"BREAK":
			l = (setting("break_layers") as Array).duplicate()
		"BOSS":
			l = [1.0, 1.0, 1.0]
		"OVER":
			l = [0.0, 0.0, 0.0]
	if hero_dead:
		l[2] = 0.0
		l[1] = minf(float(l[1]), 0.4)
	return {"theme": theme_for(phase, boss_id), "layers": l}


## Rapproche `current` de `target` à vitesse constante : un fondu complet (0 → 1) dure `fade_s`.
static func step_volume(current: float, target: float, dt: float, fade_s: float = -1.0) -> float:
	var f := fade_s if fade_s > 0.0 else float(setting("layer_fade_s"))
	var rate := 1.0 / maxf(f, 0.001)
	if target > current:
		return minf(current + rate * dt, target)
	return maxf(current - rate * dt, target)
