extends RefCounted
## Arrêt sur image — logique pure (GDD Feedback & juice R6, F3 ; ADR-0005).
## Un nouvel arrêt pendant un autre PROLONGE jusqu'au plus long (fin = max(fin_actuelle, maintenant + durée)),
## sans s'additionner. Budget glissant : au plus `budget_ms` gelées par fenêtre de `window_ms` ; seule la partie
## réellement ajoutée au gel consomme le budget. Horloge injectée (millisecondes) : testable sans moteur.

var budget_ms := 120
var window_ms := 1000
## Instant (ms) où l'affichage se libère ; 0 = rien de gelé.
var end_ms := 0
var _history: Array = []  # [instant_ms, ms_ajoutées]


func _init(budget := 120, window := 1000) -> void:
	budget_ms = budget
	window_ms = window


## Demande un arrêt de `duration_ms` à l'instant `now_ms`. Renvoie les millisecondes de gel réellement AJOUTÉES
## (0 = ignoré : déjà couvert par un arrêt plus long, ou budget épuisé).
func request(now_ms: int, duration_ms: int) -> int:
	if duration_ms <= 0:
		return 0
	_history = _history.filter(func(h: Array) -> bool: return int(h[0]) > now_ms - window_ms)
	var used := 0
	for h: Array in _history:
		used += int(h[1])
	var start := maxi(end_ms, now_ms)
	var extension := mini(now_ms + duration_ms - start, budget_ms - used)
	if extension <= 0:
		return 0
	end_ms = start + extension
	_history.append([now_ms, extension])
	return extension


func is_frozen(now_ms: int) -> bool:
	return now_ms < end_ms


## Millisecondes gelées pendant la fenêtre glissante qui se termine à `now_ms`.
func used_in_window(now_ms: int) -> int:
	var used := 0
	for h: Array in _history:
		if int(h[0]) > now_ms - window_ms:
			used += int(h[1])
	return used


func reset() -> void:
	end_ms = 0
	_history.clear()
