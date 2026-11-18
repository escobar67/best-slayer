extends GdUnitTestSuite
## Intégration des boss scriptés dans l'arène (GDD Boss scriptés) : entrée en scène, attaques, phases, fin du combat.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")

var arena: Node
var wm: Node
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _spawn(boss_id: String, final := false) -> Node3D:
	wm.set("_boss_is_final", final)
	wm.call("_spawn_boss", boss_id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	return boss


func _frames(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func test_boss_keeps_its_silhouette_and_weapon() -> void:
	var boss := await _spawn("contremaitre")
	assert_bool(boss.is_in_group("boss")).is_true()
	# Son propre modèle (bosses.json > model), jamais le modèle générique d'un ennemi (enemy_shapes.gd)
	var model := boss.get_node("Body/Model")
	assert_str(str((model.get_script() as Script).resource_path)).is_equal("res://src/gameplay/bosses/boss_model.gd")
	assert_str(str((model.get("cfg") as Dictionary)["scene"])).contains("bos_contremaitre_rig")
	# Les nœuds lus par le code de jeu (corps, marteau) restent dans la scène
	assert_bool(boss.has_node("Body/Mesh")).is_true()
	assert_bool(boss.has_node("Body/Hammer")).is_true()


## Story boss-001 : le boss sort de l'entrée, tire des attaques prêtes de sa phase et les prépare ≥ 30 ticks.
func test_contremaitre_leaves_intro_and_starts_telegraphed_attack() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	# Act
	await _frames(intro_ticks + 5)
	# Assert
	var sel: RefCounted = boss.get("selector")
	assert_int(int(boss.get("state"))).is_not_equal(0)  # plus en INTRO
	assert_array(sel.get("history")).is_not_empty()
	assert_int(int(boss.get("_windup_ticks"))).is_greater_equal(30)


func _hero_hit(target: Node, amount: float) -> int:
	return Combat.hit(target, amount, player.global_position, 0.0, {"team": "hero", "tag": "combo"})


## Story boss-002 (CA-05) : à 51 %, un coup énorme s'arrête à 50 %, 1,5 s d'invulnérabilité, puis phase 2.
func test_big_hit_stops_at_threshold_then_invulnerable_then_phase_two() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)  # CHOOSE : entrée passée
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.51)
	var hero_hp: float = player.get("health")
	# Act
	_hero_hit(boss, max_hp)
	# Assert
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5, 0.01)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_bool(boss.call("is_invulnerable_now")).is_true()
	assert_int(_hero_hit(boss, 500.0)).is_equal(0)
	var transition := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["phase_transition"]))
	await _frames(transition + 2)
	assert_bool(boss.call("is_invulnerable_now")).is_false()
	assert_float(float(player.get("health"))).is_equal(hero_hp)  # l'onde repousse sans dégâts


## Story boss-002 : seuil franchi pendant l'Étourdi → l'Étourdi se termine d'abord, puis la phase change.
func test_threshold_during_stun_changes_phase_after_stun() -> void:
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.52)
	# 13 finishers légers remplissent la jauge (104) → Étourdi
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	assert_int(int(boss.get("state"))).is_equal(6)
	_hero_hit(boss, max_hp)
	assert_int(int(boss.get("phase"))).is_equal(1)
	assert_int(int(boss.get("state"))).is_equal(6)
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5, 0.01)
	var stun := BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"]))
	await _frames(stun + 2)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_int(int(boss.get("state"))).is_equal(5)  # TRANSITION


