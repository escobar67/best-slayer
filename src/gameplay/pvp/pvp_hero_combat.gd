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
## Réglages de combat propres au mode en cours (`pvp.json > modes.<mode>.combat_override`), posés par son directeur
## et retirés à sa sortie : ils remplacent clé par clé `pvp.json > combat` (les Manches tuent moins vite que le
## Débordement). Vide : réglages communs.
static var mode_override: Dictionary = {}
## Débordement en ligne, hôte (lot 10) : fenêtre de duel jugée au tick que voyait un invité pour SON coup direct de ce
## tick (`judge_at`, posé par `pvp_rewind.gd`) : [identifiant du héros, tick de la partie, fenêtre ouverte].
static var _judged: Array = []


## Remet les états statiques du PvP à leur valeur hors partie (duels ouverts, requêtes de coups sans les héros) :
## appelé à l'entrée ET à la sortie de toute partie, pour qu'aucune partie (ni test) n'hérite de la précédente.
static func reset_match_state() -> void:
	duels_open = true
	_judged = []
	(load("res://src/gameplay/combat/hit_query.gd") as GDScript).set("pvp_active", false)


## Hôte en ligne : les coups de `attacker` au tick `tick` de la partie sont jugés avec la fenêtre de duel `open` (celle
## du tick rembobiné) au lieu de `duels_open`. Un invité dont le coup part, sur son écran, avant la fermeture d'une
## Brèche touche encore ; un coup parti avant l'ouverture ne touche pas : même fenêtre que l'hôte.
static func judge_at(attacker: Object, tick: int, open: bool) -> void:
	_judged = [attacker.get_instance_id(), tick, open]


## Fenêtre de duel valable pour un coup de `src` : celle de `judge_at` pour son coup rembobiné de ce tick, sinon
## `duels_open`.
static func duel_window(src: Object) -> bool:
	if _judged.size() == 3 and int(_judged[0]) == src.get_instance_id():
		if int(_judged[1]) == match_tick(src):
			return bool(_judged[2])
		_judged = []
	return duels_open


## Équipe de PvP d'un emplacement : les emplacements impairs sont « rouge », les pairs « bleu » (2v2 : 1 et 3 contre 2 et 4).
static func team_for_slot(slot: int) -> String:
	return "rouge" if slot % 2 == 1 else "bleu"


## Vrai si le paquet vient d'un héros et vise un HÉROS d'une AUTRE équipe de PvP. Le Fanal porte aussi `pvp_team`
## mais n'est pas un héros (pas de `hero_id`) : elle garde ses propres règles (`fanal.gd`, F-P10), sans échelle
## ni plafond de duel.
static func is_duel(packet: RefCounted, target: Object) -> bool:
	var src := packet.get("source") as Node
	if src == null or not is_instance_valid(src) or target == null or not duel_window(src):
		return false
	if src.get("hero_id") == null or target.get("hero_id") == null:
		return false
	if src.get("hero_id") == null or target.get("hero_id") == null:
		return false
	var a := str(src.get("pvp_team")) if src.get("pvp_team") != null else ""
	var b := str(target.get("pvp_team")) if target.get("pvp_team") != null else ""
	return a != "" and b != "" and a != b


## Dégâts retenus (entiers pour l'instant, minimum 1 si quelque chose passe) d'un coup héros → héros dont le chemin PvE
## a donné `pve_final`. `tick` : tick de simulation courant. Le serveur seul appelle cette fonction.
static func final_damage(packet: RefCounted, target: Object, pve_final: float, tick: int) -> int:
	var cfg := _cfg()
	var src := packet.get("source") as Node
	var attacker := str(src.get("hero_id")) if src.get("hero_id") != null else ""
	var victim := str(target.get("hero_id")) if target.get("hero_id") != null else ""
	var max_health := float(target.get("max_health")) if target.get("max_health") != null else 100.0
	var scaled := Rules.scale_damage(pve_final, attacker, victim, 0.0, cfg)
	var ultimate := _is_ultimate(src, str(packet.get("tag")))
	var salvo: Object = _salvo(target, src, str(packet.get("tag")), tick, ultimate, cfg)
	var kept: float = salvo.add(scaled, max_health, ultimate, cfg)
	# plafond par victime (commun) ou par attaquant (`burst_cap_scope` « attacker » : à deux, on tue deux fois plus vite)
	var burst: Object = _burst(target, src if str(cfg.get("burst_cap_scope", "victim")) == "attacker" else null)
	kept = burst.admit(kept, tick, max_health, cfg)
	salvo.admitted += kept
	if bool(cfg.get("fractional_health", true)):
		packet.set_meta("pvp_exact", kept)   # PV vraiment retirés (flottant) : `HeroHurt.on_damage` ne lit pas l'entier arrondi
	packet.set_meta("pvp_salvo", salvo)   # lu par `hit_control` : seuil d'interruption et un contrôle par action
	return maxi(1, int(round(kept))) if kept > 0.0 else 0


