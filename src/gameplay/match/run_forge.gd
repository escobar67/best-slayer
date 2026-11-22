extends RefCounted
## Économie du forgeron, limitée à la partie en cours.
## Le solde vit dans un `Wallet` (GDD Monnaies & matériaux n° 20) : `gold`, `ferrite` et `bones` restent des
## accesseurs vers ce portefeuille. Les gains (drops) sont décrits dans `currencies.json` et tirés par
## `DropTables` ; ce fichier ne garde que les services du forgeron (coûts, rangs, mutations).

const Wallet := preload("res://src/gameplay/economy/wallet.gd")
const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")

## Forge de l'arme (GDD Monnaies & matériaux, « Forge de l'arme ») : chaque héros a ses voies (`forge.json`), chaque
## achat monte une voie d'un rang et le rang de l'arme est leur somme. Les mutations (or + os) restent communes.
## Actions : "track:<id>" (voie du héros) ou le nom d'une mutation ("tranchant", "resonance").
const SOURCE := "forge:arme"
const TRACK_PREFIX := "track:"
## Clés de refus partagées (voir `refusal`).
const REFUSAL_UNKNOWN := "forge.refusal.unknown"
const REFUSAL_COST := "forge.refusal.cost"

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
## Rang par voie : {"rallonge": 2, ...}. Le rang de l'arme est leur somme.
var tracks: Dictionary = {}
var mutations: Array[String] = []
var rank: int:
	get:
		var total := 0
		for id: String in tracks:
			total += int(tracks[id])
		return total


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


static func config() -> Dictionary:
	return GameData.get_domain("forge")


static func max_rank() -> int:
	return int(config().get("max_rank", 7))


## Arme et voies d'un héros : {"weapon": nom, "tracks": [{id, label, desc, stats, max}]} ({} si inconnu).
static func hero_forge(hero_id: String) -> Dictionary:
	return (config().get("heroes", {}) as Dictionary).get(hero_id, {})


static func track_def(hero_id: String, track_id: String) -> Dictionary:
	for track: Dictionary in hero_forge(hero_id).get("tracks", []):
		if str(track.get("id", "")) == track_id:
			return track
	return {}


## Coût du rang suivant de l'arme (le premier achat est le rang 0) : or = ceil(base × croissance^r), ferrite = r + 1.
## Exemple avec les valeurs livrées (40, ×1,4) : rang 0 → 40 or + 1 ferrite ; rang 2 → 79 or + 3 ferrite.
static func cost_at(next_rank: int) -> Dictionary:
	var cost: Dictionary = config().get("cost", {})
	return {"gold": ceili(float(cost.get("gold_base", 40)) * pow(float(cost.get("gold_growth", 1.4)), next_rank)),
		"ferrite": next_rank + 1}


func next_cost() -> Dictionary:
	return cost_at(rank)


func track_rank(track_id: String) -> int:
	return int(tracks.get(track_id, 0))


## Raison du refus d'une action pour `hero_id` ("" = possible), en CLÉ de traduction (assets/i18n/fr.po) : l'hôte
## l'envoie telle quelle à un invité, qui la traduit dans sa langue (`refusal_text`). Clés : forge.refusal.unknown,
## .max_rank, .track_max, .mutation_active, .rank_required:<rang>, .cost (le texte du manque se calcule avec le
## portefeuille, `refusal_text`).
func refusal(action: String, hero_id: String = "") -> String:
	if action.begins_with(TRACK_PREFIX):
		var track := track_def(hero_id, action.trim_prefix(TRACK_PREFIX))
		if track.is_empty():
			return REFUSAL_UNKNOWN
		if rank >= max_rank():
			return "forge.refusal.max_rank"
		if track_rank(str(track["id"])) >= int(track.get("max", 3)):
			return "forge.refusal.track_max"
		return REFUSAL_COST if not wallet.refusal(cost_of(action)).is_empty() else ""
	var mutation_cfg: Dictionary = config().get("mutations", {})
	if not (mutation_cfg.get("list", {}) as Dictionary).has(action):
		return REFUSAL_UNKNOWN
	if mutations.has(action):
		return "forge.refusal.mutation_active"
	var ranks: Array = mutation_cfg.get("ranks", [2, 4])
	var required_rank := int(ranks[mini(mutations.size(), ranks.size() - 1)])
	if rank < required_rank:
		return "forge.refusal.rank_required:%d" % required_rank
	return REFUSAL_COST if not wallet.refusal(cost_of(action)).is_empty() else ""


