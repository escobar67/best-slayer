extends RefCounted
## Branchement du combat héros contre héros du Débordement sur `Combat.apply` (GDD multijoueur-pvp.md ; règles dans
## `pvp_combat_rules.gd`, valeurs dans `pvp.json > combat`). Chaque héros porte `pvp_team` (« » hors PvP, « rouge » / « bleu »
## en partie) : deux héros d'équipes différentes se touchent, deux héros d'une même équipe jamais.
## L'état par victime (plafond par seconde) et par action (amorti de la salve) vit dans les métadonnées du nœud victime.
## Simplification du prototype : les dégâts du chemin PvE (stat de dégâts, critique, armure) sont conservés, puis mis à
## l'échelle (`damage_scale` × coefficients par héros), amortis par action et plafonnés par seconde.

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")


## Débordement : faux hors des Brèches (GDD D2 R5, seule fenêtre de combat entre héros) ; posé par le directeur du mode,
## vrai partout ailleurs (scène d'essai sans arène coupée).
static var duels_open := true


## Remet les états statiques du PvP à leur valeur hors partie (duels ouverts, requêtes de coups sans les héros) :
## appelé à l'entrée ET à la sortie de toute partie, pour qu'aucune partie (ni test) n'hérite de la précédente.
static func reset_match_state() -> void:
	duels_open = true
	(load("res://src/gameplay/combat/hit_query.gd") as GDScript).set("pvp_active", false)


## Équipe de PvP d'un emplacement : les emplacements impairs sont « rouge », les pairs « bleu » (2v2 : 1 et 3 contre 2 et 4).
static func team_for_slot(slot: int) -> String:
	return "rouge" if slot % 2 == 1 else "bleu"


## Vrai si le paquet vient d'un héros et vise un héros d'une AUTRE équipe de PvP.
static func is_duel(packet: RefCounted, target: Object) -> bool:
	var src := packet.get("source") as Node
	if src == null or not is_instance_valid(src) or target == null or not duels_open:
		return false
	var a := str(src.get("pvp_team")) if src.get("pvp_team") != null else ""
	var b := str(target.get("pvp_team")) if target.get("pvp_team") != null else ""
	return a != "" and b != "" and a != b


## Dégâts retenus (entiers pour l'instant, minimum 1 si quelque chose passe) d'un coup héros → héros dont le chemin PvE
## a donné `pve_final`. `tick` : tick de simulation courant. Le serveur seul appelle cette fonction.
static func final_damage(packet: RefCounted, target: Object, pve_final: int, tick: int) -> int:
	var cfg: Dictionary = GameData.get_domain("pvp").get("combat", {})
	var src := packet.get("source") as Node
	var attacker := str(src.get("hero_id")) if src.get("hero_id") != null else ""
	var victim := str(target.get("hero_id")) if target.get("hero_id") != null else ""
	var max_health := float(target.get("max_health")) if target.get("max_health") != null else 100.0
	var scaled := Rules.scale_damage(float(pve_final), attacker, victim, 0.0, cfg)
	var ultimate := _is_ultimate(src, str(packet.get("tag")))
	var salvo: Object = _salvo(target, src, str(packet.get("tag")), tick, ultimate, cfg)
	var kept: float = salvo.add(scaled, max_health, ultimate, cfg)
	var burst: Object = _burst(target)
	kept = burst.admit(kept, tick, max_health, cfg)
	return maxi(1, int(round(kept))) if kept > 0.0 else 0


## Multiplicateur de critique d'un coup héros → héros adverse (audit combat PvP 2026-12-13, F-E2 ; audit objets §2.4) :
## C = 1 + κ × (crit_damage − 1), κ = `pvp.json > combat.crit_damage_ratio` (1 = comme en PvE). Exemple : ×2, κ 0,5 → ×1,5.
static func duel_crit_damage(crit_damage: float, cfg: Dictionary = {}) -> float:
	if cfg.is_empty():
		cfg = GameData.get_domain("pvp").get("combat", {})
	return 1.0 + float(cfg.get("crit_damage_ratio", 1.0)) * (crit_damage - 1.0)


static func _is_ultimate(src: Node, tag: String) -> bool:
	var gauge: Variant = src.get("_ult")
	return gauge != null and tag != "" and (gauge.get("ultimate_tags") as Array).has(tag)


static func _burst(target: Object) -> Object:
	if not target.has_meta("pvp_burst"):
		target.set_meta("pvp_burst", Rules.BurstWindow.new())
	return target.get_meta("pvp_burst")


## Salve en cours de cet attaquant sur cette victime pour cette étiquette de coup ; une nouvelle commence passé la fenêtre.
static func _salvo(target: Object, src: Node, tag: String, tick: int, ultimate: bool, cfg: Dictionary) -> Object:
	var salvos: Dictionary = target.get_meta("pvp_salvos", {})
	var key := "%d:%s" % [src.get_instance_id(), tag]
	var window := int(float(cfg.get("salvo_window_ult_s" if ultimate else "salvo_window_s", 1.0)) * float(Engine.physics_ticks_per_second))
	var entry: Variant = salvos.get(key)
	if entry == null or tick - int((entry as Array)[0]) >= window:
		# nouvelle salve : les salves closes (toutes fenêtres passées) sont purgées, la table ne grossit pas
		var longest := int(maxf(float(cfg.get("salvo_window_s", 1.0)), float(cfg.get("salvo_window_ult_s", 1.0))) * float(Engine.physics_ticks_per_second))
		for k: Variant in salvos.keys():
			if tick - int((salvos[k] as Array)[0]) >= longest:
				salvos.erase(k)
		entry = [tick, Rules.SalvoTracker.new()]
		salvos[key] = entry
		target.set_meta("pvp_salvos", salvos)
	return (entry as Array)[1]
