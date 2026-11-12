extends RefCounted
## Économie du forgeron, limitée à la partie en cours.
## Le solde vit dans un `Wallet` (GDD Monnaies & matériaux n° 20) : `gold`, `ferrite` et `bones` restent des
## accesseurs vers ce portefeuille. Les gains (drops) sont décrits dans `currencies.json` et tirés par
## `DropTables` ; ce fichier ne garde que les services du forgeron (coûts, rangs, mutations).

const Wallet := preload("res://src/gameplay/economy/wallet.gd")
const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")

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
const DAMAGE_PER_RANK := 0.10
const SPEED_BONUS := 0.20
const SKILL_COOLDOWN := 0.80
const MUTATIONS := ["tranchant", "resonance"]
const SOURCE := "forge:arme"

## Portefeuille du héros (partagé avec `MatchServer.wallet(slot)`).
var wallet: Wallet
var gold: int:
	get:
		return wallet.amount("gold")
	set(value):
		wallet.set_amount("gold", value)
var ferrite: int:
	get:
		return wallet.amount("ferrite")
	set(value):
		wallet.set_amount("ferrite", value)
var bones: int:
	get:
		return wallet.amount("bones")
	set(value):
		wallet.set_amount("bones", value)
var rank := 0
var mutations: Array[String] = []
var augment_rank := 0


func _init(shared_wallet: Wallet = null) -> void:
	wallet = shared_wallet if shared_wallet != null else Wallet.new(GameData.get_domain("currencies"))


## Crédite directement les gains d'un ennemi (tables `normal` / `elite` de currencies.json). `rng` : flux
## `drops:<slot>` ; sans flux, seuls l'or et les gains garantis sont crédités. Renvoie le surplus au plafond.
func reward(wave: int, elite: bool, rng: GameRng = null, affix := "", luck := 0.0) -> Dictionary:
	return wallet.earn(DropTables.roll(GameData.get_domain("currencies"), "elite" if elite else "normal",
		{"wave": wave, "affix": affix, "luck": luck}, rng))


func reward_boss(rng: GameRng = null, luck := 0.0) -> Dictionary:
	return wallet.earn(DropTables.roll(GameData.get_domain("currencies"), "boss", {"luck": luck}, rng))


func reward_short_wave(wave: int) -> Dictionary:
	return wallet.earn(DropTables.roll(GameData.get_domain("currencies"), "short_wave", {"wave": wave}, null))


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


func _missing_resources(gold_cost: int, material_cost: int, _balance: int, material: String) -> String:
	return wallet.refusal({"gold": gold_cost, ("bones" if material == "os de rouille" else "ferrite"): material_cost})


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
		"augment_rank": augment_rank, "wallet": wallet.snapshot()}


func restore(data: Dictionary) -> void:
	# Les autres matériaux viennent du portefeuille complet ; or, ferrite et os gardent leurs clés historiques.
	if data.has("wallet"):
		wallet.restore(data["wallet"])
	var start: Dictionary = GameData.get_domain("currencies").get("start", {})
	gold = int(data.get("gold", start.get("gold", 0)))
	ferrite = int(data.get("ferrite", start.get("ferrite", 0)))
	bones = int(data.get("bones", bones))
	rank = clampi(int(data.get("rank", 0)), 0, MAX_RANK)
	augment_rank = clampi(int(data.get("augment_rank", data.get("crescent_rank", 0))), 0, mini(rank / 2, AUGMENT_GOLD.size()))
	mutations.clear()
	for branch in data.get("mutations", [data.get("mutation", "")]):
		if MUTATIONS.has(branch) and not mutations.has(branch) \
				and rank >= (MUTATION_RANK if mutations.is_empty() else SECOND_MUTATION_RANK):
			mutations.append(branch)
