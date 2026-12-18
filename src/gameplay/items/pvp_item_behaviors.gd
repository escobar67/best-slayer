extends RefCounted
## Effets des objets spéciaux PvP du Débordement (audit `pvp-equilibrage-objets-rancune-2026-12-13.md` §1.1 et §1.3 ;
## GDD multijoueur-pvp.md D4). Même style que `item_behaviors.gd` : la partie « règle » (compteurs, seuils, recharges,
## plafonds) est en fonctions statiques pures, testées sans scène ; les branchements lisent et écrivent le héros.
##
## | Objet               | Crochet                     | Comportement                                                     |
## |---------------------|-----------------------------|------------------------------------------------------------------|
## | `pacte_sang`        | coup porté / reçu           | vol de vie (P-Soins-objets) ; +10 % de dégâts subis              |
## | `pari_combat`       | coup porté / reçu, tick     | +2 % de dégâts par tick qui touche, remis à zéro                 |
## | `coup_de_grace`     | coup porté (multiplicateur) | exécution sous un seuil ; boss : bonus de dégâts                 |
## | `dernier_elan`      | tick                        | vitesse sous 25 % de PV, réduite après un coup de héros          |
## | `ecorce_vive`       | tick                        | armure après 2 s immobile                                        |
## | `armure_colere`     | prise, coup porté           | armure fixe, recul de tes coups selon les PV perdus              |
## | `bouclier_rancune`  | coup reçu, absorption       | bouclier après un gros coup (P-Bouclier)                         |
## | `sceau_ultime`      | coup d'ultime porté         | soin selon les cibles touchées (P-Soins-objets)                  |
## | `relais_foule`      | élimination                 | soin au contact, moitié à l'allié proche                         |
## | `poche_profonde`    | élimination                 | bourse d'or (accumulateur déterministe, pas de tirage)           |
## | `garde_brisee`      | coups reçus en rafale       | onde sans dégâts : recul, garde brisée, armure −30 %             |
## | `chaine_poids`      | coups portés (3 cibles)     | ralentit les trois (P-Ralenti sur un héros)                      |
## | `pas_fossoyeur`     | fin de dash, tick           | traînée qui ralentit (P-Ralenti sur un héros)                    |
## | `competence_voisine`| coup de compétence porté    | rebond doux vers l'ennemi le plus proche, 4 par lancer           |
## | `sabots_foudre`     | tick, début de dash         | après 3 s de course, dash ×2 de distance                         |
## | `bouclier_dernier_coup` | mort d'un allié proche  | bouclier (P-Bouclier)                                            |
## | `marchand_breche`   | ouverture de Brèche         | +1 relance gratuite (offres de niveau), 2 en réserve au plus     |
## | `sablier_fele`      | début de vague (tick)       | +15 % de vitesse au porteur et à son allié, 10 s, sans cumul     |
##
## Non proposé (`enabled` faux dans les données) : `cape_fumee` (P-Furtif demande une invisibilité répliquée).
##
## Valeurs : `pvp_items.json > items.<id>.params` et `rules` ; combat entre héros : `pvp.json > combat`. Les dégâts
## d'effet passent par `Combat.hit` (rien sans l'autorité) avec une étiquette `pvp_*` : un dégât d'effet ne relance
## jamais d'effet (profondeur ≤ 1). Aucun tirage aléatoire. Les états de jeu ne changent que chez l'autorité (l'hôte) ;
## les effets visuels sont locaux et sobres (ADR-0005).

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Fx := preload("res://src/core/fx.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const ItemBehaviors := preload("res://src/gameplay/items/item_behaviors.gd")
const PvpRules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

## Préfixe des étiquettes de dégâts des effets PvP : un coup qui le porte ne nourrit aucun effet.
const TAG_PREFIX := "pvp_"
## Couleurs (charte du projet) : soins ivoire, boucliers acier, rouge mêlée, or récompense.
const HEAL_COLOR := Color(0.95, 0.92, 0.82)
const SHIELD_COLOR := Color(0.82, 0.86, 0.92)
const MELEE_COLOR := Color(1.0, 0.25, 0.2)
## Foudre (bleu électrique) ; acier pour l'onde de Garde brisée ; terre sombre pour les ralentissements
const LIGHTNING_COLOR := Color(0.45, 0.75, 1.0)
const SLOW_COLOR := Color(0.5, 0.42, 0.32)
const GOLD_COLOR := Color(1.0, 0.82, 0.3)

var player: Node3D
## Vrai dès qu'un objet PvP est pris : sans objet PvP, tous les crochets sortent tout de suite.
var active := false
var _connected := false
## Pari du combat : paliers, tick du dernier palier gagné
var bet_stacks := 0
var bet_last_tick := -100000
## Bouclier d'objet unique (P-Bouclier) : points restants, tick de fin ; recharges des déclencheurs
var shield_left := 0.0
var shield_end_tick := 0
var grudge_ready_tick := 0
## Dernier élan : ticks de maintien restants ; tick du dernier coup reçu d'un héros adverse (Blessure, Dernier élan)
var elan_linger := 0
var hero_hit_tick := -100000
## Écorce vive : ticks immobile, ticks en mouvement, armure active
var bark_still := 0
var bark_moving := 0
var bark_on := false
## Sceau d'ultime : tick de début de la fenêtre de l'ultime en cours, cibles touchées, part déjà rendue
var seal_start_tick := -100000
var seal_targets := {}
var seal_given := 0.0
## Poche profonde : accumulateur de chance (une bourse quand il atteint 1)
var purse_acc := 0.0
## Plafond de soins d'objets par seconde (P-Soins-objets)
var _heal_window: RefCounted = PvpRules.BurstWindow.new()
## Valeurs des modificateurs de stats posés par source (évite de les retirer et reposer à chaque tick)
var _mods := {}
## Garde brisée : ticks des coups reçus récents, tick où l'onde redevient prête
var guard_blows: Array[int] = []
var guard_ready_tick := 0
## Chaîne de poids : cibles touchées récemment {id d'instance: [tick, WeakRef]}, tick où elle redevient prête
var chain_hits := {}
var chain_ready_tick := 0
## Pas du fossoyeur : traînées actives [[départ, arrivée, tick de fin]]
var trails: Array = []
## Compétence voisine : rebonds restants du lancer en cours
var bounces_left := 0
## Sabots de foudre : ticks de course sans coup reçu, charge prête
var run_ticks := 0
var hooves_charged := false
## Bouclier du dernier coup : tick où il redevient prêt
var last_stand_ready_tick := 0
## Baisses de stats posées sur des monstres, restaurées à l'échéance : [[WeakRef, propriété]]
var _debuffs: Array = []
## Sablier fêlé : dernière vague vue (−1 = aucune encore)
var hourglass_wave := -1


func _init(owner: Node3D) -> void:
	player = owner


# --- Données --------------------------------------------------------------------------------------------------

static func catalog() -> Dictionary:
	return GameData.get_domain("pvp_items")


## Paramètre `key` de l'objet `id` (`pvp_items.json > items.<id>.params`).
static func param(id: String, key: String, fallback: float) -> float:
	var it: Dictionary = (catalog().get("items", {}) as Dictionary).get(id, {})
	return float((it.get("params", {}) as Dictionary).get(key, fallback))


## Règle transversale `rule.key` (`pvp_items.json > rules`).
static func rule(rule_id: String, key: String, fallback: float) -> float:
	return float(((catalog().get("rules", {}) as Dictionary).get(rule_id, {}) as Dictionary).get(key, fallback))


static func is_effect_tag(tag: String) -> bool:
	return tag.begins_with(TAG_PREFIX) or ItemBehaviors.is_effect_tag(tag)


static func secs(s: float) -> int:
	return roundi(s * Engine.physics_ticks_per_second)


# --- Règles pures ---------------------------------------------------------------------------------------------

## P-Soins-objets : soin après Blessure (`wound_mult` si un héros adverse a touché depuis moins de `wound_s`).
## Exemple : 10 PV blessé (×0,6) → 6 PV. Le plafond par seconde est appliqué ensuite (BurstWindow).
static func wounded_heal(amount: float, wounded: bool, wound_mult: float) -> float:
	return maxf(amount, 0.0) * (wound_mult if wounded else 1.0)


## Pacte de sang : soin = part des dégâts réellement infligés. Exemple : 50 dégâts, 4 % → 2 PV.
static func lifesteal(dealt: float, share: float, stacks: int) -> float:
	return maxf(dealt, 0.0) * share * maxi(stacks, 0)


## Pari du combat : nouveau nombre de paliers après un coup qui touche au tick `tick` (au plus un palier par tick :
## une attaque qui touche 5 monstres ne compte qu'une fois). Exemple : 3 paliers, dernier tick 10, tick 12 → 4.
static func bet_step(stacks: int, last_tick: int, tick: int, max_stacks: int) -> int:
	if tick == last_tick:
		return stacks
	return mini(stacks + 1, maxi(max_stacks, 0))


## Pari du combat : bonus de dégâts pour `stacks` paliers, plafonné (`hero_cap` contre un héros).
## Exemples (2 %, 20 %, 10 %) : 4 paliers → 0,08 ; 10 → 0,2 ; 10 contre un héros → 0,1.
static func bet_bonus(stacks: int, per_hit: float, cap: float, hero_cap: float, vs_hero: bool) -> float:
	return minf(maxf(stacks, 0) * per_hit, hero_cap if vs_hero else cap)


## Coup de grâce : seuil d'exécution par sorte de cible (« monster », « elite », « hero ») ; −1 pour « boss ».
static func execute_threshold(kind: String, execute_below: float, elite_below: float, hero_below: float) -> float:
	match kind:
		"monster":
			return execute_below
		"elite":
			return elite_below
		"hero":
			return hero_below
	return -1.0


## Coup de grâce : multiplicateur d'un coup non doux. Cible exécutable sous son seuil : assez pour retirer
## `overkill` × ses PV restants (le coup passe encore par l'armure et, contre un héros, par l'amorti et le plafond :
## l'exécution ne traverse ni bouclier ni Second souffle). Boss sous `execute_below` : 1 + `boss_bonus`. Sinon 1.
## `estimate` : dégâts attendus du coup avant le multiplicateur (base × stat × échelle PvP).
static func execute_mult(kind: String, health: float, max_health: float, estimate: float, p: Dictionary) -> float:
	if max_health <= 0.0 or health <= 0.0:
		return 1.0
	var ratio := health / max_health
	if kind == "boss":
		return 1.0 + float(p.get("boss_damage_bonus_below_10", 0.2)) if ratio < float(p.get("execute_below", 0.1)) else 1.0
	var line := execute_threshold(kind, float(p.get("execute_below", 0.1)), float(p.get("elite_below", 0.05)),
		float(p.get("hero_below", 0.08)))
	if line <= 0.0 or ratio >= line:
		return 1.0
	return maxf(1.0, health * float(p.get("execute_overkill", 3.0)) / maxf(estimate, 0.01))


## Dernier élan : [bonus de vitesse, ticks de maintien restants]. Sous le seuil : bonus plein (réduit si un héros a
## touché récemment) et maintien rechargé ; au-dessus : le bonus reste tant que le maintien dure.
static func elan_step(hp_ratio: float, linger: int, hero_hit_recent: bool, p: Dictionary, tps: int) -> Array:
	var bonus := float(p.get("speed_bonus_after_hero_hit" if hero_hit_recent else "speed_bonus", 0.25))
	if hp_ratio < float(p.get("hp_below", 0.25)) and hp_ratio > 0.0:
		return [bonus, roundi(float(p.get("linger_s", 2.0)) * tps)]
	linger = maxi(linger - 1, 0)
	return [bonus if linger > 0 else 0.0, linger]


## Écorce vive : [ticks immobile, ticks en mouvement, armure active] après un tick à `speed` m/s.
static func bark_step(still: int, moving: int, on: bool, speed: float, p: Dictionary, tps: int) -> Array:
	if speed < float(p.get("speed_below", 0.5)):
		still += 1
		moving = 0
		if still >= roundi(float(p.get("still_s", 2.0)) * tps):
			on = true
	else:
		moving += 1
		still = 0
		if moving >= roundi(float(p.get("lose_after_move_s", 0.5)) * tps):
			on = false
	return [still, moving, on]


## Armure en colère : multiplicateur de recul de tes coups, 1 + scale × (1 − PV/PVmax), plafonné contre un héros.
## Exemples (scale 1, cap 1,5) : PV pleins → 1 ; 10 % de PV → 1,9 ; 10 % contre un héros → 1,5.
static func anger_knockback(hp_ratio: float, scale_max: float, vs_hero: bool, hero_cap: float) -> float:
	var m := 1.0 + scale_max * (1.0 - clampf(hp_ratio, 0.0, 1.0))
	return minf(m, hero_cap) if vs_hero else m


## Bouclier de Rancune : vrai si un coup reçu (non doux) d'au moins `min_share` des PV max arrive, recharge prête.
static func grudge_triggers(received: float, max_health: float, soft: bool, tick: int, ready_tick: int, min_share: float) -> bool:
	return not soft and max_health > 0.0 and tick >= ready_tick and received >= min_share * max_health


## P-Bouclier : les boucliers d'objets ne se cumulent pas ; le plus grand s'applique, le second rafraîchit la durée.
## Renvoie [points, tick de fin]. Exemples : 10 actif + 25 → 25 ; 25 actif + 10 → 25, fin prolongée.
static func shield_merge(left: float, end_tick: int, amount: float, new_end: int, tick: int) -> Array:
	var current := left if tick < end_tick else 0.0
	return [maxf(current, amount), maxi(end_tick if current > 0.0 else 0, new_end)]


## Sceau d'ultime : part des PV max rendue pour `monsters` monstres et `heroes` héros touchés par un même ultime.
## Premier touché : `heal_share` ; chaque autre : +`per_extra_target` (monstre) ou +`hero_target_share` (héros) ;
## plafond `cap`. Exemples (10 %, 2 %, 5 %, 20 %) : 1 monstre → 0,1 ; 3 monstres → 0,14 ; 1 monstre + 2 héros → 0,2.
static func seal_share(monsters: int, heroes: int, p: Dictionary) -> float:
	if monsters + heroes <= 0:
		return 0.0
	var per_m := float(p.get("per_extra_target", 0.02))
	var per_h := float(p.get("hero_target_share", 0.05))
	var extras := per_m * monsters + per_h * heroes - (per_m if monsters > 0 else per_h)
	return minf(float(p.get("heal_share", 0.1)) + extras, float(p.get("cap", 0.2)))


## Relais de la foule : part des PV max rendue au porteur pour une élimination (« monster », « elite », « hero »,
## « boss » compte comme une Élite), par exemplaire.
static func relay_share(kind: String, p: Dictionary, stacks: int) -> float:
	var share := float(p.get("heal_share_kill", 0.01))
	if kind == "elite" or kind == "boss":
		share = float(p.get("heal_share_elite", 0.04))
	elif kind == "hero":
		share = float(p.get("hero_kill_share", 0.06))
	return share * maxi(stacks, 0)


## Poche profonde : [accumulateur, bourses] après une élimination. Monstre : +`drop_chance` × exemplaires (une bourse
## à chaque fois que l'accumulateur passe 1, sans tirage) ; Élite : `elite_chance` (1 = toujours). Héros : rien.
static func purse_step(acc: float, kind: String, p: Dictionary, stacks: int) -> Array:
	if kind == "hero" or stacks <= 0:
		return [acc, 0]
	if kind == "elite" or kind == "boss":
		return [acc, int(floor(float(p.get("elite_chance", 1.0)) * stacks + 1e-6))]
	acc += float(p.get("drop_chance", 0.12)) * stacks
	var purses := int(floor(acc + 1e-6))
	return [acc - purses, purses]


## Poche profonde : or d'une bourse, `gold_base` × (1 + `gold_per_wave` × w), ×`elite_mult` pour une Élite, arrondi.
## Exemple : vague 10 → 2 × 1,4 = 3 ; Élite → 17.
static func purse_gold(wave: int, elite: bool, p: Dictionary) -> int:
	var g := float(p.get("gold_base", 2.0)) * (1.0 + float(p.get("gold_per_wave", 0.04)) * maxi(wave, 0))
	if elite:
		g *= float(p.get("elite_mult", 6.0))
	return maxi(roundi(g), 1)


## Sorte d'une cible pour les objets : « hero », « boss » (boss, mini-boss), « elite » ou « monster ».
static func kind_of(node: Object) -> String:
	if node == null or not is_instance_valid(node):
		return "monster"
	if node is Node and (node as Node).is_in_group("player"):
		return "hero"
	if (node is Node and (node as Node).is_in_group("boss")) or bool(node.get_meta("pvp_miniboss", false)):
		return "boss"
	if node.get("is_elite") == true:
		return "elite"
	return "monster"


# --- Branchements ---------------------------------------------------------------------------------------------

func count(id: String) -> int:
	return int(player.call("special_count", id)) if active else 0


func _tick() -> int:
	return int(player.get("_sim_tick"))


func _authority() -> bool:
	return Rng.is_authority() and not bool(player.get("replica"))


## Objet pris (`item_added`) : un objet PvP active les crochets (écoute des coups portés et des éliminations).
func on_item_added(item: Dictionary) -> void:
	if not bool(item.get("pvp", false)) and not (catalog().get("items", {}) as Dictionary).has(str(item.get("special", ""))):
		return
	active = true
	if not _connected:
		_connected = true
		Combat.events().hit_landed.connect(_on_hit_landed)
		Combat.events().killed.connect(_on_any_killed)
	_apply_static_mods()
	if hourglass_wave < 0 and count("sablier_fele") > 0:
		hourglass_wave = _wave()   # pris en pleine vague : l'effet part à la vague suivante


## Stats fixes des objets (Armure en colère : armure par exemplaire).
func _apply_static_mods() -> void:
	_set_mod("pvp_armure_colere", &"armor", "flat", param("armure_colere", "armor", 8.0) * count("armure_colere"), 0.0)


## Pose (ou retire) le modificateur `source` seulement si sa valeur change. `neutral` : valeur sans effet.
func _set_mod(source: String, stat: StringName, layer: String, value: float, neutral: float) -> void:
	var block: Variant = player.get("stat_block")
	if block == null or is_equal_approx(float(_mods.get(source, neutral)), value):
		return
	block.call("remove_source", source)
	if not is_equal_approx(value, neutral):
		block.call("add_modifier", stat, layer, value, source)
	_mods[source] = value


## Multiplicateur des dégâts reçus (relais de `HeroHurt.incoming_multiplier`) : Pacte de sang.
func incoming_multiplier(_packet: RefCounted) -> float:
	if not active:
		return 1.0
	return 1.0 + param("pacte_sang", "damage_taken_mult_add", 0.1) * count("pacte_sang")


## Multiplicateur des dégâts d'un coup de ce héros sur `target` (relais de `Combat.apply` par `outgoing_multiplier`) :
## Pari du combat, Coup de grâce ; Armure en colère change le recul du paquet. Coups d'effet et coups doux exclus.
func outgoing_multiplier(packet: RefCounted, target: Object) -> float:
	if not active or packet == null or is_effect_tag(str(packet.tag)):
		return 1.0
	var mult := 1.0
	var vs_hero := PvpHeroCombat.is_duel(packet, target)
	if count("pari_combat") > 0 and bet_stacks > 0:
		mult *= 1.0 + bet_bonus(bet_stacks, param("pari_combat", "per_hit", 0.02), param("pari_combat", "cap", 0.2),
			param("pari_combat", "hero_cap", 0.1), vs_hero)
	if count("armure_colere") > 0 and float(packet.knockback) > 0.0:
		packet.knockback = float(packet.knockback) * anger_knockback(_hp_ratio(), param("armure_colere", "knockback_scale_max", 1.0),
			vs_hero, param("armure_colere", "hero_knockback_cap_mult", 1.5))
	if count("coup_de_grace") > 0 and not bool(packet.soft) and target != null:
		var kind := kind_of(target)
		if kind != "hero" or vs_hero:
			var hp := float(target.get("health")) if target.get("health") != null else 0.0
			var max_hp := float(target.get("max_health")) if target.get("max_health") != null else 0.0
			var estimate := float(packet.base) * float(packet.damage_stat) * mult
			if kind == "hero":
				estimate *= float((GameData.get_domain("pvp").get("combat", {}) as Dictionary).get("damage_scale", 0.17))
			var it: Dictionary = (catalog().get("items", {}) as Dictionary).get("coup_de_grace", {})
			var ex := execute_mult(kind, hp, max_hp, estimate, it.get("params", {}))
			if ex > 1.0 and kind != "boss" and player.is_inside_tree():
				Fx.impact(player.get_parent(), (target as Node3D).global_position + Vector3.UP * 0.9, 0.9, MELEE_COLOR, 0.25)
			mult *= ex
	return mult


func _hp_ratio() -> float:
	var m := float(player.get("max_health"))
	return float(player.get("health")) / m if m > 0.0 else 0.0


## Un coup de ce héros a touché (`Combat.events().hit_landed`, autorité seulement) : Pacte de sang, Pari du combat,
## Sceau d'ultime.
func _on_hit_landed(packet: RefCounted, target: Object) -> void:
	if not active or packet == null or packet.source != player or target == player or is_effect_tag(str(packet.tag)):
		return
	if bool(player.get("_dead")):
		return
	var tick := _tick()
	var dealt := float(packet.final_damage)
	var pact := count("pacte_sang")
	if pact > 0 and dealt > 0.0:
		item_heal(lifesteal(dealt, param("pacte_sang", "lifesteal", 0.04), pact), false)
	if count("pari_combat") > 0:
		var per := param("pari_combat", "per_hit", 0.02)
		bet_stacks = bet_step(bet_stacks, bet_last_tick, tick, roundi(param("pari_combat", "cap", 0.2) / maxf(per, 0.0001)))
		bet_last_tick = tick
	if count("sceau_ultime") > 0 and _is_ultimate_tag(str(packet.tag)):
		_seal(target, tick)
	if count("chaine_poids") > 0:
		_chain(target, tick)
	if count("competence_voisine") > 0 and bounces_left > 0 and _is_skill_tag(str(packet.tag)) and dealt > 0.0:
		_bounce(target, dealt)


func _is_ultimate_tag(tag: String) -> bool:
	var gauge: Variant = player.get("_ult")
	return gauge != null and tag != "" and (gauge.get("ultimate_tags") as Array).has(tag)


## Ultime lancé (`ultimate_used`) : nouvelle fenêtre du Sceau.
func on_ultimate_used() -> void:
	if not active:
		return
	seal_start_tick = _tick()
	seal_targets = {}
	seal_given = 0.0


func _seal(target: Object, tick: int) -> void:
	if tick - seal_start_tick > secs(param("sceau_ultime", "window_s", 2.5)):
		seal_start_tick = tick   # ultime sans signal reçu (ou fenêtre passée) : la fenêtre part de ce coup
		seal_targets = {}
		seal_given = 0.0
	var key := target.get_instance_id()
	if seal_targets.has(key):
		return
	seal_targets[key] = kind_of(target) == "hero"
	var heroes := 0
	for k: int in seal_targets:
		if bool(seal_targets[k]):
			heroes += 1
	var it: Dictionary = (catalog().get("items", {}) as Dictionary).get("sceau_ultime", {})
	var total := seal_share(seal_targets.size() - heroes, heroes, it.get("params", {}))
	var add := total - seal_given
	if add > 0.0:
		seal_given = total
		item_heal(add * float(player.get("max_health")), true)


## Soin d'objet (P-Soins-objets) : Blessure si un héros adverse a touché depuis moins de `wound_s`, puis plafond de
## `cap_share_per_s` des PV max par seconde, tous objets confondus. Renvoie les PV rendus.
func item_heal(amount: float, show := false) -> float:
	if not _authority() or bool(player.get("_dead")) or amount <= 0.0:
		return 0.0
	var max_hp := float(player.get("max_health"))
	var tick := _tick()
	var wounded := tick - hero_hit_tick < secs(rule("p_soins_objets", "wound_s", 4.0))
	var heal := wounded_heal(amount, wounded, rule("p_soins_objets", "wound_mult", 0.6))
	heal = minf(heal, max_hp - float(player.get("health")))
	if heal <= 0.0:
		return 0.0
	heal = _heal_window.admit(heal, tick, max_hp, {"hero_burst_cap_per_s": rule("p_soins_objets", "cap_share_per_s", 0.05),
		"hero_burst_window_ticks": int(rule("p_soins_objets", "window_ticks", 60.0))})
	if heal <= 0.0:
		return 0.0
	player.set("health", minf(float(player.get("health")) + heal, max_hp))
	player.emit_signal("health_changed", float(player.get("health")), max_hp)
	if show and player.is_inside_tree():
		Fx.pillar(player.get_parent(), (player as Node3D).global_position, HEAL_COLOR, 0.5, 2.2, 0.35)
	return heal


## Coup reçu (relais de `HeroHurt.on_damage`, après le bouclier) : Blessure, Pari du combat remis à zéro, Bouclier de
## Rancune. `received` : dégâts du coup avant bouclier (le coup déclencheur compte en entier).
func on_damage_taken(received: float, packet: RefCounted, _health_before: float) -> void:
	if not active or packet == null:
		return
	var tick := _tick()
	if PvpHeroCombat.is_duel(packet, player) and not bool(packet.soft):
		hero_hit_tick = tick
	if not bool(packet.soft):
		bet_stacks = 0
		run_ticks = 0
		hooves_charged = false
		if count("garde_brisee") > 0 and float(player.get("health")) > 0.0:
			_guard_blow(tick)
	var max_hp := float(player.get("max_health"))
	if count("bouclier_rancune") > 0 and float(player.get("health")) > 0.0 and grudge_triggers(received, max_hp,
			bool(packet.soft), tick, grudge_ready_tick, param("bouclier_rancune", "trigger_min_hit_share", 0.03)):
		grudge_ready_tick = tick + secs(param("bouclier_rancune", "cooldown_s", 10.0))
		give_shield(param("bouclier_rancune", "shield_share", 0.1) * max_hp * count("bouclier_rancune"),
			param("bouclier_rancune", "duration_s", 4.0))


## Bouclier d'objet (P-Bouclier : pas de cumul, le plus grand s'applique, le second rafraîchit la durée).
func give_shield(amount: float, duration_s: float) -> void:
	var tick := _tick()
	var merged := shield_merge(shield_left, shield_end_tick, amount, tick + secs(duration_s), tick)
	shield_left = float(merged[0])
	shield_end_tick = int(merged[1])
	if player.is_inside_tree():
		Fx.pillar(player.get_parent(), (player as Node3D).global_position, SHIELD_COLOR, 0.9, 2.4, 0.35)


## Absorption du bouclier d'objet avant les PV (relais de `HeroHurt.on_damage`). Renvoie les dégâts qui passent.
## Les points absorbés ont déjà compté dans le plafond par seconde entre héros (`Combat.apply`, P-Bouclier).
func absorb(damage: float) -> float:
	if not active or shield_left <= 0.0:
		return damage
	var split := ItemBehaviors.ward_absorb(damage, shield_left, _tick(), shield_end_tick)
	var absorbed := damage - float(split[0])
	shield_left = float(split[1])
	if absorbed > 0.0 and player.is_inside_tree():
		Fx.impact(player.get_parent(), (player as Node3D).global_position + Vector3.UP * 1.0, 0.8, SHIELD_COLOR, 0.25)
	return float(split[0])


## Élimination par ce héros (relais de `HeroProgress.on_enemy_killed`, hôte seulement) : Relais de la foule, Poche profonde.
func on_kill(victim: Node3D) -> void:
	if not active or victim == null or not is_instance_valid(victim):
		return
	var kind := kind_of(victim)
	var relays := count("relais_foule")
	if relays > 0 and victim.global_position.distance_to((player as Node3D).global_position) <= param("relais_foule", "radius_m", 3.0):
		var it: Dictionary = (catalog().get("items", {}) as Dictionary).get("relais_foule", {})
		var share := relay_share(kind, it.get("params", {}), relays)
		var max_hp := float(player.get("max_health"))
		item_heal(share * max_hp, kind != "monster")
		var ally := _nearest_ally(param("relais_foule", "ally_radius_m", 8.0))
		if ally != null:
			var fx: Variant = ally.get("_pvp_fx")
			if fx != null:
				fx.call("item_heal", share * param("relais_foule", "ally_share", 0.5) * float(ally.get("max_health")), kind != "monster")
	var pockets := count("poche_profonde")
	if pockets > 0:
		var it2: Dictionary = (catalog().get("items", {}) as Dictionary).get("poche_profonde", {})
		var step := purse_step(purse_acc, kind, it2.get("params", {}), pockets)
		purse_acc = float(step[0])
		if int(step[1]) > 0:
			_give_gold(int(step[1]) * purse_gold(_wave(), kind != "monster", it2.get("params", {})), victim.global_position)


## Allié de PvP vivant le plus proche à `radius` m au plus (même `pvp_team`), ou null.
func _nearest_ally(radius: float) -> Node3D:
	if not player.is_inside_tree():
		return null
	var team := str(player.get("pvp_team")) if player.get("pvp_team") != null else ""
	if team == "":
		return null
	var best: Node3D = null
	var best_d := radius
	for h: Node in player.get_tree().get_nodes_in_group("player"):
		if h == player or not (h is Node3D) or str(h.get("pvp_team")) != team or bool(h.get("_dead")):
			continue
		var d := (h as Node3D).global_position.distance_to((player as Node3D).global_position)
		if d <= best_d:
			best_d = d
			best = h as Node3D
	return best


func _server() -> Node:
	return player.get_tree().get_first_node_in_group(&"match_server") if player.is_inside_tree() else null


func _wave() -> int:
	var s := _server()
	if s == null:
		return 0
	var rs: Variant = s.get("run_stats")
	return int(rs.get("wave")) if rs != null and rs.get("wave") != null else 0


func _give_gold(gold: int, at: Vector3) -> void:
	var s := _server()
	if s == null or gold <= 0 or not s.has_method("grant"):
		return
	s.call("grant", int(s.call("slot_of_hero", player)), {"gold": gold})
	Fx.flame(player.get_parent(), at + Vector3.UP * 0.8, GOLD_COLOR, 0.35, 0.3)


## Héros à terre (relais de `HeroTick.step`) : les baisses posées sur les monstres expirent quand même.
func tick_dead() -> void:
	if active and not _debuffs.is_empty():
		_restore_debuffs(_tick())


## Un tick de simulation du héros vivant (relais de `HeroTick.step`) : Pari du combat (oubli), Dernier élan, Écorce
## vive, traînées du Pas du fossoyeur, course des Sabots de foudre, fin des baisses posées sur les monstres.
func tick(_delta: float) -> void:
	if not active or not _authority():
		return
	var tick_now := _tick()
	var tps := Engine.physics_ticks_per_second
	if not _debuffs.is_empty():
		_restore_debuffs(tick_now)
	if not trails.is_empty():
		_tick_trails(tick_now)
	if count("sabots_foudre") > 0:
		_tick_hooves(tick_now)
	if count("sablier_fele") > 0:
		_tick_hourglass()
	if bet_stacks > 0 and tick_now - bet_last_tick > secs(param("pari_combat", "reset_idle_s", 3.0)):
		bet_stacks = 0
	if count("dernier_elan") > 0:
		var it: Dictionary = (catalog().get("items", {}) as Dictionary).get("dernier_elan", {})
		var p: Dictionary = it.get("params", {})
		var recent := tick_now - hero_hit_tick < secs(float(p.get("hero_hit_window_s", 4.0)))
		var step := elan_step(_hp_ratio(), elan_linger, recent, p, tps)
		elan_linger = int(step[1])
		_set_mod("pvp_dernier_elan", &"move_speed_mult", "mult", 1.0 + float(step[0]), 1.0)
	if count("ecorce_vive") > 0:
		var it2: Dictionary = (catalog().get("items", {}) as Dictionary).get("ecorce_vive", {})
		var v: Vector3 = player.get("velocity")
		var bark := bark_step(bark_still, bark_moving, bark_on, Vector2(v.x, v.z).length(), it2.get("params", {}), tps)
		bark_still = int(bark[0])
		bark_moving = int(bark[1])
		if bool(bark[2]) != bark_on and bool(bark[2]) and player.is_inside_tree():
			Fx.pillar(player.get_parent(), (player as Node3D).global_position, SHIELD_COLOR, 0.7, 1.6, 0.3)
		bark_on = bool(bark[2])
		_set_mod("pvp_ecorce_vive", &"armor", "flat", param("ecorce_vive", "armor", 25.0) * count("ecorce_vive") if bark_on else 0.0, 0.0)


# --- Lot 2 : règles pures -------------------------------------------------------------------------------------

## Garde brisée : ticks des coups reçus encore dans la fenêtre, coup du tick `tick` compris (ordre conservé).
## Exemple : [10, 100, 150], tick 200, fenêtre 180 → [100, 150, 200].
static func blows_in_window(blows: Array, tick: int, window_ticks: int) -> Array[int]:
	var out: Array[int] = []
	for t: Variant in blows:
		if tick - int(t) < window_ticks:
			out.append(int(t))
	out.append(tick)
	return out


## Chaîne de poids : ids des `needed` cibles distinctes touchées dans la fenêtre (les plus récentes d'abord), ou [] s'il
## en manque. `hits` : {id: tick}. À égalité de tick, l'id le plus petit d'abord (aucun tirage).
static func chain_pick(hits: Dictionary, tick: int, window_ticks: int, needed: int) -> Array:
	var recent: Array = []
	for id: Variant in hits:
		if tick - int(hits[id]) < window_ticks:
			recent.append([int(hits[id]), int(id)])
	if recent.size() < needed or needed <= 0:
		return []
	recent.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0] or (a[0] == b[0] and a[1] < b[1]))
	var out: Array = []
	for e: Array in recent.slice(0, needed):
		out.append(e[1])
	return out


