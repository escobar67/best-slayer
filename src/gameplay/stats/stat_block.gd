extends RefCounted
## Bloc de stats d'un combattant (ADR-0008, GDD Stats & modificateurs).
## Seul point d'entrée pour changer une stat : add_modifier / remove_source.
## Valeur finale (F1) : clamp((base + Σflat) × max(0, 1 + Σadd) × Πmult, min, max).
## Rendements décroissants (GDD Multijoueur PVE F12, stat avec `soft_cap` K > 0) : une somme de bonus S > 0 de la couche
## add devient S / (1 + S / K). Exemple K = 3 : +2,0 → +1,2. Une somme négative reste linéaire ; la couche mult n'est
## pas touchée.
## Recharges (kind "cooldown", F2) : base × clamp((1 + Σadd) × Πmult, 0,3 ; 2,0).
## Recharges en hâte (kind "haste", F12) : base × clamp(Πmult / (1 + R), 0,3 ; 2,0), R = −Σadd quand la somme est une
## réduction (sinon malus linéaire 1 + Σadd). Exemple : −0,48 et −0,62 → × 1 / 2,1 = 0,476.

signal stat_changed(stat: StringName, old_value: float, new_value: float)

const LAYERS: Array[String] = ["flat", "add", "mult"]
const COOLDOWN_MIN := 0.3
const COOLDOWN_MAX := 2.0

var _catalog: Dictionary
var _mods: Dictionary = {}   # stat -> Array[Dictionary]
var _cache: Dictionary = {}  # stat -> float


## `catalog` : {stat: {"base": float, "min": float, "max": float, "kind": "normal"|"cooldown"|"haste",
## "soft_cap": float (facultatif)}}
func _init(catalog: Dictionary) -> void:
	_catalog = catalog
	for stat: String in _catalog:
		_mods[stat] = []
		_cache[stat] = _compute(stat)


## Copie indépendante (mêmes modificateurs, aucun signal partagé) : sert aux aperçus « avant → après ».
func duplicate_block() -> RefCounted:
	var copy: RefCounted = get_script().new(_catalog)
	for key: String in _mods:
		(copy._mods as Dictionary)[key] = (_mods[key] as Array).duplicate(true)
		copy._refresh(key)
	return copy


func has_stat(stat: StringName) -> bool:
	return _catalog.has(String(stat))


## Ajoute un modificateur. `duration_ticks` < 0 = permanent. Renvoie false (avec une erreur) si refusé.
func add_modifier(stat: StringName, layer: String, value: float, source: String, duration_ticks: int = -1) -> bool:
	var key := String(stat)
	if not _catalog.has(key):
		push_error("StatBlock : stat inconnue « %s »" % key)
		return false
	if not LAYERS.has(layer):
		push_error("StatBlock : couche inconnue « %s »" % layer)
		return false
	if source.begins_with("meta:"):
		push_error("StatBlock : la méta-progression ne fournit jamais de modificateur (« %s »)" % source)
		return false
	(_mods[key] as Array).append({"layer": layer, "value": value, "source": source, "ticks_left": duration_ticks})
	_refresh(key)
	return true


func remove_source(source: String) -> void:
	for key: String in _mods:
		var list: Array = _mods[key]
		var before := list.size()
		list = list.filter(func(m: Dictionary) -> bool: return m["source"] != source)
		if list.size() != before:
			_mods[key] = list
			_refresh(key)


## À appeler une fois par tick de simulation : fait expirer les modificateurs temporaires.
func tick() -> void:
	for key: String in _mods:
		var list: Array = _mods[key]
		var changed := false
		var kept: Array = []
		for m: Dictionary in list:
			if m["ticks_left"] > 0:
				m["ticks_left"] -= 1
				if m["ticks_left"] == 0:
					changed = true
					continue
			kept.append(m)
		if changed:
			_mods[key] = kept
			_refresh(key)


func get_stat(stat: StringName) -> float:
	var key := String(stat)
	if not _cache.has(key):
		push_error("StatBlock : stat inconnue « %s »" % key)
		return 0.0
	return _cache[key]


## Décomposition pour l'interface : une entrée par modificateur, plus l'état du plafond et `soft_cap_delta`, l'écart
## (≤ 0) que les rendements décroissants retirent à la somme de la couche add (0 sans `soft_cap`).
func get_breakdown(stat: StringName) -> Dictionary:
	var key := String(stat)
	var entry: Dictionary = _catalog.get(key, {})
	var raw := _raw(key)
	var value := get_stat(stat)
	var sum_add := 0.0
	for m: Dictionary in _mods.get(key, []):
		if m["layer"] == "add":
			sum_add += float(m["value"])
	return {
		"base": float(entry.get("base", 0.0)),
		"modifiers": (_mods.get(key, []) as Array).duplicate(true),
		"value": value,
		"at_cap": raw >= float(entry.get("max", INF)),
		"at_floor": raw <= float(entry.get("min", -INF)),
		"soft_cap_delta": soft_capped(sum_add, float(entry.get("soft_cap", 0.0))) - sum_add,
	}


