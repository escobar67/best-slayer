extends RefCounted
## Modèle d'équilibrage partagé par les tests de `tests/balance/` (GDD Multijoueur PVE, « Analyse chiffrée » et
## « Recommandations classées », point 1). Il joue une partie complète d'UN héros, sans scène, avec le vrai code du
## jeu : niveaux selon la minute (table F2 du GDD XP & niveaux), offres tirées par `ItemDB.roll_choices` (raretés,
## affinités, carte de kit, Uniques et leur limite par partie, `max_stacks`, augments à leur borne exclus), récompenses
## de boss, Failles (`RiftRules` sur le flux `rift`), Autels du Pacte (`EventRules` sur le flux `events`), forge
## (`RunForge`, revenus tirés par `DropTables` sur les vagues composées par `WaveComposer`), transformations et Éveil.
## Les stats passent par le vrai `StatBlock` : rendements décroissants et hâte compris (GDD Multijoueur PVE F12).
##
## DPS sur cible unique : rotation de `tools/balance/multijoueur/pve/sim.py` (fonction `rotation`), généralisée aux
## quatre héros. Ultime, écho de dash, soins et recul sont ignorés. Observation seulement : les tests décident.
##
##   var runs := BalanceModel.runs("fantassin", BalanceModel.MOYEN_REEL, 40)
##   var dps20 := BalanceModel.mean(runs, 20.0, "dps")

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const RiftRules := preload("res://src/gameplay/events/rift_rules.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const RerollState := preload("res://src/gameplay/items/reroll_state.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")

const HEROES: Array[String] = ["fantassin", "breche", "severe", "demain_9"]

## Politiques de choix (GDD Multijoueur PVE, Hypothèses du modèle, « Trois builds »).
## MOYEN_TEST : niveaux + boss ; une fois sur deux la carte la plus offensive, sinon la première.
## MOYEN_REEL : idem + Failles + forge. OPTIMISE : la carte qui maximise EHP^0,4 × DPS^0,6 (F1 du GDD Héros),
## relances de la partie, + Failles + Autels + forge.
const MOYEN_TEST := "moyen_test"
const MOYEN_REEL := "moyen_reel"
const OPTIMISE := "optimise"

## Minutes mesurées. 10,5 / 20,5 / 26 : heure moyenne des combats de boss (GDD Multijoueur PVE A4).
const CHECKPOINTS: Array[float] = [5.0, 8.0, 10.0, 10.5, 15.0, 19.0, 20.0, 20.5, 25.0, 25.5, 26.0]

## Table F2 du GDD XP & niveaux : (minute, niveau atteint). Au-delà de 27 min : +0,7 niveau par minute (sim.py).
const LEVEL_TABLE: Array = [[0.0, 1.0], [2.4, 5.0], [8.3, 10.0], [15.3, 15.0], [22.7, 20.0], [27.0, 23.0]]
const LEVEL_LATE_PER_MINUTE := 0.7

## Hypothèses de la rotation (sim.py) : part des tirs secondaires qui touchent une cible unique.
const SHARD_HIT_SHARE := 0.35       # tessons de Sévère (éventail)
const EMBER_HIT_SHARE := 0.5        # flammèches de Sévère
const EXTRA_BLADE_SHARE := 0.7      # lames boomerang en plus du Fantassin
const RETURN_HIT_SHARE := 0.5       # retour de la lame et coup de rappel (un sur deux)
const BRECHE_SKILL_HITS := 1.0      # une touche par cible et par lancer (volée partagée, audit des héros 2026-12-05)
## Pondération de la puissance F1 (GDD Héros) pour la politique optimisée.
const EHP_WEIGHT := 0.4
const DPS_WEIGHT := 0.6
## Relance seulement si la meilleure carte ne dépasse pas « rare » (indice de LootOffer.RARITIES).
const REROLL_IF_BEST_AT_MOST := 1

## Durée d'un combat de boss de mi-parcours (s) : le boss arrive à 10:00 / 20:00 et la vague suivante démarre après.
const MID_BOSS_FIGHT := 70.0

static var _cache := {}
## Recalage mesure / estimation par héros (voir `calibration`).
static var _calibration := {}


## Une partie simulée. Renvoie {minute: {"dps", "ehp", "items", "uniques", "rifts", "altars", "forge_rank",
## "level"}} pour chaque minute de CHECKPOINTS.
static func simulate(hero_id: String, policy: String, seed: int) -> Dictionary:
	Rng.begin_match(seed)
	var coin := RandomNumberGenerator.new()
	coin.seed = seed
	var b := Build.new(hero_id)
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var mode: Dictionary = (waves["modes"] as Dictionary)["complete"]
	var rift_cfg: Dictionary = waves.get("rift", {})
	var events_cfg: Dictionary = GameData.get_domain("events")
	var enemy_cfg: Dictionary = GameData.get_domain("enemies")
	var extras := policy != MOYEN_TEST
	var takes_altars := policy == OPTIMISE
	var rerolls := int(GameData.get_domain("progression").get("rerolls_per_game", 0)) if policy == OPTIMISE else 0
	var boss_waves: Array = mode.get("mid_boss_after_waves", [8, 16])
	var final_wave := int(mode.get("final_wave", 20))
	# Actions datées (secondes) : [temps, priorité, genre, donnée]
	var actions: Array = []
	for level in range(2, int(GameData.get_domain("progression").get("max_level", 30)) + 1):
		actions.append([level_time(level) * 60.0, 0, "level", level])
	for i in boss_waves.size():
		var end := wave_start(int(boss_waves[i]) + 1, waves) - float(waves.get("break_time", 6.0))
		actions.append([end, 1, "boss", i])
	for w in range(1, final_wave + 1):
		actions.append([wave_end(w, waves), 2, "wave", w])
	for m: float in CHECKPOINTS:
		actions.append([m * 60.0, 9, "checkpoint", m])
	var rift_state := RiftRules.new_state()
	var rift_waves := {}
	var out := {}
	while not actions.is_empty():
		actions.sort_custom(func(a: Array, c: Array) -> bool:
			return float(a[0]) < float(c[0]) or (is_equal_approx(float(a[0]), float(c[0])) and int(a[1]) < int(c[1])))
		var act: Array = actions.pop_front()
		match str(act[2]):
			"level":
				b.level_up(int(act[3]))
				rerolls = _offer(b, "", policy, coin, rerolls)
			"boss":
				b.forge.reward_boss(Rng.stream("drops:1"))
				rerolls = _offer(b, "epique", policy, coin, rerolls)
			"wave":
				var w := int(act[3])
				if extras:
					_wave_income(b, w, waves, enemy_cfg, rift_cfg if rift_waves.has(w) else {})
				if rift_waves.has(w) and extras:
					b.forge.wallet.earn(rift_cfg.get("reward", {}))
					b.rifts += 1
					rerolls = _offer(b, str(rift_cfg.get("reward_min_rarity", "epique")), policy, coin, rerolls)
				if w >= final_wave:
					continue
				var busy := false
				if EventRules.is_window(w, events_cfg, "complete"):
					var id := EventRules.draw(events_cfg, w, Rng.stream("events"))
					var ev: Dictionary = (events_cfg.get("events", {}) as Dictionary).get(id, {})
					busy = str(ev.get("kind", "")) in ["altar", "merchant", "convoy", "breach"]
					# Faille Instable : le bot l'ouvre et rafle les coffres (or fixe de la source « chest » ; le danger
					# et les matériaux tirés au hasard ne sont pas simulés)
					if str(ev.get("kind", "")) == "breach" and extras:
						var chest_gold := int(((GameData.get_domain("currencies").get("sources", {}) as Dictionary)
							.get("chest", {}) as Dictionary).get("gold_flat", 0))
						b.forge.wallet.earn({"gold": chest_gold * EventRules.breach_chest_count(w, ev)})
					# Convoi Écrasé : le bot pille (or du pillage ; l'embuscade n'est pas simulée)
					if str(ev.get("kind", "")) == "convoy" and extras:
						b.forge.wallet.earn({"gold": EventRules.convoy_loot_gold(w, ev)})
					if str(ev.get("kind", "")) == "altar" and takes_altars:
						var cost := EventRules.pact_cost(b.altars, ev)
						b.block.add_modifier(&"max_health", "mult", 1.0 - cost, "event:altar:%d" % b.altars)
						b.altars += 1
						rerolls = _offer(b, "epique", policy, coin, rerolls)
				var boss_next := boss_waves.has(w)
				if RiftRules.should_open(rift_cfg, "complete", w, boss_next, busy, rift_state, Rng.stream("rift")):
					rift_waves[w + 1] = true
				if extras:
					_buy_forge(b)
			"checkpoint":
				out[float(act[3])] = measure(b)
	return out


## Parties de `seeds` graines (7000 + i), en cache pour la durée de la session de tests.
static func runs(hero_id: String, policy: String, seeds: int) -> Array:
	var key := "%s|%s|%d|%s" % [hero_id, policy, seeds, GameData.content_hash]
	if not _cache.has(key):
		var list: Array = []
		for i in seeds:
			list.append(simulate(hero_id, policy, 7000 + i))
		_cache[key] = list
	return _cache[key]


## Vide le cache (un test qui modifie les données en mémoire doit l'appeler).
static func clear_cache() -> void:
	_cache.clear()
	_calibration.clear()


## Moyenne de `field` à la minute `minute` sur des parties de `runs`.
static func mean(list: Array, minute: float, field: String) -> float:
	var total := 0.0
	for r: Dictionary in list:
		total += float((r[minute] as Dictionary)[field])
	return total / maxf(float(list.size()), 1.0)


## Quantile `q` (0..1) de `field` à `minute`.
static func quantile(list: Array, minute: float, field: String, q: float) -> float:
	var values: Array = []
	for r: Dictionary in list:
		values.append(float((r[minute] as Dictionary)[field]))
	values.sort()
	return float(values[clampi(int(q * float(values.size())), 0, values.size() - 1)])


## Niveau atteint à `minute` (table F2, interpolation linéaire).
static func level_at(minute: float) -> float:
	for i in range(1, LEVEL_TABLE.size()):
		var a: Array = LEVEL_TABLE[i - 1]
		var c: Array = LEVEL_TABLE[i]
		if minute <= float(c[0]):
			return float(a[1]) + (float(c[1]) - float(a[1])) * (minute - float(a[0])) / (float(c[0]) - float(a[0]))
	var last: Array = LEVEL_TABLE[-1]
	return float(last[1]) + (minute - float(last[0])) * LEVEL_LATE_PER_MINUTE


## Minute où le niveau `level` est atteint (inverse de level_at).
static func level_time(level: int) -> float:
	for i in range(1, LEVEL_TABLE.size()):
		var a: Array = LEVEL_TABLE[i - 1]
		var c: Array = LEVEL_TABLE[i]
		if float(level) <= float(c[1]):
			return float(a[0]) + (float(c[0]) - float(a[0])) * (float(level) - float(a[1])) / (float(c[1]) - float(a[1]))
	var last: Array = LEVEL_TABLE[-1]
	return float(last[0]) + (float(level) - float(last[1])) / LEVEL_LATE_PER_MINUTE


## Début de la vague `w` (s) : préparation, vagues pleines et pauses, combats de boss de mi-parcours.
static func wave_start(w: int, waves: Dictionary) -> float:
	var t := float(waves.get("prep_time", 5.0)) + float(w - 1) * (float(waves.get("wave_duration", 65.0)) + float(waves.get("break_time", 6.0)))
	var mode: Dictionary = (waves["modes"] as Dictionary)["complete"]
	for bw: Variant in mode.get("mid_boss_after_waves", []):
		if w > int(bw):
			t += MID_BOSS_FIGHT
	return t


static func wave_end(w: int, waves: Dictionary) -> float:
	return wave_start(w, waves) + float(waves.get("wave_duration", 65.0))


## Revenus d'une vague entièrement tuée (solo) : chaque ennemi composé passe par DropTables (flux `drops:1`).
static func _wave_income(b: Build, w: int, waves: Dictionary, enemy_cfg: Dictionary, rift_cfg: Dictionary) -> void:
	var cfg := RiftRules.wave_cfg(waves, rift_cfg) if not rift_cfg.is_empty() else waves
	var queue := WaveComposer.compose(w, "", 1, cfg, enemy_cfg, Rng.stream("waves"), Rng.stream("spawns"))
	for e: Dictionary in queue:
		b.forge.reward(w, bool(e["elite"]), Rng.stream("drops:1"), str(e.get("affix", "")))


## Achète à la forge tant que c'est possible : à chaque rang, la voie qui donne le plus de DPS ; mutation la plus
## offensive dès qu'elle est permise.
static func _buy_forge(b: Build) -> void:
	var tracks: Array = RunForge.hero_forge(b.hero_id).get("tracks", [])
	var mutations: Dictionary = (RunForge.config().get("mutations", {}) as Dictionary).get("list", {})
	var guard := 0
	while guard < 32:
		guard += 1
		var best := ""
		var best_dps := -1.0
		var names: Array = []
		for t: Dictionary in tracks:
			names.append("track:%s" % str(t["id"]))
		var keys: Array = mutations.keys()
		keys.sort()
		names.append_array(keys)
		for action: String in names:
			if b.forge.refusal(action, b.hero_id) != "":
				continue
			var copy: RefCounted = b.block.duplicate_block()
			var trial := RunForge.new()
			trial.tracks = b.forge.tracks.duplicate()
			trial.mutations = b.forge.mutations.duplicate()
			if action.begins_with("track:"):
				var id := action.trim_prefix("track:")
				trial.tracks[id] = trial.track_rank(id) + 1
			else:
				trial.mutations.append(action)
			trial.apply(copy, b.hero_id)
			var v := rotation_dps(b.hero_id, b.hero, copy, b.specials)
			if v > best_dps + 0.0001:
				best_dps = v
				best = action
		if best == "":
			return
		b.forge.purchase(best, b.hero_id)
		b.forge.apply(b.block, b.hero_id)


## Une offre (niveau, boss, Faille, Autel) : tirage réel, relance éventuelle, choix selon la politique.
static func _offer(b: Build, min_rarity: String, policy: String, coin: RandomNumberGenerator, rerolls: int) -> int:
	var excluded := ItemDB.capped_kit_stats(ItemDB.data(), b.hero_id, b.block)
	var offer := ItemDB.roll_choices(3, b.inventory, "loot:1", min_rarity, b.block.get_stat(&"luck"), b.hero_id, excluded)
	if offer.is_empty():
		return rerolls
	if rerolls > 0 and _best_rarity(offer) <= REROLL_IF_BEST_AT_MOST:
		rerolls -= 1
		offer = ItemDB.roll_choices(3, b.inventory, RerollState.stream_key(1), min_rarity, b.block.get_stat(&"luck"),
			b.hero_id, excluded)
	var pick: Dictionary = offer[0]
	if policy == OPTIMISE:
		var best := -1.0
		for o: Dictionary in offer:
			var v := value_with(b, o, true)
			if v > best:
				best = v
				pick = o
	elif coin.randf() < 0.5:
		var best := -1.0
		for o: Dictionary in offer:
			var v := value_with(b, o, false)
			if v > best:
				best = v
				pick = o
	b.take(pick)
	return rerolls


static func _best_rarity(offer: Array) -> int:
	var best := 0
	for o: Dictionary in offer:
		best = maxi(best, LootOffer.RARITIES.find(str(o.get("rarity", "commun"))))
	return best


## PV effectifs contre les coups physiques : PV × (1 + min(armure, 150) / 100) / dégâts subis (sim.py, ehp()).
static func effective_health(block: RefCounted) -> float:
	var arm := minf(block.get_stat(&"armor"), 150.0)
	return block.get_stat(&"max_health") * (1.0 + arm / 100.0) / maxf(block.get_stat(&"damage_taken_mult"), 0.25)


static func _ticks(t: float, asp: float) -> float:
	return maxf(1.0, roundf(t / maxf(asp, 0.3)))


static func _sum_ticks(phases: Array, asp: float) -> float:
	var total := 0.0
	for p: Variant in phases:
		total += _ticks(float(p), asp)
	return total


## DPS de rotation sur cible unique, recalé sur la mesure en jeu (2026-12-02, option A du rapport d'équilibrage) :
## la part « combo » et la part « compétence » (passif compris) estimées par `raw_rotation_dps` sont multipliées chacune
## par leur rapport mesure / estimation au niveau 1 sans objet (`heroes/<id>.json > balance > measured`, banc d'essai
## `tools/balance/banc_mannequins.gd`). La croissance avec les niveaux et les objets reste celle du modèle, chaque objet
## agissant sur la part qu'il touche. Exemple : Sévère, compétence estimée 80 au niveau 1, mesurée 37 → × 0,46.
static func rotation_dps(hero_id: String, hero: Dictionary, block: RefCounted, specials: Dictionary, detail: Dictionary = {}) -> float:
	var k := calibration(hero_id, hero)
	var parts := {}
	raw_rotation_dps(hero_id, hero, block, specials, parts)
	var melee := float(parts.get("melee", 0.0)) * float(k["melee"])
	var skill := float(parts.get("skill", 0.0)) * float(k["skill"])
	detail["melee"] = melee
	detail["skill"] = skill
	detail["crit"] = parts.get("crit", 1.0)
	return melee + skill


## Rapports mesure / estimation au niveau 1 sans objet, {"melee", "skill"} (1 sans mesure). Calculés une fois par héros
## et par version de données.
static func calibration(hero_id: String, hero: Dictionary) -> Dictionary:
	var key := "%s@%d" % [hero_id, GameData.data_version]
	if _calibration.has(key):
		return _calibration[key]
	var measured: Dictionary = (hero.get("balance", {}) as Dictionary).get("measured", {})
	var k := {"melee": 1.0, "skill": 1.0}
	if measured.has("boss_melee_dps_l1") and measured.has("boss_skill_dps_l1"):
		var base := Build.new(hero_id)
		var parts := {}
		raw_rotation_dps(hero_id, base.hero, base.block, base.specials, parts)
		k["melee"] = float(measured["boss_melee_dps_l1"]) / maxf(float(parts.get("melee", 0.0)), 0.001)
		k["skill"] = float(measured["boss_skill_dps_l1"]) / maxf(float(parts.get("skill", 0.0)), 0.001)
	_calibration[key] = k
	return k


## DPS de rotation ESTIMÉ sur cible unique (sim.py, rotation()), sans recalage. `specials` : {effet: exemplaires}
## (objets + transformations). `detail` (facultatif, rempli) : {"melee", "skill", "crit"} pour les rapports.
static func raw_rotation_dps(hero_id: String, hero: Dictionary, block: RefCounted, specials: Dictionary, detail: Dictionary = {}) -> float:
	var atk: Dictionary = hero["attack"]
	var asp: float = block.get_stat(&"attack_speed_mult")
	var dmg: float = block.get_stat(&"damage_mult")
	if hero_id == "breche":
		var passive: Dictionary = hero.get("passive", {})
		var bonus_armor: float = block.get_stat(&"armor") - float((hero["stats"] as Dictionary).get("armor", 0.0))
		dmg *= 1.0 + HeroKit.armor_power(bonus_armor, float(passive.get("armor_damage_per_point", 0.0)),
			float(passive.get("armor_damage_cap", 0.0)), block.get_stat(&"armor_power_mult"))
	var hits: Array = atk["combo_damage"]
	var ph: Array = atk.get("phases", [3, 3, 8])
	var fph: Array = atk.get("finisher_phases", [22, 4, 14])
	var total := 0.0
	var time := 0.0
	var hit_count := 0.0
	if hero_id == "severe":
		var extra := int(block.get_stat(&"crescent_count_add"))
		var n := 2 + extra
		for i in n:
			total += float(hits[i % 2])
		total += float(hits[2]) + float(atk.get("finisher_bonus_per_extra", 0.0)) * float(extra)
		total += block.get_stat(&"shard_count_add") * float(atk.get("shard_damage", 0.0)) * SHARD_HIT_SHARE
		time = (float(n) * _sum_ticks(ph, asp) + _sum_ticks(fph, asp)) / 60.0
		hit_count = float(n + 1)
	else:
		for i in hits.size():
			time += _sum_ticks(fph if i == hits.size() - 1 else ph, asp) / 60.0
			total += float(hits[i])
		hit_count = float(hits.size())
	var params: Dictionary = ItemDB.data().get("special_params", {})
	var melee := total / time * dmg
	melee += float(specials.get("finisher_blast", 0)) * float((params.get("finisher_blast", {}) as Dictionary).get("damage", 0.0)) / time * dmg
	var oc: Dictionary = params.get("overcharge_chain", {})
	melee += float(specials.get("overcharge_chain", 0)) * float(oc.get("damage", 0.0)) * hit_count / time \
		/ maxf(float(oc.get("hits_needed", 5)), 1.0) * dmg
	var sk: Dictionary = hero["skill"]
	var sdm: float = block.get_stat(&"skill_damage_mult")
	var cd: float = float(sk["cooldown"]) * block.get_stat(&"skill_cooldown_mult")
	var per_cast := 0.0
	match hero_id:
		"fantassin":
			var blades: float = 1.0 + (float(specials.get("twin_boomerang", 0)) + block.get_stat(&"blade_count_add")) * EXTRA_BLADE_SHARE
			blades += float(specials.get("unique_recall_blades", 0)) * ItemDB.special_param("unique_recall_blades", "count", 4.0) * EXTRA_BLADE_SHARE * RETURN_HIT_SHARE
			var passive: Dictionary = hero.get("passive", {})
			var marks: float = float(passive.get("max_marks", 0)) + block.get_stat(&"rust_marks_add")
			var rip: float = marks * float(passive.get("rip_damage_per_mark", 0.0)) * sdm
			var recall: float = float(sk.get("return_cut_bonus", 0.0)) * block.get_stat(&"recall_cut_mult")
			per_cast = float(sk["damage"]) * sdm * (1.0 + RETURN_HIT_SHARE * block.get_stat(&"blade_return_mult")) * blades \
				+ RETURN_HIT_SHARE * recall + rip
		"breche":
			per_cast = float(sk["damage"]) * BRECHE_SKILL_HITS * sdm
			# Une garde sur deux encaisse un coup : cette estimation ne suppose pas un joueur immobile.
			per_cast += float(specials.get("unique_guard_burst", 0)) * ItemDB.special_param("unique_guard_burst", "damage", 24.0) * 0.5 * sdm
		"severe":
			var pulses: float = float(sk.get("pulses", 3)) + block.get_stat(&"braise_pulses_add")
			# Détonation après pulses − 1 pulsations tombées (audit des héros 2026-12-05 : detonation_per_pulse)
			var det: float = (float(sk.get("detonation_damage", 0.0)) + float(sk.get("detonation_per_pulse", 0.0)) * (pulses - 1.0)) \
				* block.get_stat(&"braise_detonation_mult")
			var embers: float = block.get_stat(&"ember_count_add") * pulses * float(sk.get("ember_damage", 0.0)) * EMBER_HIT_SHARE
			per_cast = (pulses * float(sk["damage"]) + det + embers) * sdm
		_:
			var outbound := 1.0 if block.get_stat(&"outbound_mark") >= 2.0 else 0.0
			per_cast = (float(sk["damage"]) + float(sk.get("mark_bonus", 0.0)) + float(sk["damage"])
				* float(sk.get("outbound_damage_ratio", 0.0)) * outbound) * sdm
			# Même disponibilité de cible que les autres dégâts de zone : un retour peut servir à fuir.
			per_cast += float(specials.get("unique_anchor_burst", 0)) * ItemDB.special_param("unique_anchor_burst", "damage", 30.0) * 0.65 * sdm
			cd = HeroKit.cooldown_after_cut(cd, cd * block.get_stat(&"return_skill_refund"),
				float(sk.get("cooldown_cut_floor", 0.0)))
	var skill := per_cast * dmg / maxf(cd, 0.01)
	var crit: float = 1.0 + minf(block.get_stat(&"crit_chance"), 1.0) * (block.get_stat(&"crit_damage") - 1.0)
	detail["melee"] = melee * crit
	detail["skill"] = skill * crit
	detail["crit"] = crit
	return (melee + skill) * crit


## État d'un héros simulé.
class Build:
	const ItemDBS := preload("res://src/gameplay/progression/item_database.gd")
	const StatCatalogS := preload("res://src/gameplay/stats/stat_catalog.gd")
	const XpMathS := preload("res://src/gameplay/progression/xp_math.gd")
	const TransformationsS := preload("res://src/gameplay/items/transformations.gd")
	const RunForgeS := preload("res://src/gameplay/match/run_forge.gd")
	const GameDataS := preload("res://src/core/game_data.gd")

	var hero_id: String
	var hero: Dictionary
	var block: RefCounted
	var specials := {}
	var inventory := {}
	var picked: Array = []
	var gained: Array = []
	var level := 1
	var forge: RefCounted
	var uniques := 0
	var rifts := 0
	var altars := 0

	func _init(id: String) -> void:
		hero_id = id
		hero = GameDataS.get_domain("hero_%s" % id)
		var st: Dictionary = hero.get("stats", {})
		var base := {"max_health": float(st.get("max_health", 100.0)), "armor": float(st.get("armor", 0.0))}
		for key in ["crit_chance", "knockback_resist"]:
			if st.has(key):
				base[key] = float(st[key])
		block = StatCatalogS.create_block(base)
		forge = RunForgeS.new()

	func level_up(new_level: int) -> void:
		level = new_level
		var bonus := XpMathS.level_bonus(GameDataS.get_domain("progression"))
		block.add_modifier(&"max_health", "flat", float(bonus["max_health_flat"]), "level:%d" % new_level)
		block.add_modifier(&"damage_mult", "add", float(bonus["damage_add"]), "level:%d" % new_level)

	## Prend un objet comme `player.add_item` : stats, exemplaires, effet, transformations atteintes.
	func take(item: Dictionary) -> void:
		apply_to(block, specials, picked, gained, item)
		var id := str(item.get("id", ""))
		inventory[id] = int(inventory.get(id, 0)) + 1
		if str(item.get("rarity", "")) == "unique":
			uniques += 1

	func apply_to(to_block: RefCounted, to_specials: Dictionary, to_picked: Array, to_gained: Array, item: Dictionary) -> void:
		StatCatalogS.apply_item(to_block, item)
		var special := str(item.get("special", ""))
		if special != "":
			to_specials[special] = int(to_specials.get(special, 0)) + 1
		to_picked.append(item)
		for t: Dictionary in TransformationsS.newly_reached(to_picked, hero_id, ItemDBS.data(), to_gained):
			to_gained.append(str(t.get("id", "")))
			StatCatalogS.apply_item(to_block, t, {}, TransformationsS.source(t))
			var ts := str(t.get("special", ""))
			if ts != "":
				to_specials[ts] = int(to_specials.get(ts, 0)) + 1


## Valeur d'une carte pour `b` : DPS après l'avoir prise (`power` faux) ou EHP^0,4 × DPS^0,6 (`power` vrai).
static func value_with(b: Build, item: Dictionary, power: bool) -> float:
	var copy: RefCounted = b.block.duplicate_block()
	var sp := b.specials.duplicate()
	var pk := b.picked.duplicate()
	var gn := b.gained.duplicate()
	b.apply_to(copy, sp, pk, gn, item)
	var dps := rotation_dps(b.hero_id, b.hero, copy, sp)
	if not power:
		return dps
	return pow(effective_health(copy), EHP_WEIGHT) * pow(dps, DPS_WEIGHT)


static func measure(b: Build) -> Dictionary:
	var detail := {}
	var dps := rotation_dps(b.hero_id, b.hero, b.block, b.specials, detail)
	return {"dps": dps, "ehp": effective_health(b.block),
		"items": b.picked.size(), "uniques": b.uniques, "rifts": b.rifts, "altars": b.altars,
		"forge_rank": int(b.forge.get("rank")), "level": b.level, "skill_share": float(detail["skill"]) / maxf(dps, 0.001),
		"crit": float(detail["crit"]), "damage_mult": float(b.block.get_stat(&"damage_mult")),
		"attack_speed_mult": float(b.block.get_stat(&"attack_speed_mult")),
		"skill_damage_mult": float(b.block.get_stat(&"skill_damage_mult")),
		"skill_cooldown_mult": float(b.block.get_stat(&"skill_cooldown_mult"))}
