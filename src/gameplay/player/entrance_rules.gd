extends RefCounted
## Séquences d'arrivée, de mort, de réapparition et de relève des héros (présentation seulement, ADR-0005).
## Logique pure : aucune scène, aucun hasard, aucun temps réel. Refonte du 2026-11-25 (retours de Juan David sur #102) :
## le corps n'est plus jamais déformé (aucune échelle) ; le mouvement est joué par le SQUELETTE, à partir de poses clés
## (`HeroSequence` les assemble en un vrai clip). Ici : la lecture des données, les courbes d'accélération et les
## pistes simples (décalage du corps pendant une chute ou une glissade, remparts de Brèche).
##
## Données : `assets/data/heroes/<id>.json > entrance > <phase>` :
##   "keys"   : poses clés du squelette, temps `t` en secondes (voir `HeroSequence`) ;
##   "offset" : [{"t", "up", "back", "ease"}] décalage du corps (m) : chute, émergence, glissade. Jamais d'échelle ;
##   "walls"  : [{"t", "spread", "drop", "ease"}] remparts de Brèche (0 = repliés / en place, 1 = déployés / tombés) ;
##   "fx"     : [{"at": 0 à 1, "kind"}] effets aux temps forts ;
##   "from"   : réutilise les poses d'une autre phase (`time_scale`, `offset_factor`) : la réapparition est l'arrivée en
##              plus court.
##
## Exemple :
##   var p := EntranceRules.resolve(cfg, "respawn")
##   var up := EntranceRules.track(p["offset"], 0.2, "up", 0.0)

const PHASES := ["arrival", "death", "respawn", "revive"]
const EASES := ["linear", "in", "out", "inout", "snap"]


## Courbe d'accélération `name` au temps normalisé `u` (0 à 1) : « in » accélère (chute), « out » freine, « inout »
## part et arrive en douceur, « snap » part très vite puis se pose (impact absorbé).
static func curve(name: String, u: float) -> float:
	u = clampf(u, 0.0, 1.0)
	match name:
		"in":
			return u * u
		"out":
			return 1.0 - (1.0 - u) * (1.0 - u)
		"inout":
			return u * u * (3.0 - 2.0 * u)
		"snap":
			return 1.0 - pow(1.0 - u, 4.0)
	return u


## Bloc complet de la phase `phase` (copie) : avec `from`, les poses et pistes de l'autre phase, temps multipliés par
## `time_scale` (< 1 = plus court) et décalages par `offset_factor`. Les champs propres à la phase restent prioritaires.
static func resolve(entrance: Dictionary, phase: String) -> Dictionary:
	var block: Variant = entrance.get(phase, {})
	if not (block is Dictionary):
		return {}
	var out := (block as Dictionary).duplicate(true)
	var source := str(out.get("from", ""))
	if source == "" or source == phase or not (entrance.get(source) is Dictionary):
		return out
	var base := (entrance[source] as Dictionary).duplicate(true)
	var k := maxf(float(out.get("time_scale", 1.0)), 0.05)
	var f := float(out.get("offset_factor", 1.0))
	for field: String in ["keys", "offset", "walls"]:
		if out.has(field) or not (base.get(field) is Array):
			continue
		var scaled := []
		for key: Dictionary in base[field]:
			var c := key.duplicate(true)
			c["t"] = float(c.get("t", 0.0)) * k
			if field == "offset":
				for axis: String in ["up", "back"]:
					if c.has(axis):
						c[axis] = float(c[axis]) * f
			scaled.append(c)
		out[field] = scaled
	if not out.has("fx") and base.get("fx") is Array:
		out["fx"] = base["fx"]
	if not out.has("blend_in") and base.has("blend_in"):
		out["blend_in"] = base["blend_in"]
	return out


## Durée (s) d'une phase résolue : le temps de sa dernière pose clé, sinon `duration`, au moins 0,1 s.
static func duration(phase_cfg: Dictionary) -> float:
	var keys: Variant = phase_cfg.get("keys", [])
	var last := 0.0
	if keys is Array:
		for key: Variant in keys:
			if key is Dictionary:
				last = maxf(last, float((key as Dictionary).get("t", 0.0)))
	if last <= 0.0:
		last = float(phase_cfg.get("duration", 0.0))
	return maxf(last, 0.1)


## Valeur de la piste `keys` (`[{"t", <field>, "ease"}]`, temps croissants) au temps `t` (s) pour le champ `field`.
## Avant la première clé : sa valeur ; après la dernière : la sienne. Entre deux clés : la courbe `ease` de la seconde.
## Une clé sans `field` est ignorée. Piste vide : `default`.
static func track(keys: Variant, t: float, field: String, default: float) -> float:
	if not (keys is Array):
		return default
	var prev: Dictionary = {}
	for key: Variant in keys:
		if not (key is Dictionary) or not (key as Dictionary).has(field):
			continue
		var k := key as Dictionary
		var kt := float(k.get("t", 0.0))
		if t <= kt:
			if prev.is_empty():
				return float(k[field])
			var pt := float(prev.get("t", 0.0))
			var u := (t - pt) / maxf(kt - pt, 0.0001)
			return lerpf(float(prev[field]), float(k[field]), curve(str(k.get("ease", "linear")), u))
		prev = k
	return default if prev.is_empty() else float(prev[field])


## Segment de poses au temps `t` : {"index": clé d'arrivée (0 avant la première), "u": avancement 0 à 1 dans le
## segment, courbe de la clé appliquée}. Sert à `HeroSequence` pour cuire le clip.
static func segment(keys: Array, t: float) -> Dictionary:
	if keys.is_empty():
		return {"index": -1, "u": 0.0}
	for i in keys.size():
		var kt := float((keys[i] as Dictionary).get("t", 0.0))
		if t <= kt:
			if i == 0:
				return {"index": 0, "u": 1.0}
			var pt := float((keys[i - 1] as Dictionary).get("t", 0.0))
			var raw := (t - pt) / maxf(kt - pt, 0.0001)
			return {"index": i, "u": curve(str((keys[i] as Dictionary).get("ease", "inout")), raw), "raw": raw}
	return {"index": keys.size() - 1, "u": 1.0, "raw": 1.0}


## Vrai si les temps des clés sont croissants (contrôle des données).
static func keys_ordered(keys: Array) -> bool:
	var last := -INF
	for key: Variant in keys:
		var kt := float((key as Dictionary).get("t", 0.0))
		if kt < last:
			return false
		last = kt
	return true