## P-Ralenti sur un héros : nouvel état {value, start, end, immune} après une application de `slow` pendant
## `dur_ticks`. Le plus fort s'applique (pas de cumul), plafond `cap` ; un épisode dure au plus `exit_s` depuis sa
## première application ; puis `immune_s` d'immunité. `state` vide = aucun ralentissement passé.
## Exemple (cap 0,25, sortie 1,2 s, immunité 2 s) : 0,3 pendant 2 s au tick 0 → value 0,25, fin 72, immunisé jusqu'à 192.
static func ralenti_apply(state: Dictionary, slow: float, dur_ticks: int, tick: int, rules: Dictionary, tps: int) -> Dictionary:
	var cap := float(rules.get("cap", 0.25))
	var exit := roundi(float(rules.get("exit_s", 1.2)) * tps)
	var immune := roundi(float(rules.get("immune_s", 2.0)) * tps)
	var end := int(state.get("end", -1))
	if tick >= end and tick < int(state.get("immune", -1)):
		return state   # immunisé
	var value := minf(maxf(slow, 0.0), cap)
	var out := {}
	if tick < end:
		out["start"] = int(state["start"])
		out["value"] = maxf(float(state.get("value", 0.0)), value)
		out["end"] = mini(maxi(end, tick + dur_ticks), int(state["start"]) + exit)
	else:
		out["start"] = tick
		out["value"] = value
		out["end"] = tick + mini(dur_ticks, exit)
	out["immune"] = int(out["end"]) + immune
	return out