## Story boss-003 (CA-06) : jauge pleine → Étourdi 3 s, dégâts reçus ×1,25 ; le recul ne l'interrompt pas.
func test_full_gauge_stuns_boss_and_increases_damage_taken() -> void:
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)
	var stunned := [false]
	boss.connect("staggered", func() -> void: stunned[0] = true)
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 30.0, {"team": "hero", "tag": "finisher"})
	assert_bool(stunned[0]).is_true()
	assert_int(int(boss.get("state"))).is_equal(6)
	var before: float = boss.get("health")
	var dealt := Combat.hit(boss, 100.0, player.global_position, 30.0, {"team": "hero", "tag": "combo"})
	assert_int(dealt).is_equal(125)
	assert_float(before - float(boss.get("health"))).is_equal(125.0)
	await _frames(BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"])) + 2)
	assert_int(int(boss.get("state"))).is_not_equal(6)
	assert_float(float(boss.get("stagger"))).is_equal(0.0)


## Story boss-003 (CA-07) : orbe géant frappé 2 fois → continue ; 3e coup → repart, 150 dégâts et +35 de déséquilibre.
func test_giant_orb_needs_three_hits_then_deals_150_to_mere_crachat() -> void:
	# Arrange
	var boss := await _spawn("mere_crachat")
	boss.call("_enter", 1)
	boss.set_physics_process(false)  # boss figé : seule la trajectoire de l'orbe compte
	boss.call("_fire_giant")
	var orb: Node3D = get_tree().get_nodes_in_group("enemy_projectile").filter(func(orb): return int(orb.get("hits_to_reflect")) == 3).back()
	var dir_before: Vector3 = orb.get("direction")
	var back_to_boss := (boss.global_position + Vector3(0.0, 1.6, 0.0) - orb.global_position).normalized()
	# Act : deux coups
	orb.call("reflect", back_to_boss)
	orb.call("reflect", back_to_boss)
	# Assert : il continue vers le héros
	assert_bool(bool(orb.get("reflected"))).is_false()
	assert_vector(orb.get("direction")).is_equal(dir_before)
	# Act : troisième coup
	orb.call("reflect", back_to_boss)
	assert_bool(bool(orb.get("reflected"))).is_true()
	var before: float = boss.get("health")
	var expected := 150
	for i in 60:
		await get_tree().physics_frame
		if float(boss.get("health")) < before:
			break
	# Assert
	assert_float(before - float(boss.get("health"))).is_equal(float(expected))
	assert_float(float(boss.get("stagger"))).is_equal(35.0)


## Story boss-004 : le boss de 10:00 tiré par le directeur a les PV de son créneau en solo (5 000), puis celui de 20:00 est l'autre.
func test_mid_bosses_from_director_use_slot_health_and_differ() -> void:
	# Arrange
	var mode_cfg: Dictionary = wm.get("mode_cfg")
	if not mode_cfg.has("mid_boss_health"):
		return  # mode sans boss de mi-parcours (tranche) : rien à vérifier
	# Act
	wm.call("_start_mid_boss")
	var first := wm.get("boss") as Node3D
	await get_tree().physics_frame
	# Assert
	assert_float(float(first.get("max_health"))).is_equal(float((mode_cfg["mid_boss_health"] as Array)[0]))
	var first_id := str(first.get("boss_id"))
	first.call("_die", true)
	wm.call("_start_mid_boss")
	var second := wm.get("boss") as Node3D
	await get_tree().physics_frame
	assert_str(str(second.get("boss_id"))).is_not_equal(first_id)
	assert_float(float(second.get("damage_scale"))).is_equal(float((mode_cfg["mid_boss_damage_mult"] as Array)[1]))


## Story boss-004 : entrée retardée tant qu'aucun héros n'est vivant.
func test_intro_waits_while_no_hero_is_alive() -> void:
	player.set("_dead", true)
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	await _frames(intro_ticks + 10)
	assert_int(int(boss.get("state"))).is_equal(0)  # toujours en INTRO
	player.set("_dead", false)
	await _frames(intro_ticks + 10)
	assert_int(int(boss.get("state"))).is_not_equal(0)


## Story boss-004 (CA-11) : à 32:00, un coup de 30 du boss fait 36 (rage du MatchServer).
func test_boss_damage_uses_match_rage() -> void:
	var boss := await _spawn("contremaitre")
	var server: Node = arena.get_node("MatchServer")
	var mode_cfg: Dictionary = (server.get("mode_cfg") as Dictionary).duplicate()
	mode_cfg["enrage_start"] = 1800
	mode_cfg["enrage_max"] = 2.0
	server.set("mode_cfg", mode_cfg)
	server.set("tick", 32 * 60 * 60)
	assert_float(float(boss.call("boss_damage", 30.0))).is_equal_approx(36.0, 0.01)
	server.set("tick", 45 * 60 * 60)
	assert_float(float(boss.call("boss_damage", 30.0))).is_equal_approx(60.0, 0.01)


## Story boss-005 (CA-02) : pendant les 2 s d'entrée, aucun dégât et aucune attaque.
func test_intro_two_seconds_invulnerable_and_no_attack() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	var hp: float = boss.get("health")
	# Act : on frappe pendant toute l'entrée
	var dealt := 0
	for i in intro_ticks - 4:
		dealt += _hero_hit(boss, 200.0)
		await get_tree().physics_frame
	# Assert
	assert_int(dealt).is_equal(0)
	assert_float(float(boss.get("health"))).is_equal(hp)
	assert_int(int(boss.get("state"))).is_equal(0)
	assert_array((boss.get("selector") as RefCounted).get("history")).is_empty()


## Story boss-005 (R11) : pas de vague pendant le combat ; le boss de 20:00 attend la mort du premier.
func test_no_wave_and_no_second_boss_while_first_is_alive() -> void:
	var mode_cfg: Dictionary = wm.get("mode_cfg")
	if (mode_cfg.get("mid_boss_times", []) as Array).size() < 2:
		return
	wm.call("_start_mid_boss")
	var first := wm.get("boss") as Node3D
	var wave_before: int = wm.get("current_wave")
	var server: Node = arena.get_node("MatchServer")
	server.set("tick", int(float((mode_cfg["mid_boss_times"] as Array)[1]) * 60.0) + 60)
	await _frames(10)
	assert_object(wm.get("boss")).is_same(first)
	assert_int(int(wm.get("phase"))).is_equal(3)  # BOSS
	assert_int(int(wm.get("current_wave"))).is_equal(wave_before)
	# Mort du premier → le second arrive (horloge déjà passée 20:00) une fois l'offre prise
	first.call("_die", true)
	await _frames(3)
	var ui := arena.get_node_or_null("LevelUpUI")
	if ui:
		ui.set("_opened_ms", -100000)  # délai anti-clic accidentel écoulé
		ui.call("_pick", 0)
	await _frames(3)
	assert_object(wm.get("boss")).is_not_same(first)


## Story boss-005 (CA-08) : onde du marteau — au sol dans l'anneau 25 dégâts, en l'air 0.
func test_hammer_shockwave_hits_grounded_hero_but_not_jumping_one() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	boss.set_physics_process(false)
	player.set_physics_process(false)
	boss.global_position = player.global_position + Vector3(6.0, 0.0, 0.0)
	var h: Dictionary = ((boss.get("boss") as Dictionary)["attacks"] as Dictionary)["hammer"]
	player.set("_hurt_ticks", 0)
	var hp: float = player.get("health")
	# Act : héros au sol
	boss.call("spawn_shockwave", float(h["ring_start"]), float(h["ring_end"]), float(h["ring_time"]),
			float(h["ring_width"]), float(h["damage"]), float(h["jump_height"]))
	for i in BossRules.to_ticks(float(h["ring_time"])) + 2:
		boss.call("_update_shockwaves", 1.0 / 60.0)
		await get_tree().physics_frame
	# Assert
	# 25 bruts, réduits par l'armure du héros comme tout coup physique (Combat F1)
	var profile: Dictionary = player.call("combat_profile")
	var expected := CombatMath.resolve_damage(float(h["damage"]), 1.0, false, 2.0,
			float((profile["resist"] as Dictionary).get("physique", 0.0)), float(profile["armor"]), true)
	assert_float(float(h["damage"])).is_equal(25.0)
	assert_float(hp - float(player.get("health"))).is_equal(float(expected))
	# Act : héros en l'air (au-dessus de jump_height) pendant tout le passage de l'anneau
	player.set("_hurt_ticks", 0)  # fin de l'invulnérabilité après coup (héros figé pour le test)
	hp = player.get("health")
	player.global_position.y += float(h["jump_height"]) + 0.5
	boss.call("spawn_shockwave", float(h["ring_start"]), float(h["ring_end"]), float(h["ring_time"]),
			float(h["ring_width"]), float(h["damage"]), float(h["jump_height"]))
	for i in BossRules.to_ticks(float(h["ring_time"])) + 2:
		boss.call("_update_shockwaves", 1.0 / 60.0)
		await get_tree().physics_frame
	assert_float(float(player.get("health"))).is_equal(hp)


## Story boss-005 (CA-09) : mort du boss de 10:00 → offre toute épique ou mieux, puis reprise des vagues après la pause.
func test_mid_boss_death_gives_epic_offer_then_waves_resume() -> void:
	# Arrange
	wm.call("_start_mid_boss")
	var boss := wm.get("boss") as Node3D
	await get_tree().physics_frame
	var wave_before: int = wm.get("current_wave")
	# Act
	boss.call("_die", true)
	await _frames(3)
	# Assert : offre de boss, cartes au moins épiques
	var ui := arena.get_node("LevelUpUI")
	assert_bool(bool(ui.get("_boss_offer"))).is_true()
	var keys: Array = (GameData.get_domain("loot_items")["rarities"] as Dictionary).keys()
	var floor_index := keys.find("epique")
	for card: Dictionary in ui.get("_choices"):
		assert_int(keys.find(str(card.get("rarity", "")))).is_greater_equal(floor_index)
	assert_int(int(wm.get("phase"))).is_equal(2)  # BREAK
	# Le héros prend sa carte ; la pause de 6 s se termine → vague suivante
	ui.set("_opened_ms", -100000)  # délai anti-clic accidentel écoulé
	ui.call("_pick", 0)
	var break_time := float(GameData.get_domain("arena_waves").get("break_time", 6.0))
	wm.set("_phase_time", break_time - 0.05)
	await _frames(6)
	assert_int(int(wm.get("phase"))).is_equal(1)  # WAVE
	assert_int(int(wm.get("current_wave"))).is_equal(wave_before + 1)


## Story boss-005 (CA-10) : mort du Grand Recycleur → victoire émise une seule fois.
func test_final_boss_death_emits_victory_once() -> void:
	var server: Node = arena.get_node("MatchServer")
	var ends := [0]
	server.connect("match_ended", func(_o: int, result: String, _r: String) -> void:
		if result == "won":
			ends[0] += 1)
	var boss := await _spawn("grand_recycleur", true)
	boss.call("_die", true)
	boss.call("_die", true)
	await _frames(5)
	assert_int(ends[0]).is_equal(1)
	assert_bool(bool(server.call("is_over"))).is_true()


## Story boss-005 (autorité, ADR-0006) : hors serveur, le boss ne choisit rien et ne prend aucun dégât.
func test_client_boss_takes_no_decision_and_no_damage() -> void:
	var boss := await _spawn("contremaitre")
	Rng.authority_override = 0
	boss.call("_enter", 1)
	var hp: float = boss.get("health")
	await _frames(40)
	assert_array((boss.get("selector") as RefCounted).get("history")).is_empty()
	assert_int(_hero_hit(boss, 300.0)).is_equal(0)
	assert_float(float(boss.get("health"))).is_equal(hp)


func _hud_extra() -> Control:
	var script := load("res://src/ui/hud_extra.gd")
	for n in arena.find_children("*", "Control", true, false):
		if n.get_script() == script:
			return n as Control
	return null


## Story boss-006 : barre de boss avec marqueurs de phase, jauge qui passe en « Étourdi » puis revient.
func test_boss_bar_shows_phase_markers_and_stun_state() -> void:
	# Arrange
	var hud := _hud_extra()
	assert_object(hud).is_not_null()
	var boss := await _spawn("grand_recycleur")
	# Assert : barre visible, 2 marqueurs (66 % et 33 %)
	assert_bool((hud.get("_boss_box") as Control).visible).is_true()
	assert_int((hud.get("_phase_markers") as Array).size()).is_equal(2)
	# Act : jauge pleine
	boss.call("_enter", 1)
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	# Assert : état Étourdi affiché
	assert_bool((hud.get("_stun_label") as Label).visible).is_true()
	await _frames(BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"])) + 3)
	assert_bool((hud.get("_stun_label") as Label).visible).is_false()
