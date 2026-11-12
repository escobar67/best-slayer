extends RefCounted
## Tirage des mutateurs de partie (GDD Mutateurs de partie, R1, R2, R6, F1, F2).
## Logique pure : le flux de hasard est injecté (flux nommé « mutators » en partie, ADR-0007).
## Tirage pondéré sans remise ; un candidat incompatible ou qui ferait sortir la somme des menaces
## de [threat_min, threat_max] est retiré (max_attempts essais par emplacement, sinon moins de mutateurs).


## Tire les mutateurs d'une partie. `data` : domaine « mutators » ; `mode` : clé de count_by_mode.
## Renvoie la liste ordonnée des identifiants (vide = partie sans mutateur).
static func draw(data: Dictionary, mode: String, rng: RefCounted) -> Array[String]:
	var out: Array[String] = []
	var bounds := count_bounds(data, mode)
	if bounds.y <= 0 or rng == null:
		return out
	var count: int = rng.int_range(bounds.x, bounds.y)
	var catalog: Dictionary = data.get("mutators", {})
	var pool: Array = []
	var ids: Array = catalog.keys()
	ids.sort()
	for id: String in ids:
		if float((catalog[id] as Dictionary).get("weight", 0.0)) > 0.0:
			pool.append({"id": id, "weight": float(catalog[id]["weight"])})
	var attempts := maxi(int(data.get("max_attempts", 8)), 1)
	for slot in count:
		var picked := ""
		for attempt in attempts:
			if pool.is_empty():
				break
			var candidate := str((rng.pick_weighted(pool) as Dictionary)["id"])
			if can_add(data, out, candidate):
				picked = candidate
				break
		if picked == "":
			break
		out.append(picked)
		pool = pool.filter(func(entry: Dictionary) -> bool: return entry["id"] != picked)
	return out


## Bornes [min, max] du nombre de mutateurs pour un mode (mode inconnu = aucun mutateur).
static func count_bounds(data: Dictionary, mode: String) -> Vector2i:
	var raw: Variant = (data.get("count_by_mode", {}) as Dictionary).get(mode, [0, 0])
	if not (raw is Array) or (raw as Array).size() < 2:
		return Vector2i.ZERO
	var lo := maxi(int(raw[0]), 0)
	return Vector2i(lo, maxi(int(raw[1]), lo))


## Vrai si `candidate` peut rejoindre `chosen` : connu, pas déjà pris, compatible, menace totale dans les bornes.
static func can_add(data: Dictionary, chosen: Array, candidate: String) -> bool:
	var catalog: Dictionary = data.get("mutators", {})
	if not catalog.has(candidate) or chosen.has(candidate):
		return false
	for other: String in chosen:
		if incompatible(data, candidate, other):
			return false
	var total := total_threat(data, chosen) + int((catalog[candidate] as Dictionary).get("threat", 0))
	return total >= int(data.get("threat_min", -2)) and total <= int(data.get("threat_max", 2))


## Incompatibilité déclarée dans un sens ou dans l'autre.
static func incompatible(data: Dictionary, a: String, b: String) -> bool:
	var catalog: Dictionary = data.get("mutators", {})
	var list_a: Array = (catalog.get(a, {}) as Dictionary).get("incompatible", [])
	var list_b: Array = (catalog.get(b, {}) as Dictionary).get("incompatible", [])
	return list_a.has(b) or list_b.has(a)


## F1 : somme des menaces d'une liste de mutateurs.
static func total_threat(data: Dictionary, ids: Array) -> int:
	var catalog: Dictionary = data.get("mutators", {})
	var total := 0
	for id: String in ids:
		total += int((catalog.get(id, {}) as Dictionary).get("threat", 0))
	return total


## Vérifie le catalogue (données) : renvoie la liste des problèmes, vide si tout est cohérent.
static func validate(data: Dictionary, known_stats: Array = []) -> Array[String]:
	var problems: Array[String] = []
	var catalog: Dictionary = data.get("mutators", {})
	var lo := int(data.get("threat_min", -2))
	var hi := int(data.get("threat_max", 2))
	for id: String in catalog:
		var m: Dictionary = catalog[id]
		for key: String in ["label", "desc", "weight", "threat", "incompatible", "scope", "modifiers", "hooks"]:
			if not m.has(key):
				problems.append("%s : clé « %s » absente" % [id, key])
		var threat := int(m.get("threat", 0))
		if threat < lo or threat > hi:
			problems.append("%s : menace %d hors de [%d, %d]" % [id, threat, lo, hi])
		if not ["players", "enemies", "both"].has(str(m.get("scope", ""))):
			problems.append("%s : scope inconnu « %s »" % [id, m.get("scope", "")])
		for other: String in m.get("incompatible", []):
			if not catalog.has(other):
				problems.append("%s : incompatibilité inconnue « %s »" % [id, other])
		for mod: Dictionary in m.get("modifiers", []):
			if not ["flat", "add", "mult"].has(str(mod.get("layer", ""))):
				problems.append("%s : couche inconnue « %s »" % [id, mod.get("layer", "")])
			if not known_stats.is_empty() and not known_stats.has(str(mod.get("stat", ""))):
				problems.append("%s : stat inconnue « %s »" % [id, mod.get("stat", "")])
	return problems