## Sabots de foudre : [ticks de course, charge] après un tick à `speed` m/s (base `base_speed`), hors dash.
static func hooves_step(run: int, charged: bool, speed: float, base_speed: float, dashing: bool, p: Dictionary, tps: int) -> Array:
	if charged or dashing:
		return [run, charged]
	if speed >= float(p.get("min_speed_share", 0.5)) * base_speed and base_speed > 0.0:
		run += 1
	else:
		run = 0
	return [run, run >= roundi(float(p.get("charge_after_s", 3.0)) * tps)]


## Recul P-Recul d'un héros : min(`knockback_mult` × K ; `knockback_max`). Exemple : 14 → 8,4 ; 40 → 17.
static func hero_knockback(k: float, combat: Dictionary) -> float:
	return PvpRules.knockback(k, combat)   # une seule formule, partagée avec les coups (lot 9)


# --- Lot 2 : branchements -------------------------------------------------------------------------------------

func _params(id: String) -> Dictionary:
	return ((catalog().get("items", {}) as Dictionary).get(id, {}) as Dictionary).get("params", {})


func _same_team(node: Object) -> bool:
	var team := str(player.get("pvp_team")) if player.get("pvp_team") != null else ""
	return node == player or (team != "" and node is Node and (node as Node).is_in_group("player") and str(node.get("pvp_team")) == team)


