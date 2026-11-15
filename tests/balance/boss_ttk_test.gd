extends GdUnitTestSuite

## Équilibrage des boss : durée de combat d'un joueur réel (GDD Boss scriptés F1).
## Modèle : DPS de rotation du héros (données) × build moyen simulé (niveau + objets tirés avec les poids de rareté,
## un joueur sur deux choisit l'objet le plus offensif) × 60 % de temps de frappe effectif.

const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Rng := preload("res://src/core/rng.gd")
const WaveScript := preload("res://src/gameplay/waves/wave_manager.gd")
const GameData := preload("res://src/core/game_data.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")

const UPTIME := 0.6
const BUILDS := 40
## créneau -> [niveau du joueur, objets, durée min (s), durée max (s)]
const SLOTS := {
	"10:00": {"level": 11, "extra_items": 1, "min": 60.0, "max": 90.0, "boss": 0},
	"20:00": {"level": 21, "extra_items": 2, "min": 60.0, "max": 90.0, "boss": 1},
	"final": {"level": 26, "extra_items": 2, "min": 120.0, "max": 180.0, "boss": 2},
}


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


func test_boss_fight_durations() -> void:
	var waves := GameData.get_domain("arena_waves")["modes"]["complete"] as Dictionary
	var mid: Array = waves["mid_boss_health"]
	var bosses := GameData.get_domain("bosses")
	var hp := {"10:00": float(mid[0]), "20:00": float(mid[1]), "final": float((bosses["grand_recycleur"] as Dictionary)["health"])}
	for name: String in SLOTS:
		var slot: Dictionary = SLOTS[name]
		var dps := _average_dps(slot)
		var effective := dps * UPTIME
		var seconds: float = hp[name] / effective
		print("[balance] boss %s : DPS brut %.0f, effectif %.0f, PV %.0f -> %.0f s (cible %d-%d)" % [name, dps, effective, hp[name], seconds, slot["min"], slot["max"]])
		assert_float(seconds).is_between(float(slot["min"]), float(slot["max"]))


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
