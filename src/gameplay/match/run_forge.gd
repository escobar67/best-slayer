extends RefCounted
## Économie du forgeron, limitée à la partie en cours.

const MAX_RANK := 5
const MUTATION_RANK := 2
const SECOND_MUTATION_RANK := 4
const MUTATION_GOLD := 75
const AUGMENT_GOLD := [100, 150]
const AUGMENT_FERRITE := [3, 5]
const AUGMENTS := {
	"fantassin": {"label": "Coup de rappel", "effect": "+30 % de bonus par cran", "stat": &"recall_cut_mult", "layer": "add", "step": 0.30},
	"breche": {"label": "Portée des remparts", "effect": "+15 % par cran", "stat": &"rempart_range_mult", "layer": "add", "step": 0.15},
	"severe": {"label": "Croissant supplémentaire", "effect": "+1 lancer par cran · limite totale de 4",
		"stat": &"crescent_count_add", "layer": "flat", "step": 1.0},
	"demain_9": {"label": "Aller-retour", "effect": "+15 % de recharge du dash récupérée par cran",
		"stat": &"runner_dash_refund", "layer": "flat", "step": 0.15},
}
const KILLS_PER_FERRITE := 24
const DAMAGE_PER_RANK := 0.10
const SPEED_BONUS := 0.20
const SKILL_COOLDOWN := 0.80
const MUTATIONS := ["tranchant", "resonance"]
const SOURCE := "forge:arme"
const START_GOLD := 40
const START_FERRITE := 1

var gold := START_GOLD
var ferrite := START_FERRITE
var bones := 0
var rank := 0
var mutations: Array[String] = []
var augment_rank := 0
var ferrite_progress := 0


func reward(wave: int, elite: bool) -> void:
	var base := 12 if elite else 1
	gold = mini(9999, gold + ceili(base * (1.0 + 0.04 * wave)))
	if elite:
		ferrite = mini(99, ferrite + 1)
	else:
		ferrite_progress += 1
		if ferrite_progress >= KILLS_PER_FERRITE:
			ferrite = mini(99, ferrite + 1)
			ferrite_progress = 0


func reward_boss() -> void:
	gold = mini(9999, gold + 60)
	ferrite = mini(99, ferrite + 2)
	bones = mini(99, bones + 1)


func reward_short_wave(wave: int) -> void:
	gold = mini(9999, gold + 60)
	ferrite = mini(99, ferrite + 2)
	if wave in [4, 6]:
		bones = mini(99, bones + 1)


func upgrade_cost() -> int:
	return ceili(40.0 * pow(1.6, rank))


func refusal(action: String) -> String:
	if action == "upgrade":
		if rank >= MAX_RANK:
			return "Rang maximal"
		return _missing_resources(upgrade_cost(), rank + 1, ferrite, "ferrite")
	if action == "augment":
		if augment_rank >= AUGMENT_GOLD.size():
			return "Augmentations achetées"
		var required_rank := 2 + 2 * augment_rank
		if rank < required_rank:
			return "Arme +%d requise" % required_rank
		return _missing_resources(AUGMENT_GOLD[augment_rank], AUGMENT_FERRITE[augment_rank], ferrite, "ferrite")
	if not MUTATIONS.has(action):
		return "Service inconnu"
	if mutations.has(action):
		return "Mutation active"
	var required_rank := MUTATION_RANK if mutations.is_empty() else SECOND_MUTATION_RANK
	if rank < required_rank:
		return "Arme +%d requise" % required_rank
	return _missing_resources(MUTATION_GOLD, 1, bones, "os de rouille")


func _missing_resources(gold_cost: int, material_cost: int, balance: int, material: String) -> String:
	var missing: PackedStringArray = []
	if gold < gold_cost:
		missing.append("%d or" % (gold_cost - gold))
	if balance < material_cost:
		missing.append("%d %s" % [material_cost - balance, material])
	return "Il manque " + " et ".join(missing) if not missing.is_empty() else ""


func purchase(action: String) -> String:
	var reason := refusal(action)
	if reason != "":
		return reason
	if action == "upgrade":
		gold -= upgrade_cost()
		ferrite -= rank + 1
		rank += 1
	elif action == "augment":
		gold -= AUGMENT_GOLD[augment_rank]
		ferrite -= AUGMENT_FERRITE[augment_rank]
		augment_rank += 1
	else:
		gold -= MUTATION_GOLD
		bones -= 1
		mutations.append(action)
	return ""


func apply(block: RefCounted, hero_id: String) -> void:
	block.remove_source(SOURCE)
	if rank > 0:
		block.add_modifier(&"damage_mult", "add", rank * DAMAGE_PER_RANK, SOURCE)
	if mutations.has("tranchant"):
		block.add_modifier(&"attack_speed_mult", "add", SPEED_BONUS, SOURCE)
	if mutations.has("resonance"):
		block.add_modifier(&"skill_cooldown_mult", "mult", SKILL_COOLDOWN, SOURCE)
	var augment: Dictionary = AUGMENTS.get(hero_id, {})
	if augment_rank > 0 and augment.has("stat"):
		block.add_modifier(augment["stat"], augment["layer"], augment["step"] * augment_rank, SOURCE)


func snapshot() -> Dictionary:
	return {"gold": gold, "ferrite": ferrite, "bones": bones, "rank": rank, "mutations": mutations.duplicate(),
		"ferrite_progress": ferrite_progress, "augment_rank": augment_rank}


func restore(data: Dictionary) -> void:
	gold = clampi(int(data.get("gold", START_GOLD)), 0, 9999)
	ferrite = clampi(int(data.get("ferrite", START_FERRITE)), 0, 99)
	bones = clampi(int(data.get("bones", bones)), 0, 99)
	rank = clampi(int(data.get("rank", 0)), 0, MAX_RANK)
	ferrite_progress = clampi(int(data.get("ferrite_progress", 0)), 0, KILLS_PER_FERRITE - 1)
	augment_rank = clampi(int(data.get("augment_rank", data.get("crescent_rank", 0))), 0, mini(rank / 2, AUGMENT_GOLD.size()))
	mutations.clear()
	for branch in data.get("mutations", [data.get("mutation", "")]):
		if MUTATIONS.has(branch) and not mutations.has(branch) \
				and rank >= (MUTATION_RANK if mutations.is_empty() else SECOND_MUTATION_RANK):
			mutations.append(branch)