## Baisse temporaire `prop` × `factor` sur un monstre (le plus fort s'applique), restaurée au tick `end_tick` au plus tôt.
func _debuff_monster(node: Node3D, prop: String, factor: float, end_tick: int) -> void:
	if node == null or not is_instance_valid(node) or node.get(prop) == null:
		return
	var base_key := "pvp_base_" + prop
	var end_key := "pvp_end_" + prop
	var f_key := "pvp_factor_" + prop
	if not node.has_meta(base_key):
		node.set_meta(base_key, float(node.get(prop)))
		node.set_meta(f_key, 1.0)
		node.set_meta(end_key, 0)
		_debuffs.append([weakref(node), prop])
	var f := minf(float(node.get_meta(f_key)), factor)
	node.set_meta(f_key, f)
	node.set_meta(end_key, maxi(int(node.get_meta(end_key)), end_tick))
	node.set(prop, float(node.get_meta(base_key)) * f)


func _restore_debuffs(tick: int) -> void:
	var keep: Array = []
	for d: Array in _debuffs:
		var node: Object = (d[0] as WeakRef).get_ref()
		if node == null or not is_instance_valid(node):
			continue
		var prop := str(d[1])
		if not node.has_meta("pvp_base_" + prop):
			continue   # déjà restauré par un autre héros
		if tick < int(node.get_meta("pvp_end_" + prop)):
			keep.append(d)
			continue
		node.set(prop, float(node.get_meta("pvp_base_" + prop)))
		for k in ["pvp_base_", "pvp_end_", "pvp_factor_"]:
			node.remove_meta(k + prop)
	_debuffs = keep


