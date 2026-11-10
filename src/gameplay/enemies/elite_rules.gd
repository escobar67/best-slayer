extends RefCounted
## Élites (GDD IA ennemie, R8, F3) : logique pure.
## PV = PV_type × mult_vague × health_mult ; dégâts × damage_mult ; XP × xp_mult ; kr = max(kr_type, kr_élite) ;
## taille × scale ; modificateurs propres au type (`elite_mods` dans enemies.json) ; un affixe exactement.

const GameRng := preload("res://src/core/game_rng.gd")


## Valeurs finales d'un Élite (avant armure et résistances). `type_data` = entrée du type, `elite` = bloc "elite".
static func elite_stats(type_data: Dictionary, elite: Dictionary, wave_mult: float) -> Dictionary:
	return {
		"health": float(type_data.get("health", 0.0)) * wave_mult * float(elite.get("health_mult", 5.0)),
		"damage": float(type_data.get("damage", 0.0)) * float(elite.get("damage_mult", 1.5)),
		"xp": int(type_data.get("xp", 1)) * int(elite.get("xp_mult", 8)),
		"knockback_resist": maxf(float(type_data.get("knockback_resist", 0.0)), float(elite.get("knockback_resist", 0.7))),
		"scale": float(elite.get("scale", 1.6)),
	}


## Multiplicateur propre au type pour un Élite (ex. "windup_mult" du Rouillard) ; 1 pour un ennemi normal.
static func type_mod(type_data: Dictionary, key: String, is_elite: bool) -> float:
	if not is_elite:
		return 1.0
	return float((type_data.get("elite_mods", {}) as Dictionary).get(key, 1.0))


## Garantit exactement un affixe à un Élite : celui donné par les Vagues s'il est connu, sinon un tirage uniforme
## (flux `spawns`, clés triées pour ne pas dépendre de l'ordre du JSON). Un ennemi normal n'a jamais d'affixe.
static func ensure_affix(is_elite: bool, affix: String, affixes: Dictionary, spawns: GameRng) -> String:
	if not is_elite:
		return ""
	if affixes.has(affix):
		return affix
	var keys: Array = affixes.keys()
	keys.sort()
	if keys.is_empty() or spawns == null:
		return ""
	return str(spawns.pick(keys))
