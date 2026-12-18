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
	"astrarique": "boss_astrarique",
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
	"boss_layers": {"intro": [1.0, 0.0, 0.0], "first": [1.0, 1.0, 0.0], "last": [1.0, 1.0, 1.0]},
	"low_health_ratio": 0.2,
	"low_health_db": -27.0,
	"boss_local_fallback": "combat_contremaitre",  # piste locale d'un boss sans thème à lui (jamais de musique générée)
	"bar_sync": true,                # fondus calés sur la prochaine mesure (audit point 66)
	"bpm": 120.0,                    # tempo par défaut d'un thème absent de `tempo`
	"beats_per_bar": 4,              # temps par mesure par défaut (4/4)
	"tempo": {},                     # thème -> {"bpm", "beats_per_bar"} ; bpm 0 = pas de calage
	"end_themes": {"victory": "victory", "defeat": "defeat"},  # piste jouée une fois en fin de partie
	"theme_gain_db": {},             # thème (local : "local_<nom>") -> correction en dB ; absent = 0
	"arena_themes": {},              # carte (map_id) -> thèmes de combat joués à tour de rôle ; absente = `arena`
	"arena_rotate_waves": 2,         # vagues par thème avant de passer au suivant de la liste de la carte
	# Débordement (PvP, lot 8) : poids de l'intensité, volume de base au calme, couches pendant le boss commun
	"pvp": {"pressure": 0.6, "enemy_share": 0.6, "breach": 0.25, "hurt": 0.15, "sudden": 0.75, "calm_volume": 0.55,
		"boss_layers": [1.0, 1.0, 1.0]},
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


## Thème du moment : celui du boss pendant son combat s'il en a un, sinon le thème de combat de la carte
## (`arena_theme`). Sans carte (Débordement, tests), `arena`.
static func theme_for(phase: String, boss_id: String, map_id := "", wave := 0) -> String:
	if phase == "BOSS" and BOSS_THEMES.has(boss_id):
		return BOSS_THEMES[boss_id]
	return arena_theme(map_id, wave, phase)


## Thème de combat d'une carte (2026-12-18, « une partie ne joue qu'un thème ») : liste `arena_themes.<map_id>`,
## parcourue à tour de rôle toutes les `arena_rotate_waves` vagues ; carte absente ou liste vide : `arena`.
## Déterministe (aucun hasard) : le même numéro de vague donne le même thème chez l'hôte et l'invité.
## Hors vague (préparation, pause, boss), on compte la vague QUI VIENT : le changement tombe au début de la pause,
## au calme, jamais en plein combat, et un boss sans thème garde la piste de la pause qui le précède.
## Exemple (fonderie : [a, b], 2 vagues) : vagues 1-2 → a, 3-4 → b, 5-6 → a ; pause après la vague 2 → b.
static func arena_theme(map_id: String, wave: int, phase := "WAVE") -> String:
	var table: Dictionary = setting("arena_themes") if setting("arena_themes") is Dictionary else {}
	var list: Array = table.get(map_id, []) if table.get(map_id, []) is Array else []
	if list.is_empty():
		return ARENA_THEME
	var n := wave if phase == "WAVE" else wave + 1
	var every := maxi(int(setting("arena_rotate_waves")), 1)
	var idx := ((maxi(n, 1) - 1) / every) % list.size()
	var theme := str(list[idx]).strip_edges()
	return theme if theme != "" else ARENA_THEME


## Tous les thèmes publiés connus : arène, boss et thèmes de combat des cartes (sans doublon).
static func all_themes() -> Array:
	var out: Array = [ARENA_THEME]
	out.append_array(BOSS_THEMES.values())
	var table: Dictionary = setting("arena_themes") if setting("arena_themes") is Dictionary else {}
	for map_id: String in table:
		for t: Variant in (table[map_id] if table[map_id] is Array else []):
			if not out.has(str(t)):
				out.append(str(t))
	return out


## Pistes locales (dossier de musique de Juan David) à essayer, dans l'ordre, pendant un combat de boss :
## `combat_final` pour le boss final, puis `combat_<boss>`, puis la piste de repli `boss_local_fallback`
## (retour de Juan David, 2026-12-10 : un vrai thème de boss plutôt qu'une boucle générée). Pure.
## Exemple : boss_local_themes("mere_crachat", false) → ["combat_mere_crachat", "combat_contremaitre"]
static func boss_local_themes(boss_id: String, is_final: bool) -> Array:
	var out: Array = []
	if is_final:
		out.append("combat_final")
	out.append("combat_" + boss_id)
	var fallback := str(setting("boss_local_fallback")).strip_edges()
	if fallback != "" and not out.has(fallback):
		out.append(fallback)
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
## `map_id` / `wave` : carte et vague en cours, pour le thème de combat de la carte (`arena_theme`).
## Renvoie {"theme": String, "layers": Array[float]}.
static func targets(phase: String, i: float, boss_id: String = "", hero_dead: bool = false, map_id := "",
		wave := 0) -> Dictionary:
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
	return {"theme": theme_for(phase, boss_id, map_id, wave), "layers": l}