## Ralentit `node` : monstre (hors boss) −`monster_slow` ; héros adverse −`hero_slow` (P-Ralenti). Alliés : jamais.
func _slow(node: Object, monster_slow: float, monster_ticks: int, hero_slow: float, hero_ticks: int) -> void:
	if node == null or not is_instance_valid(node) or _same_team(node):
		return
	var tick := _tick()
	var kind := kind_of(node)
	if kind == "hero":
		if hero_slow <= 0.0 or not PvpHeroCombat.duels_open:
			return
		var rules: Dictionary = (catalog().get("rules", {}) as Dictionary).get("p_ralenti", {})
		var state: Dictionary = node.get_meta("pvp_ralenti", {})
		var next := ralenti_apply(state, hero_slow, hero_ticks, tick, rules, Engine.physics_ticks_per_second)
		if next == state:
			return
		if int(next["start"]) == tick:
			# Ténacité (F-P4, lot 9) : un NOUVEL épisode sur un héros contrôlé il y a peu dure moins longtemps
			# (×`tenacity_factor`). Jamais refusé, aucun cran consommé ; un rafraîchissement ne change rien.
			var tenacity := PvpHeroCombat.slow_scale(node, PvpHeroCombat.match_tick(node))
			next["end"] = tick + maxi(roundi(float(int(next["end"]) - tick) * tenacity), 1)
			next["immune"] = int(next["end"]) + roundi(float(rules.get("immune_s", 2.0)) * Engine.physics_ticks_per_second)
		node.set_meta("pvp_ralenti", next)
		var block: Variant = node.get("stat_block")
		if block != null:
			block.call("remove_source", "pvp_ralenti")
			block.call("add_modifier", &"move_speed_mult", "mult", 1.0 - float(next["value"]), "pvp_ralenti", int(next["end"]) - tick)
	elif kind != "boss" and monster_slow > 0.0:
		_debuff_monster(node as Node3D, "move_speed", 1.0 - monster_slow, tick + monster_ticks)


