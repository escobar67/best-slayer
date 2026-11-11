extends RefCounted
## Budget de lisibilité — logique pure (GDD Feedback & juice R3, R4, F1).
##   charge = Σ poids des effets actifs (P2 = 2, P3 = 1, P4 = 0,5 ; P1 hors budget, jamais réduit).
##   charge > 60 → niveau 1 : P4 à 50 % ; charge > 90 → niveau 2 : P4 coupés, P3 à 50 %, chiffres regroupés par 0,5 s.
##   Retour au niveau 0 seulement sous 50 (hystérésis). Un effet réduit pèse moins (poids × échelle).
##
## Exemple :
##   var r := ReadabilityModel.new()
##   var s := r.register(3, now_s, 0.3)   # échelle à appliquer à l'effet (1, 0,5 ou 0 = ne pas l'afficher)

const P1 := 1
const P2 := 2
const P3 := 3
const P4 := 4

var weights := {2: 2.0, 3: 1.0, 4: 0.5}
var reduce_above := 60.0
var cut_above := 90.0
var recover_below := 50.0
## 0 normal, 1 P4 réduits, 2 P4 coupés et P3 réduits
var level := 0
var _active: Array = []  # [fin_s, poids_effectif]


func _init(cfg: Dictionary = {}) -> void:
	var w: Dictionary = cfg.get("weights", {})
	for k in w:
		weights[int(k)] = float(w[k])
	reduce_above = float(cfg.get("reduce_above", reduce_above))
	cut_above = float(cfg.get("cut_above", cut_above))
	recover_below = float(cfg.get("recover_below", recover_below))


## Charge actuelle (effets non expirés).
func load_at(now_s: float) -> float:
	var total := 0.0
	for e: Array in _active:
		if float(e[0]) > now_s:
			total += float(e[1])
	return total


## Échelle (0..1) d'un effet de priorité `priority` au niveau courant. P1 et P2 ne sont jamais réduits.
func scale_for(priority: int) -> float:
	if priority <= P2:
		return 1.0
	if priority == P3:
		return 0.5 if level >= 2 else 1.0
	return 0.0 if level >= 2 else (0.5 if level == 1 else 1.0)


## Met à jour le niveau à partir de la charge (hystérésis).
func update(now_s: float) -> int:
	_active = _active.filter(func(e: Array) -> bool: return float(e[0]) > now_s)
	var l := load_at(now_s)
	var needed := 2 if l > cut_above else (1 if l > reduce_above else 0)
	if needed >= level:
		level = needed
	elif l < recover_below:
		level = 0
	return level


## Déclare un effet qui vivra `duration_s` ; renvoie son échelle (0 = ne pas l'afficher).
func register(priority: int, now_s: float, duration_s: float) -> float:
	update(now_s)
	if priority <= P1:
		return 1.0  # hors budget, jamais réduit
	var s := scale_for(priority)
	if s > 0.0:
		_active.append([now_s + maxf(duration_s, 0.0), float(weights.get(priority, 1.0)) * s])
	return s


## Fenêtre de regroupement des chiffres au niveau courant.
func merge_window(normal: float, overloaded: float) -> float:
	return overloaded if level >= 2 else normal
