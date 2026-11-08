extends RefCounted
## Un flux de hasard (GDD Hasard à graine, F3). N'utilise que randi() (32 bits) pour rester
## stable entre versions de Godot. Ne jamais appeler randf/randi globaux dans le gameplay.

const TWO_32 := 4294967296

var _rng := RandomNumberGenerator.new()


func _init(stream_seed: int = 0) -> void:
	_rng.seed = stream_seed


func get_state() -> int:
	return _rng.state


func set_state(state: int) -> void:
	_rng.state = state


## Entier inclusif dans [lo, hi], sans biais de modulo. Si lo == hi, ne consomme aucun tirage.
func int_range(lo: int, hi: int) -> int:
	if hi < lo:
		push_error("GameRng.int_range : lo (%d) > hi (%d)" % [lo, hi])
		return lo
	var n := hi - lo + 1
	if n == 1:
		return lo
	var limit := TWO_32 - (TWO_32 % n)
	var r := _rng.randi()
	while r >= limit:
		r = _rng.randi()
	return lo + (r % n)


## Flottant dans [0, 1).
func float01() -> float:
	return _rng.randi() / 4294967296.0


## Choix uniforme ; renvoie null sans consommer de tirage si le tableau est vide.
func pick(items: Array) -> Variant:
	if items.is_empty():
		return null
	return items[int_range(0, items.size() - 1)]


## Choix pondéré. Chaque élément est un Dictionary avec "id" et un poids entier (clé `weight_key`).
## Les éléments sont triés par id pour que l'ordre fourni ne change pas le résultat.
## Renvoie null sans consommer de tirage si le poids total est 0.
func pick_weighted(items: Array, weight_key: String = "weight") -> Variant:
	var sorted_items := items.duplicate()
	sorted_items.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a.get("id", "")) < str(b.get("id", "")))
	var total := 0
	for item: Dictionary in sorted_items:
		total += maxi(int(item.get(weight_key, 0)), 0)
	if total <= 0:
		return null
	var r := int_range(0, total - 1)
	var cumulative := 0
	for item: Dictionary in sorted_items:
		cumulative += maxi(int(item.get(weight_key, 0)), 0)
		if r < cumulative:
			return item
	return null


## Mélange de Fisher–Yates sur place. 0 ou 1 élément : renvoie le tableau tel quel, sans tirage.
func shuffle(items: Array) -> Array:
	for i in range(items.size() - 1, 0, -1):
		var j := int_range(0, i)
		var tmp: Variant = items[i]
		items[i] = items[j]
		items[j] = tmp
	return items


# --- Aides ajoutées pour le gameplay (vagues, IA, boss) -----------------------------------------

## Flottant dans [lo, hi).
func range_f(lo: float, hi: float) -> float:
	return lo + float01() * (hi - lo)


## Vrai avec la probabilité p.
func chance(p: float) -> bool:
	return float01() < p


## Choix pondéré avec un tableau de poids (flottants) parallèle à `items`, dans l'ordre fourni.
## Renvoie null sans consommer de tirage si le poids total est nul.
func pick_weighted_values(items: Array, weights: Array) -> Variant:
	var total := 0.0
	for w in weights:
		total += maxf(float(w), 0.0)
	if items.is_empty() or total <= 0.0:
		return null
	var roll := float01() * total
	for i in items.size():
		roll -= maxf(float(weights[i]), 0.0)
		if roll < 0.0:
			return items[i]
	return items[items.size() - 1]
