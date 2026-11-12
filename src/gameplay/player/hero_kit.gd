extends RefCounted
## Cadre commun du kit (GDD Héros & compétences R1, R3, R4, R11, R12 ; ADR-0003, ADR-0006) : logique pure.
## Un héros = `heroes/<id>.json` avec un profil de stats et 4 pièces : attaque (clic gauche), compétence (clic droit,
## recharge), ultime (E, jauge) et passif (toujours actif). Ce script valide la fiche et décide si un lancer est
## accepté. Les décisions de lancer sont prises par le serveur (`authority`) : un client ne consomme ni recharge
## ni jauge (TR-heros-002) ; il pourra seulement prédire l'animation et le son.

const PIECES := ["attack", "skill", "ultimate", "passive"]
const REQUIRED_STATS := ["max_health", "move_speed", "armor", "dash_cooldown"]

## Raisons de refus d'un lancer (chaîne vide = accepté).
const OK := ""
const REFUSED_CLIENT := "client"
const REFUSED_DEAD := "dead"
const REFUSED_STUNNED := "stunned"
const REFUSED_LOCKED := "locked"
const REFUSED_COOLDOWN := "cooldown"
const REFUSED_GAUGE := "gauge"
const REFUSED_BUSY := "busy"


## Erreurs de structure d'une fiche de héros (liste vide = fiche valide).
static func validate(data: Dictionary) -> Array[String]:
	var errors: Array[String] = []
	var id := str(data.get("id", "?"))
	if typeof(data.get("schema_version")) not in [TYPE_INT, TYPE_FLOAT]:
		errors.append("%s : schema_version manquant" % id)
	for key in ["id", "name", "role", "role_id"]:
		if str(data.get(key, "")) == "":
			errors.append("%s : champ « %s » manquant" % [id, key])
	var stats: Variant = data.get("stats")
	if not stats is Dictionary:
		errors.append("%s : bloc « stats » manquant" % id)
	else:
		for key in REQUIRED_STATS:
			if typeof((stats as Dictionary).get(key)) not in [TYPE_INT, TYPE_FLOAT]:
				errors.append("%s : stats.%s manquant" % [id, key])
	for piece in PIECES:
		var block: Variant = data.get(piece)
		if not block is Dictionary:
			errors.append("%s : pièce « %s » manquante" % [id, piece])
		elif str((block as Dictionary).get("name", "")) == "":
			errors.append("%s : la pièce « %s » n'a pas de nom" % [id, piece])
	var skill: Dictionary = data.get("skill", {}) if data.get("skill") is Dictionary else {}
	if float(skill.get("cooldown", 0.0)) <= 0.0:
		errors.append("%s : skill.cooldown doit être > 0" % id)
	var ult: Dictionary = data.get("ultimate", {}) if data.get("ultimate") is Dictionary else {}
	if float(ult.get("charge_max", 0.0)) <= 0.0:
		errors.append("%s : ultimate.charge_max doit être > 0" % id)
	return errors


## Noms affichables des 4 pièces, dans l'ordre des touches.
static func piece_names(data: Dictionary) -> Array[String]:
	var names: Array[String] = []
	for piece in PIECES:
		names.append(str((data.get(piece, {}) as Dictionary).get("name", piece)))
	return names


## Décision serveur pour la compétence. `state` : authority, dead, stunned, locked, cooldown_left, recast.
## Une relance (rappel de la lame, seconde pression) n'attend pas la recharge mais reste refusée étourdi ou mort.
static func skill_refusal(state: Dictionary) -> String:
	var common := _common_refusal(state)
	if common != OK:
		return common
	if not bool(state.get("recast", false)) and float(state.get("cooldown_left", 0.0)) > 0.0:
		return REFUSED_COOLDOWN
	return OK


## Décision serveur pour l'ultime. `state` : authority, dead, stunned, locked, gauge_full, casting.
static func ultimate_refusal(state: Dictionary) -> String:
	var common := _common_refusal(state)
	if common != OK:
		return common
	if bool(state.get("casting", false)):
		return REFUSED_BUSY
	if not bool(state.get("gauge_full", false)):
		return REFUSED_GAUGE
	return OK


## R8 / TR-heros-004 : un objet qui vise un héros (`hero`) déclare la pièce du kit qu'il modifie (`kit`).
## Le héros n'est pas modifié : la pièce lit l'effet de l'objet (stat ou effet spécial) au moment où elle agit.
## Renvoie les erreurs (objet sans étiquette, étiquette inconnue, héros inconnu).
static func item_kit_errors(items: Array, hero_ids: Array) -> Array[String]:
	var errors: Array[String] = []
	for item: Dictionary in items:
		var id := str(item.get("id", "?"))
		var piece := str(item.get("kit", ""))
		if item.has("hero"):
			if not str(item["hero"]) in hero_ids:
				errors.append("%s : héros « %s » inconnu" % [id, item["hero"]])
			if piece == "":
				errors.append("%s : objet de héros sans étiquette de pièce « kit »" % id)
		if piece != "" and not piece in PIECES:
			errors.append("%s : pièce « %s » inconnue" % [id, piece])
	return errors


## F4 : recharge de la compétence = base × `skill_cooldown_mult` (le plancher est appliqué par Stats).
static func skill_cooldown(base: float, cooldown_mult: float) -> float:
	return maxf(base * cooldown_mult, 0.0)


static func _common_refusal(state: Dictionary) -> String:
	if not bool(state.get("authority", true)):
		return REFUSED_CLIENT
	if bool(state.get("dead", false)):
		return REFUSED_DEAD
	if bool(state.get("stunned", false)):
		return REFUSED_STUNNED
	if bool(state.get("locked", false)):
		return REFUSED_LOCKED
	return OK
