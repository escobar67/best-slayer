extends RefCounted
## Tables de drop des ressources (GDD Monnaies & matériaux n° 20, règle 2, F1, F2 ; CA-03).
## Calcul pur sur `currencies.json` : le flux de hasard est fourni par l'appelant (`Rng.stream("drops:<slot>")`,
## ADR-0007), donc même graine ⇒ mêmes drops.
##
## Sources (`sources` des données) : "normal", "elite" (matériau garanti selon l'affixe), "boss",
## "short_wave" (prime de fin de vague du mode tranche), "chest".
##   var gains := DropTables.roll(cfg, "elite", {"wave": 5, "affix": "blinde", "luck": 10.0}, rng)
##   # → {"gold": 15, "ferrite": 1, "ash": 1}

const GameRng := preload("res://src/core/game_rng.gd")

const EPS := 0.000001


## F1 — Or par ennemi : ceil(base × (1 + gold_wave_growth × vague)).
static func gold_for(base: float, wave: int, config: Dictionary) -> int:
	if base <= 0.0:
		return 0
	return ceili(base * (1.0 + float(config.get("gold_wave_growth", 0.0)) * maxi(wave, 0)) - 0.0001)


## F2 — Probabilité d'un matériau : p_base × (1 + Chance × luck_factor), bornée à [0 ; 1].
static func material_chance(p_base: float, luck: float, config: Dictionary) -> float:
	return clampf(p_base * (1.0 + maxf(luck, 0.0) * float(config.get("luck_factor", 0.0))), 0.0, 1.0)


## Vrai si la prime de fin de vague s'applique à cette vague (liste `short_wave.waves`).
static func short_wave_rewarded(wave: int, config: Dictionary) -> bool:
	var table: Dictionary = (config.get("sources", {}) as Dictionary).get("short_wave", {})
	for w: Variant in table.get("waves", []):
		if int(w) == wave:
			return true
	return false


## Tire les gains d'une source. `context` : {"wave": int, "affix": String, "luck": float, "divisor": float} (tout est
## optionnel). Les matériaux à probabilité sont tirés dans l'ordre alphabétique des identifiants (indépendant de l'ordre
## du JSON) ; les gains garantis ne consomment aucun tirage. `rng` peut être null : aucun matériau aléatoire.
## `divisor` (GDD Multijoueur PVE P7, F9 ; 1 par défaut) : part d'un joueur en coop, M(N). L'or puis chaque quantité
## garantie (ordre alphabétique) valent `divided(q, divisor)` ; les probabilités sont divisées. Diviseur 1 : rien ne change
## et aucun tirage de plus.
static func roll(config: Dictionary, source: String, context: Dictionary, rng: GameRng) -> Dictionary:
	var table: Dictionary = (config.get("sources", {}) as Dictionary).get(source, {})
	var gains := {}
	if table.is_empty():
		return gains
	var wave := int(context.get("wave", 0))
	var divisor := maxf(float(context.get("divisor", 1.0)), 1.0)
	var gold := gold_for(float(table.get("gold_base", 0.0)), wave, config) + int(table.get("gold_flat", 0))
	gold = divided(gold, divisor, rng)
	if gold > 0:
		gains["gold"] = gold
	_add(gains, table.get("guaranteed", {}), divisor, rng)
	_add(gains, (table.get("by_affix", {}) as Dictionary).get(str(context.get("affix", "")), {}), divisor, rng)
	_add(gains, (table.get("by_wave", {}) as Dictionary).get(str(wave), {}), divisor, rng)
	var chances: Dictionary = table.get("chances", {})
	var keys: Array = chances.keys()
	keys.sort()
	var luck := float(context.get("luck", 0.0))
	for id: String in keys:
		var p := material_chance(float(chances[id]), luck, config) / divisor
		if p >= 1.0 or (p > 0.0 and rng != null and rng.chance(p)):
			gains[id] = int(gains.get(id, 0)) + 1
	return gains


## F9 (GDD Multijoueur PVE) : quantité `amount` ÷ `divisor` avec un arrondi aléatoire, x = amount / divisor →
## ⌊x⌋ + 1 avec la probabilité x − ⌊x⌋ (un tirage de `rng`), sinon ⌊x⌋. L'espérance vaut exactement x.
## Diviseur ≤ 1 : `amount` sans tirage ; sans flux : ⌊x⌋. Exemple : divided(2, 2,8, rng) → 1 (71 %) ou 0.
static func divided(amount: int, divisor: float, rng: GameRng) -> int:
	if divisor <= 1.0 + EPS or amount <= 0:
		return amount
	var x := float(amount) / divisor
	var whole := floori(x)
	if x - float(whole) > EPS and rng != null and rng.chance(x - float(whole)):
		whole += 1
	return whole


static func _add(gains: Dictionary, extra: Dictionary, divisor: float = 1.0, rng: GameRng = null) -> void:
	var ids: Array = extra.keys()
	ids.sort()
	for id: String in ids:
		var q := divided(int(extra[id]), divisor, rng)
		if q > 0:
			gains[id] = int(gains.get(id, 0)) + q