## F12 : somme de bonus de la couche add après rendements décroissants. `k` ≤ 0 ou somme ≤ 0 : inchangée.
## Exemples : soft_capped(2.0, 3.0) = 1,2 ; soft_capped(1.0, 1.5) = 0,6 ; soft_capped(−0.3, 3.0) = −0,3.
static func soft_capped(sum_add: float, k: float) -> float:
	if k <= 0.0 or sum_add <= 0.0:
		return sum_add
	return sum_add / (1.0 + sum_add / k)


## Rendements décroissants de la couche mult (questionnaire 2026-12-13 : « pas de plafond fixe, mais un calcul qui évite
## ×2 + ×2 + ×2 ») : le produit `prod` des facteurs reste intact jusqu'à `free` (×2), puis la part au-dessus est compressée :
## free + (prod − free) / (1 + (prod − free) / k). `k` ≤ 0 ou `prod` ≤ `free` : inchangé.
## Exemples (free 2, k 4) : ×1,5 → ×1,5 ; ×2 → ×2 ; ×4 → ×3,33 ; ×8 → ×4,4 ; ×16 → ×5,1.
static func mult_compressed(prod: float, k: float, free := 2.0) -> float:
	if k <= 0.0 or prod <= free:
		return prod
	var extra := prod - free
	return free + extra / (1.0 + extra / k)


## F12 : facteur de hâte d'une recharge avant la couche mult. Réduction (somme < 0) : 1 / (1 − somme) ; malus : 1 + somme.
## Exemples : haste_factor(−1.1) = 0,476 ; haste_factor(−0.48) = 0,676 ; haste_factor(0.2) = 1,2.
static func haste_factor(sum_add: float) -> float:
	return 1.0 / (1.0 - sum_add) if sum_add < 0.0 else 1.0 + sum_add


# --- interne ---------------------------------------------------------------

func _refresh(key: String) -> void:
	var old: float = _cache[key]
	var new_value := _compute(key)
	_cache[key] = new_value
	if not is_equal_approx(old, new_value):
		stat_changed.emit(StringName(key), old, new_value)


func _raw(key: String) -> float:
	var entry: Dictionary = _catalog[key]
	var flats: Array = []
	var adds: Array = []
	var mults: Array = []
	var exact_mult := 1.0
	for m: Dictionary in _mods.get(key, []):
		match m["layer"]:
			"flat": flats.append(m["value"])
			"add": adds.append(m["value"])
			"mult":
				# Les triches de l'Entraînement (source « practice ») restent des facteurs exacts, hors compression
				if str(m["source"]) == "practice":
					exact_mult *= float(m["value"])
				else:
					mults.append(m["value"])
	# Tri avant somme : le résultat ne dépend pas de l'ordre d'ajout, au bit près.
	flats.sort()
	adds.sort()
	mults.sort()
	var sum_flat := 0.0
	for v: float in flats:
		sum_flat += v
	var sum_add := 0.0
	for v: float in adds:
		sum_add += v
	var prod_mult := 1.0
	for v: float in mults:
		prod_mult *= v
	var base := float(entry.get("base", 0.0))
	var kind := str(entry.get("kind", "normal"))
	if kind == "cooldown":
		return base * clampf((1.0 + sum_add) * prod_mult * exact_mult, COOLDOWN_MIN, COOLDOWN_MAX)
	if kind == "haste":
		return base * clampf(prod_mult * exact_mult * haste_factor(sum_add), COOLDOWN_MIN, COOLDOWN_MAX)
	return (base + sum_flat) * maxf(0.0, 1.0 + soft_capped(sum_add, float(entry.get("soft_cap", 0.0)))) \
			* mult_compressed(prod_mult, float(entry.get("mult_soft_cap", 0.0)), float(entry.get("mult_free_until", 2.0))) * exact_mult


func _compute(key: String) -> float:
	var entry: Dictionary = _catalog[key]
	if str(entry.get("kind", "normal")) in ["cooldown", "haste"]:
		return _raw(key)
	return clampf(_raw(key), float(entry.get("min", -INF)), float(entry.get("max", INF)))
