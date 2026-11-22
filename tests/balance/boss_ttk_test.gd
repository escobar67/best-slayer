extends GdUnitTestSuite

## Équilibrage des boss : durée de combat d'un joueur réel (GDD Boss scriptés F1), solo et coop (GDD Multijoueur PVE,
## A4, B1, B2, B7, CA-04, CA-07). Modèle : `tests/balance/balance_model.gd`, build « moyen réel » (une fois sur deux la
## carte la plus offensive ; niveaux, boss, Failles, forge et Uniques comptés), pour CHACUN des quatre héros
## (recommandation 1 du GDD Multijoueur PVE : l'ancien modèle ne voyait que le Fantassin sans Failles ni forge).
## Durée = PV ÷ (DPS × UPTIME), DPS à l'heure moyenne du combat (10,5 / 20,5 / 26 min).

const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")
const WaveScript := preload("res://src/gameplay/waves/wave_manager.gd")
const GameData := preload("res://src/core/game_data.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const BalanceModel := preload("res://tests/balance/balance_model.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")

const UPTIME := 0.6
const BUILDS := 40
## créneau -> minute du combat, durée min / max (s) (GDD Boss scriptés F1)
const FIGHTS := {
	"10:00": {"minute": 10.5, "min": 60.0, "max": 90.0},
	"20:00": {"minute": 20.5, "min": 60.0, "max": 90.0},
	"final": {"minute": 26.0, "min": 120.0, "max": 180.0},
}
## Coop (GDD Multijoueur PVE F7, hypothèse de calibrage) : le héros visé par le boss frappe 60 % du temps, les autres 80 %.
const COOP_UPTIME_TARGETED := 0.6
const COOP_UPTIME_OTHERS := 0.8
## CA-07 : durée (et fréquence d'étourdissement) en coop / solo.
const COOP_RATIO_MIN := 0.9
const COOP_RATIO_MAX := 1.1
func _boss_health() -> Dictionary:
	var waves := GameData.get_domain("arena_waves")["modes"]["complete"] as Dictionary
	var mid: Array = waves["mid_boss_health"]
	var bosses := GameData.get_domain("bosses")
	return {"10:00": float(mid[0]), "20:00": float(mid[1]), "final": float((bosses["grand_recycleur"] as Dictionary)["health"])}


## Durée solo (s) du combat `fight` pour `hero`, build moyen réel.
func _solo_seconds(hero: String, fight: String) -> float:
	var dps := BalanceModel.mean(BalanceModel.runs(hero, BalanceModel.MOYEN_REEL, BUILDS), float(FIGHTS[fight]["minute"]), "dps")
	return float(_boss_health()[fight]) / (dps * UPTIME)


## CA-07 (solo) : chaque héros, build moyen réel, tue chaque boss dans la cible du GDD Boss scriptés F1.
func test_solo_boss_durations_stay_in_target_for_every_hero() -> void:
	var hp := _boss_health()
	for fight: String in FIGHTS:
		for hero: String in BalanceModel.HEROES:
			var seconds := _solo_seconds(hero, fight)
			var dps := float(hp[fight]) / seconds / UPTIME
			print("[balance] boss %s, %s : DPS %.0f, PV %.0f -> %.0f s (cible %d-%d)" % [fight, hero, dps, hp[fight], seconds,
				FIGHTS[fight]["min"], FIGHTS[fight]["max"]])
			assert_float(seconds).override_failure_message("boss %s, %s : %.0f s" % [fight, hero, seconds]).is_between(float(FIGHTS[fight]["min"]), float(FIGHTS[fight]["max"]))


## CA-07 (coop) : à N = 2, 3, 4 héros, chaque boss dure 0,9 à 1,1 fois le solo (build moyen réel, moyenne des héros).
## Hypothèse de ciblage du code actuel (B4 non codé, `src/gameplay/bosses/` hors périmètre) : le boss vise UN héros, qui
## frappe 60 % du temps ; les autres, non visés, 80 % (F7). PV du boss × (1 + k (N − 1)), `bosses.json > coop`.
func test_coop_boss_durations_stay_close_to_solo() -> void:
	var coop: Dictionary = GameData.get_domain("bosses")["coop"]
	var hp := _boss_health()
	for fight: String in FIGHTS:
		var dps := 0.0
		for hero: String in BalanceModel.HEROES:
			dps += BalanceModel.mean(BalanceModel.runs(hero, BalanceModel.MOYEN_REEL, BUILDS), float(FIGHTS[fight]["minute"]), "dps")
		dps /= float(BalanceModel.HEROES.size())
		var solo := float(hp[fight]) / (dps * COOP_UPTIME_TARGETED)
		var cells: Array[String] = []
		var ratios: Array[float] = []
		for n in range(1, 5):
			var boss_hp := float(hp[fight]) * BossRules.coop_health_mult(n, float(coop["health_per_extra_hero"]))
			var seconds := boss_hp / (dps * float(n) * _coop_uptime(n))
			cells.append("N=%d %.0f s (×%.2f)" % [n, seconds, seconds / solo])
			ratios.append(seconds / solo)
		print("[balance] boss %s coop, moyenne des héros : %s" % [fight, " | ".join(cells)])
		for n in range(2, 5):
			assert_float(ratios[n - 1]).override_failure_message("boss %s, N = %d : ×%.2f le solo" % [fight, n, ratios[n - 1]]).is_between(COOP_RATIO_MIN, COOP_RATIO_MAX)


## CA-07 (coop), ciblage à la menace (décision de Juan David du 2026-11-22) : le boss vise le héros qui lui inflige le
## plus de dégâts, qui frappe donc 60 % du temps pendant que les autres frappent 80 %. Pour chaque équipe de N héros
## différents (toutes les combinaisons des quatre), durée coop / durée solo à DPS moyen de l'équipe ∈ [0,9 ; 1,1].
func test_coop_boss_durations_stay_close_to_solo_when_the_top_damage_dealer_is_targeted() -> void:
	var k := float(GameData.get_domain("bosses")["coop"]["health_per_extra_hero"])
	for fight: String in FIGHTS:
		var dps := {}
		for hero: String in BalanceModel.HEROES:
			dps[hero] = BalanceModel.mean(BalanceModel.runs(hero, BalanceModel.MOYEN_REEL, BUILDS), float(FIGHTS[fight]["minute"]), "dps")
		var lo := INF
		var hi := -INF
		for team: Array in _teams(BalanceModel.HEROES):
			var n := team.size()
			if n < 2:
				continue
			var total := 0.0
			var top := 0.0
			for hero: String in team:
				total += float(dps[hero])
				top = maxf(top, float(dps[hero]))
			var team_damage := COOP_UPTIME_TARGETED * top + COOP_UPTIME_OTHERS * (total - top)
			var ratio := (1.0 + k * float(n - 1)) * (total / float(n)) * COOP_UPTIME_TARGETED / team_damage
			lo = minf(lo, ratio)
			hi = maxf(hi, ratio)
			assert_float(ratio).override_failure_message("boss %s, équipe %s : ×%.2f le solo" % [fight, team, ratio]).is_between(COOP_RATIO_MIN, COOP_RATIO_MAX)
		print("[balance] boss %s coop, ciblage à la menace (plus gros DPS visé), équipes de 2 à 4 : ×%.2f à ×%.2f le solo" % [fight, lo, hi])


## Toutes les équipes (sous-ensembles non vides) des héros, dans l'ordre de la liste.
func _teams(heroes: Array) -> Array:
	var out: Array = []
	for mask in range(1, 1 << heroes.size()):
		var team: Array = []
		for i in heroes.size():
			if mask & (1 << i):
				team.append(heroes[i])
		out.append(team)
	return out


## B2 : à N héros, le boss est étourdi aussi souvent qu'en solo (0,9 à 1,1 fois), avec la même hypothèse de frappe :
## gain de déséquilibre ∝ N × u(N), seuil × (1 + s (N − 1)).
func test_coop_stagger_frequency_matches_solo() -> void:
	var s := float(GameData.get_domain("bosses")["coop"]["stagger_per_extra_hero"])
	for n in range(2, 5):
		var frequency := float(n) * _coop_uptime(n) / COOP_UPTIME_TARGETED / (1.0 + s * float(n - 1))
		assert_float(frequency).override_failure_message("étourdissements à N = %d : ×%.2f le solo" % [n, frequency]).is_between(COOP_RATIO_MIN, COOP_RATIO_MAX)


## F7 : temps de frappe moyen d'un héros à N joueurs (un seul visé).
func _coop_uptime(n: int) -> float:
	return (COOP_UPTIME_TARGETED + COOP_UPTIME_OTHERS * float(n - 1)) / float(n)


## Ancien modèle (build « moyen du test » du Fantassin, niveaux et objets de niveau seulement) : sert encore au test de
## nettoyage des vagues ci-dessous, dont la cible est un joueur moyen sans Failles ni forge.
func _rotation_dps(hero: Dictionary, block: RefCounted) -> float:
	var atk: Dictionary = hero["attack"]
	var asp: float = block.get_stat(&"attack_speed_mult")
	# Durées réelles en ticks (GDD Combat F3), mises à l'échelle par la vitesse d'attaque
	var hits: Array = atk["combo_damage"]
	var total := 0.0
	var time := 0.0
	for i in hits.size():
		var ph: Array = atk.get("finisher_phases", [22, 4, 14]) if i == hits.size() - 1 else atk.get("phases", [3, 3, 8])
		for t in ph:
			time += maxf(1.0, roundf(float(t) / maxf(asp, 0.3))) / 60.0
		total += float(hits[i])
	var melee: float = total / time * block.get_stat(&"damage_mult")
	var skill: Dictionary = hero["skill"]
	# Le lancer touche à l'aller. On compte un retour réussi et un coup armé sur deux lancers.
	var blade_hit: float = float(skill["damage"]) * block.get_stat(&"skill_damage_mult")
	var recall_hit: float = float(skill.get("return_cut_bonus", 0.0)) * block.get_stat(&"recall_cut_mult")
	# Passif « Rouille mordante » sur un boss : le combo remplit les marques (max_marks + Rouille profonde) entre deux
	# lancers, la lame les arrache (rip_damage_per_mark chacune). Modèle ajouté le 2026-11-13 : les augments de rouille
	# (Rouille profonde, Tranche rouillée) ont une valeur réelle contre un boss que l'ancien modèle ignorait.
	var passive: Dictionary = hero.get("passive", {})
	var marks: float = float(passive.get("max_marks", 0)) + (block.get_stat(&"rust_marks_add") if block.has_stat(&"rust_marks_add") else 0.0)
	var rip: float = marks * float(passive.get("rip_damage_per_mark", 0.0)) * block.get_stat(&"skill_damage_mult")
	var per_cast: float = blade_hit * (1.0 + 0.5 * block.get_stat(&"blade_return_mult")) + 0.5 * recall_hit + rip
	var blade: float = per_cast * block.get_stat(&"damage_mult") / (float(skill["cooldown"]) * block.get_stat(&"skill_cooldown_mult"))
	var crit: float = 1.0 + clampf(block.get_stat(&"crit_chance"), 0.0, 1.0) * (block.get_stat(&"crit_damage") - 1.0)
	return (melee + blade) * crit


func _offense(hero: Dictionary, block: RefCounted, item: Dictionary) -> float:
	var copy: RefCounted = block.duplicate_block()
	StatCatalog.apply_item(copy, item)
	return _rotation_dps(hero, copy)


func _average_dps(slot: Dictionary) -> float:
	var hero: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	var prog := GameData.get_domain("progression")
	var total := 0.0
	for b in BUILDS:
		var rng := RandomNumberGenerator.new()
		rng.seed = 7000 + b
		Rng.begin_match(7000 + b)
		var block := StatCatalog.create_block({})
		var owned := {}
		var picked: Array = []
		var gained: Array = []
		var level: int = slot["level"]
		var bonus := XpMath.level_bonus(prog)
		for l in range(2, level + 1):
			block.add_modifier(&"max_health", "flat", float(bonus["max_health_flat"]), "level:%d" % l)
			block.add_modifier(&"damage_mult", "add", float(bonus["damage_add"]), "level:%d" % l)
		for i in (level - 1) + int(slot["extra_items"]):
			var offers := ItemDB.roll_choices(3, owned, "loot:1", "epique" if i >= level - 1 else "", 0.0, "fantassin")
			var pick: Dictionary = offers[0]
			if rng.randf() < 0.5:
				for o: Dictionary in offers:
					if _offense(hero, block, o) > _offense(hero, block, pick):
						pick = o
			StatCatalog.apply_item(block, pick)
			owned[pick["id"]] = int(owned.get(pick["id"], 0)) + 1
			# Transformations de build (GDD Objets & raretés R14, R15) : leurs stats comptent dans le build moyen
			picked.append(pick)
			for t: Dictionary in Transformations.newly_reached(picked, "fantassin", ItemDB.data(), gained):
				gained.append(str(t["id"]))
				StatCatalog.apply_item(block, t, {}, Transformations.source(t))
		total += _rotation_dps(hero, block)
	return total / BUILDS


## Croissance des ennemis : à chaque vague, la masse de PV à abattre doit rester faisable (à partir de la vague 10 : 15 à 60 % de la durée de la
## vague pour un joueur moyen qui touche en moyenne MULTI_TARGET ennemis par coup) — ni trivial, ni écrasant.
const MULTI_TARGET := 2.5
const CLEAR_MIN := 0.15
const CLEAR_MAX := 0.60


func test_enemy_growth_keeps_waves_clearable() -> void:
	var director: Node3D = auto_free(WaveScript.new())
	var cfg: Dictionary = GameData.get_domain("arena_waves")
	var ecfg: Dictionary = GameData.get_domain("enemies")
	director.set("cfg", cfg)
	director.set("enemy_cfg", ecfg)
	Rng.begin_match(4242)
	var worst_lo := 9.0
	var worst_hi := 0.0
	var queues := {}
	for w in range(1, 21):
		queues[w] = director.call("compose_wave", w, "", 1)
	for w in range(1, 21):
		var queue: Array = queues[w]
		var hp := 0.0
		for e: Dictionary in queue:
			var base := float((ecfg["types"][e["type"]] as Dictionary)["health"])
			var mult := WaveComposer.health_multiplier(w, cfg)   # F1b : montée de fin de partie comprise
			if bool(e["elite"]):
				mult *= float(ecfg["elite"]["health_mult"])
			hp += base * mult
		var level := 1 + int(round(w * 1.25))
		var dps := _average_dps({"level": level, "extra_items": 0}) * UPTIME * MULTI_TARGET
		var ratio := hp / dps / float(cfg["wave_duration"])
		if w >= 10:  # les premières vagues sont volontairement faciles (prise en main)
			worst_lo = minf(worst_lo, ratio)
		worst_hi = maxf(worst_hi, ratio)
		if w in [1, 5, 10, 15, 20]:
			print("[balance] vague %d : PV %.0f, DPS utile %.0f, nettoyage = %.0f %% de la vague" % [w, hp, dps, ratio * 100.0])
	assert_float(worst_lo).is_greater_equal(CLEAR_MIN)
	assert_float(worst_hi).is_less_equal(CLEAR_MAX)