## Rapproche `current` de `target` à vitesse constante : un fondu complet (0 → 1) dure `fade_s`.
static func step_volume(current: float, target: float, dt: float, fade_s: float = -1.0) -> float:
	var f := fade_s if fade_s > 0.0 else float(setting("layer_fade_s"))
	var rate := 1.0 / maxf(f, 0.001)
	if target > current:
		return minf(current + rate * dt, target)
	return maxf(current - rate * dt, target)


## Couches d'un thème de boss selon le moment du combat (boss épiques, 2026-12-03 ; `audio.json > music >
## boss_layers`) : pendant l'entrée, la base seule ; puis `first` en phase 1 et `last` à la dernière phase, les phases
## intermédiaires à mi-chemin. Héros local mort : mêmes réductions que `targets`.
##   MusicModel.boss_layers(false, 2, 2, false)   # [1, 1, 1]
static func boss_layers(intro: bool, phase: int, phase_count: int, hero_dead := false) -> Array:
	var cfg: Dictionary = setting("boss_layers") if setting("boss_layers") is Dictionary else {}
	var l: Array
	if intro:
		l = (cfg.get("intro", [1.0, 0.0, 0.0]) as Array).duplicate()
	else:
		var first: Array = cfg.get("first", [1.0, 1.0, 0.0])
		var last: Array = cfg.get("last", [1.0, 1.0, 1.0])
		var k := 1.0 if phase_count <= 1 else clampf(float(phase - 1) / float(phase_count - 1), 0.0, 1.0)
		l = []
		for i in LAYER_COUNT:
			l.append(lerpf(float(first[i]), float(last[i]), k))
	if hero_dead:
		l[2] = 0.0
		l[1] = minf(float(l[1]), 0.4)
	return l


## Phase d'un boss lue sur sa vie (x = phase courante, y = nombre de phases) : un seuil `t` de ]0, 1[ est franchi quand
## la vie relative est ≤ t. Fonctionne aussi chez l'invité, qui ne reçoit que la vie.
##   MusicModel.boss_phase_of(0.4, [0.66, 0.33])   # Vector2i(2, 3)
static func boss_phase_of(health_ratio: float, thresholds: Array) -> Vector2i:
	var count := 1
	var passed := 0
	for t in thresholds:
		var f := float(t)
		if f > 0.0 and f < 1.0:
			count += 1
			if health_ratio <= f + 0.0005:
				passed += 1
	return Vector2i(passed + 1, count)


## Tempo d'un thème (audit point 66, 2026-12-04 ; `audio.json > music > tempo`) : x = BPM, y = temps par mesure.
## Un thème local (« local_<nom> ») prend le réglage de <nom>. Absent : `bpm` / `beats_per_bar` par défaut.
##   MusicModel.tempo_of("arena")   # Vector2(96, 4) avec les données publiées
static func tempo_of(theme: String) -> Vector2:
	var table: Dictionary = setting("tempo") if setting("tempo") is Dictionary else {}
	var key := theme
	if not table.has(key) and key.begins_with("local_"):
		key = key.substr(6)
	var t: Dictionary = table.get(key, {}) if table.get(key, {}) is Dictionary else {}
	return Vector2(float(t.get("bpm", setting("bpm"))), float(t.get("beats_per_bar", setting("beats_per_bar"))))


## Temps (s) jusqu'à la prochaine barre de mesure, à partir de la position de lecture `position_s` d'une piste au tempo
## `bpm` en `beats_per_bar` temps par mesure. 0 si on est sur la barre (à 1 ms près) ou si le tempo est inconnu (≤ 0) :
## le fondu part tout de suite.
##   MusicModel.seconds_to_next_bar(2.5, 120.0, 4)   # mesure de 2 s → 1,5 s
static func seconds_to_next_bar(position_s: float, bpm: float, beats_per_bar: int) -> float:
	if bpm <= 0.0 or beats_per_bar <= 0 or position_s < 0.0:
		return 0.0
	var bar := 60.0 / bpm * float(beats_per_bar)
	var into := fmod(position_s, bar)
	if into < 0.001 or bar - into < 0.001:
		return 0.0
	return bar - into


