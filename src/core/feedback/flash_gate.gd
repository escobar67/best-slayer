extends RefCounted
## Flashs et mode photosensibilité — logique pure (GDD Feedback & juice R8, CA-07).
## Mode normal : chaque flash est affiché à pleine intensité.
## Mode photosensibilité : aucun flash plein écran ; au plus `max_per_s` flashs par fenêtre glissante d'une seconde,
## affichés atténués (`soft_mix`) ; les suivants sont ignorés (l'information passe par le son et les chiffres).
##
## Exemple :
##   var g := FlashGate.new(true, 3, 0.45)
##   var k := g.request(now_s, false)   # 0 = ne pas flasher, sinon intensité 0..1

var photosensitive := false
var max_per_s := 3
var soft_mix := 0.45
var _history: Array[float] = []


func _init(photo := false, max_flashes := 3, mix := 0.45) -> void:
	photosensitive = photo
	max_per_s = max_flashes
	soft_mix = mix


## Intensité accordée à un flash demandé à `now_s` (0 = refusé). `fullscreen` : flash de tout l'écran.
func request(now_s: float, fullscreen := false) -> float:
	if not photosensitive:
		return 1.0
	if fullscreen:
		return 0.0
	var kept: Array[float] = []
	for t in _history:
		if t > now_s - 1.0:
			kept.append(t)
	_history = kept
	if _history.size() >= max_per_s:
		return 0.0
	_history.append(now_s)
	return soft_mix
