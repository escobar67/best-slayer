extends RefCounted
## Mutateurs actifs d'une partie (GDD Mutateurs de partie, R4, R5, R7).
## Pose les modificateurs de stats sous la source « mutator:<id> » (ADR-0008) et expose les crochets nommés
## que lisent le MatchServer, le directeur de vagues et l'habillage d'arène. Aucun code par mutateur ici :
## tout vient de assets/data/mutators.json.

const SOURCE_PREFIX := "mutator:"
## Durées d'attaque des ennemis mises à l'échelle par la stat « attack_cooldown_mult » (Cadence Folle)
const ENEMY_COOLDOWN_PROPS: Array[String] = ["recover_time", "fire_interval"]

## Identifiants actifs, dans l'ordre du tirage
var ids: Array[String] = []

var _catalog := {}


## `data` : domaine « mutators » ; `active_ids` : résultat du tirage (les identifiants inconnus sont ignorés).
func _init(data: Dictionary = {}, active_ids: Array = []) -> void:
	_catalog = data.get("mutators", {})
	for id: Variant in active_ids:
		if _catalog.has(str(id)) and not ids.has(str(id)):
			ids.append(str(id))


## Source des modificateurs d'un mutateur (« mutator:sang_chaud »).
static func source(id: String) -> String:
	return SOURCE_PREFIX + id


func is_empty() -> bool:
	return ids.is_empty()


func is_active(id: String) -> bool:
	return ids.has(id)


## Vrai si un mutateur actif porte ce crochet.
func has_hook(hook_name: String) -> bool:
	for id in ids:
		if ((_catalog[id] as Dictionary).get("hooks", {}) as Dictionary).has(hook_name):
			return true
	return false


## Valeur d'un crochet nommé (premier mutateur actif qui le porte), ou `default`.
func hook(hook_name: String, default: float = 0.0) -> float:
	for id in ids:
		var hooks: Dictionary = (_catalog[id] as Dictionary).get("hooks", {})
		if hooks.has(hook_name):
			return float(hooks[hook_name])
	return default


## Pose sur `block` les modificateurs destinés à `side` (« players » ou « enemies »). Idempotent :
## les anciennes sources « mutator:* » de ces mutateurs sont retirées d'abord. Renvoie le nombre posé.
func apply_to(block: RefCounted, side: String) -> int:
	if block == null:
		return 0
	var count := 0
	for id in ids:
		var m: Dictionary = _catalog[id]
		block.remove_source(source(id))
		for mod: Dictionary in m.get("modifiers", []):
			var scope := str(mod.get("scope", m.get("scope", "both")))
			if scope != "both" and scope != side:
				continue
			var stat := StringName(str(mod.get("stat", "")))
			if not block.has_stat(stat):
				continue
			if block.add_modifier(stat, str(mod.get("layer", "add")), float(mod.get("value", 0.0)), source(id)):
				count += 1
	return count


## Retire tous les modificateurs de ces mutateurs.
func remove_from(block: RefCounted) -> void:
	if block == null:
		return
	for id in ids:
		block.remove_source(source(id))


## Ennemi à l'apparition (R4) : modificateurs, PV remis à l'échelle si « max_health » a changé,
## durées d'attaque multipliées par « attack_cooldown_mult » (bornée par la formule des recharges).
func apply_to_enemy(enemy: Object) -> void:
	var block: RefCounted = enemy.get("stat_block")
	if block == null or ids.is_empty():
		return
	var health_before: float = block.get_stat(&"max_health")
	if apply_to(block, "enemies") == 0:
		return
	var health_after: float = block.get_stat(&"max_health")
	if health_before > 0.0 and not is_equal_approx(health_before, health_after):
		var ratio := health_after / health_before
		enemy.set("max_health", float(enemy.get("max_health")) * ratio)
		enemy.set("health", float(enemy.get("health")) * ratio)
	var cooldown: float = block.get_stat(&"attack_cooldown_mult") if block.has_stat(&"attack_cooldown_mult") else 1.0
	if is_equal_approx(cooldown, 1.0):
		return
	for prop in ENEMY_COOLDOWN_PROPS:
		if prop in enemy:
			enemy.set(prop, float(enemy.get(prop)) * cooldown)


## Crochet « on_kill_heal_pct » : PV après un kill (`pct` des PV max, jamais au-delà du maximum, jamais sur un mort).
static func kill_heal(current: float, max_health: float, pct: float) -> float:
	if current <= 0.0 or pct <= 0.0:
		return current
	return minf(current + max_health * pct, max_health)


## Lignes pour l'interface : [{id, label, desc, threat}] dans l'ordre du tirage.
func lines() -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for id in ids:
		var m: Dictionary = _catalog[id]
		out.append({"id": id, "label": str(m.get("label", id)), "desc": str(m.get("desc", "")),
			"threat": int(m.get("threat", 0))})
	return out


## Libellé d'un mutateur du catalogue (pour le détail des stats), ou l'identifiant s'il est inconnu.
static func label_of(data: Dictionary, id: String) -> String:
	return str(((data.get("mutators", {}) as Dictionary).get(id, {}) as Dictionary).get("label", id))


## Suspension : la liste des identifiants suffit (les valeurs viennent des données, figées par content_hash).
func snapshot() -> Array:
	return ids.duplicate()
