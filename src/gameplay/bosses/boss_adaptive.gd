extends RefCounted
## Boss adaptatifs (GDD Boss adaptatifs, n° 13) — logique pure, sans scène ni hasard.
## Compte les directions d'esquive de chaque héros (gauche, droite, arrière, avant, vues depuis sa caméra), les fait
## décroître avec le temps de partie (F4), en tire au plus deux « habitudes » (F1) et la force du contre de chacune (F2).
## Le boss multiplie alors le poids de l'attaque-contre par (1 + force) au tirage (F3). Seuls les POIDS changent :
## ni PV, ni dégâts, ni télégraphe (R7).
##
##   var obs := BossAdaptive.new(GameData.get_domain("bosses")["adaptive"])
##   obs.record_dodge(1, Vector2(-1, 0))          # le joueur 1 esquive à gauche (x = droite, y = arrière)
##   obs.advance(delta)                            # temps de partie (décroissance toutes les `decay_period` s)
##   var p := obs.profile(1)                      # [{habit: "dodge_left", share: 0.73, force: 0.4}]
##   var m := BossAdaptive.weight_mults(p, {"dodge_left": "chain"})   # {"chain": 1.4}

const HABITS: Array[String] = ["dodge_left", "dodge_right", "dodge_back", "dodge_forward"]

var min_observations := 12.0
var threshold := 0.55
var force_max := 1.0
var second_force := 0.6
var max_habits := 2
var decay_period := 180.0
var decay_factor := 0.5
var dead_zone := 0.3

## Compteurs par emplacement de joueur : slot -> {habit -> nombre (décroît, donc flottant)}.
var counts := {}
## Habitudes déjà annoncées par le boss, par emplacement (R6 : une fois par habitude et par partie).
var announced := {}
var _clock := 0.0


func _init(cfg: Dictionary = {}) -> void:
	min_observations = float(cfg.get("min_observations", min_observations))
	threshold = float(cfg.get("threshold", threshold))
	force_max = float(cfg.get("force_max", force_max))
	second_force = float(cfg.get("second_force", second_force))
	max_habits = int(cfg.get("max_habits", max_habits))
	decay_period = float(cfg.get("decay_period", decay_period))
	decay_factor = float(cfg.get("decay_factor", decay_factor))
	dead_zone = float(cfg.get("dead_zone", dead_zone))


## Direction d'une esquive d'après l'entrée de déplacement au moment du dash (repère caméra : x = droite,
## y = arrière). "" si le joueur ne tenait aucune direction (dash dans l'axe du héros) : rien n'est compté.
static func classify(move: Vector2, zone := 0.3) -> String:
	if move.length() < zone:
		return ""
	if absf(move.x) > absf(move.y):
		return "dodge_right" if move.x > 0.0 else "dodge_left"
	return "dodge_back" if move.y > 0.0 else "dodge_forward"


## Compte une esquive du joueur `slot`. Renvoie l'habitude comptée ("" si aucune direction).
func record_dodge(slot: int, move: Vector2) -> String:
	var habit := classify(move, dead_zone)
	if habit == "":
		return ""
	var own: Dictionary = counts.get(slot, {})
	own[habit] = float(own.get(habit, 0.0)) + 1.0
	counts[slot] = own
	return habit


## Fait avancer le temps de partie : tous les `decay_period` s, chaque compteur est multiplié par `decay_factor` (F4).
func advance(seconds: float) -> void:
	if decay_period <= 0.0:
		return
	_clock += seconds
	while _clock >= decay_period:
		_clock -= decay_period
		for slot: Variant in counts:
			var own: Dictionary = counts[slot]
			for habit: Variant in own:
				own[habit] = float(own[habit]) * decay_factor


## Nombre d'esquives (décroissance comprise) observées pour ce joueur.
func total(slot: int) -> float:
	var sum := 0.0
	for v: Variant in (counts.get(slot, {}) as Dictionary).values():
		sum += float(v)
	return sum


## F2 — force du contre pour une part observée : clamp((part − seuil) / (1 − seuil), 0, 1) × force_max.
static func force_for(share: float, seuil: float, fmax: float) -> float:
	if seuil >= 1.0:
		return 0.0
	return clampf((share - seuil) / (1.0 - seuil), 0.0, 1.0) * fmax


## F1 + F2 — habitudes actives du joueur (au plus `max_habits`), de la plus marquée à la moins marquée :
## [{habit, share, force}]. Vide sous `min_observations` (CA-02) ou si aucune part n'atteint le seuil.
## Le second contre ne garde que `second_force` de sa force.
func profile(slot: int) -> Array:
	var sum := total(slot)
	var out: Array = []
	if sum < min_observations - 0.0001 or sum <= 0.0:
		return out
	var own: Dictionary = counts.get(slot, {})
	for habit in HABITS:   # ordre fixe : à part égale, le résultat ne dépend pas de l'ordre des esquives
		var share := float(own.get(habit, 0.0)) / sum
		if share >= threshold - 0.0001:
			out.append({"habit": habit, "share": share, "force": force_for(share, threshold, force_max)})
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return float(a["share"]) > float(b["share"]) or (is_equal_approx(float(a["share"]), float(b["share"]))
				and HABITS.find(str(a["habit"])) < HABITS.find(str(b["habit"]))))
	out = out.slice(0, maxi(max_habits, 0))
	for i in out.size():
		if i > 0:
			(out[i] as Dictionary)["force"] = float((out[i] as Dictionary)["force"]) * second_force
	return out


## F3 — multiplicateurs de poids par attaque pour un profil et la table de contres du boss (habitude -> attaque).
## Deux habitudes contrées par la même attaque : la plus forte compte (le poids reste ≤ × (1 + force_max)).
static func weight_mults(prof: Array, counters: Dictionary) -> Dictionary:
	var out := {}
	for h: Dictionary in prof:
		var attack := str(counters.get(str(h["habit"]), ""))
		if attack == "":
			continue
		out[attack] = maxf(float(out.get(attack, 1.0)), 1.0 + float(h["force"]))
	return out


## R6 — vrai la première fois seulement qu'une habitude de ce joueur est annoncée (l'appel la marque annoncée).
func take_announcement(slot: int, habit: String) -> bool:
	var own: Array = announced.get(slot, [])
	if own.has(habit):
		return false
	own.append(habit)
	announced[slot] = own
	return true


## Suspension : compteurs, annonces et horloge de décroissance (clés en texte pour le JSON).
func snapshot() -> Dictionary:
	var c := {}
	for slot: Variant in counts:
		c[str(slot)] = (counts[slot] as Dictionary).duplicate()
	var a := {}
	for slot: Variant in announced:
		a[str(slot)] = (announced[slot] as Array).duplicate()
	return {"counts": c, "announced": a, "clock": _clock}


## Reprise : profil recalculé à partir des compteurs restaurés, jamais ré-annoncé (Edge Cases).
func restore(data: Dictionary) -> void:
	counts = {}
	announced = {}
	for key: Variant in (data.get("counts", {}) as Dictionary):
		var own := {}
		var saved: Dictionary = data["counts"][key]
		for habit: Variant in saved:
			own[str(habit)] = float(saved[habit])
		counts[int(str(key))] = own
	for key: Variant in (data.get("announced", {}) as Dictionary):
		var list: Array = []
		for habit: Variant in data["announced"][key]:
			list.append(str(habit))
		announced[int(str(key))] = list
	_clock = float(data.get("clock", 0.0))
