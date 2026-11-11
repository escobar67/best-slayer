extends GdUnitTestSuite
## Le modèle animé du Fantassin est chargé et ses 10 clips sont disponibles.

func test_model_has_all_clips() -> void:
	var p: Node = auto_free((load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate())
	p.set("is_local", false)
	add_child(p)
	await get_tree().process_frame
	var animator := p.get_node("HeroAnimator")
	var ap: AnimationPlayer = animator.get("player")
	assert_object(ap).is_not_null()
	for clip in ["idle", "run", "attack_1", "attack_2", "attack_3", "throw", "dash", "jump", "hit", "death", "quaternius/ultimate"]:
		assert_bool(ap.has_animation(clip)).override_failure_message("clip manquant : " + clip).is_true()
	await get_tree().process_frame
	assert_bool(ap.is_playing()).is_true()
