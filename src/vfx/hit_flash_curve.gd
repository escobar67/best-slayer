extends RefCounted
## Courbe du flash d'un ennemi touché (2026-12-03, feedback local ADR-0005) — logique pure, testée sans scène.
## Pic BLANC franc tenu `hold_s` (2 images à 60 i/s) sur tout le corps, puis déclin exponentiel rapide sur `decay_s`
## vers la couleur d'attaque éclaircie (code couleur du 2026-11-23 gardé pour la traîne). Utilisée par rim_flash.gd.
## Réglages : feedback.json > flash (hold_ms, decay_ms, curve, core, peak_color, crit_time_mult) et rim (hit_strength,
## hit_emission, crit_strength, crit_emission).
##
##   var k := HitFlashCurve.level(0.05, 0.033, 0.11, "expo_out")   # 1 pendant le pic, puis retombe à 0
##   var c := HitFlashCurve.color(k, Color.WHITE, tint)            # blanc au pic, couleur d'attaque en traîne

## Niveau 0..1 à `t` secondes du coup : 1 jusqu'à `hold_s`, puis déclin `curve` (« expo_out » ou « linear ») sur
## `decay_s`, exactement 0 ensuite. Exemple : `level(0.0, 0.033, 0.11)` = 1.
static func level(t: float, hold_s: float, decay_s: float, curve := "expo_out") -> float:
	if t < 0.0:
		return 0.0
	if t <= hold_s:
		return 1.0
	if decay_s <= 0.0:
		return 0.0
	var u := (t - hold_s) / decay_s
	if u >= 1.0:
		return 0.0
	if curve == "linear":
		return 1.0 - u
	# expo_out : 2^(−10u) ramené pour toucher 0 pile à la fin du déclin
	var floor_v := pow(2.0, -10.0)
	return (pow(2.0, -10.0 * u) - floor_v) / (1.0 - floor_v)


## Couleur au niveau `k` : `peak` au pic, glisse vers `tail` plus vite que l'intensité ne baisse (k²), pour que la
## traîne lise la couleur d'attaque. Exemple : `color(1.0, Color.WHITE, Color.RED)` = blanc.
static func color(k: float, peak: Color, tail: Color) -> Color:
	var c := tail.lerp(peak, clampf(k * k, 0.0, 1.0))
	c.a = 1.0
	return c


## Réglages d'un coup reçu : `mix` = intensité accordée (FlashGate.resolve), `peak` = pic blanc permis (faux en mode
## photosensible), `rim_only` = repli photosensible (liseré seul, ni cœur ni éclat du corps).
## Renvoie {hold_s, decay_s, curve, strength, emission, core}. Le critique est plus fort et `crit_time_mult` plus long.
static func settings(flash: Dictionary, rim: Dictionary, crit: bool, mix: float, peak: bool, rim_only: bool) -> Dictionary:
	var t_mult := float(flash.get("crit_time_mult", 1.3)) if crit else 1.0
	var strength := float(rim.get("crit_strength" if crit else "hit_strength", 3.5 if crit else 2.5))
	var emission := float(rim.get("crit_emission" if crit else "hit_emission", 1.4 if crit else 0.9))
	return {
		"hold_s": float(flash.get("hold_ms", 33.0)) / 1000.0 * t_mult if peak else 0.0,
		"decay_s": float(flash.get("decay_ms", 110.0)) / 1000.0 * t_mult,
		"curve": str(flash.get("curve", "expo_out")),
		"strength": strength * mix,
		"emission": 0.0 if rim_only else emission * mix,
		"core": float(flash.get("core", 0.55)) * mix if peak and not rim_only else 0.0,
	}