## Garde brisée : un coup reçu de plus ; au `hits`-ième en `window_s`, onde sans dégâts (recharge `cooldown_s`).
func _guard_blow(tick: int) -> void:
	var p := _params("garde_brisee")
	guard_blows = blows_in_window(guard_blows, tick, secs(float(p.get("window_s", 3.0))))
	if guard_blows.size() < int(p.get("hits", 3)) or tick < guard_ready_tick or not player.is_inside_tree():
		return
	guard_blows.clear()
	guard_ready_tick = tick + secs(float(p.get("cooldown_s", 6.0)))
	var at := (player as Node3D).global_position
	var radius := float(p.get("radius_m", 3.5))
	var k := float(p.get("knockback", 14.0))
	var reduction := float(p.get("armor_reduction", 0.3))
	var dur := secs(float(p.get("armor_reduction_s", 3.0)))
	var combat: Dictionary = GameData.get_domain("pvp").get("combat", {})
	for node in HitQuery.disc(player.get_world_3d(), at, radius, HitQuery.LAYER_ENEMY, [player]):
		if _same_team(node):
			continue
		var dir := node.global_position - at
		dir.y = 0.0
		if kind_of(node) == "hero":
			if not PvpHeroCombat.duels_open or bool(node.get("_dead")):
				continue
			node.call("apply_knockback", dir, hero_knockback(k, combat))   # recul plafonné, hors Ténacité (F-P5)
			var kit: Variant = node.get("_roster_kit")
			if kit != null and float(kit.get("guard_left")) > 0.0:
				kit.set("guard_left", 0.0)   # garde de Brèche brisée, sans recharge de plus
			var block: Variant = node.get("stat_block")
			if block != null:
				block.call("remove_source", "pvp_garde_brisee")
				block.call("add_modifier", &"armor", "mult", 1.0 - reduction, "pvp_garde_brisee", dur)
		else:
			if node.has_method("pull_toward"):
				node.call("pull_toward", at, -k)   # repousse (sans effet sur un boss)
			_debuff_monster(node, "armor", 1.0 - reduction, _tick() + dur)
	Fx.impact(player.get_parent(), at + Vector3.UP * 0.9, radius * 0.6, SHIELD_COLOR, 0.3)
	Fx.nova(player.get_parent(), at, radius, SHIELD_COLOR, 8, 0.3)
	Audio.play("bulwark_pulse", at)


