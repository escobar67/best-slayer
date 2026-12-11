extends GdUnitTestSuite
## Intégration des boss scriptés dans l'arène (GDD Boss scriptés) : entrée en scène, attaques, phases, fin du combat.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")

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
	assert_str(str((model.get("cfg") as Dictionary)["scene"])).contains("bos_contremaitre_")
	# Robot Tripo (2026-12-10) : sa chaîne est simulée (chaine_vivante.gd), pas figée
	assert_object(boss.find_child("ChaineVivante", true, false)).is_not_null()
	# Les nœuds lus par le code de jeu (corps, marteau) restent dans la scène
	assert_bool(boss.has_node("Body/Mesh")).is_true()
	assert_bool(boss.has_node("Body/Hammer")).is_true()


## Story boss-001 : le boss sort de l'entrée, tire des attaques prêtes de sa phase et les prépare ≥ 30 ticks.
func test_contremaitre_leaves_intro_and_starts_telegraphed_attack() -> void:
	# Arrange
	var boss := await _spawn("contremaitre")
	var intro_ticks := BossRules.to_ticks(float((boss.get("boss") as Dictionary)["intro_time"]))
	# Le héros se tient à portée de ses attaques (le point d'apparition du boss dépend du tirage de la vague)
	player.set_physics_process(false)
	player.global_position = boss.global_position + Vector3(0.0, 0.0, 8.0)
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


## Retour du test coop du 2026-12-03 : le chiffre de dégâts affiché (et le total de dégâts) disait le coup entier alors
## que le boss, arrêté à son seuil de phase, n'en perdait qu'une partie (ou rien pendant l'Étourdi qui attend la
## transition) : « 50 000 de dégâts et la barre bouge à peine ». Les dégâts annoncés sont ceux réellement retirés.
func test_hit_stopped_at_phase_threshold_reports_only_health_removed() -> void:
	# Arrange : boss étourdi à 52 % (le seuil sera atteint pendant l'Étourdi)
	var boss := await _spawn("contremaitre")
	boss.call("_enter", 1)
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.52)
	for i in 13:
		Combat.hit(boss, 1.0, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	var announced := []
	var listen := func(packet: RefCounted, _target: Object) -> void: announced.append(int(packet.final_damage))
	Combat.events().damage_taken.connect(listen)
	var before: float = boss.get("health")
	# Act : un coup énorme (arrêté au seuil), puis un second pendant que le boss attend sa transition au seuil
	_hero_hit(boss, max_hp)
	var removed := before - float(boss.get("health"))
	_hero_hit(boss, 500.0)
	Combat.events().damage_taken.disconnect(listen)
	# Assert : chaque coup n'annonce que ce qu'il retire ; pendant l'Étourdi le second passe (audit 2026-12-04 point 7)
	assert_array(announced).has_size(2)
	assert_int(int(announced[0])).is_equal(roundi(removed))
	assert_int(int(announced[1])).is_greater(0)
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.5 - float(announced[1]), 0.6)


## Audit 2026-12-04 point 7 (décision de Juan David) : seuil atteint pendant l'Étourdi → la fenêtre ×1,25 n'est pas
## perdue, les coups suivants retirent des PV jusqu'au seuil SUIVANT, jamais deux phases d'un coup.
func test_hits_during_stun_after_threshold_deal_damage_down_to_following_threshold() -> void:
	var boss := await _spawn("grand_recycleur", true)
	boss.call("_enter", 1)
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.67)
	boss.call("add_stagger", 1000.0)
	assert_int(int(boss.get("state"))).is_equal(6)
	_hero_hit(boss, max_hp)   # atteint 66 % pendant l'Étourdi : changement différé
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.66, 0.01)
	# Act : un coup normal, puis un coup énorme
	var dealt := _hero_hit(boss, 500.0)
	assert_int(dealt).is_greater(0)
	assert_float(float(boss.get("health"))).is_less(max_hp * 0.66 - 1.0)
	_hero_hit(boss, max_hp)
	# Assert : arrêt au seuil suivant (33 %), toujours phase 1 et Étourdi
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.33, 0.01)
	assert_int(int(boss.get("phase"))).is_equal(1)
	assert_int(int(boss.get("state"))).is_equal(6)
	# Fin de l'Étourdi : une seule phase à la fois (phase 2, pas 3)
	var stun := BossRules.to_ticks(float((GameData.get_domain("bosses")["stagger"] as Dictionary)["stun_time"]))
	await _frames(stun + 2)
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_int(int(boss.get("state"))).is_equal(5)


