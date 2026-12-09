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


## Passif « armure → puissance » (Brèche, « Acier résonant ») : part de dégâts gagnée pour `bonus_armor` points
## d'armure au-dessus de la base. `scale` (augment « Acier vivant », ≥ 1) multiplie le taux ET le plafond.
## Exemple : `armor_power(40.0, 0.005, 0.4, 1.0)` → 0,2 ; `armor_power(200.0, 0.005, 0.4, 1.3)` → 0,52 (plafond).
static func armor_power(bonus_armor: float, per_point: float, cap: float, scale: float = 1.0) -> float:
	var factor := maxf(scale, 1.0)
	return minf(maxf(bonus_armor, 0.0) * per_point * factor, cap * factor)


## Longueur visible (m) de la rallonge d'énergie de l'épée : le bonus de portée du combo, ramené à l'échelle de
## l'arme par `per_reach`. Exemple : `energy_extension_length(1.35, 2.8, 0.6)` → 0,588 ; sans bonus → 0.
static func energy_extension_length(reach_mult: float, attack_range: float, per_reach: float) -> float:
	return maxf(reach_mult - 1.0, 0.0) * attack_range * per_reach


## Recharge restante après un raccourci (augment « Mesure d'avance ») : on retire `cut` secondes sans jamais
## descendre sous `floor` ; une recharge déjà sous le plancher n'est pas touchée.
## Exemple : `cooldown_after_cut(3.0, 0.45, 1.0)` → 2,55 ; `cooldown_after_cut(1.2, 0.45, 1.0)` → 1,0 ;
## `cooldown_after_cut(0.6, 0.45, 1.0)` → 0,6.
static func cooldown_after_cut(left: float, cut: float, floor_left: float) -> float:
	if cut <= 0.0:
		return left
	return maxf(left - cut, minf(left, maxf(floor_left, 0.0)))


## Armure gagnée en garde (augment « Blindage réactif ») après un coup encaissé : +`step` × `level`, plafonnée à
## `cap` × `level`. `level` = stat `guard_armor_add` (0 = augment absent → 0).
## Exemple : `guard_armor_after(18.0, 2.0, 20.0, 1.0)` → 20 ; `guard_armor_after(0.0, 2.0, 20.0, 0.0)` → 0.
static func guard_armor_after(current: float, step: float, cap: float, level: float) -> float:
	if level <= 0.0:
		return current
	return maxf(current, minf(current + step * level, cap * level))


## Augment « Parade parfaite » (Brèche) : un coup encaissé dans les `window` s qui suivent la pose de la garde
## remplit le stock d'un coup. Les ticks de zone (`soft`) ne comptent jamais : la parade se gagne sur un vrai coup.
## Exemple : `is_perfect_guard(0.1, 0.17, false)` → vrai ; `is_perfect_guard(0.2, 0.17, false)` → faux.
static func is_perfect_guard(elapsed: float, window: float, soft: bool) -> bool:
	return window > 0.0 and not soft and elapsed >= 0.0 and elapsed <= window


## Esquive au dernier moment (`hero_controller.json > read_dodge`) : un coup ennemi qui arrive pendant
## l'invulnérabilité du dash est « lu » s'il est un vrai coup (pas une zone persistante : `soft`) et si ce dash n'a pas
## déjà été lu. Exemple : `is_read_dodge(true, false, false)` → vrai ; `is_read_dodge(true, true, false)` → faux.
static func is_read_dodge(dashing: bool, already_read: bool, soft: bool) -> bool:
	return dashing and not already_read and not soft


## Recharge restante du dash après une esquive lue : le dash redevient prêt `refill` s après la fin du dash en cours
## (`dash_left` s), jamais plus tard qu'avant (min avec `current`), jamais plus tôt que le plancher `floor_extra`
## après la fin du dash (décision du 2026-11-21).
## Exemple : `read_dodge_cooldown(0.6, 0.1, 0.25, 0.25)` → 0.35 ; `read_dodge_cooldown(0.2, 0.1, 0.25, 0.25)` → 0.2.
static func read_dodge_cooldown(current: float, dash_left: float, refill: float, floor_extra: float) -> float:
	return minf(current, maxf(dash_left, 0.0) + maxf(refill, floor_extra))