## Deux jeux de couches égaux (à 0,001 près ; entiers et réels confondus).
static func layers_equal(a: Array, b: Array) -> bool:
	if a.size() != b.size():
		return false
	for i in a.size():
		if absf(float(a[i]) - float(b[i])) > 0.001:
			return false
	return true


## Thème de fin de partie selon le résultat (`MatchMath.Outcome` : 1 victoire, 2 défaite ; 0 = rien). Pure.
## `reason` = motif de fin du serveur : « draw » (égalité du Débordement, rangée dans les défaites) joue
## `end_themes.draw` (vide = silence : le son d'égalité de l'écran de fin suffit), jamais la musique de défaite.
## Exemple : end_theme_for(1) → "victory" ; end_theme_for(2) → "defeat" ; end_theme_for(2, "draw") → "" ;
## end_theme_for(0) → "".
static func end_theme_for(outcome: int, reason := "") -> String:
	var themes: Dictionary = setting("end_themes")
	if outcome == 2 and reason == "draw":
		return str(themes.get("draw", ""))
	match outcome:
		1:
			return str(themes.get("victory", ""))
		2:
			return str(themes.get("defeat", ""))
	return ""


## Correction de volume propre à un thème, en dB (`theme_gain_db`) ; 0 si absent. Pure.
## Exemple : avec {"local_home": -6.0}, theme_gain_db("local_home") → -6.0 ; theme_gain_db("arena") → 0.0.
static func theme_gain_db(theme: String) -> float:
	return float((setting("theme_gain_db") as Dictionary).get(theme, 0.0))


# --- Débordement (PvP, lot 8) --------------------------------------------------------------------

static func _pvp(key: String) -> float:
	var c: Dictionary = setting("pvp")
	return float(c.get(key, (DEFAULTS["pvp"] as Dictionary).get(key, 0.0)))


## Intensité de la musique du Débordement (0..1) : elle monte avec la PRESSION, pas avec la vague.
## I = `pressure` × max(pression de ma moitié, `enemy_share` × pression adverse) + `breach` si une Brèche est ouverte
## + `hurt` × part de PV perdus ; en mort subite, jamais sous `sudden`. Pressions en part du seuil de débordement
## (1 = la moitié déborde), bornées à 1.
## Exemple (0,6 ; 0,6 ; 0,25 ; 0,15 ; 0,75) : moitié à demi pleine, calme → 0,3 ; qui déborde en Brèche → 0,85.
static func pvp_intensity(pressure_mine: float, pressure_theirs: float, breach_open: bool, hp_ratio: float,
		sudden: bool) -> float:
	var p := maxf(clampf(pressure_mine, 0.0, 1.0), _pvp("enemy_share") * clampf(pressure_theirs, 0.0, 1.0))
	var i := _pvp("pressure") * p + (_pvp("breach") if breach_open else 0.0) \
		+ _pvp("hurt") * (1.0 - clampf(hp_ratio, 0.0, 1.0))
	if sudden:
		i = maxf(i, _pvp("sudden"))
	return clampf(i, 0.0, 1.0)


## Couches de la musique du Débordement à l'intensité `i` : le volume de base monte de `calm_volume` (I = 0) à 1
## (I = 1), les percussions et les cuivres entrent aux seuils `thresholds`, au même volume. Une piste unique (thème
## sans ses trois couches) suit donc le volume de base : elle monte elle aussi avec la pression.
## Boss commun en vie (`boss_on`) : `pvp.boss_layers`, tout de suite. Héros local à terre : mêmes réductions que `targets`.
## Exemple (0,55) : pvp_layers(0.0) → [0.55, 0, 0] ; pvp_layers(1.0) → [1, 1, 1] ; pvp_layers(0.2, true) → [1, 1, 1].
static func pvp_layers(i: float, boss_on := false, hero_dead := false) -> Array:
	var l: Array
	if boss_on:
		var c: Dictionary = setting("pvp")
		l = (c.get("boss_layers", (DEFAULTS["pvp"] as Dictionary)["boss_layers"]) as Array).duplicate()
	else:
		var base := lerpf(_pvp("calm_volume"), 1.0, clampf(i, 0.0, 1.0))
		var on := layers_for(i)
		l = [base, base * float(on[1]), base * float(on[2])]
	if hero_dead:
		l[2] = 0.0
		l[1] = minf(float(l[1]), 0.4)
	return l