## Audit 2026-12-04 point 7 : un coup qui ne retire aucun PV n'émet pas `hit_landed` (ne remplit pas l'ultime).
func test_zero_damage_hit_does_not_emit_hit_landed() -> void:
	var boss := await _spawn("grand_recycleur", true)
	boss.call("_enter", 1)
	var max_hp: float = boss.get("max_health")
	boss.set("health", max_hp * 0.67)
	boss.call("add_stagger", 1000.0)
	_hero_hit(boss, max_hp)
	_hero_hit(boss, max_hp)   # PV au seuil suivant : plus rien ne passe pendant l'Étourdi
	var landed := []
	var listen := func(packet: RefCounted, _target: Object) -> void: landed.append(int(packet.final_damage))
	Combat.events().hit_landed.connect(listen)
	var dealt := _hero_hit(boss, 500.0)
	Combat.events().hit_landed.disconnect(listen)
	assert_int(dealt).is_equal(0)
	assert_array(landed).is_empty()
	assert_float(float(boss.get("health"))).is_equal_approx(max_hp * 0.33, 0.01)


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


## Boss épiques (2026-12-03, arrivée du 2026-12-04) : le boss sort de terre, la barre reste vide ; à l'impact la
## carte-titre s'affiche et la barre se remplit ; puis la carte de phase au changement de phase, puis les effets de mort.
func test_epic_boss_bar_fills_during_intro_then_phase_card_and_death_effects_play() -> void:
	# Arrange
	var hud := _hud_extra()
	var boss := await _spawn("contremaitre")
	var bar := hud.get("_boss_bar") as Control
	var show := hud.get("_boss_show") as Control
	var intro := float((boss.get("boss") as Dictionary)["intro_time"])
	var reveal := intro * float((GameData.get_domain("feedback")["boss_arrival"] as Dictionary)["reveal_share"])
	# Porte de forge (2026-12-11) : dans une arène qui a une porte, le Contremaître l'enfonce ; sa carte-titre
	# tombe quand il a franchi la porte (planned_reveal), pas à la part commune de la sortie de terre.
	var door_reveal := BossDoorArrival.planned_reveal(boss)
	var by_door := door_reveal >= 0.0
	if by_door:
		reveal = minf(door_reveal, intro)
	await _frames(2)
	var model := boss.get_node("Body/Model") as Node3D
	# Assert : arrivée — boss enfoui (ou derrière la porte), pas encore de carte, barre vide
	assert_object(model.get("arrival")).is_not_null()
	if by_door:
		assert_object((model.get("arrival") as Object).get_script()).is_equal(BossDoorArrival)
	else:
		assert_float(model.position.y).is_less(-1.0)
	assert_str(str(show.get("last_card"))).is_equal("arrival")
	assert_float(float(bar.get("shown"))).is_equal(0.0)
	# Act : jusqu'à l'impact
	await _frames(BossRules.to_ticks(reveal) + 4)
	# Assert : carte-titre sans phrase dessous, boss sorti, barre qui se remplit
	assert_str(str(show.get("last_card"))).is_equal("intro")
	if not by_door:
		assert_float(model.position.y).is_greater(-0.5)
	assert_bool(bool(bar.call("is_filling"))).is_true()
	await _frames(BossRules.to_ticks(intro - reveal) + 6)
	assert_bool(bool(bar.call("is_filling"))).is_false()
	assert_float(float(bar.get("shown"))).is_equal(1.0)
	assert_int(int(boss.get("state"))).is_not_equal(0)
	# Act : passage à 50 % → phase 2
	boss.call("_enter", 1)
	var mx := float(boss.get("max_health"))
	Combat.hit(boss, mx * 0.6, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})
	await _frames(BossRules.to_ticks(3.5))
	# Assert : carte de phase, marque franchie, phase II affichée
	assert_int(int(boss.get("phase"))).is_equal(2)
	assert_str(str(show.get("last_card"))).is_equal("phase")
	assert_int(int(bar.get("phase"))).is_equal(2)
	# Act : mort
	boss.call("_die", true)
	await _frames(3)
	# Assert
	assert_str(str(show.get("last_card"))).is_equal("death")
