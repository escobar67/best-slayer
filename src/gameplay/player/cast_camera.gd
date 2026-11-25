extends RefCounted
## Plan d'ultime (2026-11-25, demande de Juan David pour Sévère) : pendant la préparation la caméra se rapproche et se
## resserre sur l'héroïne ; à la frappe elle est éjectée d'un coup plus large que la normale, puis revient en place.
## Modèle pur : il ne touche à aucun nœud, `tick` rend le décalage de champ de vision (degrés) et de distance (m) à
## ajouter à la caméra. Présentation seulement (ADR-0005) : caméra locale du joueur qui lance, jamais celle des autres.
##
## Exemple :
##   var cc := CastCamera.new()
##   cc.begin(1.0, cfg)        # préparation d'1 s
##   var o := cc.tick(delta)   # Vector2(fov, distance) à ajouter
##   cc.release(cfg)           # frappe : éjection puis retour

enum Phase { IDLE, IN, OUT }

var phase := Phase.IDLE
var _t := 0.0
var _windup := 1.0
var _from := Vector2.ZERO
var _cfg := {}


## Démarre la préparation : la caméra se resserre en `windup` s jusqu'à `zoom_fov_deg` / `zoom_distance`.
func begin(windup: float, cfg: Dictionary) -> void:
	_cfg = cfg
	_windup = maxf(windup, 0.05)
	_t = 0.0
	phase = Phase.IN


## Frappe : depuis la position resserrée, éjection en `snap_s` s jusqu'à `snap_fov_deg` / `snap_distance` (plus large
## que la normale), puis retour à zéro en `settle_s` s.
func release(cfg: Dictionary = {}) -> void:
	if not cfg.is_empty():
		_cfg = cfg
	_from = _offset_in(_t) if phase == Phase.IN else current()
	_t = 0.0
	phase = Phase.OUT


## Coupe tout (mort, retour au hub) : la caméra revient à la normale.
func cancel() -> void:
	phase = Phase.IDLE
	_t = 0.0


## Avance de `delta` s et renvoie le décalage (x = degrés de champ de vision, y = mètres de distance).
func tick(delta: float) -> Vector2:
	_t += delta
	if phase == Phase.IN and _t > _windup + float(_cfg.get("max_hold_s", 0.6)):
		release()   # filet de sécurité : la frappe n'est jamais venue
	return current()


## Décalage actuel sans avancer le temps.
func current() -> Vector2:
	match phase:
		Phase.IN:
			return _offset_in(_t)
		Phase.OUT:
			var snap := maxf(float(_cfg.get("snap_s", 0.08)), 0.01)
			var settle := maxf(float(_cfg.get("settle_s", 0.45)), 0.01)
			var wide := Vector2(float(_cfg.get("snap_fov_deg", 9.0)), float(_cfg.get("snap_distance", 1.2)))
			if _t < snap:
				# Éjection : départ brutal (sortie de courbe rapide)
				return _from.lerp(wide, 1.0 - pow(1.0 - _t / snap, 3.0))
			var u := clampf((_t - snap) / settle, 0.0, 1.0)
			if u >= 1.0:
				phase = Phase.IDLE
				return Vector2.ZERO
			return wide * pow(1.0 - u, 2.0)
	return Vector2.ZERO


## Vrai tant que la caméra n'est pas revenue à la normale.
func active() -> bool:
	return phase != Phase.IDLE


func _offset_in(t: float) -> Vector2:
	var z := smoothstep(0.0, 1.0, clampf(t / _windup, 0.0, 1.0))
	return Vector2(float(_cfg.get("zoom_fov_deg", -12.0)), float(_cfg.get("zoom_distance", -1.4))) * z