## Prix de l'action : prochain rang d'arme pour une voie, prix d'une mutation sinon.
func cost_of(action: String) -> Dictionary:
	if action.begins_with(TRACK_PREFIX):
		var cost := next_cost()
		return {"gold": int(cost["gold"]), "ferrite": int(cost["ferrite"])}
	var mutation_cfg: Dictionary = config().get("mutations", {})
	return {"gold": int(mutation_cfg.get("gold", 75)), "bones": int(mutation_cfg.get("bones", 1))}


## Texte d'un refus (`refusal`) dans la langue de CE poste ; `purse` et `cost` servent au manque de ressources. Pure.
static func refusal_text(code: String, purse: RefCounted, cost: Dictionary) -> String:
	if code == "":
		return ""
	if code == REFUSAL_COST:
		var missing: String = purse.call("refusal", cost) if purse != null else ""
		return missing if missing != "" else TranslationServer.translate("forge.unavailable")
	if code.begins_with("forge.refusal.rank_required:"):
		return TranslationServer.translate("forge.refusal.rank_required") % int(code.get_slice(":", 1))
	return TranslationServer.translate(code)


func purchase(action: String, hero_id: String = "") -> String:
	var reason := refusal(action, hero_id)
	if reason != "":
		return reason
	if action.begins_with(TRACK_PREFIX):
		var cost := next_cost()
		gold -= int(cost["gold"])
		ferrite -= int(cost["ferrite"])
		var id := action.trim_prefix(TRACK_PREFIX)
		tracks[id] = track_rank(id) + 1
	else:
		var mutation_cfg: Dictionary = config().get("mutations", {})
		gold -= int(mutation_cfg.get("gold", 75))
		bones -= int(mutation_cfg.get("bones", 1))
		mutations.append(action)
	return ""


## Applique la forge au bloc de stats du héros (source unique `forge:arme`, remplacée à chaque appel).
func apply(block: RefCounted, hero_id: String) -> void:
	block.remove_source(SOURCE)
	for track: Dictionary in hero_forge(hero_id).get("tracks", []):
		var ranks := track_rank(str(track["id"]))
		if ranks > 0:
			add_stats(block, track.get("stats", {}), ranks)
	var listed: Dictionary = (config().get("mutations", {}) as Dictionary).get("list", {})
	for branch in mutations:
		add_stats(block, (listed.get(branch, {}) as Dictionary).get("stats", {}), 1)


## Ajoute `times` fois des stats exprimées en clés d'objet (couche add/flat : valeur × fois ; mult : valeur^fois).
static func add_stats(block: RefCounted, item_stats: Dictionary, times: int) -> void:
	for key: String in item_stats:
		var target := StatCatalog.item_target(key)
		if target.is_empty():
			continue
		var value := float(item_stats[key])
		var total := pow(value, times) if str(target["layer"]) == "mult" else value * times
		block.add_modifier(StringName(str(target["stat"])), str(target["layer"]), total, SOURCE)


func snapshot() -> Dictionary:
	return {"gold": gold, "ferrite": ferrite, "bones": bones, "rank": rank, "tracks": tracks.duplicate(),
		"mutations": mutations.duplicate(), "wallet": wallet.snapshot()}


func restore(data: Dictionary) -> void:
	# Les autres matériaux viennent du portefeuille complet ; or, ferrite et os gardent leurs clés historiques.
	if data.has("wallet"):
		wallet.restore(data["wallet"])
	var start: Dictionary = GameData.get_domain("currencies").get("start", {})
	gold = int(data.get("gold", start.get("gold", 0)))
	ferrite = int(data.get("ferrite", start.get("ferrite", 0)))
	bones = int(data.get("bones", bones))
	tracks.clear()
	var budget := max_rank()
	var saved: Dictionary = data.get("tracks", {})
	var ids: Array = saved.keys()
	ids.sort()
	for id in ids:
		var ranks := clampi(int(saved[id]), 0, budget)
		if ranks > 0:
			tracks[str(id)] = ranks
			budget -= ranks
	mutations.clear()
	var mutation_cfg: Dictionary = config().get("mutations", {})
	var listed: Dictionary = mutation_cfg.get("list", {})
	var required: Array = mutation_cfg.get("ranks", [2, 4])
	for branch in data.get("mutations", [data.get("mutation", "")]):
		if listed.has(branch) and not mutations.has(branch) \
				and rank >= int(required[mini(mutations.size(), required.size() - 1)]):
			mutations.append(branch)
