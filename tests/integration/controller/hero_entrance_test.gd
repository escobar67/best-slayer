extends GdUnitTestSuite
## Arrivée, mort et relève jouées par le squelette (refonte du 2026-11-25, retours de Juan David : « le personnage
## s'aplatit en 2D sur le sol », « il s'écrase et rebondit »). Pour chaque héros : clips cités présents dans son lecteur,
## clips cuits sans piste d'échelle, corps jamais mis à l'échelle à la mort, à la relève ni dans une réplique.

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const HEROES := ["fantassin", "severe", "breche", "demain_9"]


func _hero(id: String) -> Node:
	var p: Node = auto_free((load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate())
	p.set("is_local", false)
	p.set("use_roster_selection", false)
	p.set("hero_id", id)
	add_child(p)
	return p


func _clips_in(value: Variant, out: Array) -> void:
	if value is Dictionary:
		var d := value as Dictionary
		if d.has("clip"):
			out.append(str(d["clip"]))
		if d.has("proc"):
			out.append("proc/" + str(d["proc"]))
		for k: Variant in d:
			_clips_in(d[k], out)
	elif value is Array:
		for v: Variant in value:
			_clips_in(v, out)


func test_every_clip_named_in_the_data_exists_in_the_hero_player() -> void:
	for id: String in HEROES:
		var p := _hero(id)
		await get_tree().process_frame
		var ent := p.get_node("HeroEntrance")
		var ap: AnimationPlayer = ent.get("_animator").call("anim_player")
		var clips := []
		_clips_in((p.get("hero") as Dictionary)["entrance"], clips)
		assert_bool(clips.is_empty()).is_false()
		for clip: String in clips:
			assert_bool(ap.has_animation(clip)).override_failure_message("%s : clip absent %s" % [id, clip]).is_true()


func test_baked_sequences_last_their_data_length_and_have_no_scale_track() -> void:
	for id: String in HEROES:
		var p := _hero(id)
		await get_tree().process_frame
		var ent := p.get_node("HeroEntrance")
		var ap: AnimationPlayer = ent.get("_animator").call("anim_player")
		for phase: String in Rules.PHASES:
			assert_bool(bool(ent.call("play", phase))).override_failure_message("%s %s" % [id, phase]).is_true()
			var anim := ap.get_animation("seq/" + phase)
			assert_float(anim.length).is_equal_approx(float(ent.call("length_of", phase)), 0.001)
			for t in anim.get_track_count():
				assert_int(anim.track_get_type(t)).is_not_equal(Animation.TYPE_SCALE_3D)
			ent.call("stop")


func test_death_keeps_body_scale_and_plays_the_death_clip_until_respawn() -> void:
	for id: String in HEROES:
		var p := _hero(id)
		await get_tree().process_frame
		var body := p.get_node("Body") as Node3D
		var ent := p.get_node("HeroEntrance")
		p.call("_die")
		var ap: AnimationPlayer = ent.get("_animator").call("anim_player")
		assert_str(ap.current_animation).is_equal("seq/death")
		ent.call("seek", 99.0)
		await get_tree().process_frame
		await get_tree().process_frame
		assert_vector(body.scale).override_failure_message("%s : corps aplati" % id).is_equal(Vector3.ONE)
		assert_bool(bool(ent.get("_animator").get("suspended"))).is_true()   # reste couché
		p.call("respawn", (p as Node3D).global_position, 1.0, 0.5)
		assert_str(str(ent.call("current_phase"))).is_equal("revive")
		assert_vector(body.scale).is_equal(Vector3.ONE)


func test_revive_ends_with_the_animator_back_and_body_in_place() -> void:
	var p := _hero("breche")
	await get_tree().process_frame
	var ent := p.get_node("HeroEntrance")
	p.call("_die")
	p.call("respawn", (p as Node3D).global_position, 1.0, 0.5)
	await get_tree().create_timer(float(ent.call("length_of", "revive")) + 0.4).timeout
	await get_tree().process_frame
	assert_bool(bool(ent.call("is_playing"))).is_false()
	assert_bool(bool(ent.get("_animator").get("suspended"))).is_false()
	assert_vector((p.get_node("Body") as Node3D).position).is_equal(Vector3.ZERO)


func test_replica_death_is_not_flattened() -> void:
	var p := _hero("fantassin")
	p.set("replica", true)
	await get_tree().process_frame
	p.call("apply_replica_state", 0.0, 100.0, true)
	assert_vector((p.get_node("Body") as Node3D).scale).is_equal(Vector3.ONE)
	assert_str(str(p.get_node("HeroEntrance").call("current_phase"))).is_equal("death")
	p.call("apply_replica_state", 50.0, 100.0, false)
	assert_str(str(p.get_node("HeroEntrance").call("current_phase"))).is_equal("revive")


## Audit du 2026-11-30 : l'arrivée de Brèche a un effet à l'instant 0 ; lancé depuis `play` pendant le `_ready` de
## l'arène, il appelait `add_child()` sur un nœud occupé (erreurs moteur, effet perdu). Il part à la première image.
func test_arrival_effect_at_time_zero_fires_on_the_first_frame_not_inside_play() -> void:
	# Arrange
	var p := _hero("breche")
	await get_tree().process_frame
	var ent := p.get_node("HeroEntrance")
	var events: Array = Rules.resolve((p.get("hero") as Dictionary)["entrance"], "arrival").get("fx", [])
	assert_float(float((events[0] as Dictionary).get("at", 1.0))).is_equal(0.0)
	# Act
	assert_bool(bool(ent.call("play", "arrival"))).is_true()
	var fired_in_play := (ent.get("_fired") as Dictionary).size()
	await get_tree().process_frame
	# Assert
	assert_int(fired_in_play).is_equal(0)
	assert_bool((ent.get("_fired") as Dictionary).has(0)).is_true()
	ent.call("stop")
