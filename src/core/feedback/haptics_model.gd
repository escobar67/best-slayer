extends RefCounted
## Vibrations de la manette (audit AAA 2026-12-09, levier « impact ») : traduit un trauma d'écran (0..1, le même
## que la secousse de caméra) en impulsion des deux moteurs. Modèle pur, sans `Input` : `Feedback.rumble` l'applique.
##   - moteur léger (aigu, `weak`) : proportionnel au trauma, il donne le « tac » de chaque coup ;
##   - moteur lourd (grave, `strong`) : seulement au-delà de `strong_from` (finisher, coup reçu, ultime, explosion) ;
##   - durée : de `min_s` (petit coup) à `max_s` (trauma 1) ;
##   - cumul : une impulsion plus faible que celle en cours est ignorée, une plus forte la remplace (comme le hit-stop,
##     on garde la plus forte et la plus longue, jamais une somme).
## Réglages : feedback.json > haptics ; `scale` = Options > Vibrations (0 = coupé).
##
## Exemple :
##   var m := HapticsModel.new(Feedback.cfg.get("haptics", {}))
##   var p := m.request(now_s, 0.55, 1.0)   # {} = rien à jouer, sinon {weak, strong, duration_s}

var cfg: Dictionary
## Fin (s) et forces de l'impulsion en cours.
var end_s := -1.0
var weak := 0.0
var strong := 0.0


func _init(config: Dictionary = {}) -> void:
	cfg = config


## Impulsion pour un trauma `trauma` (0..1) à l'échelle `scale` (0..1) : {weak, strong, duration_s}, ou {} sous le
## seuil `min_trauma`, réglage à 0 ou vibrations désactivées. Pure.
##   pulse(0.55, 1.0, cfg)  # finisher → moteur léger ≈ 0,5, moteur lourd ≈ 0,25
static func pulse(trauma: float, scale: float, c: Dictionary) -> Dictionary:
	if not bool(c.get("enabled", true)) or scale <= 0.0 or trauma < float(c.get("min_trauma", 0.12)):
		return {}
	var t := clampf(trauma, 0.0, 1.0)
	var k := clampf(scale, 0.0, 1.0)
	var from := clampf(float(c.get("strong_from", 0.4)), 0.0, 0.99)
	var w := clampf(t * float(c.get("weak_k", 0.9)), 0.0, 1.0) * k
	var s := clampf((t - from) / (1.0 - from) * float(c.get("strong_k", 1.0)), 0.0, 1.0) * k
	return {"weak": w, "strong": s, "duration_s": lerpf(float(c.get("min_s", 0.06)), float(c.get("max_s", 0.22)), t)}


## Demande une impulsion à `now_s` : renvoie celle à jouer maintenant ({} si rien, ou si l'impulsion en cours la
## couvre déjà). Une impulsion jouée remplace la précédente sur la manette : on garde le plus fort de chaque moteur et
## la fin la plus tardive.
func request(now_s: float, trauma: float, scale: float) -> Dictionary:
	var p := pulse(trauma, scale, cfg)
	if p.is_empty():
		return {}
	var active := now_s < end_s
	var end := now_s + float(p["duration_s"])
	if active and weak >= float(p["weak"]) and strong >= float(p["strong"]) and end_s >= end:
		return {}
	if active:
		p["weak"] = maxf(weak, float(p["weak"]))
		p["strong"] = maxf(strong, float(p["strong"]))
		end = maxf(end, end_s)
		p["duration_s"] = end - now_s
	weak = float(p["weak"])
	strong = float(p["strong"])
	end_s = end
	return p


## Oublie l'impulsion en cours (manette changée, partie quittée).
func reset() -> void:
	end_s = -1.0
	weak = 0.0
	strong = 0.0