## Chaîne de poids : retient la cible ; 3 cibles distinctes en 2 s → les trois ralenties (recharge 4 s).
func _chain(target: Object, tick: int) -> void:
	if target == null or not is_instance_valid(target) or _same_team(target):
		return
	var p := _params("chaine_poids")
	var window := secs(float(p.get("window_s", 2.0)))
	var ticks := {}
	for id: int in chain_hits.keys():
		if tick - int(chain_hits[id][0]) >= window:
			chain_hits.erase(id)
	chain_hits[target.get_instance_id()] = [tick, weakref(target)]
	if tick < chain_ready_tick:
		return
	for id: int in chain_hits:
		ticks[id] = int(chain_hits[id][0])
	var picked := chain_pick(ticks, tick, window, int(p.get("targets", 3)))
	if picked.is_empty():
		return
	chain_ready_tick = tick + secs(float(p.get("cooldown_s", 4.0)))
	for id: int in picked:
		var node: Object = (chain_hits[id][1] as WeakRef).get_ref()
		_slow(node, float(p.get("slow", 0.3)), secs(float(p.get("slow_s", 2.0))), float(p.get("slow_hero", 0.2)),
			secs(float(p.get("slow_hero_s", 1.2))))
		if node is Node3D and is_instance_valid(node) and player.is_inside_tree():
			Fx.beam(player.get_parent(), (player as Node3D).global_position + Vector3.UP * 1.0,
				(node as Node3D).global_position + Vector3.UP * 0.9, SLOW_COLOR, 0.25, 0.2)
	chain_hits.clear()


## Début d'un dash (relais de `HeroRush.start_dash`) : Sabots de foudre (distance ×2 pour ce dash).
func on_dash_start() -> void:
	if not active or not hooves_charged or not _authority():
		return
	hooves_charged = false
	run_ticks = 0
	var p := _params("sabots_foudre")
	var block: Variant = player.get("stat_block")
	if block != null:
		block.call("remove_source", "pvp_sabots_foudre")
		block.call("add_modifier", &"dash_speed_mult", "mult", float(p.get("dash_distance_mult", 2.0)), "pvp_sabots_foudre",
			int(player.get("dash_ticks")) + 1)
	if player.is_inside_tree():
		hooves_dash_fx(player.get_parent(), (player as Node3D).global_position, player.get("_dash_direction"))


func _tick_hooves(tick: int) -> void:
	var p := _params("sabots_foudre")
	var v: Vector3 = player.get("velocity")
	var base := float(player.get("move_speed"))
	var step := hooves_step(run_ticks, hooves_charged, Vector2(v.x, v.z).length(), base, bool(player.get("is_dashing")), p,
		Engine.physics_ticks_per_second)
	run_ticks = int(step[0])
	hooves_charged = bool(step[1])
	if hooves_charged and player.is_inside_tree() and tick % maxi(secs(float(p.get("spark_every_s", 0.5))), 1) == 0:
		hooves_charged_fx(player.get_parent(), (player as Node3D).global_position)


## Sabots chargés (présentation seulement) : quelques étincelles électriques crépitent aux pieds. Plus d'éclairs droits
## (`Fx.nova`) : vus de la caméra de jeu, leurs rubans pâles faisaient deux plaques blanches dressées derrière le héros
## (Juan David, 2026-12-18 ; règle « pas d'aplat ni de remplissage blanc, de vrais effets »).
##   PvpItemBehaviors.hooves_charged_fx(get_parent(), global_position)
static func hooves_charged_fx(parent: Node, feet: Vector3) -> void:
	var fx := _hooves_fx()
	FxBursts.emit(parent, FxBursts.SPARKS, feet + Vector3.UP * 0.12, Vector3.UP, LIGHTNING_COLOR,
		int(fx.get("charged_sparks", 4)), float(fx.get("charged_speed", 0.35)), float(fx.get("charged_size", 0.7)), 0.8, 70.0)


static func _hooves_fx() -> Dictionary:
	var item: Dictionary = (catalog().get("items", {}) as Dictionary).get("sabots_foudre", {})
	return (item.get("params", {}) as Dictionary).get("fx", {})


## Départ du dash chargé : gerbe d'étincelles bleues arrachée en arrière, crépitement de foudre en planche animée
## (`flipbooks > effects > elem_foudre`, à l'échelle `fx.dash_crackle_size`) et braises électriques le long de l'élan.
static func hooves_dash_fx(parent: Node, feet: Vector3, dir: Variant) -> void:
	var fx := _hooves_fx()
	var flat := Vector3.FORWARD
	if dir is Vector3 and Vector2((dir as Vector3).x, (dir as Vector3).z).length() > 0.01:
		flat = Vector3((dir as Vector3).x, 0.0, (dir as Vector3).z).normalized()
	FxBursts.emit(parent, FxBursts.SPARKS, feet + Vector3.UP * 0.25, (-flat + Vector3.UP * 0.6).normalized(), LIGHTNING_COLOR,
		int(fx.get("dash_sparks", 14)), 0.8)
	FxBursts.emit(parent, FxBursts.EMBERS, feet + Vector3.UP * 0.5, Vector3.UP, LIGHTNING_COLOR, int(fx.get("dash_embers", 6)), 1.0)
	Fx.flipbook(parent, "elem_foudre", feet + Vector3.UP * 0.4, flat, LIGHTNING_COLOR, float(fx.get("dash_crackle_size", 0.6)))


