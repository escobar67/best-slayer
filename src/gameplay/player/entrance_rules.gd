extends RefCounted
## Courbes d'arrivée, de mort, de réapparition et de relève des héros (présentation seulement, ADR-0005).
## Logique pure : aucune scène, aucun hasard, aucun temps réel. `HeroEntrance` appelle `sample` à chaque image et
## applique le résultat au corps visuel du héros ; la simulation (position, PV, collisions) n'est jamais touchée.
##
## `u` va de 0 (début) à 1 (fin). Le résultat est un Dictionary :
##   "up"    : décalage vertical du corps (m) ;      "back" : recul le long de l'axe de regard (m, > 0 = derrière) ;
##   "scale" : échelle du corps ;                    "yaw"  : rotation ajoutée autour de la verticale (rad) ;
##   "visible" : faux tant que le héros n'est pas encore apparu.
##
## Les réglages viennent de `assets/data/heroes/<id>.json > entrance` (voir ce bloc pour les champs de chaque style).
##
## Exemple :
##   var s := EntranceRules.sample("arrival", "plant", 0.2, cfg["arrival"])
##   body.position.y = s["up"]

## Corps aplati d'un héros à terre (identique à `Player._die` et `apply_replica_state`).
const LYING_SCALE := Vector3(1.5, 0.1, 1.5)

const PHASES := ["arrival", "death", "respawn", "revive"]


## Résultat neutre : le corps à sa place normale.
static func rest() -> Dictionary:
	return {"up": 0.0, "back": 0.0, "scale": Vector3.ONE, "yaw": 0.0, "visible": true}


## Valeurs du corps au temps normalisé `u` (0 à 1) pour `phase` ("arrival", "death", "respawn", "revive"), dans le
## style `style` ("plant", "float", "rift", "trail"). `cfg` : bloc de la phase dans les données du héros.
static func sample(phase: String, style: String, u: float, cfg: Dictionary) -> Dictionary:
	u = clampf(u, 0.0, 1.0)
	match phase:
		"arrival":
			return _arrival(style, u, cfg, 1.0)
		"respawn":
			# Réapparition : l'arrivée du même héros, plus courte et moins haute (le temps est réglé par l'appelant)
			return _arrival(style, u, cfg, clampf(float(cfg.get("height_factor", 0.4)), 0.0, 1.0))
		"death":
			return _death(u, cfg)
		"revive":
			return _revive(u, cfg)
	return rest()


## Durée (s) d'une phase, au moins 0,1 s.
static func duration(cfg: Dictionary, fallback: float) -> float:
	return maxf(float(cfg.get("duration", fallback)), 0.1)


static func _arrival(style: String, u: float, cfg: Dictionary, height_factor: float) -> Dictionary:
	var out := rest()
	var height := float(cfg.get("height", 0.0)) * height_factor
	match style:
		"plant":
			# Chute rapide, impact à `land_at`, écrasement puis redressement
			var land := clampf(float(cfg.get("land_at", 0.45)), 0.05, 0.9)
			if u < land:
				var f := u / land
				out["up"] = height * (1.0 - f * f)
			else:
				var g := (u - land) / (1.0 - land)
				var squash := float(cfg.get("squash", 0.3)) * sin(PI * minf(g * 1.6, 1.0)) * (1.0 - g)
				out["scale"] = Vector3(1.0 + squash * 0.5, 1.0 - squash, 1.0 + squash * 0.5)
		"float":
			# Descente lente et douce, avec un tour sur soi qui s'éteint
			var e := _smooth(u)
			out["up"] = height * (1.0 - e)
			out["yaw"] = float(cfg.get("spin", 1.6)) * (1.0 - e)
		"rift":
			# Le corps grandit hors de la Faille : minuscule, puis léger dépassement et retour à l'échelle 1
			var e := _out_back(_smooth(u), float(cfg.get("overshoot", 1.2)))
			var s := lerpf(float(cfg.get("start_scale", 0.05)), 1.0, e)
			out["scale"] = Vector3(s, s, s)
			out["up"] = -float(cfg.get("sink", 0.6)) * (1.0 - _smooth(u))
			out["visible"] = u > 0.04
		"trail":
			# Le héros rattrape le présent : surgit de derrière lui à grande vitesse puis freine net
			var e := 1.0 - pow(1.0 - u, 3.0)
			out["back"] = float(cfg.get("distance", 6.0)) * (1.0 - e)
			out["visible"] = u > 0.03
		_:
			pass
	return out


static func _death(u: float, cfg: Dictionary) -> Dictionary:
	var out := rest()
	# Soubresaut au début (lévitation, recul), puis chute jusqu'au corps à terre
	var hop := float(cfg.get("hop", 0.0))
	out["up"] = hop * sin(PI * minf(u / 0.45, 1.0)) * (1.0 - u)
	out["back"] = float(cfg.get("back", 0.0)) * (1.0 - pow(1.0 - u, 2.0))
	var fall := _smooth(clampf((u - float(cfg.get("fall_start", 0.2))) / maxf(1.0 - float(cfg.get("fall_start", 0.2)), 0.01), 0.0, 1.0))
	var scale := Vector3.ONE.lerp(LYING_SCALE, fall)
	var wobble := float(cfg.get("wobble", 0.0)) * sin(u * 38.0) * (1.0 - u)
	scale.x *= 1.0 + wobble
	out["scale"] = scale
	return out


static func _revive(u: float, cfg: Dictionary) -> Dictionary:
	var out := rest()
	# Du corps à terre à la position debout, avec un léger sursaut qui retombe
	var e := _out_back(u, float(cfg.get("overshoot", 1.4)))
	out["scale"] = LYING_SCALE.lerp(Vector3.ONE, clampf(e, 0.0, 1.2))
	out["up"] = float(cfg.get("lift", 0.5)) * sin(PI * u) * (1.0 - u * 0.5)
	return out


static func _smooth(t: float) -> float:
	t = clampf(t, 0.0, 1.0)
	return t * t * (3.0 - 2.0 * t)


static func _out_back(t: float, overshoot: float) -> float:
	t = clampf(t, 0.0, 1.0)
	var c3 := overshoot + 1.0
	return 1.0 + c3 * pow(t - 1.0, 3.0) + overshoot * pow(t - 1.0, 2.0)
