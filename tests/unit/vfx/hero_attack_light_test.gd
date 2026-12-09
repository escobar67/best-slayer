extends GdUnitTestSuite
## Lumière des attaques des héros (fil « Corriger la lumière des attaques », 2026-12-08). Règle de Juan David : la
## lumière vient de ce qui se passe à l'écran (impact, zone, trajectoire), jamais du héros ni de son arme.
## Présentation seulement : ces tests verrouillent où naissent les lumières, pas le rendu.

const HeroLight := preload("res://src/vfx/hero_light.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D


func before_test() -> void:
	_root = auto_free(Node3D.new())
	add_child(_root)


func _lights() -> Array[Node]:
	return _root.find_children("*", "OmniLight3D", true, false)


# --- Réglages -----------------------------------------------------------------------------------------------------

func test_hero_light_settings_exist_and_keep_the_hero_dark() -> void:
	var c := HeroLight.cfg()
	assert_bool(c.is_empty()).is_false()
	assert_bool(bool(c.get("body_flash_on_ultimate", true))).is_false()
	assert_bool(bool(c.get("body_flash_on_catch", true))).is_false()
	assert_float(float(c.get("weapon_emission_mix", 1.0))).is_less(0.5)
	assert_float(float(c.get("weapon_aura_mix", 1.0))).is_less(0.5)


func test_weapon_emission_keeps_only_a_share_of_the_rise() -> void:
	# Arrange : repos 3, ancien pic 5
	var c := {"weapon_emission_mix": 0.15}
	# Act / Assert
	assert_float(HeroLight.weapon_emission(c, 3.0, 5.0)).is_equal_approx(3.3, 0.001)
	# Un pic sous le repos ne fait jamais baisser l'arme
	assert_float(HeroLight.weapon_emission(c, 3.0, 1.0)).is_equal_approx(3.0, 0.001)
	# mix 1 = ancienne flambée
	assert_float(HeroLight.weapon_emission({"weapon_emission_mix": 1.0}, 3.0, 5.8)).is_equal_approx(5.8, 0.001)


func test_aura_peak_keeps_only_a_share_of_the_rise() -> void:
	assert_float(HeroLight.aura_peak({"weapon_aura_mix": 0.25}, 3.0)).is_equal_approx(1.5, 0.001)
	assert_float(HeroLight.aura_peak({}, 2.6)).is_equal_approx(2.6, 0.001)
	assert_float(HeroLight.aura_peak({"weapon_aura_mix": 0.25}, 0.5)).is_equal_approx(1.0, 0.001)


# --- Héros et armes : plus de lumière sans coup -------------------------------------------------------------------

func test_severe_cast_flick_lights_nothing_at_her_hand() -> void:
	SevereFx.cast_flick(_root, Vector3(0, 1.25, 0), Vector3.FORWARD, true)
	assert_int(_lights().size()).is_equal(0)


func test_fantassin_full_charge_does_not_light_the_sword() -> void:
	FantassinFx.charge_pulse(_root, Vector3(0.3, 1.4, 0), 1.0, true)
	assert_int(_lights().size()).is_equal(0)


func test_fantassin_blade_catch_does_not_light_the_hero() -> void:
	FantassinFx.blade_catch(_root, Vector3(0, 1.2, 0))
	assert_int(_lights().size()).is_equal(0)


func test_breche_full_charge_does_not_light_her_chest() -> void:
	BrecheFx.charge_pulse(_root, Vector3.ZERO, 1.0, true)
	assert_int(_lights().size()).is_equal(0)


# --- Les lumières qui restent naissent dans l'effet ---------------------------------------------------------------

func test_crown_release_light_sits_in_the_fire_fan_in_front_of_her() -> void:
	SevereFx.crown_release(_root, Vector3.ZERO, Vector3.FORWARD, 40.0)
	var lights := _lights()
	assert_int(lights.size()).is_greater(0)
	for l: Node in lights:
		var p := (l as Node3D).global_position
		# Devant elle (au moins 1 m dans l'axe), pas sur son buste
		assert_float(p.dot(Vector3.FORWARD)).is_greater(1.0)


func test_fan_release_light_sits_in_the_fan_not_in_her_hand() -> void:
	var hand := Vector3(0, 1.2, 0)
	var dirs: Array[Vector3] = [Vector3.FORWARD.rotated(Vector3.UP, 0.3), Vector3.FORWARD, Vector3.FORWARD.rotated(Vector3.UP, -0.3)]
	SevereFx.fan_release(_root, hand, dirs, 1.0)
	var lights := _lights()
	assert_int(lights.size()).is_greater(0)
	for l: Node in lights:
		var p := (l as Node3D).global_position
		assert_float((p - hand).dot(Vector3.FORWARD)).is_greater(0.5)


func test_breche_citadel_windup_does_not_light_her() -> void:
	# Rendu AAA (par défaut) : les arcs tournent autour d'elle, aucune lumière tant que la vague n'est pas partie
	BrecheFx.citadel_windup(_root, Vector3.ZERO, 0.3, Vector3.FORWARD)
	assert_int(_lights().size()).is_equal(0)


func test_fantassin_ult_windup_does_not_light_him() -> void:
	FantassinFx.ult_windup(_root, Vector3.ZERO, 4, 1.6, 0.3, BoxMesh.new(), StandardMaterial3D.new())
	assert_int(_lights().size()).is_equal(0)


# --- Trajectoire : l'éclat de feu porte sa lumière -----------------------------------------------------------------

func test_bolt_light_follows_the_bolt_and_is_capped() -> void:
	var cap := int((HeroLight.cfg().get("bolt_light", {}) as Dictionary).get("max", 4))
	var start := HeroLight.bolt_lights_alive()
	var made := 0
	for i in cap + 3:
		var bolt := Node3D.new()
		_root.add_child(bolt)
		if HeroLight.attach_bolt_light(bolt, SevereFx.FIRE) != null:
			made += 1
			assert_object(bolt.get_node_or_null("LumiereEclat")).is_not_null()
	# Plafond respecté, et au moins un éclat éclairé si la place le permet
	assert_int(start + made).is_less_equal(cap)
	if start < cap:
		assert_int(made).is_greater(0)
	# Les lumières s'éteignent avec leur éclat
	for c in _root.get_children():
		c.free()
	assert_int(HeroLight.bolt_lights_alive()).is_equal(start)