## Fin du dash (relais de `HeroRush.end_dash`) : Pas du fossoyeur pose une traînée (au plus `max_trails`).
func on_dash_end(from: Vector3, to: Vector3) -> void:
	if not active or count("pas_fossoyeur") <= 0 or not _authority() or from.distance_to(to) < 0.1:
		return
	var p := _params("pas_fossoyeur")
	var dur := float(p.get("trail_s", 2.0))
	trails.append([from, to, _tick() + secs(dur)])
	while trails.size() > int(p.get("max_trails", 2)):
		trails.pop_front()
	if player.is_inside_tree():
		Fx.streak(player.get_parent(), from + Vector3.UP * 0.08, to + Vector3.UP * 0.08, SLOW_COLOR, float(p.get("trail_width_m", 1.2)) * 0.25, dur)


func _tick_trails(tick: int) -> void:
	var p := _params("pas_fossoyeur")
	trails = trails.filter(func(t: Array) -> bool: return tick < int(t[2]))
	if trails.is_empty() or tick % maxi(int(p.get("check_every_ticks", 6)), 1) != 0 or not player.is_inside_tree():
		return
	var refresh := secs(float(p.get("refresh_s", 0.3)))
	for t: Array in trails:
		var from: Vector3 = t[0]
		var to: Vector3 = t[1]
		var dir := to - from
		dir.y = 0.0
		if dir.length() < 0.1:
			continue
		for node in HitQuery.box(player.get_world_3d(), from, dir.normalized(), dir.length(), float(p.get("trail_width_m", 1.2)) * 0.5,
				HitQuery.LAYER_ENEMY, [player]):
			_slow(node, float(p.get("slow_monster", 0.35)), refresh, float(p.get("slow_hero", 0.2)), refresh)


## Compétence lancée (`skill_used`) : Compétence voisine recharge ses rebonds pour ce lancer.
func on_skill_used() -> void:
	if active and count("competence_voisine") > 0:
		bounces_left = int(param("competence_voisine", "max_bounces", 4.0))


func _is_skill_tag(tag: String) -> bool:
	return (_params("competence_voisine").get("skill_tags", []) as Array).has(tag)


## Compétence voisine : rebond doux (sans recul ni invulnérabilité) vers l'ennemi le plus proche de la cible.
func _bounce(target: Object, dealt: float) -> void:
	if not (target is Node3D) or not is_instance_valid(target) or not player.is_inside_tree():
		return
	var at := (target as Node3D).global_position
	var reach := param("competence_voisine", "range_m", 4.0)
	var foes: Array = []
	var spots: Array = []
	for node in HitQuery.disc(player.get_world_3d(), at, reach, HitQuery.LAYER_ENEMY, [player, target]):
		if node != target and not _same_team(node):
			foes.append(node)
			spots.append(node.global_position)
	var near := ItemBehaviors.nearest(at, spots, 1, reach)
	if near.is_empty():
		return
	bounces_left -= 1
	var foe := foes[near[0]] as Node3D
	var damage := dealt * param("competence_voisine", "share", 0.2) * count("competence_voisine")
	Combat.hit(foe, damage, at, 0.0, player.call("_hero_opts", {"tag": "pvp_voisine", "soft": true, "damage_stat": 1.0,
		"crit_damage": 1.0}))
	Fx.beam(player.get_parent(), at + Vector3.UP * 0.9, foe.global_position + Vector3.UP * 0.9, MELEE_COLOR, 0.16, 0.6)


## Mort d'un héros (`Combat.events().killed`) : Bouclier du dernier coup si c'est un allié à portée.
func _on_any_killed(victim: Object, _killer: Object) -> void:
	if not active or count("bouclier_dernier_coup") <= 0 or victim == player or not is_instance_valid(victim):
		return
	if not (victim is Node3D) or not (victim as Node).is_in_group("player") or not _same_team(victim) or bool(player.get("_dead")):
		return
	var p := _params("bouclier_dernier_coup")
	var tick := _tick()
	if tick < last_stand_ready_tick or (victim as Node3D).global_position.distance_to((player as Node3D).global_position) \
			> float(p.get("ally_radius_m", 12.0)):
		return
	last_stand_ready_tick = tick + secs(float(p.get("cooldown_s", 20.0)))
	give_shield(float(p.get("shield_share", 0.25)) * float(player.get("max_health")), float(p.get("duration_s", 5.0)))


# --- Lot 3 : économie et équipe -------------------------------------------------------------------------------

## Sablier fêlé : vrai si une nouvelle vague commence (numéro différent du dernier vu, vague ≥ 1).
static func wave_started(last_wave: int, wave: int) -> bool:
	return wave >= 1 and wave != last_wave


## Ouverture d'une Brèche (relais de `DebordementDirector`) : Marchand de la Brèche, +`rerolls_per_breach` relance(s)
## gratuite(s) par exemplaire, `max_stored` en réserve au plus. Les relances restent par joueur.
func on_breach_opened(server: Node) -> void:
	var merchants := count("marchand_breche")
	if merchants <= 0 or server == null or not _authority() or server.get("rerolls") == null:
		return
	var p := _params("marchand_breche")
	var slot := int(server.call("slot_of_hero", player))
	server.get("rerolls").call("grant_bonus", slot, int(p.get("rerolls_per_breach", 1)) * merchants, int(p.get("max_stored", 2)))
	if player.is_inside_tree():
		Fx.flame(player.get_parent(), (player as Node3D).global_position + Vector3.UP * 1.6, GOLD_COLOR, 0.35, 0.4)


## Sablier fêlé : au début de chaque vague, le porteur et ses coéquipiers de PvP gagnent +`speed_bonus` de vitesse de
## déplacement pendant `first_seconds`. Même source de modificateur pour tous : deux Sabliers ne se cumulent pas.
func _tick_hourglass() -> void:
	var wave := _wave()
	if not wave_started(hourglass_wave, wave):
		return
	hourglass_wave = wave
	var p := _params("sablier_fele")
	var ticks := secs(float(p.get("first_seconds", 10.0)))
	var mult := 1.0 + float(p.get("speed_bonus", 0.15))
	var team := [player]
	if player.is_inside_tree():
		for h: Node in player.get_tree().get_nodes_in_group("player"):
			if h != player and _same_team(h):
				team.append(h)
	for h: Node in team:
		var block: Variant = h.get("stat_block")
		if block == null:
			continue
		block.call("remove_source", "pvp_sablier_fele")
		block.call("add_modifier", &"move_speed_mult", "mult", mult, "pvp_sablier_fele", ticks)
