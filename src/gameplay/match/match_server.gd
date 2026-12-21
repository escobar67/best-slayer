extends Node
## MatchServer (ADR-0006, ADR-0011) : SEUL propriétaire de l'état de partie.
## Il détient l'horloge en ticks (60 Hz), la phase, les kills, la série, les vies, les réapparitions et le résultat.
## Les autres systèmes (directeur de vagues, interface, boss) lisent cet état et demandent des changements
## par les méthodes ci-dessous ; ils ne le modifient jamais directement.
## Logique pure : voir match_math.gd (GDD Gestion de partie F1 à F7).
##
## Monnaies & matériaux (GDD n° 20, règle 7 : toute transaction passe par ici). API pour l'Artisanat, les
## Événements et les boutiques — `slot` = emplacement du joueur (1 en solo), ressources de currencies.json
## ("gold", "ferrite", "ash", "sap", "bones", "rift_dust") :
##   server.wallet(slot)                          → Wallet en lecture (amount, can_afford, refusal, ids…)
##   server.request_spend(slot, {"gold": 50, "ash": 2}) → {"ok": bool, "reason": String} ; tout ou rien
##   server.grant(slot, {"rift_dust": 1})         → {"ok", "reason", "surplus", "xp"} ; surplus au plafond → XP
##   server.roll_drops("elite", wave, affix, slot) → gains tirés dans le flux `drops:<slot>` (non crédités)
## Signaux : `wallet_changed(slot)` après chaque transaction, `resource_gained(slot, gains, overflow_xp)`.
## Ne modifiez jamais un Wallet directement : un client n'a pas l'autorité et son changement serait perdu.

