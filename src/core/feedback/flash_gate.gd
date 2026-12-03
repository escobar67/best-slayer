extends RefCounted
## Flashs et mode photosensibilité — logique pure (GDD Feedback & juice R8, CA-07).
## Mode normal : chaque flash est affiché à pleine intensité.
## Mode photosensibilité : aucun flash plein écran ; au plus `max_per_s` flashs par fenêtre glissante d'une seconde,
## affichés atténués (`soft_mix`) ; les suivants sont ignorés (l'information passe par le son et les chiffres).
##
## Exemple :
##   var g := FlashGate.new(true, 3, 0.45)
##   var k := g.request(now_s, false)   # 0 = ne pas flasher, sinon intensité 0..1
##   var r := FlashGate.resolve(k, true, flash_cfg)   # repli « rim » au-delà de la limite (2026-12-03)

var photosensitive := false
var max_per_s := 3
var soft_mix := 0.45
var _history: Array[float] = []
## Instants (s) des liserés de repli montrés dans la dernière seconde, partagés par tous les ennemis (2026-12-03).
static var _rim_history: Array[float] = []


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


## Flash d'un ennemi touché (2026-12-03) : décide comment montrer un coup à partir de l'intensité accordée par
## `request` (`granted`). Mode normal : pic blanc permis. Mode photosensibilité : jamais de pic blanc plein corps ; au-delà
## de la limite, repli `flash.photosensitive_fallback` = "rim" : un liseré faible (`photosensitive_rim_mix`) au lieu de
## rien, lui aussi plafonné : au plus `photosensitive_rim_max_per_s` (défaut 6) liserés par fenêtre glissante d'une
## seconde, tous ennemis confondus ; au-delà, rien. `now_s` < 0 : horloge du moteur (tests : passer l'instant).
## Renvoie {mix: 0..1, peak: bool, rim_only: bool} ; mix = 0 → ne rien montrer.
## Exemple : `resolve(0.0, true, {"photosensitive_fallback": "rim", "photosensitive_rim_mix": 0.3}).mix` = 0.3.
static func resolve(granted: float, photo: bool, flash: Dictionary, now_s := -1.0) -> Dictionary:
	if granted > 0.0:
		return {"mix": granted, "peak": not photo, "rim_only": false}
	if photo and str(flash.get("photosensitive_fallback", "none")) == "rim":
		var t := now_s if now_s >= 0.0 else Time.get_ticks_msec() / 1000.0
		var kept: Array[float] = []
		for h in _rim_history:
			if h > t - 1.0:
				kept.append(h)
		_rim_history = kept
		if _rim_history.size() < int(flash.get("photosensitive_rim_max_per_s", 6)):
			_rim_history.append(t)
			return {"mix": clampf(float(flash.get("photosensitive_rim_mix", 0.3)), 0.0, 1.0), "peak": false, "rim_only": true}
	return {"mix": 0.0, "peak": false, "rim_only": false}


## Oublie les liserés de repli déjà montrés (changement de partie, tests).
static func reset_rim_history() -> void:
	_rim_history.clear()