## Nombre de contrôles (étourdissement, ralentissement, poussée) subis par `victim` dans la fenêtre de Ténacité.
static func control_count(victim: Object, tick: int) -> int:
	return _controls(victim, tick, _cfg()).size()


## Facteur de durée d'un ralentissement d'objet sur `victim` : 1 sans contrôle récent, `tenacity_factor` sinon.
## Jamais refusé et aucun cran de Ténacité consommé : les objets restent utiles en pleine mêlée, et une zone qui
## ralentit ne protège pas sa victime des étourdissements (juge du lot 9, P5).
static func slow_scale(victim: Object, tick: int) -> float:
	var cfg := _cfg()
	return 1.0 if _controls(victim, tick, cfg).is_empty() else float(cfg.get("tenacity_factor", 0.5))


## Coup d'un héros ramené à 0 par l'amorti ou le plafond par seconde : petites étincelles grises sur la victime
## (`combat.capped_feedback`), au plus une gerbe toutes les `every_ticks`. Vrai si la gerbe est partie.
## Affichage local de l'hôte seulement pour l'instant (pas encore répliqué chez les invités).
static func show_capped(packet: RefCounted, target: Object) -> bool:
	var fb: Dictionary = _cfg().get("capped_feedback", {})
	if fb.is_empty() or not (target is Node3D) or not (target as Node3D).is_inside_tree():
		return false
	var tick := match_tick(target)
	if tick - int(target.get_meta("pvp_capped_tick", -1000000)) < int(fb.get("every_ticks", 12)):
		return false
	target.set_meta("pvp_capped_tick", tick)
	var at: Vector3 = (target as Node3D).global_position + Vector3(0.0, float(fb.get("height_m", 1.1)), 0.0)
	var dir: Vector3 = at - (packet.get("origin") as Vector3)
	dir.y = 0.0
	(load("res://src/vfx/impact_sparks.gd") as GDScript).call("spawn", (target as Node3D).get_parent(), at,
		-dir.normalized() + Vector3(0.0, 0.5, 0.0), Color(str(fb.get("color", "#9aa0a8"))), int(fb.get("count", 6)),
		float(fb.get("speed", 4.0)), float(fb.get("life_s", 0.25)), float(fb.get("size", 0.8)))
	return true


## Horloge unique des règles de duel : le tick de la partie (`MatchServer.tick`), le même pour tous les héros, qu'ils
## soient gelés ou non par le réseau. Hors partie (essai, test sans serveur) : les images physiques du moteur.
static func match_tick(node: Object) -> int:
	if node is Node and (node as Node).is_inside_tree():
		var server := (node as Node).get_tree().get_first_node_in_group(&"match_server")
		if server != null:
			return int(server.get("tick"))
	return Engine.get_physics_frames()


## Réaction d'un héros à un coup d'un héros adverse (F-P4, F-P5) : {light, stagger (ticks), knockback (K'), interrupt}.
## `base_stagger` : étourdissement PvE du héros ; `damage` : PV retirés par ce paquet ; `salvo` : salve du paquet
## (`SalvoTracker`, null = paquet isolé).
## - Coup léger (cumul de l'action < `interrupt_min_share` × PV max) : dégâts seuls, aucun contrôle compté.
## - Coup lourd : recul ×`knockback_mult` plafonné, toujours ; étourdissement réduit par la Ténacité et attaque
##   annulée tant que la victime n'est pas immunisée ; un seul contrôle compté par action (salve).
## « Étourdi » et « interrompu » vont toujours ensemble : l'invité, qui coupe l'attaque sur tout étourdissement, suit.
static func hit_control(victim: Object, base_stagger: int, knockback: float, damage: float, tick: int, salvo: Object = null) -> Dictionary:
	var cfg := _cfg()
	var max_health := float(victim.get("max_health")) if victim.get("max_health") != null else 100.0
	var out := {"light": true, "stagger": 0, "knockback": 0.0, "interrupt": false}
	if not Rules.is_heavy(float(salvo.admitted) if salvo != null else damage, max_health, cfg):
		return out
	out["light"] = false
	out["knockback"] = Rules.knockback(knockback, cfg)
	if salvo != null and bool(salvo.controlled):
		return out   # cette action a déjà contrôlé la victime : les paquets suivants ne recomptent pas
	var recent := _controls(victim, tick, cfg)
	var ticks := Rules.tenacity_ticks(base_stagger, recent.size(), cfg)
	if ticks > 0:
		recent.append(tick)
		victim.set_meta("pvp_controls", recent)
		if salvo != null:
			salvo.controlled = true
		out["stagger"] = ticks
		out["interrupt"] = true
	return out


