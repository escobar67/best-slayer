extends RefCounted
## Sélection des attaques d'un boss (GDD Boss scriptés R4, F3). Logique pure, en ticks (ADR-0006).
##
## Une attaque est **prête** si : la phase courante est dans `[min_phase, max_phase]`, sa recharge est écoulée,
## la distance à la cible est dans `[min_range, max_range]` (clés facultatives), et elle n'a pas été utilisée
## `max_repeats` fois de suite. Tirage pondéré dans le flux fourni (`Rng.stream("boss")`) ; la dernière attaque
## voit son poids × `repeat_weight_mult`. Les ids sont triés : l'ordre des données ne change pas le tirage.
##
## Exemple :
##   var sel := BossAttackSelector.new(boss_data["attacks"], all_bosses["selection"])
##   var id := sel.choose(Rng.stream("boss"), phase, distance)   # "" → rien de prêt : se repositionner
##   sel.tick()                                                   # une fois par tick de physique

const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")

## Données des attaques : id -> {weight, cooldown (s), min_phase, max_phase, min_range, max_range, …}
var attacks: Dictionary = {}
var repeat_weight_mult := 0.5
var max_repeats := 2
## Dernières attaques lancées (la plus récente en dernier)
var history: Array[String] = []
## Recharges restantes, en ticks
var cooldowns: Dictionary = {}


func _init(attack_data: Dictionary = {}, selection_cfg: Dictionary = {}) -> void:
	attacks = attack_data
	repeat_weight_mult = float(selection_cfg.get("repeat_weight_mult", 0.5))
	max_repeats = int(selection_cfg.get("max_repeats", 2))


## Fait avancer les recharges d'un tick.
func tick() -> void:
	for k: String in cooldowns.keys():
		cooldowns[k] = maxi(int(cooldowns[k]) - 1, 0)


## Ids des attaques prêtes pour cette phase et cette distance (triés).
func ready_attacks(phase: int, dist: float) -> Array[String]:
	var out: Array[String] = []
	var ids: Array = attacks.keys()
	ids.sort()
	for id: String in ids:
		var a: Dictionary = attacks[id]
		if phase < int(a.get("min_phase", 1)) or phase > int(a.get("max_phase", 99)):
			continue
		if int(cooldowns.get(id, 0)) > 0:
			continue
		if dist < float(a.get("min_range", 0.0)) or dist > float(a.get("max_range", INF)):
			continue
		if _would_exceed_repeats(id):
			continue
		out.append(id)
	return out


## Poids effectif d'une attaque prête (F3 : × 0,5 si c'était la dernière).
func weight_of(id: String) -> float:
	var w := float((attacks[id] as Dictionary).get("weight", 1))
	if not history.is_empty() and history[-1] == id:
		w *= repeat_weight_mult
	return w


## Tire une attaque prête et l'enregistre. Renvoie "" (sans consommer de tirage) si aucune n'est prête.
func choose(rng: RefCounted, phase: int, dist: float) -> String:
	var options := ready_attacks(phase, dist)
	if options.is_empty():
		return ""
	var weights: Array = []
	for id in options:
		weights.append(weight_of(id))
	var id := str(rng.pick_weighted_values(options, weights))
	record(id)
	return id


## Enregistre une attaque lancée hors tirage (enchaînement scripté) : historique et recharge.
func record(id: String) -> void:
	history.append(id)
	while history.size() > maxi(max_repeats, 1) + 1:
		history.pop_front()
	var a: Dictionary = attacks.get(id, {})
	if a.has("cooldown"):
		cooldowns[id] = BossRules.to_ticks(float(a["cooldown"]))


func _would_exceed_repeats(id: String) -> bool:
	if history.size() < max_repeats:
		return false
	for i in range(history.size() - max_repeats, history.size()):
		if history[i] != id:
			return false
	return true
