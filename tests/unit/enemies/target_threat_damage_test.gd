extends GdUnitTestSuite
## Ciblage à la menace des boss et des Élites (décision de Juan David du 2026-11-22 : « le boss change de cible en fonction
## de qui est le plus proche ou qui l'attire le plus », GDD Multijoueur PVE B4, GDD IA ennemie F1) : menace par les dégâts
## récents (demi-vie), hystérésis (marge + délai), provocation de la garde de Brèche prioritaire.

const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const GameData := preload("res://src/core/game_data.gd")

const A := 1
const B := 2
const STEP := 0.05   # une décision toutes les 3 images à 60 Hz


## Réglages d'un boss : `ai.targeting` des ennemis, puis `bosses.json > targeting` par-dessus (comme enemy_base).
func _boss_selector() -> RefCounted:
	var s := TargetSelector.new()
	s.configure(GameData.get_domain("enemies")["ai"]["targeting"])
	s.configure(GameData.get_domain("bosses").get("targeting", {}))
	return s


func _cands(da: float, db: float, a_guard := false) -> Array:
	return [{"key": A, "slot": 1, "distance": da, "targetable": true, "guarding": a_guard},
			{"key": B, "slot": 2, "distance": db, "targetable": true}]


## A au contact (3 m) frappe peu, B à 6 m inflige dix fois plus de dégâts : le boss passe à B après le délai.
func test_boss_turns_to_the_hero_dealing_clearly_more_damage() -> void:
	# Arrange
	var s := _boss_selector()
	assert_int(s.pick(_cands(3.0, 6.0), 0.0)).is_equal(A)
	# Act : 6 s de combat, une décision toutes les 0,05 s, chacun frappe toutes les 0,5 s
	var t := 0.0
	while t < 6.0:
		t += STEP
		if fmod(t, 0.5) < STEP:
			s.record_hit(A, t, 10.0)
			s.record_hit(B, t, 100.0)
		s.pick(_cands(3.0, 6.0), t)
	# Assert
	assert_int(s.current_key).is_equal(B)


## Dégâts proches (B fait 20 % de plus que A, à peine plus loin) : le boss garde sa cible, aucune oscillation.
func test_close_damage_shares_never_switch_the_target() -> void:
	var s := _boss_selector()
	s.pick(_cands(4.0, 4.5), 0.0)
	var switches := 0
	var previous: int = s.current_key
	var t := 0.0
	while t < 20.0:
		t += STEP
		if fmod(t, 0.5) < STEP:
			s.record_hit(A, t, 50.0)
			s.record_hit(B, t, 60.0)
		s.pick(_cands(4.0, 4.5), t)
		if s.current_key != previous:
			switches += 1
			previous = s.current_key
	assert_int(switches).is_equal(0)
	assert_int(s.current_key).is_equal(A)


## Deux héros qui frappent fort chacun leur tour (1 s sur 2) : les changements, s'il y en a, sont espacés d'au moins
## `switch_cooldown`.
func test_switches_are_spaced_by_the_cooldown() -> void:
	var s := _boss_selector()
	s.pick(_cands(4.0, 4.0), 0.0)
	var switch_times: Array[float] = []
	var previous: int = s.current_key
	var t := 0.0
	while t < 30.0:
		t += STEP
		if fmod(t, 0.25) < STEP:
			s.record_hit(A if int(t) % 2 == 0 else B, t, 200.0)
		s.pick(_cands(4.0, 4.0), t)
		if s.current_key != previous:
			switch_times.append(t)
			previous = s.current_key
	for i in range(1, switch_times.size()):
		assert_float(switch_times[i] - switch_times[i - 1]).is_greater_equal(s.switch_cooldown - 0.0001)


## La garde de Brèche à moins de 8 m passe devant l'auteur de tous les dégâts, tout de suite (sans attendre le délai).
func test_guard_taunt_beats_the_top_damage_dealer_at_once() -> void:
	var s := _boss_selector()
	s.record_hit(B, 0.0, 500.0)
	assert_int(s.pick(_cands(6.0, 2.0), 0.1)).is_equal(B)
	assert_int(s.pick(_cands(6.0, 2.0, true), 0.15)).is_equal(A)


## Fenêtre glissante : la menace de dégâts diminue de moitié toutes les `damage_half_life` s.
func test_damage_threat_halves_every_half_life() -> void:
	var s := _boss_selector()
	var half := float(s.damage_half_life)
	s.record_hit(A, 0.0, 100.0)
	assert_float(s.damage_threat(A, half)).is_equal_approx(50.0, 0.001)
	assert_float(s.damage_threat(A, 2.0 * half)).is_equal_approx(25.0, 0.001)
	s.record_hit(A, 2.0 * half, 100.0)
	assert_float(s.damage_threat(A, 2.0 * half)).is_equal_approx(125.0, 0.001)


## Ennemis normaux : règle d'origine, les dégâts ne comptent pas (seul « a frappé dans les 3 s »).
func test_normal_enemies_ignore_damage_amounts() -> void:
	var s := TargetSelector.new()
	s.configure(GameData.get_domain("enemies")["ai"]["targeting"])
	s.record_hit(A, 0.0, 1000.0)
	s.record_hit(B, 0.0, 1.0)
	assert_float(s.score(A, 5.0, 0.5)).is_equal_approx(s.score(B, 5.0, 0.5), 0.0001)


## Données livrées : menace par les dégâts pour les boss et les Élites ; hystérésis du boss ; verrou pendant l'attaque.
func test_shipped_threat_values() -> void:
	var boss: Dictionary = GameData.get_domain("bosses").get("targeting", {})
	assert_float(float(boss.get("damage_threat_bonus", 0.0))).is_greater(0.0)
	assert_float(float(boss.get("switch_margin", 0.0))).is_greater_equal(2.0)
	assert_float(float(boss.get("switch_cooldown", 0.0))).is_greater_equal(2.0)
	assert_array(boss.get("lock_states", [])).contains(["WINDUP", "ACTIVE"])
	var elite: Dictionary = (GameData.get_domain("enemies")["elite"] as Dictionary).get("targeting", {})
	assert_float(float(elite.get("damage_threat_bonus", 0.0))).is_greater(0.0)
