extends GdUnitTestSuite
## Préparation d'attaque (rendu AAA du 2026-12-07) : seul le liseré prend la couleur du télégraphe. Le moindre éclat du
## corps (0,015 × éclat 4 = 0,06 d'émission rouge) dépassait l'albédo peint dans la pénombre des arènes : Faucheurs et
## Tank viraient au rouge uni et leur détail disparaissait.

const ENEMY := "res://src/gameplay/enemies/enemy.tscn"


func test_winding_up_lights_only_the_rim_not_the_painted_body() -> void:
	# Arrange
	var e := (load(ENEMY) as PackedScene).instantiate() as Node3D
	add_child(e)
	auto_free(e)
	e.set_physics_process(false)
	await get_tree().process_frame
	# Act
	e.call("set_glow", 4.0)
	# Assert : corps sans émission, liseré branché sur chaque matériau du modèle
	for m: BaseMaterial3D in e.get("_model_mats"):
		assert_float(m.emission_energy_multiplier).is_equal(0.0)
		assert_object(m.next_pass).is_not_null()
