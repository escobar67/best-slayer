extends RefCounted
## Perte simulée des messages NON FIABLES (harnais réseau, `--net-loss=P [--net-burst]` ; debug seulement, plan
## multijoueur E19). Deux modes, tirés d'un générateur congruentiel à graine fixe (aucun hasard global : `rng_lint`) :
## - **uniforme** : chaque message est perdu avec la probabilité `loss` ;
## - **en rafales** (modèle de Gilbert-Elliott à deux états) : en état « bon », rien n'est perdu et chaque message peut
##   ouvrir une rafale ; en état « mauvais », tout est perdu pendant `burst_min` à `burst_max` messages (tirage uniforme),
##   puis retour à l'état bon. La chance d'ouvrir une rafale est calculée pour que la perte MOYENNE reste `loss`
##   (`burst_start_chance`). Le Wi-Fi perd souvent ainsi : plusieurs paquets de suite, rarement un seul.
##
## Exemple : var m := LossModel.new(0.02, true, 3, 8, 2211); if m.next_lost(): return   # message jeté

## Perte moyenne visée (0 à 1).
var loss := 0.0
## Vrai : pertes en rafales ; faux : pertes uniformes.
var bursty := false
var burst_min := 3
var burst_max := 8
## Compteurs (journal) : messages vus, perdus, rafales ouvertes.
var seen := 0
var lost := 0
var bursts := 0

var _state := 2211
var _burst_left := 0


func _init(p_loss := 0.0, p_bursty := false, p_min := 3, p_max := 8, p_seed := 2211) -> void:
	loss = clampf(p_loss, 0.0, 0.5)
	bursty = p_bursty
	burst_min = maxi(p_min, 1)
	burst_max = maxi(p_max, burst_min)
	_state = p_seed & 0x7fffffff


## Vrai si le message suivant est perdu.
func next_lost() -> bool:
	seen += 1
	if loss <= 0.0:
		return false
	if not bursty:
		var out := _next_unit() < loss
		lost += 1 if out else 0
		return out
	if _burst_left > 0:
		_burst_left -= 1
		lost += 1
		return true
	if _next_unit() < burst_start_chance(loss, burst_min, burst_max):
		bursts += 1
		lost += 1
		_burst_left = burst_min + int(_next_unit() * float(burst_max - burst_min + 1)) - 1
		return true
	return false


## Chance, pour un message en état bon, d'ouvrir une rafale de `lo` à `hi` messages, pour une perte moyenne `loss`.
## Une rafale de longueur moyenne L arrive après (1 − p) / p messages reçus : perte = L / (L + (1 − p) / p), d'où
## p = loss / (L × (1 − loss) + loss). Exemple : 2 %, rafales de 3 à 8 (L = 5,5) → p ≈ 0,0037. Pure.
static func burst_start_chance(p_loss: float, lo: int, hi: int) -> float:
	var mean := (float(lo) + float(hi)) * 0.5
	return p_loss / (mean * (1.0 - p_loss) + p_loss)


## Nombre pseudo-aléatoire dans [0, 1) (générateur congruentiel, période 2³¹).
func _next_unit() -> float:
	_state = (_state * 1103515245 + 12345) & 0x7fffffff
	return float(_state) / 2147483648.0