static func _cfg() -> Dictionary:
	var base: Dictionary = GameData.get_domain("pvp").get("combat", {})
	if mode_override.is_empty():
		return base
	var merged := base.duplicate()
	merged.merge(mode_override, true)
	return merged


static func _controls(victim: Object, tick: int, cfg: Dictionary) -> Array:
	return Rules.controls_in_window(victim.get_meta("pvp_controls", []), tick, cfg, Engine.physics_ticks_per_second)


## Dégâts exacts (flottants) d'un paquet de duel après résolution, sinon son entier.
static func exact_damage(packet: RefCounted) -> float:
	return float(packet.get_meta("pvp_exact", float(packet.get("final_damage"))))


## Stat de dégâts d'un coup héros → héros adverse (remplace `packet.damage_stat`, audit du 2026-12-13 F-E1 et F-E3) :
## Puissance PvP = tous les bonus de `damage_mult` de l'attaquant additionnés (couche add telle quelle, couche mult
## en m − 1, Acier résonant) puis un seul rendement décroissant, cadence du combo comprise ; × exécution et ultime.
## Attaquant sans bloc de stats (test, piège) : la stat du paquet, inchangée.
## Limite connue : `skill_damage_mult` et la hâte des compétences restent ceux du PvE (dans la base du coup).
static func duel_damage_stat(packet: RefCounted) -> float:
	var src := packet.get("source") as Node
	var block: Variant = src.get("stat_block") if src != null else null
	if block == null:
		return float(packet.get("damage_stat"))
	var cfg := _cfg()
	var b := 0.0
	for m: Dictionary in (block.call("get_breakdown", &"damage_mult") as Dictionary).get("modifiers", []):
		if str(m["layer"]) == "add":
			b += float(m["value"])
		elif str(m["layer"]) == "mult":
			b += float(m["value"]) - 1.0
	if src.has_method("armor_power_bonus"):
		b += float(src.call("armor_power_bonus"))
	var b_cad := float(block.call("get_stat", &"attack_speed_mult")) - 1.0 if bool(packet.get("cadenced")) else 0.0
	return Rules.power_factor(b, b_cad, cfg) * Rules.execution_factor(bool(packet.get("empowered")), _is_ultimate(src, str(packet.get("tag"))), cfg)


## Chance qu'un critique tiré par l'attaquant reste critique face à un héros (`crit_chance_max`, F-E2).
static func crit_keep_chance(packet: RefCounted) -> float:
	var src := packet.get("source") as Node
	if src == null or not src.has_method("stat"):
		return 1.0
	return Rules.crit_keep_chance(float(src.call("stat", "crit_chance")), _cfg())


## Multiplicateur de critique d'un coup héros → héros adverse (audit combat PvP 2026-12-13, F-E2 ; audit objets §2.4) :
## C = 1 + κ × (crit_damage − 1), κ = `pvp.json > combat.crit_damage_ratio` (1 = comme en PvE). Exemple : ×2, κ 0,5 → ×1,5.
static func duel_crit_damage(crit_damage: float, cfg: Dictionary = {}) -> float:
	if cfg.is_empty():
		cfg = _cfg()
	return 1.0 + float(cfg.get("crit_damage_ratio", 1.0)) * (crit_damage - 1.0)


static func _is_ultimate(src: Node, tag: String) -> bool:
	var gauge: Variant = src.get("_ult") if src != null else null
	return gauge != null and tag != "" and (gauge.get("ultimate_tags") as Array).has(tag)


static func _burst(target: Object, attacker: Object = null) -> Object:
	if attacker == null:
		if not target.has_meta("pvp_burst"):
			target.set_meta("pvp_burst", Rules.BurstWindow.new())
		return target.get_meta("pvp_burst")
	var windows: Dictionary = target.get_meta("pvp_burst_by", {})
	var key := attacker.get_instance_id()
	if not windows.has(key):
		windows[key] = Rules.BurstWindow.new()
		target.set_meta("pvp_burst_by", windows)
	return windows[key]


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