const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const RerollState := preload("res://src/gameplay/items/reroll_state.gd")
const OfferLedger := preload("res://src/gameplay/items/offer_ledger.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const RunStats := preload("res://src/gameplay/match/match_run_stats.gd")
const Wallet := preload("res://src/gameplay/economy/wallet.gd")
const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const MutatorDraw := preload("res://src/gameplay/mutators/mutator_draw.gd")
const MutatorSet := preload("res://src/gameplay/mutators/mutator_set.gd")
const ReviveRules := preload("res://src/gameplay/match/revive_rules.gd")
const ReviveMarker := preload("res://src/gameplay/match/revive_marker.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")
const Enchantments := preload("res://src/gameplay/items/enchantments.gd")

signal phase_changed(phase: int)
signal kills_changed(kills: int)
signal streak_changed(streak: int, damage_bonus: float)
signal hero_died(hero: Node3D)
signal hero_respawning(seconds: float, respawns_left: int)
signal hero_respawned(hero: Node3D)
signal respawns_changed(respawns_left: int)
## Coop / PVP (plan multijoueur E04) : le héros de l'emplacement `slot` est à terre ; `seconds` = délai de sa
## réapparition automatique, −1 s'il n'en a pas (Cauchemar en coop : il ne revient que relevé, GDD Multijoueur PVE M7).
## Le solo garde `hero_respawning` (vies et compte à rebours historiques).
signal slot_down(slot: int, seconds: float)
## Coop : `hero` a été relevé par l'allié de l'emplacement `rescuer_slot` (GDD Multijoueur PVE M3). Suivi de hero_respawned.
signal hero_revived(hero: Node3D, rescuer_slot: int)
signal match_ended(outcome: int, result: String, reason: String)
## Partie de PvP décidée : équipe gagnante (« » = nul), avant `match_ended` (dont le résultat est celui de ce poste).
signal pvp_decided(winner: String, reason: String)
signal forge_changed
## Monnaies & matériaux : le portefeuille du joueur `slot` a changé (gain, dépense, restauration, fin de partie).
signal wallet_changed(slot: int)
## Gains crédités au joueur `slot` ; `overflow_xp` > 0 si un plafond a converti du surplus en XP (CA-04).
signal resource_gained(slot: int, gains: Dictionary, overflow_xp: int)
## Réponse à une demande d'offre (choix ou relance) : `accepted` faux = refus (`reason`).
signal offer_request_resolved(slot: int, offer_id: int, kind: String, accepted: bool, reason: String)
## Coop / PVP (plan multijoueur E05a ; GDD Multijoueur PVE, Améliorations, règles 1 et 2) : une offre vient d'être
## tirée et mise dans la réserve du joueur `slot` (montée de niveau, boss, Faille ou Autel). Jamais émis en solo.
signal offer_reserved(slot: int, offer_id: int)
## Coop / PVP (plan multijoueur E06b ; GDD Gestion de partie R11) : le joueur `slot` a quitté la partie (abandon) ; la
## partie continue pour les autres. Jamais émis en solo (l'abandon y termine la partie).
signal player_left(slot: int)

enum Phase { PREP, WAVE, BREAK, BOSS, OVER }

const TICKS_PER_SECOND := 60
const STREAK_SOURCE := "streak"

var cfg := {}
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
var mode := "complete"
## Mode d'équipe (plan multijoueur E02b) : "solo", "coop" ou "pvp". Décidé au démarrage, jamais déduit du nombre de
## héros inscrits (un joueur de coop seul dans sa partie n'a pas la pause du solo).
var team_mode := "solo"
const TEAM_MODES: Array[String] = ["solo", "coop", "pvp"]
## Débordement (PvP) : point de réapparition d'un héros (`func(hero) -> Vector3`, devant le Fanal de son équipe),
## posé par le directeur du mode ; invalide ailleurs (point sûr F6 habituel).
var respawn_point_provider: Callable
## Débordement : multiplicateur des délais de réapparition PvP (×1,5 en mort subite, GDD D2 R6).
var pvp_respawn_mult := 1.0
## Manches de la Faille (PvP, GDD multijoueur-pvp.md D7) : vrai = un héros mort reste à terre jusqu'à la fin de la
## manche ; le directeur du mode le relève (`respawn_hero_now`). Faux partout ailleurs.
var respawn_hold := false
## Manches de la Faille : relèvement par un allié de la même équipe (réglages ReviveRules : time, radius, health,
## invuln, hit_pause ; vide = aucun relèvement en PvP). Posé par `set_pvp_revive`.
var _pvp_revive := {}
## Manches de la Faille : vrai si le héros mort peut être relevé (budget de l'équipe, heure de la manche).
var pvp_revive_gate: Callable
## Faux = une montée de niveau ne réserve plus d'offre (Manches de la Faille : offres entre deux manches seulement).
var level_offers := true
## Manches de la Faille (revue AAA 2026-12-21) : rareté imposée aux offres de niveau PvP tirées pendant la préparation,
## la même pour les quatre joueurs (indice dans `PvpItems.RARITIES`) ; −1 : rareté tirée comme d'habitude.
var pvp_offer_rank := -1
## Équipe gagnante de la partie de PvP finie (« » : nul, ou partie non décidée / hors PvP).
var pvp_winner := ""
## Débordement : motif de la fin (« fanal », « timeout »), envoyé aux invités avec l'équipe gagnante (lot 10).
var pvp_reason := ""
## Nombre maximal d'emplacements de joueurs (GDD Multijoueur PVE : coop de 2 à 4).
const MAX_SLOTS := 4
var mode_cfg := {}
var master_seed := 0
## Données figées à l'entrée en Préparation (GDD Gestion de partie, Données CA-06)
var data_version := 0
var content_hash := ""
var tick := 0
## Ticks passés en pause entre les vagues, à plusieurs, au-delà de la pause du solo (`break_time`), retirés de l'horloge
## de rythme (`pace_clock`). Retour du test du 2026-11-22 : la pause à plusieurs attend les joueurs à la forge ou devant
## une offre, là où le solo met le jeu en pause ; le rythme de la partie (boss à l'heure, enrage, limite de temps, ennemis
## vivants, valeur de l'XP, délai de réapparition) reste ainsi celui du solo. Invité : celui de l'hôte (état de la partie).
var break_bonus_ticks := 0
var phase := Phase.PREP
var kills := 0
var streak := 0
var respawns_used := 0
## Mode Entraînement (`practice_rules.gd`, éditeur seulement) : la fin de partie n'est pas inscrite au profil.
var practice := false
var outcome := MatchMath.Outcome.NONE
var result := ""          # "won" | "lost" | "abandoned"
var defeat_reason := ""
## Vrai tant qu'une offre d'objets est affichée (un emplacement au moins) : en solo, le délai de réapparition est alors
## gelé (F2). L'interface le demande par `set_offer_open(slot, on)`.
var offer_open := false
## Emplacements dont l'offre est affichée (coop : information seulement, rien n'est gelé — règle 9 des augments).
var _offer_shown := {}
## Emplacements dont la forge ou l'étal du Marchand est ouvert (coop : la pause entre les vagues les attend,
## `break_busy_slots`).
var _forge_shown := {}
## Relances d'offres d'objets (GDD Objets R3) : compteur par joueur côté serveur (RerollState), flux loot_reroll:<emplacement>
var rerolls := RerollState.new(int(GameData.get_domain("progression").get("rerolls_per_game", 3)))
## Relances consommées par le joueur 1 (compatibilité : suspension, vagues)
var rerolls_used: int:
	get:
		return rerolls.per_game - rerolls.remaining(1, false)
	set(value):
		rerolls.set_remaining(1, rerolls.per_game - value)
## Offres d'objets tirées par le serveur (GDD Écran d'amélioration R10) : id, objets, résolue ou non
var offers := OfferLedger.new()
## Partie suspendue (solo, entre deux vagues) : plus rien n'avance, rien n'est enregistré
var suspended := false
## Dégâts infligés par les héros pendant la partie (GDD Profil F3 : statistique cumulée et écran de fin)
var damage_dealt := 0
## Mesures pour les objectifs de maîtrise (vague, série maximale, boss) — GDD Méta-progression ; sans effet sur le jeu
var run_stats := RunStats.new()
## Mutateurs de la partie (GDD Mutateurs de partie) : tirés dans start(), restaurés par restore()
var mutators := MutatorSet.new()

var _heroes: Array[Node3D] = []
## Héros à terre, PAR EMPLACEMENT (plan multijoueur E04 ; avant : une seule attente, la 2e mort écrasait la 1re) :
## slot → {"hero": Node3D, "ticks": int (réapparition automatique, −1 = aucune), "pos": Vector3 (stèle),
##         "revive": Dictionary (état ReviveRules, vide hors coop), "marker": Node3D (stèle visible, coop)}
var _downs := {}
## Réanimations déjà reçues par emplacement (M4 : + 1,5 s chacune).
var _revives_received := {}
## Coups reçus par emplacement depuis le tick précédent (pause du compteur de réanimation, M3).
var _hits_by_slot := {}
## Ticks restants pendant lesquels aucune réanimation ne progresse (changement de phase de boss, M5).
var _revive_lock_ticks := 0
## Réglages de réanimation (arena_waves.json > revive, complétés par ReviveRules.DEFAULTS).
var _revive_cfg := {}
var _last_kill_clock := -100.0
var _final_boss_dead := false
## Une forge PAR EMPLACEMENT, chacune sur le portefeuille de son joueur (plan multijoueur E06b ; GDD Multijoueur PVE,
## règle commune 6). Solo : seulement l'emplacement 1, créée au démarrage comme avant ; les autres à la demande.
var _forges := {}
## Vrai si le mode de partie a un Forgeron et des ressources (« complete », « tranche »).
var _economy_on := false
var _wallets := {}
## Emplacements des joueurs qui ont quitté la partie (abandon en coop / PVP, plan multijoueur E06b).
var _left := {}
## Éliminations et dégâts finaux PAR EMPLACEMENT (plan multijoueur E07 : écran de fin par joueur). Le total d'équipe
## reste `kills` / `damage_dealt`. Un coup ou une élimination dont la source n'est pas un héros inscrit n'est compté
## que dans le total d'équipe. Mesure seulement : sans effet sur le jeu.
var _kills_by_slot := {}
var _damage_by_slot := {}
## Dégâts finaux reçus par chaque héros inscrit (slot → int), pour l'écran de pause (« Dégâts subis »). Mesure seulement.
var _taken_by_slot := {}
## Dégâts finaux par emplacement ET par étiquette de coup (`DamagePacket.tag`) : slot → {tag: int}. Lu par le
## récapitulatif de l'écran de fin (`damage_sources`, `src/ui/end_recap_model.gd`). Mesure seulement : sans effet sur le jeu.
var _sources_by_slot := {}
## Écouteurs liés à chaque héros inscrit (identifiant d'instance → {"died", "leveled"}) : les mêmes Callable servent à
## la connexion et à la déconnexion (`leave`).
var _hero_links := {}
## Invité réseau (plan multijoueur E16a) : objet qui transmet les demandes de ce poste à l'hôte (`send_request(kind,
## args)`, NetSession). Null partout ailleurs (solo, coop locale, hôte). Le registre local ne contient alors que le miroir
## des offres de ce joueur (`OfferLedger.adopt`) : la demande y est vérifiée, puis l'hôte, seul à appliquer, la valide.
var remote: Object = null
## Invité réseau (plan multijoueur E16) : état de CE joueur reçu de l'hôte, lu par les interfaces à la place du calcul
## local : forge ({"ok", "state", "offer", "cost", "refusals": {action: motif}}). Les héros à terre de toute l'équipe
## arrivent à part (`apply_remote_downs`). Vide hors réseau.
var remote_state := {}
## Invité réseau : demandes d'offre envoyées à l'hôte et sans réponse (offer_id → {"kind", "ms"}), et délai (ms) au-delà
## duquel une demande sans réponse (coupée par la limite de débit, connexion perdue) libère l'offre.
var _remote_pending := {}
var remote_pending_ms := 3000
var _remote_downs: Array = []
var _remote_downs_ms := 0
## Invité réseau : niveau et offres en attente de chaque héros de l'équipe, reçus de l'hôte (`apply_remote_team`).
var _remote_team := {}
## Hôte en réseau (plan multijoueur E27) : profil qui reçoit les gains de méta du joueur de ce poste à la fin
## (`record_multi`), et son emplacement. Posé par NetSession ; null partout ailleurs (solo, coop locale).
var multi_profile: Object = null
var multi_slot := 1
## Hôte : mesures de méta de chaque emplacement au début de la vague `_wave_runs_at` (`wave_run`).
var _wave_runs := {}
var _wave_runs_at := -1


# --- Démarrage ----------------------------------------------------------------------------

## Démarre une partie : graine, mode, héros présents dans la scène.
## `p_team_mode` : "solo" (défaut, seul cas utilisé aujourd'hui), "coop" ou "pvp".
func start(game_mode: String, arena_cfg: Dictionary, seed_value: int, p_team_mode := "solo") -> void:
	cfg = arena_cfg
	mode = game_mode
	team_mode = p_team_mode if TEAM_MODES.has(p_team_mode) else "solo"
	_begin_economy()
	mode_cfg = (cfg.get("modes", {}) as Dictionary).get(mode, {})
	master_seed = seed_value if seed_value != 0 else Rng.random_master_seed()
	Rng.begin_match(master_seed)
	rerolls.reset(rerolls_total())
	offers = OfferLedger.new()
	_offer_shown.clear()
	_forge_shown.clear()
	offer_open = false
	data_version = GameData.data_version
	content_hash = GameData.content_hash
	tick = 0
	break_bonus_ticks = 0
	kills = 0
	damage_dealt = 0
	_kills_by_slot.clear()
	_damage_by_slot.clear()
	_taken_by_slot.clear()
	_sources_by_slot.clear()
	_left.clear()
	if not Combat.events().hit_landed.is_connected(_on_hit_landed):
		Combat.events().hit_landed.connect(_on_hit_landed)
	if not Combat.events().killed.is_connected(_on_kill_credit):
		Combat.events().killed.connect(_on_kill_credit)
	if not Combat.events().damage_taken.is_connected(_on_damage_taken):
		Combat.events().damage_taken.connect(_on_damage_taken)
	streak = 0
	respawns_used = 0
	run_stats = RunStats.new()
	outcome = MatchMath.Outcome.NONE
	result = ""
	defeat_reason = ""
	_reset_downs()
	_final_boss_dead = false
	pvp_winner = ""
	suspended = false
	set_phase(Phase.PREP)
	_heroes.clear()
	for h in get_tree().get_nodes_in_group("player"):
		if get_parent().is_ancestor_of(h):
			register_hero(h as Node3D)
	for h in _heroes:
		if bool(MatchSettings.intro) and is_instance_valid(h) and h.has_method("begin_entrance"):
			h.call("begin_entrance")
	_draw_mutators()
	var hero_id := str(_heroes[0].get("hero_id")) if not _heroes.is_empty() else ""
	ProfileService.begin_match(master_seed, profile_mode(), hero_id)


## Mode transmis au profil (plan multijoueur E07) : « arena_solo_<mode> » en solo, « arena_coop_<mode> » ou
## « arena_pvp_<mode> » sinon. Le profil n'écrit ni marqueur de partie en cours ni statistique hors solo
## (`ProfileService.is_solo_mode`, GDD Profil R8).
func profile_mode() -> String:
	return "arena_%s_%s" % [team_mode, mode]


## Cumule les dégâts finaux des coups portés par l'équipe des héros (GDD Profil F3).
func _on_hit_landed(packet: RefCounted, _target: Object) -> void:
	if suspended or is_over() or str(packet.get("team")) != "hero":
		return
	var dealt := maxi(int(packet.get("final_damage")), 0)
	damage_dealt += dealt
	var slot := _credited_slot(packet.get("source"))
	if slot > 0:
		_damage_by_slot[slot] = int(_damage_by_slot.get(slot, 0)) + dealt
		if dealt > 0:
			var by_tag: Dictionary = _sources_by_slot.get_or_add(slot, {})
			var tag := str(packet.get("tag"))
			by_tag[tag] = int(by_tag.get(tag, 0)) + dealt


## Élimination d'un ennemi (Combat.events().killed) : créditée au joueur dont le héros a porté le coup (E07).
## L'ennemi est reconnu à son profil de combat (équipe « enemy ») : il a déjà quitté le groupe « enemy » quand
## `killed` est émis (`enemy_base.gd > _die`). Corrigé le 2026-11-22 (audit de parties coop complètes) : chaque joueur
## finissait à 0 élimination, et les objectifs de méta « éliminations » d'une partie en réseau n'avançaient jamais.
func _on_kill_credit(victim: Object, killer: Object) -> void:
	if suspended or is_over() or not is_enemy(victim):
		return
	var slot := _credited_slot(killer)
	if slot > 0:
		_kills_by_slot[slot] = int(_kills_by_slot.get(slot, 0)) + 1


## Vrai si `victim` est un ennemi des héros : son profil de combat est de l'équipe « enemy » (ennemis, Élites, boss),
## ou il est encore dans le groupe « enemy ». Pure (lecture seule).
static func is_enemy(victim: Object) -> bool:
	if not is_instance_valid(victim) or not (victim is Node):
		return false
	if (victim as Node).is_in_group("enemy"):
		return true
	return victim.has_method("combat_profile") \
		and str((victim.call("combat_profile") as Dictionary).get("team", "")) == "enemy"


## Emplacement du héros inscrit `source` (0 si la source n'est pas un héros de la partie : piège, ennemi, rien).
func _credited_slot(source: Variant) -> int:
	if not is_instance_valid(source) or not (source is Node3D) or not _heroes.has(source as Node3D):
		return 0
	return slot_of_hero(source as Node)


## Bilan du joueur `slot` pour l'écran de fin (plan multijoueur E07) et la pause : {"kills", "damage", "taken"}.
func player_stats(slot: int) -> Dictionary:
	return {"kills": int(_kills_by_slot.get(slot, 0)), "damage": int(_damage_by_slot.get(slot, 0)),
		"taken": int(_taken_by_slot.get(slot, 0))}


## Dégâts du joueur `slot` par étiquette de coup ({tag: int}, copie) pour le récapitulatif de fin. Vide chez l'invité
## réseau (les coups ne se résolvent que chez l'hôte) : le récapitulatif reste alors caché.
func damage_sources(slot: int) -> Dictionary:
	return (_sources_by_slot.get(slot, {}) as Dictionary).duplicate()


## Mesures de méta-progression du joueur `slot` (plan multijoueur E27, MetaModel) : celles de la partie (vague, plus
## longue série, boss) et les siennes (éliminations, dégâts, niveau, héros), durée en s. Chez l'invité réseau : la
## dernière reçue de l'hôte (une par vague, `remote_slot_state`), avec la durée locale.
func meta_run(slot: int) -> Dictionary:
	if remote != null:
		var r: Dictionary = (remote_state.get("run", {}) as Dictionary).duplicate()
		r["duration"] = pace_clock()
		return r
	var out := run_stats.to_dict()
	var stats := player_stats(slot)
	var h := hero_in_slot(slot)
	out.merge({"kills": int(stats["kills"]), "damage_dealt": int(stats["damage"]), "duration": pace_clock(),
		"level": int(h.get("level")) if h != null else 0, "hero": str(h.get("hero_id")) if h != null else "",
		"respawns_used": respawns_used}, true)
	return out


## Mesures de `slot` figées au début de la vague en cours (envoyées à l'invité une fois par vague : son poste note ses
## gains de méta à chaque fin de vague, plan multijoueur E27).
func wave_run(slot: int) -> Dictionary:
	if run_stats.wave != _wave_runs_at:
		_wave_runs_at = run_stats.wave
		_wave_runs = {}
	if not _wave_runs.has(slot):
		_wave_runs[slot] = meta_run(slot)
	return _wave_runs[slot]


func _exit_tree() -> void:
	# Rembobinage PvP de CETTE partie (état statique de HitQuery) : jamais hérité par la suivante
	var hq := load("res://src/gameplay/combat/hit_query.gd") as GDScript
	var rw: Variant = hq.get("rewind")
	if rw is RefCounted and (rw as RefCounted).get("server") == self:
		hq.set("rewind", null)
	_clear_all_downs()
	if Combat.events().hit_landed.is_connected(_on_hit_landed):
		Combat.events().hit_landed.disconnect(_on_hit_landed)
	if Combat.events().damage_taken.is_connected(_on_damage_taken):
		Combat.events().damage_taken.disconnect(_on_damage_taken)
	if Combat.events().killed.is_connected(_on_kill_credit):
		Combat.events().killed.disconnect(_on_kill_credit)
	if Combat.events().killed.is_connected(_on_mutator_kill):
		Combat.events().killed.disconnect(_on_mutator_kill)


func register_hero(hero: Node3D) -> void:
	if hero == null or _heroes.has(hero):
		return
	_heroes.append(hero)
	_assign_slot(hero)
	var links: Dictionary = _hero_links.get(hero.get_instance_id(), {})
	if links.is_empty():
		links = {"died": _on_hero_died.bind(hero), "leveled": _on_hero_leveled_up.bind(hero)}
		_hero_links[hero.get_instance_id()] = links
	# start() rappelé sur les mêmes héros (redémarrage, tests) : une seule connexion
	if not hero.is_connected("died", links["died"]):
		hero.connect("died", links["died"])
	if hero.has_signal("leveled_up") and not hero.is_connected("leveled_up", links["leveled"]):
		hero.connect("leveled_up", links["leveled"])
	mutators.apply_to(hero.get("stat_block"), "players")


# --- Lecture (MatchContext) -----------------------------------------------------------------

func clock() -> float:
	return float(tick) / float(TICKS_PER_SECOND)


## Horloge de rythme (s) : `clock()` sans le surplus de pause à plusieurs (`break_bonus_ticks`). Solo : `clock()`.
func pace_clock() -> float:
	return float(maxi(tick - break_bonus_ticks, 0)) / float(TICKS_PER_SECOND)


## Directeur de vagues : un tick de pause à plusieurs au-delà de celle du solo (retiré de `pace_clock`).
func note_break_bonus_tick() -> void:
	if Rng.is_authority():
		break_bonus_ticks += 1


func heroes() -> Array[Node3D]:
	return _heroes


func living_heroes() -> Array[Node3D]:
	var out: Array[Node3D] = []
	for h in _heroes:
		if is_instance_valid(h) and not bool(h.get("_dead")):
			out.append(h)
	return out


func is_over() -> bool:
	return outcome != MatchMath.Outcome.NONE or suspended


func respawns_total() -> int:
	return int(cfg.get("solo_respawns", MatchMath.SOLO_RESPAWNS))


func respawns_left() -> int:
	return maxi(respawns_total() - respawns_used, 0)


## Vrai si au moins un héros attend sa réapparition (solo : le héros ; coop : n'importe quel emplacement).
func respawn_pending() -> bool:
	return not _downs.is_empty()


## Vrai si un héros est à terre (lecture sans copie, pour les bots à chaque tick).
func has_downed() -> bool:
	return not _downs.is_empty()


## Héros à terre, par emplacement croissant (lecture pour le HUD) :
## [{"slot": int, "seconds_left": float (−1 = pas de réapparition automatique), "revive": float (0 à 1), "pos": Vector3}]
func downed() -> Array:
	if remote != null:
		return _remote_downed_now()
	var out: Array = []
	var slots := _downs.keys()
	slots.sort()
	for slot: int in slots:
		var e: Dictionary = _downs[slot]
		var ticks := int(e["ticks"])
		out.append({"slot": slot, "seconds_left": float(ticks) / TICKS_PER_SECOND if ticks >= 0 else -1.0,
			"revive": ReviveRules.ratio(e["revive"]) if not (e["revive"] as Dictionary).is_empty() else 0.0,
			"pos": e["pos"]})
	return out


## Délai de réapparition automatique d'un héros qui meurt maintenant, en secondes ; −1 = aucune.
## Solo : `respawn_delay` (3 s, GDD Gestion F2). Coop : F3 `min(5 + 0,5 t ; 20)` × difficulté, aucune en Cauchemar
## (`arena_waves.json > coop_respawn`, GDD Multijoueur PVE M1, M7). PVP : F4 (niveau du héros, t en minutes), valeurs
## de `arena_waves.json > pvp_respawn` (plan multijoueur E07).
func respawn_seconds(hero: Node = null) -> float:
	if is_solo():
		return float(cfg.get("respawn_delay", 3.0))
	var minutes := pace_clock() / 60.0
	if team_mode == "pvp":
		var lv: Variant = hero.get("level") if is_instance_valid(hero) else null
		var p: Dictionary = cfg.get("pvp_respawn", {})
		return MatchMath.pvp_respawn_seconds(int(lv) if lv != null else 1, minutes, float(p.get("base", 6.0)),
			float(p.get("per_level", 0.6)), float(p.get("per_minute", 0.3)), float(p.get("max", 30.0))) * pvp_respawn_mult
	var c: Dictionary = cfg.get("coop_respawn", {})
	var diff := str(cfg.get("difficulty", "normal"))
	if not bool((c.get("auto_respawn", {}) as Dictionary).get(diff, true)):
		return -1.0
	var mult := float((c.get("difficulty_mult", {}) as Dictionary).get(diff, 1.0))
	return MatchMath.coop_respawn_seconds(minutes, float(c.get("base", 5.0)), float(c.get("per_minute", 0.5)),
		float(c.get("max", 20.0))) * mult


## Changement de phase de boss (GDD Multijoueur PVE M5) : aucune réanimation ne progresse pendant `revive.phase_lock` s.
## Appelé par le directeur de vagues sur le signal `phase_changed` du boss.
func lock_revives() -> void:
	_revive_lock_ticks = ReviveRules.to_ticks(float(_revive_cfg.get("phase_lock", 1.5)))


## Rage des boss après 30:00 (F7), plafonnée par le mode.
func enrage_mult() -> float:
	var start_at := float(mode_cfg.get("enrage_start", 0))
	if start_at <= 0.0 or pace_clock() < start_at:
		return 1.0
	return minf(MatchMath.enrage_multiplier(pace_clock()), float(mode_cfg.get("enrage_max", 2.0)))


# --- Boucle à tick fixe ---------------------------------------------------------------------

## Priorité de physique : MatchServer avance son horloge AVANT les héros et le reste de la simulation, quel que soit
## l'ordre des nœuds dans la scène (plan multijoueur E02a ; ADR-0006 : un seul tick de référence pour tout le monde).
const PHYSICS_PRIORITY := -100


func _enter_tree() -> void:
	process_physics_priority = PHYSICS_PRIORITY
	add_to_group(&"match_server")   # retrouvé par les interfaces (Feedback.local_slot) sans référence directe


func _physics_process(_delta: float) -> void:
	if is_over():
		return
	tick += 1
	# Invité réseau (audit du 2026-12-04, point 70) : l'horloge avance seulement pour l'affichage entre deux états de
	# l'hôte (`ReplicaWorld.apply_status` la recale). Série, réapparitions, défaite d'équipe et limite de temps ne se
	# jugent que chez l'hôte : ici, `_tick_streak` remettait à 0 la série répliquée (son dernier kill local n'existe pas),
	# retirait le bonus de dégâts des héros et émettait `streak_changed(0)` à chaque tick.
	if not Rng.is_authority():
		return
	_tick_respawn()
	# Coop : défaite si aucun héros connecté n'est vivant après les morts du tick précédent ET les réapparitions de ce
	# tick, résolues en premier (GDD Multijoueur PVE M2, CA-11 ; GDD Gestion CA-09 : un héros qui revient à ce tick
	# compte comme vivant), quels que soient les délais et les réanimations en cours. Une victoire (win()) a déjà clos
	# la partie.
	if team_mode == "coop" and _team_wiped_now():
		lose("team_wiped")
		return
	_tick_streak()
	var cap := float(mode_cfg.get("hard_cap", 0))
	if cap > 0.0 and pace_clock() >= cap:
		end_match(MatchMath.resolve_tick(false, true, clock()), "lost", "time")


# --- Phases ---------------------------------------------------------------------------------

func set_phase(p: int) -> void:
	if not Rng.is_authority():
		return
	if phase == Phase.OVER and p != Phase.OVER:
		return
	phase = p as Phase
	if phase == Phase.WAVE:
		_forge_shown.clear()   # la forge ferme pendant une vague : aucun état oublié ne retient la pause suivante
	phase_changed.emit(phase)


# --- Kills et série ---------------------------------------------------------------------------

## F5 : la série monte si l'écart avec le kill précédent est ≤ 4 s ; +1 % de dégâts par tranche de 10 (max +10 %).
func register_kill(is_final_boss := false) -> void:
	if is_over() or not Rng.is_authority():
		return
	kills += 1
	kills_changed.emit(kills)
	streak = MatchMath.next_streak(streak, _last_kill_clock, clock())
	_last_kill_clock = clock()
	run_stats.note_streak(streak)
	_apply_streak()
	if is_final_boss:
		_final_boss_dead = true


func _tick_streak() -> void:
	if streak > 0 and MatchMath.streak_expired(_last_kill_clock, clock()):
		streak = 0
		_apply_streak()


func _apply_streak() -> void:
	var bonus := MatchMath.streak_damage_bonus(streak)
	for h in _heroes:
		if not is_instance_valid(h):
			continue
		var block: RefCounted = h.get("stat_block")
		if block == null:
			continue
		block.remove_source(STREAK_SOURCE)
		if bonus > 0.0:
			block.add_modifier(&"damage_mult", "add", bonus, STREAK_SOURCE)
	streak_changed.emit(streak, bonus)


# --- Mort et réapparition -----------------------------------------------------------------------

func _on_hero_died(hero: Node3D) -> void:
	if is_over():
		return
	hero_died.emit(hero)
	var slot := slot_of_hero(hero)
	if is_solo():
		# Solo strictement inchangé : vies de la difficulté (`solo_respawns`), délai fixe `respawn_delay`
		if respawns_used < respawns_total():
			respawns_used += 1
			var ticks := int(round(float(cfg.get("respawn_delay", 3.0)) * TICKS_PER_SECOND))
			_downs[slot] = {"hero": hero, "ticks": ticks, "pos": hero.global_position, "revive": {}, "marker": null}
			respawns_changed.emit(respawns_left())
			hero_respawning.emit(float(ticks) / TICKS_PER_SECOND, respawns_left())
			return
		var states: Array = []
		for h in _heroes:
			states.append("dead" if bool(h.get("_dead")) else "alive")
		if MatchMath.team_wiped(states):
			end_match(MatchMath.resolve_tick(false, true, clock()), "lost", "no_lives")
		return
	# Coop / PVP : une attente par emplacement, sans limite de vies (M1) ; la défaite est jugée en fin de tick (M2)
	_clear_down(slot)
	var seconds := -1.0 if respawn_hold and team_mode == "pvp" else respawn_seconds(hero)
	var entry := {"hero": hero, "ticks": ReviveRules.to_ticks(seconds) if seconds >= 0.0 else -1,
		"pos": hero.global_position, "revive": {}, "marker": null}
	if team_mode == "coop":
		var duration := ReviveRules.duration_seconds(_revive_cfg, int(_revives_received.get(slot, 0)))
		entry["revive"] = ReviveRules.new_state(ReviveRules.to_ticks(duration))
		entry["marker"] = _spawn_marker(slot, hero.global_position)
	elif team_mode == "pvp" and not _pvp_revive.is_empty() and (not pvp_revive_gate.is_valid() or bool(pvp_revive_gate.call(hero))):
		entry["revive"] = ReviveRules.new_state(ReviveRules.to_ticks(float(_revive_cfg.get("time", 3.0))))
		entry["marker"] = _spawn_marker(slot, hero.global_position)
	_downs[slot] = entry
	slot_down.emit(slot, seconds)


## Réapparitions du tick, par emplacement croissant (déterministe) : réanimation d'abord (coop), puis délai automatique ;
## le premier des deux l'emporte (M3). Le délai n'est gelé par une offre ouverte qu'en solo (GDD Gestion F2 ; en
## multijoueur, règle 9 des augments : pas de pause).
func _tick_respawn() -> void:
	if not _downs.is_empty():
		_tick_downs()
	_hits_by_slot.clear()
	# Décompté APRÈS les stèles : `phase_lock` s = exactement autant de ticks gelés (M5)
	if _revive_lock_ticks > 0:
		_revive_lock_ticks -= 1


func _tick_downs() -> void:
	var slots := _downs.keys()
	slots.sort()
	for slot: int in slots:
		var entry: Dictionary = _downs[slot]
		# Variant d'abord : un héros libéré pendant son attente (déconnexion, retour au menu) ne se type plus en Node3D
		var maybe: Variant = entry["hero"]
		if not is_instance_valid(maybe):
			_clear_down(slot)
			continue
		var hero := maybe as Node3D
		if not (entry["revive"] as Dictionary).is_empty() and _step_revive(slot, entry):
			continue
		var ticks := int(entry["ticks"])
		if ticks < 0:
			continue
		ticks = MatchMath.advance_respawn(ticks, offer_open and is_solo())
		entry["ticks"] = ticks
		if ticks > 0:
			continue
		_clear_down(slot)
		var invuln_s := float(cfg.get("respawn_invulnerability", float(MatchMath.SPAWN_INVULN_TICKS) / TICKS_PER_SECOND))
		hero.call("respawn", safe_point() if not respawn_point_provider.is_valid() else respawn_point_provider.call(hero), invuln_s)
		hero_respawned.emit(hero)


## Relève ou replace tout de suite `hero` en `at` (PV pleins, `invuln_s` s d'invulnérabilité) et retire son attente
## de réapparition. Manches de la Faille : début de boutique et de manche (`manches_director.gd`). Serveur seul.
func respawn_hero_now(hero: Node3D, at: Vector3, invuln_s: float) -> void:
	if not Rng.is_authority() or not is_instance_valid(hero) or is_over():
		return
	var was_dead := bool(hero.get("_dead"))
	_clear_down(slot_of_hero(hero))
	hero.call("respawn", at, invuln_s)
	if was_dead:
		hero_respawned.emit(hero)


## Manches de la Faille : active le relèvement en PvP avec `rcfg` (clés ReviveRules) ; {} le coupe.
func set_pvp_revive(rcfg: Dictionary) -> void:
	_pvp_revive = rcfg.duplicate()
	_revive_cfg = ReviveRules.config(cfg)
	for key: String in _pvp_revive:
		_revive_cfg[key] = _pvp_revive[key]


## Retire les stèles en cours (les héros restent à terre) : fin de la fenêtre de relèvement d'une manche.
## Éteint la stèle d'un seul emplacement (Manches de la Faille : héros à terre qui saigne jusqu'au bout ou qu'un
## adversaire achève) ; sans effet si cet emplacement n'est pas à terre.
func drop_revive(slot: int) -> void:
	var entry: Variant = _downs.get(slot)
	if not (entry is Dictionary):
		return
	(entry as Dictionary)["revive"] = {}
	var marker: Variant = (entry as Dictionary).get("marker")
	if marker is Node and is_instance_valid(marker):
		(marker as Node).queue_free()
	(entry as Dictionary)["marker"] = null


func drop_revives() -> void:
	for slot: int in _downs.keys():
		var entry: Dictionary = _downs[slot]
		entry["revive"] = {}
		var marker: Variant = entry.get("marker")
		if marker is Node and is_instance_valid(marker):
			(marker as Node).queue_free()
		entry["marker"] = null


## Avance la stèle de l'emplacement `slot` d'un tick (ReviveRules.step) ; vrai si le héros vient d'être relevé :
## il revient SUR la stèle avec `revive.health` × PV max et `revive.invuln` s d'invulnérabilité (M3).
func _step_revive(slot: int, entry: Dictionary) -> bool:
	var hero := entry["hero"] as Node3D   # validité vérifiée par _tick_downs
	var pos: Vector3 = entry["pos"]
	var radius := float(_revive_cfg.get("radius", 2.5))
	var in_radius: Array = []
	var team: Variant = hero.get("pvp_team") if team_mode == "pvp" else null
	for h in living_heroes():
		if team != null and h.get("pvp_team") != team:
			continue   # PvP : seul un allié relève
		if h != hero and ReviveRules.in_range(h.global_position, pos, radius):
			in_radius.append(slot_of_hero(h))
	var st := ReviveRules.step(entry["revive"], in_radius, _hits_by_slot,
		ReviveRules.to_ticks(float(_revive_cfg.get("hit_pause", 0.5))), _revive_lock_ticks > 0)
	entry["revive"] = st
	var marker: Variant = entry["marker"]
	if is_instance_valid(marker):
		(marker as Node).call("set_progress", ReviveRules.ratio(st), int(st["rescuer"]) > 0)
	if not bool(st["done"]):
		return false
	_revives_received[slot] = int(_revives_received.get(slot, 0)) + 1
	_clear_down(slot)
	hero.call("respawn", pos, float(_revive_cfg.get("invuln", 2.0)), ReviveRules.health_ratio(_revive_cfg))
	hero_respawned.emit(hero)
	Audio.play("coop_revive", hero.global_position)
	hero_revived.emit(hero, int(st["rescuer"]))
	return true


## Coup reçu par un héros (Combat.events().damage_taken) : compté pour la pause de réanimation de son emplacement.
## Les dégâts sur la durée (`soft`) ne sont pas des coups (GDD Combat) et ne mettent pas le compteur en pause.
func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	if not suspended and not is_over() and target is Node3D and _heroes.has(target as Node3D):
		var hurt := slot_of_hero(target as Node)
		if hurt > 0:
			_taken_by_slot[hurt] = int(_taken_by_slot.get(hurt, 0)) + maxi(int(packet.get("final_damage")), 0)
	if (team_mode != "coop" and _pvp_revive.is_empty()) or is_over() or _downs.is_empty() or bool(packet.get("soft")):
		return
	if not (target is Node3D) or not _heroes.has(target as Node3D):
		return
	var slot := slot_of_hero(target as Node)
	_hits_by_slot[slot] = int(_hits_by_slot.get(slot, 0)) + 1


## Défaite d'équipe à la fin d'un tick (M2) : vivant / mort / déconnecté (héros libéré, ou joueur coupé en attente de
## reconnexion : `net_absent` vrai, posé par la session réseau). Audit du 2026-12-04, point 9 : l'ancienne lecture de
## `connected`, propriété absente du héros, comptait un invité coupé (invulnérable) comme vivant.
func _team_wiped_now() -> bool:
	var states: Array = []
	for h in _heroes:
		if not is_instance_valid(h) or h.get("net_absent") == true:
			states.append("disconnected")
		elif bool(h.get("_dead")):
			states.append("dead")
		else:
			states.append("alive")
	return MatchMath.team_wiped(states)


## Stèle visible au sol à l'endroit de la mort (coop), à la couleur du joueur (GDD Multijoueur PVE L5).
func _spawn_marker(slot: int, pos: Vector3) -> Node3D:
	var parent := get_parent()
	if parent == null or not is_inside_tree():
		return null
	var colors: Array = _revive_cfg.get("marker_colors", [])
	var color := Color(str(colors[(slot - 1) % colors.size()])) if not colors.is_empty() and slot >= 1 else Color.WHITE
	var marker: Node3D = ReviveMarker.new()
	marker.name = "ReviveMarker%d" % slot
	marker.call("setup", color, float(_revive_cfg.get("radius", 2.5)))
	parent.add_child(marker)
	marker.global_position = pos
	return marker


func _clear_down(slot: int) -> void:
	if not _downs.has(slot):
		return
	var marker: Variant = (_downs[slot] as Dictionary).get("marker")
	if marker is Node and is_instance_valid(marker):
		(marker as Node).queue_free()
	_downs.erase(slot)


## Retire toutes les attentes et libère les stèles (fin de partie, sortie de l'arbre, redémarrage).
func _clear_all_downs() -> void:
	for slot: int in _downs.keys():
		_clear_down(slot)
	_downs.clear()


func _reset_downs() -> void:
	_clear_all_downs()
	_revives_received.clear()
	_hits_by_slot.clear()
	_revive_lock_ticks = 0
	_revive_cfg = ReviveRules.config(cfg)
	for key: String in _pvp_revive:
		_revive_cfg[key] = _pvp_revive[key]


## F6 : point de réapparition à ≥ 10 m de tout ennemi et ≥ 4 m de tout danger ; solo : le plus proche du centre.
func safe_point() -> Vector3:
	var candidates: Array = []
	var h := float(cfg.get("arena_half_size", 27.0)) - 3.0
	var index := 0
	for x in [-h, -h / 2.0, 0.0, h / 2.0, h]:
		for z in [-h, -h / 2.0, 0.0, h / 2.0, h]:
			var pos := Vector3(x, 0.1, z)
			# Arène ronde (Radôme 12) : les coins du carré sortent du muret
			if float(cfg.get("arena_radius", 0.0)) > 0.0 and Vector2(x, z).length() > float(cfg["arena_radius"]) - 3.0:
				continue
			# Carte qui le demande (`respawn_probe`, La Fonderie : un point de la grille tombe dans un socle) : point
			# écarté s'il touche le décor
			if bool(cfg.get("respawn_probe", false)) and not _respawn_point_free(pos):
				continue
			candidates.append({"index": index, "pos": pos})
			index += 1
	var enemies: Array = []
	for e in get_tree().get_nodes_in_group("enemy"):
		enemies.append((e as Node3D).global_position)
	var hazards: Array = []
	for z in get_tree().get_nodes_in_group("hazard"):
		hazards.append((z as Node3D).global_position)
	var allies: Array = []
	for a in living_heroes():
		allies.append(a.global_position)
	var best := MatchMath.choose_safe_point(candidates, enemies, hazards, allies, Vector3.ZERO)
	return (candidates[best]["pos"] as Vector3) if best >= 0 else Vector3(0.0, 0.1, 0.0)


## Vrai si une sphère de la taille d'un héros (rayon 0,6 m, posée 0,3 m au-dessus du sol) au point `pos` ne touche
## aucun décor (calque 1 : murs, socles, obstacles).
func _respawn_point_free(pos: Vector3) -> bool:
	var world := get_viewport().find_world_3d() if is_inside_tree() else null
	if world == null:
		return true
	var query := PhysicsShapeQueryParameters3D.new()
	var sphere := SphereShape3D.new()
	sphere.radius = 0.6
	query.shape = sphere
	query.transform = Transform3D(Basis(), Vector3(pos.x, 0.9, pos.z))
	query.collision_mask = 1
	return world.direct_space_state.intersect_shape(query, 1).is_empty()


# --- Fin de partie ---------------------------------------------------------------------------------

## Résout la fin (victoire avant défaite). Le premier résultat gagne ; les suivants sont ignorés.
func end_match(new_outcome: int, new_result: String, reason := "") -> void:
	if is_over() or not Rng.is_authority() or new_outcome == MatchMath.Outcome.NONE:
		return
	outcome = new_outcome as MatchMath.Outcome
	result = new_result
	defeat_reason = reason
	set_phase(Phase.OVER)
	_freeze_combat()
	_clear_all_downs()   # plus de réapparition ni de stèle après la fin
	offers.cancel_all()
	var level := 0
	var hero_id := ""
	if not _heroes.is_empty() and is_instance_valid(_heroes[0]):
		level = int(_heroes[0].get("level"))
		hero_id = str(_heroes[0].get("hero_id"))
	var meta_extra := run_stats.to_dict()
	meta_extra["respawns_used"] = respawns_used
	if not practice:   # Entraînement : ni statistiques, ni monnaies, ni records
		ProfileService.record_match(result, clock(), kills, level, master_seed, hero_id, damage_dealt, meta_extra)
	if multi_profile != null and is_instance_valid(multi_profile):
		multi_profile.call("record_multi", result, meta_run(multi_slot))   # hôte en réseau (E27) ; jamais en solo
	match_ended.emit(outcome, result, reason)


## Groupes figés à la fin de la partie : ennemis vivants, projectiles et zones des ennemis, héros.
const FROZEN_GROUPS := ["enemy", "enemy_projectile", "hazard", "player"]


## Fin de partie : le combat s'arrête net derrière l'écran de fin (retour de Juan David du 2026-12-10 : à la victoire,
## les ennemis restants frappaient encore le héros, on les entendait). Plus aucun coup ne s'applique (`Combat.halt_for`),
## et l'IA, les projectiles, les zones et les héros de cette partie cessent d'être traités (image figée, sons de coup
## coupés). Un boss déjà mort continue sa mort (il n'est plus dans le groupe « enemy »).
func _freeze_combat() -> void:
	Combat.halt_for(self)
	if not is_inside_tree():
		return
	var scope := get_parent() if get_parent() != null else self
	for group: String in FROZEN_GROUPS:
		for n in get_tree().get_nodes_in_group(group):
			if n is Node and scope.is_ancestor_of(n) and not _is_dead(n):
				(n as Node).process_mode = Node.PROCESS_MODE_DISABLED


static func _is_dead(n: Node) -> bool:
	if n.has_method("combat_profile"):
		return bool((n.call("combat_profile") as Dictionary).get("dead", false))
	return false


## Victoire : le boss final est tombé (priorité sur une défaite du même tick).
func win() -> void:
	_final_boss_dead = true
	end_match(MatchMath.resolve_tick(true, false, clock()), "won")


func lose(reason := "") -> void:
	end_match(MatchMath.resolve_tick(false, true, clock()), "lost", reason)


## Fin d'une partie de PvP (Débordement, GDD multijoueur-pvp.md D2 R6) : `winner` = équipe gagnante (« » = nul), gardée
## dans `pvp_winner` et annoncée par `pvp_decided`. Le résultat de CE poste (gagné, perdu ; nul = perdu « draw ») se
## déduit de `local_team`, l'équipe de son joueur. Ne passe pas par `win()` : aucun boss final n'est tombé.
func end_pvp(winner: String, reason: String, local_team: String) -> void:
	if is_over() or not Rng.is_authority():
		return
	pvp_winner = winner
	pvp_reason = reason
	pvp_decided.emit(winner, reason)
	var mine: String = (load("res://src/gameplay/pvp/debordement_rules.gd") as GDScript).call("result_for", winner, local_team)
	if mine == "won":
		end_match(MatchMath.Outcome.VICTORY, "won")
	else:
		end_match(MatchMath.Outcome.DEFEAT, "lost", "draw" if mine == "draw" else reason)


func freeze_for_suspend() -> void:
	suspended = true


## Abandon volontaire. Solo, ou `slot` ≤ 0 (tout le monde) : la partie se termine en défaite (GDD Profil R9).
## Coop / PVP (plan multijoueur E06b ; GDD Gestion de partie R11) : seul le joueur `slot` quitte la partie (`leave`) ;
## elle continue pour les autres, et c'est une défaite s'il était le dernier joueur connecté.
## Réseau (J1) : `slot` devra être déduit de la connexion qui envoie la demande.
func abandon(slot: int = 0) -> void:
	if is_solo() or slot <= 0:
		end_match(MatchMath.Outcome.DEFEAT, "abandoned", "abandoned")
		return
	leave(slot)


## Coop / PVP : le joueur `slot` quitte la partie. Il compte comme déconnecté : sa stèle et ses offres en réserve sont
## retirées, son héros est retiré de la partie (puis libéré) et n'est plus compté dans N à la vague suivante (règle
## commune 3 : départ volontaire, sans délai de grâce). S'il n'y avait plus d'autre joueur connecté : défaite
## (« abandoned »), et son héros reste pour l'écran de fin. Renvoie vrai si le joueur a bien quitté la partie.
func leave(slot: int) -> bool:
	if not Rng.is_authority() or is_over() or is_solo() or _left.has(slot):
		return false
	var hero := hero_in_slot(slot)
	if hero == null:
		return false
	var others := 0
	for h in _heroes:
		if h != hero and is_instance_valid(h) and not _left.has(slot_of_hero(h)):
			others += 1
	if others == 0:
		end_match(MatchMath.Outcome.DEFEAT, "abandoned", "abandoned")
		return true
	_left[slot] = true
	_clear_down(slot)
	_hits_by_slot.erase(slot)
	offers.cancel_slot(slot)
	set_offer_open(slot, false)
	_heroes.erase(hero as Node3D)
	var links: Dictionary = _hero_links.get(hero.get_instance_id(), {})
	_hero_links.erase(hero.get_instance_id())
	if not links.is_empty():
		if hero.is_connected("died", links["died"]):
			hero.disconnect("died", links["died"])
		if hero.has_signal("leveled_up") and hero.is_connected("leveled_up", links["leveled"]):
			hero.disconnect("leveled_up", links["leveled"])
	if hero.is_in_group("player"):
		hero.remove_from_group("player")
	hero.queue_free()
	player_left.emit(slot)
	return true


## Vrai si le joueur `slot` a quitté la partie (abandon en coop / PVP).
func has_left(slot: int) -> bool:
	return _left.has(slot)


# --- Relances -------------------------------------------------------------------------------------

func rerolls_total() -> int:
	return int(GameData.get_domain("progression").get("rerolls_per_game", 3))


## Invité réseau : état du joueur `slot` envoyé par l'hôte (relances, portefeuille, forge). Présentation seulement ;
## chaque demande repart vers l'hôte, qui la valide pour l'emplacement de l'expéditeur.
func apply_remote_state(slot: int, state: Dictionary) -> void:
	if remote == null:
		return
	if state.get("rerolls") is int:
		rerolls.set_remaining(slot, int(state["rerolls"]))
	if state.get("economy") is bool:
		_economy_on = bool(state["economy"])
	if state.get("wallet") is Dictionary:
		wallet(slot).restore(state["wallet"])
		wallet_changed.emit(slot)
	if state.get("forge") is Dictionary:
		remote_state["forge"] = state["forge"]
		forge_changed.emit()
	if state.get("run") is Dictionary:
		remote_state["run"] = state["run"]


## Invité réseau : héros à terre de l'équipe (forme de `downed`), envoyés par l'hôte ; le délai est décompté ici.
func apply_remote_downs(list: Array) -> void:
	_remote_downs = list
	_remote_downs_ms = Time.get_ticks_msec()


## Niveau et offres en attente de chaque héros de l'équipe, par emplacement (portraits des alliés, GDD HUD de combat
## R1 « haut droite », GDD Multijoueur PVE offres 14 ; plan multijoueur E22) : {slot: {"level": int, "offers": int}}.
## Chez l'invité réseau : la dernière liste de l'hôte (`apply_remote_team`). Lecture seule.
func team_info() -> Dictionary:
	if remote != null:
		return _remote_team
	var out := {}
	for h in _heroes:
		if is_instance_valid(h):
			var slot := int(h.get("slot"))
			out[slot] = {"level": int(h.get("level")), "offers": pending_offers(slot)}
	return out


## Invité réseau : [[emplacement, niveau, offres]…] envoyés par l'hôte (EventBatch.E_TEAM, déjà vérifiés).
func apply_remote_team(list: Array) -> void:
	var out := {}
	for e: Variant in list:
		if e is Array and (e as Array).size() == 3:
			out[int(e[0])] = {"level": int(e[1]), "offers": int(e[2])}
	_remote_team = out


func _remote_downed_now() -> Array:
	var gone := float(Time.get_ticks_msec() - _remote_downs_ms) / 1000.0
	var out: Array = []
	for d: Variant in _remote_downs:
		if d is Dictionary:
			var e: Dictionary = (d as Dictionary).duplicate()
			if float(e.get("seconds_left", -1.0)) >= 0.0:
				e["seconds_left"] = maxf(float(e["seconds_left"]) - gone, 0.0)
			out.append(e)
	return out


func _remote_forge() -> Dictionary:
	return remote_state.get("forge", {})


## Relances restantes du joueur `slot` (une réserve par emplacement, plan multijoueur E05a ; solo : 1).
func rerolls_left(slot: int = 1) -> int:
	return rerolls.remaining(slot)


## Consomme une relance du joueur `slot`. Refusée hors serveur ou à 0 restante.
func try_reroll(slot: int = 1) -> bool:
	if not Rng.is_authority():
		return false
	return rerolls.consume(slot)


# --- Offres d'objets (GDD Écran d'amélioration R1, R10 ; ADR-0006, ADR-0011) ------------------------

## Solo = mode d'équipe « solo » décidé au démarrage (la pause n'existe qu'en solo ; plan multijoueur E02b).
func is_solo() -> bool:
	return team_mode == "solo"


## Emplacement stable d'un héros (1 à MAX_SLOTS) : on garde celui qu'il porte déjà s'il est libre (reconnexion, héros
## placé par le salon), sinon on prend le plus petit libre. Un emplacement ne change jamais quand un autre héros part.
func _assign_slot(hero: Node) -> void:
	var taken: Array[int] = []
	for h in _heroes:
		if h != hero and is_instance_valid(h):
			taken.append(slot_of_hero(h))
	var own: Variant = hero.get("slot")
	var wanted := int(own) if own != null else 0
	if wanted < 1 or wanted > MAX_SLOTS or taken.has(wanted):
		wanted = 0
		for s in range(1, MAX_SLOTS + 1):
			if not taken.has(s):
				wanted = s
				break
	hero.set("slot", wanted)


## Emplacement d'un héros inscrit : sa propriété `slot`, ou sa place dans l'ordre d'inscription pour un nœud qui n'a
## pas cette propriété (doublures de test) ; 0 s'il n'est pas inscrit.
func slot_of_hero(hero: Node) -> int:
	var own: Variant = hero.get("slot") if is_instance_valid(hero) else null
	if own != null and int(own) >= 1:
		return int(own)
	return _heroes.find(hero) + 1


## Héros inscrit qui occupe l'emplacement `slot`, ou null (lecture stricte, sans repli).
func hero_in_slot(slot: int) -> Node:
	for h in _heroes:
		if is_instance_valid(h) and slot_of_hero(h) == slot:
			return h
	return null


## Pause de la simulation (ADR-0011) : seulement en solo ; en multijoueur la demande est ignorée.
func set_paused(on: bool) -> void:
	if on and not is_solo():
		return
	get_tree().paused = on


## Point d'entrée UNIQUE des commandes d'un joueur (ADR-0006, ADR-0015 ; plan multijoueur E02a).
## Le serveur ne fait jamais confiance à la trame reçue : il la recopie en la bornant (direction ≤ 1, boutons connus,
## lacet fini) et la numérote au tick serveur. En solo et pour le héros de l'hôte, la trame est appliquée au tick même
## (aucun tampon de gigue) ; le tampon des invités viendra avec le réseau (J1).
## Renvoie false si aucun héros n'occupe `slot` ou si la trame est invalide.
## Exemple : `server.submit_input(1, InputFrame.make(0, Vector2(0, -1), yaw, InputFrame.DASH))`
func submit_input(slot: int, frame: RefCounted) -> bool:
	# Emplacement strict : seulement un héros inscrit (pas le repli « premier héros de la scène » de _hero_for)
	var hero := hero_in_slot(slot)
	if hero == null or frame == null or not hero.has_method("submit_frame"):
		return false
	hero.call("submit_frame", sanitize_frame(frame, tick + 1))
	return true


## Copie bornée d'une trame reçue, numérotée `at_tick` (le tick où le héros l'appliquera). Fonction pure, testable.
static func sanitize_frame(frame: RefCounted, at_tick: int) -> RefCounted:
	var mask := InputFrame.JUMP | InputFrame.DASH | InputFrame.ATTACK | InputFrame.SKILL | InputFrame.ULTIMATE \
		| InputFrame.INTERACT
	var mv: Vector2 = frame.get("move")
	if not (is_finite(mv.x) and is_finite(mv.y)):
		mv = Vector2.ZERO
	var yaw := float(frame.get("yaw"))
	# Lacet fini et ramené dans [−π, π] (un lacet énorme d'un client garderait une direction imprécise)
	yaw = wrapf(yaw, -PI, PI) if is_finite(yaw) else 0.0
	var out := InputFrame.make(at_tick, mv, yaw, int(frame.get("buttons")) & mask, int(frame.get("held")) & mask)
	# Visée (viseur fixe) : lacet ramené dans [−π, π], tangage borné à ±85° (un tangage absurde ne vise rien)
	var aim_yaw := float(frame.get("aim_yaw"))
	var aim_pitch := float(frame.get("aim_pitch"))
	out.call("with_aim", wrapf(aim_yaw, -PI, PI) if is_finite(aim_yaw) else yaw,
		clampf(aim_pitch, -deg_to_rad(85.0), deg_to_rad(85.0)) if is_finite(aim_pitch) else 0.0)
	out.set("origin", int(frame.get("tick")))   # tick de l'invité, renvoyé dans l'accusé de prédiction (E19)
	return out


func _hero_for(slot: int) -> Node:
	var inscrit := hero_in_slot(slot)
	if inscrit != null:
		return inscrit
	for h in get_tree().get_nodes_in_group("player"):
		if get_parent() != null and get_parent().is_ancestor_of(h):
			return h
	return null


## Tire une offre pour le joueur `slot` (flux loot:<slot>, ou loot_reroll:<slot> pour une relance). `count` : nombre de
## cartes (0 = `choices_per_level`).
func _roll_offer(slot: int, boss: bool, stream: String, count: int = 0) -> Array:
	var hero := _hero_for(slot)
	if hero == null:
		return []
	var hero_id := str(hero.get("hero_id"))
	# Un augment de kit dont la stat est déjà à sa borne ne ferait plus rien : il n'est pas proposé
	var excluded: Array = ItemDB.capped_kit_stats(ItemDB.data(), hero_id, hero.get("stat_block"))
	var full_offer := count <= 0
	if full_offer:
		count = int(GameData.get_domain("progression").get("choices_per_level", 3))
	if team_mode == "pvp" and not boss:
		return _roll_pvp_offer(slot, hero, stream, count, full_offer, excluded)
	var items := ItemDB.roll_choices(count, hero.get("inventory"), stream, "epique" if boss else "",
		float(hero.call("stat", "luck")), hero_id, excluded, int(_pity_misses.get(slot, 0)))
	if full_offer and not boss:
		_note_offer_for_pity(slot, items)
	return items


## Offres de suite sans carte spéciale disponible, par joueur (PvP, `pvp_items.json > offer.special_fallback_after`).
var _pvp_special_misses := {}


## PvP (Débordement, GDD multijoueur-pvp D4 ; audit objets PvP 2026-12-13 §2.3) : offre de niveau structurée, attaque +
## défense (cartes de base `_pvp`) + spéciale, tirée dans le flux `stream`, sans Chance. Récompenses de boss : chemin
## PvE (inchangé). `count` < offre complète (carte de remplacement) : les dernières cartes d'une offre tirée, sans
## toucher aux compteurs de protection.
func _roll_pvp_offer(slot: int, hero: Node, stream: String, count: int, full_offer: bool, excluded: Array) -> Array:
	var owned: Dictionary = hero.get("inventory")
	var progression := GameData.get_domain("progression")
	var kit: Array = ItemDB.items_for_hero(ItemDB.data(), str(hero.get("hero_id"))).filter(func(it: Dictionary) -> bool:
		return LootOffer.is_kit_item(it) and not LootOffer.is_maxed(it, owned) \
			and not excluded.any(func(key): return (it.get("stats", {}) as Dictionary).has(key)))
	var picked: Variant = hero.get("picked_items")
	var drawn := PvpItems.roll_level_offer(Rng.stream(stream), owned, picked if picked is Array else [], {
		"team_size": _pvp_team_size(hero), "pity_misses": int(_pity_misses.get(slot, 0)),
		"pity_after": int(progression.get("pity_after_offers", 0)),
		"special_misses": int(_pvp_special_misses.get(slot, 0)), "kit_items": kit,
		"kit_chance": float(progression.get("kit_offer_chance", 0.0)), "rank": pvp_offer_rank})
	var items: Array = drawn["items"]
	if not full_offer:
		return items.slice(maxi(items.size() - count, 0))
	_note_offer_for_pity(slot, items)
	_pvp_special_misses[slot] = 0 if bool(drawn["special"]) else int(_pvp_special_misses.get(slot, 0)) + 1
	return items


## Série d'offres complètes sans carte rare ou mieux, par joueur (protection contre la malchance, progression.json >
## pity_after_offers). Remise à zéro dès qu'une offre en contient une.
var _pity_misses := {}


func _note_offer_for_pity(slot: int, offer: Array) -> void:
	var by_id := {}
	for item: Dictionary in offer:
		by_id[str(item.get("id", ""))] = item
	var ids: Array = by_id.keys()
	_pity_misses[slot] = 0 if LootOffer.has_good_card(ids, by_id) else int(_pity_misses.get(slot, 0)) + 1


## Héros inscrits de la même équipe de PvP que `hero` (lui compris) ; 1 hors PvP.
func _pvp_team_size(hero: Node) -> int:
	var team := str(hero.get("pvp_team")) if hero.get("pvp_team") != null else ""
	if team == "":
		return 1
	var n := 0
	for slot: int in range(1, MAX_SLOTS + 1):
		var h := hero_in_slot(slot)
		if h != null and str(h.get("pvp_team")) == team:
			n += 1
	return maxi(n, 1)


## Ouvre une offre : le serveur tire les objets et les enregistre. Renvoie {"id": int, "items": Array} (id −1 si refus).
## Solo seulement : l'écran tire à l'ouverture (inchangé, test d'or). En coop, l'offre est déjà tirée : `reserve_offer`.
func open_offer(slot: int = 1, boss: bool = false) -> Dictionary:
	if not Rng.is_authority() or outcome != MatchMath.Outcome.NONE:
		return {"id": -1, "items": []}
	var items := _roll_offer(slot, boss, "loot:%d" % slot)
	return {"id": offers.register(slot, items, boss), "items": items}


## Coop / PVP (plan multijoueur E05a ; GDD Objets R6, GDD Multijoueur PVE, Améliorations, règles 1 à 3) : tire l'offre
## du joueur `slot` TOUT DE SUITE (flux `loot:<slot>`, Uniques dans `uniques:<slot>`) et la range dans sa réserve.
## Les cartes ne dépendent donc pas du moment où il l'ouvre (AM-02). `boss` : récompense (boss, Faille, Autel), au
## moins épique, servie avant les montées de niveau ; `level` : niveau atteint (titre). Renvoie l'id, ou −1 si refus
## (client, partie finie, emplacement vide). Exemple : `server.reserve_offer(2, true)` à la mort d'un boss.
func reserve_offer(slot: int, boss: bool = false, level: int = 0) -> int:
	if not Rng.is_authority() or is_over() or hero_in_slot(slot) == null:
		return -1
	var id := offers.register(slot, _roll_offer(slot, boss, "loot:%d" % slot), boss, level)
	offer_reserved.emit(slot, id)
	return id


## Montée de niveau d'un héros inscrit : en coop / PVP, une offre de plus dans sa réserve (AM-01). Rien en solo (l'écran
## d'amélioration ouvre et tire tout de suite, comme avant).
func _on_hero_leveled_up(level: int, hero: Node3D) -> void:
	if is_solo() or not level_offers:
		return
	reserve_offer(slot_of_hero(hero), false, level)


## Réserve du joueur `slot` dans l'ordre d'affichage (récompenses d'abord, puis niveaux), en lecture.
func offer_queue(slot: int) -> Array[int]:
	return offers.queue(slot)


## Nombre d'offres en réserve du joueur `slot` (`boss_only` : récompenses seulement), en lecture, sans copie.
func pending_offers(slot: int, boss_only: bool = false) -> int:
	return offers.open_count(slot, boss_only)


## Description d'une offre pour l'affichage : {"id", "kind": "boss"|"level", "level", "items"} ; {} si inconnue.
func offer_info(offer_id: int) -> Dictionary:
	if not offers.has_offer(offer_id):
		return {}
	return {"id": offer_id, "kind": "boss" if offers.is_boss(offer_id) else "level", "level": offers.level_of(offer_id),
		"items": offers.items(offer_id)}


## Demande de l'interface : l'offre du joueur `slot` est affichée (`on`) ou fermée (ADR-0006 : l'écran ne modifie pas
## l'état lui-même). Solo : gèle le délai de réapparition (Gestion F2). Coop : rien n'est gelé (règle 9).
## Invité en réseau : l'état est aussi envoyé à l'hôte (la pause à plusieurs attend ce joueur, `break_busy_slots`).
func set_offer_open(slot: int, on: bool) -> void:
	var was := _offer_shown.has(slot)
	if on:
		_offer_shown[slot] = true
	else:
		_offer_shown.erase(slot)
	offer_open = not _offer_shown.is_empty()
	if remote != null and was != on:
		remote.call("send_request", "offer_shown", {"on": on})   # au changement seulement (débit fiable borné)


## Demande de l'interface : la forge (ou l'étal du Marchand) du joueur `slot` est ouverte (`on`) ou fermée. Ne change
## rien au jeu lui-même ; à plusieurs, la pause entre les vagues attend ce joueur (`break_busy_slots`). Invité : envoyé
## à l'hôte.
func set_forge_open(slot: int, on: bool) -> void:
	var was := _forge_shown.has(slot)
	if on:
		_forge_shown[slot] = true
	else:
		_forge_shown.erase(slot)
	if remote != null and was != on:
		remote.call("send_request", "forge_shown", {"on": on})


## Emplacements des joueurs vivants et présents dont la forge, l'étal ou l'offre est ouvert, triés : à plusieurs, la pause entre
## les vagues les attend (`WaveManager.break_held`, arena_waves.json > coop_break ; retour du test du 2026-11-22). Un
## héros à terre, parti ou coupé ne retient personne. Une offre ne compte que si ce joueur en a vraiment en réserve
## (état du serveur) : un « fermée » perdu ou un invité qui ment ne retient pas l'équipe au-delà de ses offres.
func break_busy_slots() -> Array[int]:
	var out: Array[int] = []
	for slot: int in range(1, MAX_SLOTS + 1):
		var offer := _offer_shown.has(slot) and pending_offers(slot) > 0
		if not (offer or _forge_shown.has(slot)) or has_left(slot):
			continue
		var hero := hero_in_slot(slot)
		if hero == null or hero.get("_dead") == true or hero.get("net_absent") == true:
			continue
		out.append(slot)
	return out


## Vrai si l'offre du joueur `slot` est affichée sur son écran.
func is_offer_shown(slot: int) -> bool:
	return _offer_shown.has(slot)


## Demande de choix (ADR-0006) : validée puis appliquée au héros. Renvoie {"ok", "reason", "item"} et émet la réponse.
## Refus (l'offre reste ouverte) : "not_authority", "match_over", "unknown_offer", "wrong_slot", "already_resolved",
## "no_hero" (aucun héros dans l'emplacement), "bad_index", "maxed" (objet déjà au maximum d'exemplaires : possible
## quand deux offres en réserve proposent le même objet borné, GDD Objets, cas limites ; voir `refresh_offer`).
## Réseau (J1) : `slot` devra être déduit de la connexion qui envoie la demande, jamais lu dans la demande elle-même.
func request_offer_choice(slot: int, offer_id: int, index: int) -> Dictionary:
	if remote != null:
		return _remote_offer_choice(slot, offer_id, index)
	var reason := _offer_refusal(slot, offer_id)
	# Coop / PVP : emplacement strict (jamais le repli « premier héros de la scène », qui donnerait l'objet à un autre)
	var hero: Node = null
	if reason == "":
		hero = _hero_for(slot) if is_solo() else hero_in_slot(slot)
	if reason == "" and hero == null:
		reason = "no_hero"
	if reason == "":
		var list := offers.items(offer_id)
		var owned: Variant = hero.get("inventory")
		if index >= 0 and index < list.size() and owned is Dictionary and LootOffer.is_maxed(list[index], owned):
			reason = "maxed"
	var answer := {"ok": false, "reason": reason, "item": {}}
	if reason == "":
		answer = offers.choose(slot, offer_id, index)
	if answer["ok"]:
		hero.call("add_item", _capped_item(hero, answer["item"]))
	offer_request_resolved.emit(slot, offer_id, "choice", bool(answer["ok"]), str(answer["reason"]))
	return answer


## Carte de base PvP rognée au plafond cumulé de sa stat (`pvp_items.json > base_caps`) ; tout autre objet : inchangé.
func _capped_item(hero: Node, item: Dictionary) -> Dictionary:
	var picked: Variant = hero.get("picked_items")
	return PvpItems.clamp_to_caps(item, picked if picked is Array else [])


## Invité réseau : le choix est vérifié sur le miroir local (offre de ce joueur, encore ouverte, carte existante, objet
## pas au maximum) puis DEMANDÉ à l'hôte avec l'identifiant de l'objet (l'hôte refuse si sa carte a changé). Rien n'est
## résolu ni ajouté ici avant sa réponse (`apply_remote_answer`) : l'offre reste « en attente », cartes verrouillées.
## Renvoie {"ok": false, "reason": "sent"} quand la demande part, ou le motif du refus local.
func _remote_offer_choice(slot: int, offer_id: int, index: int) -> Dictionary:
	var reason := _remote_refusal(slot, offer_id)
	var items := offers.items(offer_id)
	if reason == "" and (index < 0 or index >= items.size()):
		reason = "bad_index"
	if reason == "":
		var hero := hero_in_slot(slot)
		var owned: Variant = hero.get("inventory") if hero != null else null
		if owned is Dictionary and LootOffer.is_maxed(items[index], owned):
			reason = "maxed"
	if reason == "":
		_remote_pending[offer_id] = {"kind": "choice", "ms": Time.get_ticks_msec()}
		remote.call("send_request", "offer_choice", {"id": offer_id, "index": index,
			"item": str((items[index] as Dictionary).get("id", ""))})
		reason = "sent"
	return {"ok": false, "reason": reason, "item": {}}


## Invité réseau : motif de refus local d'une demande sur l'offre `offer_id` ("" : la demande peut partir).
func _remote_refusal(slot: int, offer_id: int) -> String:
	var reason := offers.refusal(slot, offer_id)
	if reason == "" and outcome != MatchMath.Outcome.NONE:
		reason = "match_over"
	if reason == "" and _remote_busy(offer_id):
		reason = "pending"
	return reason


## Invité réseau : vrai si une demande sur l'offre `offer_id` attend encore la réponse de l'hôte.
func _remote_busy(offer_id: int) -> bool:
	var p: Dictionary = _remote_pending.get(offer_id, {})
	return not p.is_empty() and Time.get_ticks_msec() - int(p["ms"]) < remote_pending_ms


## Invité réseau : réponse de l'hôte à une demande de ce joueur (choix ou relance de l'offre `offer_id`). Un choix
## accepté résout l'offre ici et montre l'objet sur le héros (carte `index` de l'hôte) ; un refus la rouvre (cartes
## renvoyées par l'hôte si elles ont changé). Émet `offer_request_resolved` (l'écran d'offre termine le choix).
func apply_remote_answer(slot: int, offer_id: int, kind: String, ok: bool, reason: String, index: int) -> void:
	if remote == null:
		return
	_remote_pending.erase(offer_id)
	if kind == "choice" and ok:
		var answer := offers.choose(slot, offer_id, index)
		var hero := hero_in_slot(slot)
		if bool(answer["ok"]) and hero != null and hero.has_method("add_item"):
			hero.call("add_item", _capped_item(hero, answer["item"]))
	offer_request_resolved.emit(slot, offer_id, kind, ok, reason)


## Hôte réseau : état du joueur `slot` à montrer chez lui (relances, portefeuille, forge et motif de refus de chaque
## achat). Comparé d'un envoi à l'autre par NetSession (seuls les changements partent).
func remote_slot_state(slot: int) -> Dictionary:
	var forge := {"ok": can_use_forge(slot), "state": forge_state(slot), "offer": forge_offer(slot), "cost": forge_cost(slot)}
	var refusals := {}
	if bool(forge["ok"]):
		var actions: Array = []
		for track: Dictionary in (forge["offer"] as Dictionary).get("tracks", []):
			actions.append(RunForge.TRACK_PREFIX + str(track["id"]))
		actions.append_array(((RunForge.config().get("mutations", {}) as Dictionary).get("list", {}) as Dictionary).keys())
		for action: String in actions:
			refusals[action] = forge_refusal(action, slot)
	forge["refusals"] = refusals
	var out := {"rerolls": rerolls_left(slot), "economy": _economy_on, "wallet": wallet(slot).snapshot(), "forge": forge}
	var hero := hero_in_slot(slot)
	if hero != null and hero.has_method("xp_needed"):   # barre d'XP : dans l'état, pas un message par gemme
		out["xp"] = int(hero.get("xp"))
		out["needed"] = int(hero.call("xp_needed"))
		out["level"] = int(hero.get("level"))
	if run_stats.wave > 1:
		out["run"] = wave_run(slot)   # gains de méta de l'invité, notés chez lui à chaque fin de vague (E27)
	return out


## Premier motif de refus commun aux demandes d'offre ("" = recevable) : client, partie finie, puis registre.
func _offer_refusal(slot: int, offer_id: int) -> String:
	if not Rng.is_authority():
		return "not_authority"
	if outcome != MatchMath.Outcome.NONE:
		return "match_over"
	return offers.refusal(slot, offer_id)


## Nombre maximal de tirages pour remplacer une carte devenue invalide (technique : évite une boucle sans fin si le
## catalogue n'a plus rien à proposer ; la carte est alors retirée).
const REPLACE_TRIES := 8


## Coop (GDD Objets & raretés, cas limite « max_stacks atteint entre le tirage et l'ouverture ») : avant d'afficher une
## offre de la réserve, chaque carte dont l'objet est déjà au maximum d'exemplaires du héros est remplacée par un tirage
## dans `loot_reroll:<slot>` (déterministe, AUCUNE relance consommée) qui n'est ni invalide ni déjà dans l'offre.
## Renvoie les objets de l'offre, à jour. Sans effet sur une offre valide (le flux n'est pas touché).
func refresh_offer(slot: int, offer_id: int) -> Array:
	var items := offers.items(offer_id)
	var hero := hero_in_slot(slot)
	if _offer_refusal(slot, offer_id) != "" or hero == null:
		return items
	var owned: Dictionary = hero.get("inventory")
	var fresh: Array = []
	var changed := false
	for item: Dictionary in items:
		if not LootOffer.is_maxed(item, owned):
			fresh.append(item)
			continue
		changed = true
		var replacement := _replacement_card(slot, offers.is_boss(offer_id), items + fresh, owned)
		if not replacement.is_empty():
			fresh.append(replacement)
	if changed:
		offers.replace(slot, offer_id, fresh)
	return fresh


## Une carte de remplacement pour l'emplacement `slot` (flux loot_reroll:<slot>) : ni au maximum, ni déjà dans `taken`.
func _replacement_card(slot: int, boss: bool, taken: Array, owned: Dictionary) -> Dictionary:
	var ids: Array = []
	for item: Dictionary in taken:
		ids.append(str(item.get("id", "")))
	for i in REPLACE_TRIES:
		var drawn := _roll_offer(slot, boss, RerollState.stream_key(slot), 1)
		if drawn.is_empty():
			return {}
		var card: Dictionary = drawn[0]
		if not ids.has(str(card.get("id", ""))) and not LootOffer.is_maxed(card, owned):
			return card
	return {}


## Demande de relance : consomme une relance et remplace les objets de l'offre. Renvoie {"ok", "reason", "items"}.
func request_reroll(slot: int, offer_id: int) -> Dictionary:
	if remote != null:
		# Invité réseau : l'hôte relance et renvoie l'offre ; les cartes restent verrouillées jusqu'à sa réponse
		var refusal := _remote_refusal(slot, offer_id)
		if refusal == "" and not rerolls.can_reroll(slot):
			refusal = "no_rerolls"
		if refusal == "":
			_remote_pending[offer_id] = {"kind": "reroll", "ms": Time.get_ticks_msec()}
			remote.call("send_request", "reroll", {"id": offer_id})
			refusal = "sent"
		return {"ok": false, "reason": refusal, "items": []}
	var reason := _offer_refusal(slot, offer_id)
	var level_offer := reason != "" or not offers.is_boss(offer_id)   # relances gratuites (objet PvP) : offres de niveau
	if reason == "" and not rerolls.can_reroll(slot, level_offer):
		reason = "no_rerolls"
	var items: Array = []
	if reason == "":
		rerolls.consume(slot, level_offer)
		items = _roll_offer(slot, offers.is_boss(offer_id), RerollState.stream_key(slot))
		offers.replace(slot, offer_id, items)
	offer_request_resolved.emit(slot, offer_id, "reroll", reason == "", reason)
	return {"ok": reason == "", "reason": reason, "items": items}


static func reroll_stream(slot: int = 1) -> String:
	return "loot_reroll:%d" % slot


# --- Boutique de Vulcain ---------------------------------------------------------------------------
# Une forge par emplacement (plan multijoueur E06b ; GDD Multijoueur PVE, règle commune 6) : chaque joueur vivant
# forge l'arme de SON héros avec SON portefeuille, entre les vagues. `slot` = 1 par défaut (solo, inchangé).
# Réseau (J1) : `slot` devra être déduit de la connexion qui envoie la demande.

## Forge du joueur `slot` (créée à la demande sur son portefeuille, seulement pour un emplacement occupé), ou null si
## la partie n'a pas de Forgeron.
func _forge_for(slot: int) -> RunForge:
	if not _economy_on or slot < 1:
		return null
	if not _forges.has(slot):
		if hero_in_slot(slot) == null:
			return null
		_forges[slot] = RunForge.new(wallet(slot))
	return _forges[slot]


func forge_state(slot: int = 1) -> Dictionary:
	if remote != null:
		return _remote_forge().get("state", {})
	var forge := _forge_for(slot)
	return forge.snapshot() if forge != null else {}


## Le joueur `slot` peut utiliser sa forge : partie avec Forgeron, en préparation ou entre les vagues, son héros vivant
## et toujours dans la partie. Une offre affichée ne l'interdit qu'en solo (pause de l'écran) ; en coop rien ne
## s'arrête (GDD Multijoueur PVE, Améliorations, règle 13). Solo : un seul héros, comme avant.
func can_use_forge(slot: int = 1) -> bool:
	if remote != null:
		return bool(_remote_forge().get("ok", false))
	if not _economy_on or not Rng.is_authority() or is_over() or (offer_open and is_solo()):
		return false
	if phase != Phase.PREP and phase != Phase.BREAK:
		return false
	var hero := forge_hero(slot)
	return hero != null and not bool(hero.get("_dead"))


func forge_refusal(action: String, slot: int = 1) -> String:
	if remote != null:
		var refusals: Dictionary = _remote_forge().get("refusals", {})
		return str(refusals.get(action, "forge.unavailable")) if can_use_forge(slot) else "forge.unavailable"
	if not can_use_forge(slot):
		return "forge.unavailable"
	var reason: String = _forge_for(slot).refusal(action, forge_hero_id(slot))
	if reason == "" and not forge_changes_something(action, slot):
		return "forge.no_effect"
	return reason


## Texte du refus `code` (clé de `forge_refusal` / `buy_at_forge`) pour l'action `action` du joueur `slot`, dans la
## langue de ce poste (le manque de ressources est calculé avec SON portefeuille, miroir de l'hôte chez un invité).
func forge_text(code: String, action: String, slot: int = 1) -> String:
	var forge := _forge_for(slot) if remote == null else null
	var cost: Dictionary = forge.cost_of(action) if forge != null else _remote_cost(action, slot)
	return RunForge.refusal_text(code, wallet(slot), cost)


func _remote_cost(action: String, slot: int) -> Dictionary:
	if action.begins_with(RunForge.TRACK_PREFIX):
		var c: Dictionary = forge_cost(slot)
		return {"gold": int(c.get("gold", 0)), "ferrite": int(c.get("ferrite", 0))}
	var mutation_cfg: Dictionary = RunForge.config().get("mutations", {})
	return {"gold": int(mutation_cfg.get("gold", 75)), "bones": int(mutation_cfg.get("bones", 1))}


## Vrai si l'achat `action` change au moins une stat du héros servi. Faux quand toutes ses stats sont déjà à leur
## plafond ou à leur plancher (ex. vitesse d'attaque ×3, recharge au plancher) : la forge ne vend rien d'inutile.
func forge_changes_something(action: String, slot: int = 1) -> bool:
	var hero := forge_hero(slot)
	if hero == null or hero.get("stat_block") == null:
		return true
	var item_stats: Dictionary = {}
	if action.begins_with(RunForge.TRACK_PREFIX):
		item_stats = RunForge.track_def(forge_hero_id(slot), action.trim_prefix(RunForge.TRACK_PREFIX)).get("stats", {})
	else:
		item_stats = ((RunForge.config().get("mutations", {}) as Dictionary).get("list", {}) as Dictionary) \
			.get(action, {}).get("stats", {})
	if item_stats.is_empty():
		return true
	var block: RefCounted = hero.get("stat_block")
	var copy: RefCounted = block.duplicate_block()
	StatCatalog.apply_item(copy, {"id": "forge_preview", "stats": item_stats})
	for key: String in item_stats:
		var target := StatCatalog.item_target(key)
		if target.is_empty():
			return true
		var stat := StringName(str(target["stat"]))
		if not is_equal_approx(float(block.get_stat(stat)), float(copy.get_stat(stat))):
			return true
	return false


## Héros servi par la forge du joueur `slot`, ou null. Solo : le seul héros (aucun si la scène en a plusieurs, comme
## avant). Coop / PVP : le héros inscrit dans cet emplacement (lecture stricte, jamais un autre).
func forge_hero(slot: int = 1) -> Node:
	if is_solo():
		if slot != 1 or _heroes.size() != 1 or not is_instance_valid(_heroes[0]):
			return null
		return _heroes[0]
	return hero_in_slot(slot)


func forge_hero_id(slot: int = 1) -> String:
	var hero := forge_hero(slot)
	return str(hero.get("hero_id")) if hero != null else ""


## Arme et voies du héros servi, avec le rang acheté de chaque voie :
## {"weapon": nom, "tracks": [{id, label, desc, stats, max, rank}]}. Lecture seule pour l'interface.
func forge_offer(slot: int = 1) -> Dictionary:
	if remote != null:
		return _remote_forge().get("offer", {})
	var hero_id := forge_hero_id(slot)
	var data: Dictionary = RunForge.hero_forge(hero_id).duplicate(true)
	var forge := _forge_for(slot)
	if data.is_empty() or forge == null:
		return {}
	for track: Dictionary in data.get("tracks", []):
		track["rank"] = forge.track_rank(str(track["id"]))
	return data


## Coût du prochain rang de l'arme du joueur `slot` : {"gold", "ferrite"}.
func forge_cost(slot: int = 1) -> Dictionary:
	if remote != null:
		return _remote_forge().get("cost", {})
	var forge := _forge_for(slot)
	return forge.next_cost() if forge != null else {}


## Achat à la forge du joueur `slot` (validé ici, payé avec SON portefeuille). Renvoie "" ou le motif du refus.
func buy_at_forge(action: String, slot: int = 1) -> String:
	var reason := forge_refusal(action, slot)
	if reason != "":
		return reason
	if remote != null:
		remote.call("send_request", "forge_buy", {"action": action})   # l'hôte achète pour cet emplacement
		return ""
	_forge_for(slot).purchase(action, forge_hero_id(slot))
	_apply_forge(slot)
	forge_changed.emit()
	return ""


# --- Enchantement d'objets (GDD Artisanat d'objets n° 19, R3 et F3) ---------------------------------------------
# Même fenêtre que la forge de l'arme (préparation et pauses, héros vivant), même portefeuille. Invité réseau : pas
# encore répliqué (refus `forge.refusal.enchant_host_only`, section cachée chez lui) — étape suivante.

## Clé de refus quand l'enchantement n'est pas disponible sur ce poste (invité réseau).
const ENCHANT_HOST_ONLY := "forge.refusal.enchant_host_only"


## Objets détenus par le héros du joueur `slot`, dans l'ordre de prise, un par identifiant :
## [{"id", "name", "rarity", "count", "enchant": id ou "", "enchant_label"}]. Vide pour un invité réseau.
func enchant_items(slot: int = 1) -> Array:
	var hero := forge_hero(slot)
	var forge := _forge_for(slot) if remote == null else null
	if hero == null or forge == null:
		return []
	var owned: Dictionary = hero.get("inventory") if hero.get("inventory") is Dictionary else {}
	var listed := Enchantments.catalog()
	var seen := {}
	var out: Array = []
	for item: Dictionary in hero.get("picked_items"):
		var id := str(item.get("id", ""))
		if id == "" or seen.has(id) or int(owned.get(id, 0)) <= 0:
			continue
		seen[id] = true
		var e: Dictionary = forge.enchants.get(id, {})
		out.append({"id": id, "name": str(item.get("name", id)), "rarity": str(item.get("rarity", "commun")),
			"count": int(owned[id]), "enchant": str(e.get("id", "")),
			"enchant_label": str((listed.get(str(e.get("id", "")), {}) as Dictionary).get("label", ""))})
	return out


## Propositions d'enchantement pour l'objet `item_id` du joueur `slot` (tirées au premier appel dans `craft:<slot>`,
## puis gardées) : [{"id", "label", "desc", "stats"}]. Les bonus suivent la famille du pouvoir, même force à toute rareté.
func enchant_choices(slot: int, item_id: String) -> Array:
	var forge := _forge_for(slot) if remote == null else null
	var item := _owned_item(slot, item_id)
	if forge == null or item.is_empty() or not Rng.is_authority():
		return []
	var listed := Enchantments.catalog()
	var out: Array = []
	for id: String in forge.enchant_choices(item_id, Rng.stream("craft:%d" % slot), str(item.get("family", ""))):
		var entry: Dictionary = listed.get(id, {})
		out.append({"id": id, "label": str(entry.get("label", id)), "desc": str(entry.get("desc", "")),
			"stats": Enchantments.scaled_stats(id, str(item.get("rarity", "commun")))})
	return out


## Prix d'un enchantement ({"sap": n} avec les données livrées).
func enchant_cost() -> Dictionary:
	return Enchantments.cost()


## Motif de refus de l'enchantement `enchant_id` sur `item_id` pour le joueur `slot` ("" = possible).
func enchant_refusal(slot: int, item_id: String, enchant_id: String) -> String:
	if remote != null:
		return ENCHANT_HOST_ONLY
	if not can_use_forge(slot):
		return "forge.unavailable"
	var hero := forge_hero(slot)
	var owned: Dictionary = hero.get("inventory") if hero.get("inventory") is Dictionary else {}
	return _forge_for(slot).enchant_refusal(item_id, enchant_id, owned)


## Texte du refus `code` d'un enchantement, dans la langue de ce poste (manque calculé sur SON portefeuille).
func enchant_text(code: String, slot: int = 1) -> String:
	return RunForge.refusal_text(code, wallet(slot), Enchantments.cost())


## Enchante l'objet `item_id` du joueur `slot` (validé ici, payé avec SON portefeuille, stats posées sous
## `enchant:<objet>`). Renvoie "" ou le motif du refus.
func buy_enchant(slot: int, item_id: String, enchant_id: String) -> String:
	var reason := enchant_refusal(slot, item_id, enchant_id)
	if reason != "":
		return reason
	var hero := forge_hero(slot)
	reason = _forge_for(slot).enchant(item_id, enchant_id, str(_owned_item(slot, item_id).get("rarity", "commun")),
		hero.get("inventory"))
	if reason == "":
		_apply_forge(slot)
		forge_changed.emit()
	return reason


## Dernier exemplaire pris de l'objet `item_id` par le héros du joueur `slot` ({} s'il ne le détient pas).
func _owned_item(slot: int, item_id: String) -> Dictionary:
	var hero := forge_hero(slot)
	if hero == null or not (hero.get("inventory") is Dictionary) or int(hero.get("inventory").get(item_id, 0)) <= 0:
		return {}
	var items: Array = hero.get("picked_items")
	for i in range(items.size() - 1, -1, -1):
		if str((items[i] as Dictionary).get("id", "")) == item_id:
			return items[i]
	return {}


## Pose les rangs de la forge `slot` sur le héros servi (solo : le premier héros inscrit, comme avant).
func _apply_forge(slot: int = 1) -> void:
	var hero: Node = forge_hero(slot) if not is_solo() else (_heroes[0] if not _heroes.is_empty() else null)
	var forge := _forge_for(slot)
	if hero == null or forge == null:
		return
	var hero_id := str(hero.get("hero_id"))
	forge.apply(hero.get("stat_block"), hero_id)
	if hero_id == "severe":
		hero.call("sync_crescents")


## Prime de fin de vague du mode tranche (table `short_wave`), créditée directement.
## Solo : joueur 1 ; coop / PVP : chaque joueur encore dans la partie (plan multijoueur E07), dans l'ordre des emplacements.
func reward_short_wave(wave: int) -> void:
	var currencies := GameData.get_domain("currencies")
	if mode == "tranche" and phase == Phase.WAVE and DropTables.short_wave_rewarded(wave, currencies) \
			and _economy_on:
		for slot in _reward_slots():
			grant(slot, DropTables.roll(currencies, "short_wave", {"wave": wave}, null))


## Emplacements payés par une prime d'équipe : [1] en solo ; sinon ceux des héros inscrits, par ordre croissant.
func _reward_slots() -> Array[int]:
	if is_solo():
		return [1]
	var out: Array[int] = []
	for h in _heroes:
		if is_instance_valid(h) and not out.has(slot_of_hero(h)):
			out.append(slot_of_hero(h))
	out.sort()
	return out


## Crédit direct des gains d'un ennemi, d'un Élite ou d'un boss au joueur `slot` (sans butin au sol : tests, outils).
func reward_forge(wave: int, elite: bool, boss := false, slot: int = 1) -> void:
	grant(slot, roll_drops("boss" if boss else ("elite" if elite else "normal"), wave, "", slot))


# --- Monnaies & matériaux (GDD n° 20 ; API décrite en tête de fichier) ---------------------------------

## Portefeuille du joueur `slot` (créé à la demande). Lecture seule pour les appelants : passer par
## `request_spend` et `grant` pour toute transaction.
func wallet(slot: int = 1) -> Wallet:
	if not _wallets.has(slot):
		_wallets[slot] = Wallet.new(GameData.get_domain("currencies"))
	return _wallets[slot]


## Vrai si la partie distribue des ressources (modes avec forgeron).
func economy_enabled() -> bool:
	return _economy_on


## Demande de dépense (règles 7 et 8, CA-02, CA-05) : validée par le serveur, tout ou rien.
## Renvoie {"ok": bool, "reason": String} — `reason` est un motif lisible par le joueur.
func request_spend(slot: int, costs: Dictionary) -> Dictionary:
	var reason := _transaction_refusal()
	if reason != "":
		return {"ok": false, "reason": reason}
	var answer := wallet(slot).spend(costs)
	if answer["ok"]:
		_economy_changed(slot)
	return answer


## Crédite des gains (ramassage, événement, récompense). Le surplus au plafond est converti en XP (CA-04).
## Renvoie {"ok": bool, "reason": String, "surplus": Dictionary, "xp": int}.
func grant(slot: int, gains: Dictionary) -> Dictionary:
	var reason := _transaction_refusal()
	if reason != "" or gains.is_empty():
		return {"ok": reason == "", "reason": reason, "surplus": {}, "xp": 0}
	var purse := wallet(slot)
	var surplus := purse.earn(gains)
	var xp := purse.overflow_xp(surplus)
	var hero := _hero_for(slot)
	if xp > 0 and hero != null and hero.has_method("add_xp"):
		hero.call("add_xp", xp)
	_economy_changed(slot)
	resource_gained.emit(slot, gains, xp)
	return {"ok": true, "reason": "", "surplus": surplus, "xp": xp}


## Tire les gains d'une source ("normal", "elite", "boss", "chest") pour le joueur `slot`, sans les créditer
## (flux `drops:<slot>`, CA-03). La Chance du héros augmente la probabilité des matériaux (F2).
func roll_drops(source: String, wave: int, affix := "", slot: int = 1) -> Dictionary:
	if not economy_enabled() or is_over() or not Rng.is_authority():
		return {}
	var hero := _hero_for(slot)
	var luck := float(hero.call("stat", "luck")) if hero != null and hero.has_method("stat") else 0.0
	var currencies := GameData.get_domain("currencies")
	var divisor := drop_divisor(source, _heroes.size(), currencies, GameData.get_domain("arena_waves"))
	return DropTables.roll(currencies, source,
		{"wave": wave, "affix": affix, "luck": luck, "divisor": divisor}, Rng.stream("drops:%d" % slot))


## GDD Multijoueur PVE P7, F9 : diviseur des gains d'une source pour chaque joueur. Les ennemis tués, dont le nombre
## suit M(N) (`currencies.json > coop_divided_sources`), donnent M(N) = 1 + `coop_scale_per_player` × (N − 1) quand
## `coop_divide_by_scale` est vrai ; tout le reste (boss, primes, coffres) et le solo donnent 1.
## Exemple : ("normal", 4 héros, données livrées) → 2,8 ; ("boss", 4, …) → 1.
static func drop_divisor(source: String, heroes: int, currencies: Dictionary, waves: Dictionary) -> float:
	if heroes <= 1 or not bool(currencies.get("coop_divide_by_scale", false)):
		return 1.0
	if not (currencies.get("coop_divided_sources", []) as Array).has(source):
		return 1.0
	return WaveComposer.coop_scale(heroes, waves)


func _transaction_refusal() -> String:
	if not Rng.is_authority():
		return tr("Seul le serveur valide les transactions")
	if is_over():
		return tr("La partie est terminée")
	return ""


func _economy_changed(slot: int) -> void:
	wallet_changed.emit(slot)
	if _forges.has(slot):
		forge_changed.emit()


func _begin_economy() -> void:
	_wallets = {}
	_forges = {}
	_economy_on = mode in ["complete", "tranche"]
	if _economy_on:
		_forges[1] = RunForge.new(wallet(1))
	if not phase_changed.is_connected(_expire_wallets):
		phase_changed.connect(_expire_wallets)


## Fin de partie (règle 6, CA-01) : « Or gagné » part au profil, puis toutes les ressources expirent.
func _expire_wallets(new_phase: int) -> void:
	if new_phase != Phase.OVER or not Rng.is_authority():
		return
	# Solo seulement (plan multijoueur E07) : en coop le profil n'enregistre rien, et l'or annoncé resterait en attente
	# jusqu'à la partie solo suivante, qui le compterait à tort.
	if is_solo():
		ProfileService.note_gold_earned(wallet(1).earned("gold"))
	for slot: int in _wallets:
		(_wallets[slot] as Wallet).clear()
		_economy_changed(slot)


# --- Suspension ---------------------------------------------------------------------------------------

func snapshot() -> Dictionary:
	return {"tick": tick, "kills": kills, "respawns_used": respawns_used,
		"rerolls_used": rerolls_used, "forge": forge_state(), "run_stats": run_stats.to_dict(),
		"mutators": mutators.snapshot()}


func restore(data: Dictionary) -> void:
	tick = int(data.get("tick", 0))
	suspended = false
	kills = int(data.get("kills", 0))
	damage_dealt = int(data.get("damage_dealt", damage_dealt))
	# Reprise d'une partie suspendue : la suspension n'existe qu'en solo, d'où l'emplacement 1
	var saved_sources: Variant = data.get("damage_sources")
	if saved_sources is Dictionary:
		_sources_by_slot[1] = (saved_sources as Dictionary).duplicate()
	respawns_used = int(data.get("respawns_used", 0))
	run_stats.from_dict(data.get("run_stats", {}))
	rerolls_used = int(data.get("rerolls_used", rerolls_used))
	if data.has("mutators") and (data["mutators"] as Array) != mutators.ids:
		_set_mutators(data["mutators"])   # reprise : les mutateurs sauvegardés, jamais un nouveau tirage
	if _economy_on:
		_forge_for(1).restore(data.get("forge", {}))
		if not _heroes.is_empty() and is_instance_valid(_heroes[0]):
			_apply_forge()
		forge_changed.emit()
	kills_changed.emit(kills)
	respawns_changed.emit(respawns_left())


# --- Mutateurs de partie (GDD Mutateurs de partie R1 à R5) --------------------------------------------

signal mutators_changed

## Tirage serveur au début de la partie (flux « mutators ») puis pose des modificateurs sur les héros.
## MatchSettings.mutators : "auto" = tirage, "off" = aucun, sinon liste forcée d'identifiants.
func _draw_mutators() -> void:
	var data: Dictionary = GameData.get_domain("mutators")
	var wanted := str(MatchSettings.mutators)
	var ids: Array = []
	if wanted == "auto":
		if Rng.is_authority():
			ids = MutatorDraw.draw(data, mode, Rng.stream("mutators"))
	elif wanted != "off" and wanted != "":
		ids = Array(wanted.split(",", false))
	_set_mutators(ids)


func _set_mutators(ids: Array) -> void:
	for h in _heroes:
		if is_instance_valid(h):
			mutators.remove_from(h.get("stat_block"))
	mutators = MutatorSet.new(GameData.get_domain("mutators"), ids)
	for h in _heroes:
		if is_instance_valid(h):
			mutators.apply_to(h.get("stat_block"), "players")
	if not Combat.events().killed.is_connected(_on_mutator_kill):
		Combat.events().killed.connect(_on_mutator_kill)
	ProfileService.set_match_mutators(mutators.snapshot())
	mutators_changed.emit()


## Invité réseau (plan multijoueur, 2026-11-22) : mutateurs TIRÉS PAR L'HÔTE, reçus avec « go ». L'invité n'en tire
## jamais (`MatchSettings.mutators` = "off") ; sans eux il ne voyait ni le bandeau ni l'ambiance (Nuit Néon), et la
## fiche de son héros ignorait leurs modificateurs. Les crochets de jeu (soin à l'élimination…) restent à l'hôte :
## aucun n'est branché ici. Identifiants inconnus ignorés (MutatorSet). Sans effet hors invité réseau.
## Exemple : `server.adopt_mutators(["nuit_neon"])`.
func adopt_mutators(ids: Array) -> void:
	if remote == null:
		return
	for h in _heroes:
		if is_instance_valid(h):
			mutators.remove_from(h.get("stat_block"))
	mutators = MutatorSet.new(GameData.get_domain("mutators"), ids)
	for h in _heroes:
		if is_instance_valid(h):
			mutators.apply_to(h.get("stat_block"), "players")
	mutators_changed.emit()


## Crochet « on_kill_heal_pct » (Sang Chaud, F3) : le héros qui tue reprend une part de ses PV max.
## Seuls les héros de la partie sont soignés : un ennemi qui tue ne se soigne jamais (CA-03).
func _on_mutator_kill(victim: Object, killer: Object) -> void:
	if is_over() or not Rng.is_authority():
		return
	var pct := mutators.hook("on_kill_heal_pct")
	if pct <= 0.0 or victim == killer or not (killer is Node3D) or not _heroes.has(killer as Node3D) \
			or bool(killer.get("_dead")):
		return
	var max_hp := float(killer.get("max_health"))
	var healed := MutatorSet.kill_heal(float(killer.get("health")), max_hp, pct)
	killer.set("health", healed)
	killer.emit_signal("health_changed", healed, max_hp)


## Ennemi qui apparaît (R4) : appelé par l'ennemi lui-même, une fois ses stats de base posées.
func apply_mutators_to_enemy(enemy: Object) -> void:
	mutators.apply_to_enemy(enemy)


## Valeur d'un crochet nommé des mutateurs actifs (R5), ou `default` si aucun ne le porte.
func mutator_hook(hook_name: String, default: float = 0.0) -> float:
	return mutators.hook(hook_name, default)
