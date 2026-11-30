extends GdUnitTestSuite
## Équilibrage : la courbe d'XP doit rester à ±15 % du temps prévu par le GDD XP & niveaux (table F2).
## Simulation sans scène : on compose chaque vague avec le vrai directeur, on suppose qu'elle est entièrement tuée
## en étant répartie uniformément sur sa durée, plus les boss de mi-parcours (40 XP à 10 min, 80 XP à 20 min).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveScript := preload("res://src/gameplay/waves/wave_manager.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")

## niveau -> minutes prévues (GDD F2)
const TARGETS := {5: 2.4, 10: 8.3, 15: 15.3, 20: 22.7}
const TOLERANCE := 0.15
const SEEDS := 12
## Les ennemis meurent en moyenne ce nombre de secondes après leur apparition (le joueur ne les tue pas instantanément)
const KILL_LAG := 20.0


## Renvoie la liste [(temps_s, xp_cumulée)] pour une partie complète.
func _simulate(seed: int) -> Array:
	var director: Node3D = auto_free(WaveScript.new())
	var cfg: Dictionary = GameData.get_domain("arena_waves")
	var ecfg: Dictionary = GameData.get_domain("enemies")
	director.set("cfg", cfg)
	director.set("enemy_cfg", ecfg)
	Rng.begin_match(seed)
	var prep := float(cfg["prep_time"])
	var dur := float(cfg["wave_duration"])
	var brk := float(cfg["break_time"])
	var points: Array = [[0.0, 0.0]]
	var t := prep
	var xp := 0.0
	for w in range(1, 21):
		var queue: Array = director.call("compose_wave", w, "", 1)
		var gain := 0.0
		var tier := XpMath.value_tier((t + dur * 0.5) / 60.0, GameData.get_domain("progression"))
		for e: Dictionary in queue:
			var base := float((ecfg["types"][e["type"]] as Dictionary)["xp"]) * tier
			gain += base * (float(ecfg["elite"]["xp_mult"]) if bool(e["elite"]) else 1.0)
		for step in 10:  # répartition uniforme sur la vague
			points.append([t + dur * (step + 1) / 10.0 + KILL_LAG, gain / 10.0])
		t += dur
		for boss_t in [600.0, 1200.0]:
			if t - dur < boss_t and t >= boss_t:
				points.append([boss_t, 40.0 if boss_t == 600.0 else 80.0])
		t += brk
	points.sort_custom(func(a, b): return a[0] < b[0])
	for point: Array in points:
		xp += float(point[1])
		point[1] = xp
	return points


func _time_to_reach(points: Array, needed: float) -> float:
	for i in range(1, points.size()):
		if points[i][1] >= needed:
			var a: Array = points[i - 1]
			var b: Array = points[i]
			var f: float = (needed - a[1]) / maxf(b[1] - a[1], 0.0001)
			return float(a[0]) + (float(b[0]) - float(a[0])) * f
	return INF


func _xp_at(points: Array, seconds: float) -> float:
	var last := 0.0
	for p in points:
		if p[0] > seconds:
			break
		last = p[1]
	return last


func test_report_income() -> void:
	var avg := {}
	for s in SEEDS:
		var pts := _simulate(1000 + s)
		for m in [2.4, 8.3, 15.3, 22.7]:
			avg[m] = float(avg.get(m, 0.0)) + _xp_at(pts, m * 60.0) / SEEDS
	print("[balance] XP aux jalons : ", avg)


func test_xp_pacing_within_tolerance() -> void:
	var params := GameData.get_domain("progression")
	for level in TARGETS:
		var needed := float(XpMath.cumulative(level, params))
		var total := 0.0
		for s in SEEDS:
			total += _time_to_reach(_simulate(1000 + s), needed)
		var minutes := total / SEEDS / 60.0
		var target: float = TARGETS[level]
		print("[balance] niveau %d : %.1f min (cible %.1f)" % [level, minutes, target])
		assert_float(minutes).is_between(target * (1.0 - TOLERANCE), target * (1.0 + TOLERANCE))
