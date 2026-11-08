extends RefCounted
## Logique pure de la musique adaptative (GDD Sons & musique) : à partir de l'état de la partie, calcule le thème
## (arène ou un thème par boss) et le volume cible (0..1) de chacune des 3 couches.
##   couche 0 = ambiance (toujours là), couche 1 = tension (ennemis nombreux), couche 2 = combat (foule dense / boss).

const ARENA_THEME := "arena"
const BOSS_THEMES := {
	"contremaitre": "boss_contremaitre",
	"grand_recycleur": "boss_grand_recycleur",
	"mere_crachat": "boss_mere_crachat",
}
const LAYER_COUNT := 3
const TENSION_ENEMIES := 10.0     # tension pleine à ce nombre d'ennemis
const COMBAT_FROM := 12.0         # le combat commence au-dessus
const COMBAT_FULL := 28.0
const FADE_UP := 0.8              # unités de volume par seconde
const FADE_DOWN := 0.5


static func theme_for(phase: String, boss_id: String) -> String:
	if phase == "BOSS" and BOSS_THEMES.has(boss_id):
		return BOSS_THEMES[boss_id]
	return ARENA_THEME


static func all_themes() -> Array:
	var out: Array = [ARENA_THEME]
	out.append_array(BOSS_THEMES.values())
	return out


static func layer_path(theme: String, layer: int) -> String:
	return "res://assets/audio/music/%s_%d.wav" % [theme, layer]


## phase : "PREP"|"WAVE"|"BREAK"|"BOSS"|"OVER". Renvoie {"theme": String, "layers": Array[float]}.
static func targets(phase: String, enemies: int, boss_id: String = "", hero_dead: bool = false) -> Dictionary:
	var l := [1.0, 0.0, 0.0]
	match phase:
		"WAVE":
			l[1] = clampf(enemies / TENSION_ENEMIES, 0.0, 1.0)
			l[2] = clampf((enemies - COMBAT_FROM) / (COMBAT_FULL - COMBAT_FROM), 0.0, 1.0)
		"BREAK":
			l[1] = 0.25
		"BOSS":
			l = [1.0, 1.0, 1.0]
		"OVER":
			l = [0.0, 0.0, 0.0]
	if hero_dead:
		l[2] = 0.0
		l[1] = minf(l[1], 0.4)
	return {"theme": theme_for(phase, boss_id), "layers": l}


## Rapproche `current` de `target` à vitesse limitée (montée plus vive que la descente).
static func step_volume(current: float, target: float, dt: float) -> float:
	if target > current:
		return minf(current + FADE_UP * dt, target)
	return maxf(current - FADE_DOWN * dt, target)