## Pulsations restantes du Sceau qui comptent pour « Braise contenue » (audit des héros 2026-12-05) : celles ajoutées
## par le Soufflet ardent (`extra`) ne comptent pas ; elles sont comptées comme les dernières à tomber (lecture la plus
## stricte : détoner tôt avec le Soufflet ne rend que les pulsations de base restantes au-delà des siennes). Pure.
## Exemple : `contained_base_pulses(5, 2)` → 3 ; `contained_base_pulses(1, 2)` → 0 ; `contained_base_pulses(3, 0)` → 3.
static func contained_base_pulses(pulses_left: int, extra: int) -> int:
	return maxi(pulses_left - maxi(extra, 0), 0)


## Augment « Braise contenue » (Sévère) : dégâts ajoutés à la détonation = pulsations restantes × dégâts d'une
## pulsation × `mult` (0 = augment absent). Détoner tôt ne fait plus perdre de dégâts.
## Exemple : `contained_seal_bonus(2, 12.0, 1.5)` → 36 ; `contained_seal_bonus(2, 12.0, 0.0)` → 0.
static func contained_seal_bonus(pulses_left: int, pulse_damage: float, mult: float) -> float:
	return maxf(float(pulses_left), 0.0) * maxf(pulse_damage, 0.0) * maxf(mult, 0.0)


## Réduction de recharge accordée par un arrachement de rouille, bornée par ce qui reste du plafond du lancer
## (augment « Tranche dévorante » : sans plafond, quatre cibles à 3 marques rendraient la lame prête aussitôt).
## Exemple : `capped_cut(0.9, 1.5)` → 0,9 ; `capped_cut(0.9, 0.4)` → 0,4 ; plafond < 0 = pas de plafond.
static func capped_cut(requested: float, budget_left: float) -> float:
	if budget_left < 0.0:
		return maxf(requested, 0.0)
	return clampf(requested, 0.0, budget_left)


## Légendaire « Cape du Dernier Souffle » (Second souffle) : soin d'un coup pendant la riposte = `ratio` × dégâts
## infligés, sans dépasser ce qu'il reste du plafond `cap_left` ni les PV manquants.
## Exemple : `riposte_heal(40.0, 0.6, 50.0, 100.0)` → 24 ; `riposte_heal(40.0, 0.6, 10.0, 100.0)` → 10.
static func riposte_heal(damage: float, ratio: float, cap_left: float, missing: float) -> float:
	return maxf(minf(minf(damage * ratio, cap_left), missing), 0.0)


## Recharge du Second souffle : kills restants avant de se réarmer après un déclenchement.
## Exemple : `breath_kills_after(30, 1)` → 29 ; `breath_kills_after(0, 1)` → 0 (déjà prête).
static func breath_kills_after(left: int, kills: int) -> int:
	return maxi(left - maxi(kills, 0), 0)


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


## Écart angulaire (radians) entre deux lames boomerang voisines quand le Fantassin en lance `total`.
## L'écart vaut `step_deg`, réduit pour que l'éventail ne dépasse jamais ±`max_side_deg` de chaque côté.
## Exemple : `blade_fan_step(3, 22, 75)` → 22° ; `blade_fan_step(11, 22, 75)` → 15° (5 lames par côté).
static func blade_fan_step(total: int, step_deg: float, max_side_deg: float) -> float:
	var per_side := ceili(maxi(total - 1, 0) / 2.0)
	if per_side == 0:
		return 0.0
	return deg_to_rad(minf(step_deg, max_side_deg / per_side))


## Décalage angulaire de la lame `index` : 0 au centre, puis alternance droite, gauche, en s'écartant.
## Exemple avec un écart `step` : 0 → 0 ; 1 → +step ; 2 → −step ; 3 → +2·step.
static func blade_fan_offset(index: int, step: float) -> float:
	if index <= 0:
		return 0.0
	return step * ceilf(index / 2.0) * (1.0 if index % 2 == 1 else -1.0)
