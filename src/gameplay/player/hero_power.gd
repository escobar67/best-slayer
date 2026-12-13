extends RefCounted
## Équilibre entre héros (GDD Héros & compétences R6, R7, F1, profil de dégâts par rôle) : logique pure, données dans
## `heroes/roles.json` (bandes par rôle, profil de dégâts, réglages de F1) et `heroes/<id>.json` (stats, combo,
## compétence, bloc `balance` et ses mesures).
## Outil d'observation : il calcule, les tests décident.

const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")


## Stats hors de la bande de leur rôle (`role_id`). Liste vide = fiche conforme.
static func role_violations(hero: Dictionary, roles: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var id := str(hero.get("id", "?"))
	var role := str(hero.get("role_id", ""))
	if not roles.has(role):
		out.append("%s : rôle « %s » inconnu" % [id, role])
		return out
	var stats: Dictionary = hero.get("stats", {})
	var bands: Dictionary = roles[role]
	for key: String in bands:
		var band: Array = bands[key]
		var value := float(stats.get(key, 0.0))
		if value < float(band[0]) - 0.0001 or value > float(band[1]) + 0.0001:
			out.append("%s (%s) : %s = %s hors de [%s ; %s]" % [id, role, key, value, band[0], band[1]])
	return out


## PV effectifs (Combat F1) : PV / (1 − min(A / (A + 100), 0,6)).
static func effective_health(stats: Dictionary) -> float:
	var armor := float(stats.get("armor", 0.0))
	return float(stats.get("max_health", 1.0)) / (1.0 - minf(armor / (armor + CombatMath.ARMOR_K), CombatMath.ARMOR_MAX))


## DPS de la rotation de référence sur une cible (attaque + compétence, sans ultime ni objet) :
## combo enchaîné sans pause (phases en ticks à 60 Hz), critique moyen, compétence lancée dès sa recharge.
static func rotation_dps(hero: Dictionary, crit_damage: float) -> float:
	var atk: Dictionary = hero.get("attack", {})
	var damage: Array = atk.get("combo_damage", [])
	if damage.is_empty():
		return 0.0
	var ticks := _sum(atk.get("phases", [])) * (damage.size() - 1) + _sum(atk.get("finisher_phases", atk.get("phases", [])))
	var crit := float((hero.get("stats", {}) as Dictionary).get("crit_chance", 0.0))
	var attack_dps := _sum(damage) / maxf(ticks / 60.0, 0.001) * (1.0 + crit * (crit_damage - 1.0))
	var sk: Dictionary = hero.get("skill", {})
	var bal: Dictionary = hero.get("balance", {})
	var per_cast := float(sk.get("damage", 0.0)) * float(bal.get("skill_hits_per_cast", 1)) + float(bal.get("skill_bonus_per_cast", 0.0))
	var cooldown := float(sk.get("cooldown", 0.0))
	return attack_dps + (per_cast / cooldown if cooldown > 0.0 else 0.0)


## F1 : score de puissance de `hero` par rapport à `reference`.
static func power_score(hero: Dictionary, reference: Dictionary, cfg: Dictionary, crit_damage: float) -> float:
	var ehp_ratio := effective_health(hero.get("stats", {})) / effective_health(reference.get("stats", {}))
	var dps_ratio := rotation_dps(hero, crit_damage) / maxf(rotation_dps(reference, crit_damage), 0.001)
	var speed := float((hero.get("stats", {}) as Dictionary).get("move_speed", 0.0)) / float(cfg.get("reference_speed", 7.0))
	var control := float((hero.get("balance", {}) as Dictionary).get("control_bonus", 0.0))
	return pow(ehp_ratio, float(cfg.get("ehp_weight", 0.4))) * pow(dps_ratio, float(cfg.get("dps_weight", 0.4))) \
			* pow(speed, float(cfg.get("speed_weight", 0.2))) * (1.0 + control)


## Profil de dégâts par rôle (décision de Juan David, 2026-12-02 ; `roles.json > damage_profile`) : rapport du DPS
## mesuré de `hero` à celui de `reference` (`balance.measured.<key>`, `key` = "boss_dps_l1" ou "wave_dps_l1").
## 0 si l'un des deux n'a pas de mesure. Exemple : Demain-9 115 / Fantassin 89 sur boss → 1,29.
static func measured_ratio(hero: Dictionary, reference: Dictionary, key: String) -> float:
	var mine := float(((hero.get("balance", {}) as Dictionary).get("measured", {}) as Dictionary).get(key, 0.0))
	var ref := float(((reference.get("balance", {}) as Dictionary).get("measured", {}) as Dictionary).get(key, 0.0))
	return mine / ref if mine > 0.0 and ref > 0.0 else 0.0


## Rapport de vitesse de nettoyage d'une vraie vague (banc, essai « nettoyage », 2026-12-08) : temps de `reference`
## divisé par celui de `hero` (`balance.measured.clear_s_l1`) ; > 1 = `hero` nettoie plus vite. 0 sans mesure.
## Exemple : Fantassin 8,2 s, Sévère 6,4 s → 1,28.
static func clear_ratio(hero: Dictionary, reference: Dictionary) -> float:
	var mine := float(((hero.get("balance", {}) as Dictionary).get("measured", {}) as Dictionary).get("clear_s_l1", 0.0))
	var ref := float(((reference.get("balance", {}) as Dictionary).get("measured", {}) as Dictionary).get("clear_s_l1", 0.0))
	return ref / mine if mine > 0.0 and ref > 0.0 else 0.0


## Rapport de l'axe `axis` (« boss » ou « wave ») au héros de référence. L'axe « wave » suit `profile.wave_metric` :
## « clear » = vitesse de nettoyage d'une vraie vague (`clear_ratio`), sinon DPS mesuré en groupe (`wave_dps_l1`).
static func axis_ratio(hero: Dictionary, reference: Dictionary, profile: Dictionary, axis: String) -> float:
	if axis == "wave" and str(profile.get("wave_metric", "dps")) == "clear":
		return clear_ratio(hero, reference)
	return measured_ratio(hero, reference, axis + "_dps_l1")


## Écarts de `hero` à son profil de rôle (`profile` = roles.json > damage_profile) : liste de « boss » / « wave » hors
## bande, « mesure » si le héros n'a pas de mesure ; vide si son rôle n'a pas de profil ou s'il est dans les bandes.
static func profile_violations(hero: Dictionary, reference: Dictionary, profile: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var bands: Dictionary = (profile.get("roles", {}) as Dictionary).get(str(hero.get("role_id", "")), {})
	if bands.is_empty():
		return out
	for axis: String in ["boss", "wave"]:
		var ratio := axis_ratio(hero, reference, profile, axis)
		var band: Array = bands.get(axis, [0.0, INF])
		if ratio <= 0.0:
			out.append("mesure")
			return out
		if ratio < float(band[0]) - 0.005 or ratio > float(band[1]) + 0.005:
			out.append(axis)
	return out


## Vrai si P est dans la fenêtre `cfg.band` (R7). Indicatif depuis le 2026-12-02 (profil par rôle).
static func in_band(score: float, cfg: Dictionary) -> bool:
	var band: Array = cfg.get("band", [0.95, 1.05])
	return score >= float(band[0]) - 0.0001 and score <= float(band[1]) + 0.0001


static func _sum(values: Array) -> float:
	var total := 0.0
	for v in values:
		total += float(v)
	return total
