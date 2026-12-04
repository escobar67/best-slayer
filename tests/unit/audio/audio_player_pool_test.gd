extends GdUnitTestSuite
## Audit point 48 : le service audio réutilise ses lecteurs (réservoir borné par `max_voices`) au lieu d'en
## créer un par son.

const AudioServiceScript := preload("res://src/core/audio_service.gd")

const SOUNDS := 200
const BURST := 60
const MAX_VOICES := 48  # limite de voix du projet (assets/data/audio.json)


func _service() -> Node:
	var svc: Node = auto_free(AudioServiceScript.new())
	add_child(svc)
	return svc


func test_two_hundred_sounds_in_a_row_reuse_players() -> void:
	# Arrange
	var svc := _service()
	var stream := AudioStreamWAV.new()
	var ids := {}
	# Act : 200 sons à la suite, 2D et 3D, chacun terminé avant le suivant
	for i in SOUNDS:
		var p: Node = svc._make_player({}, stream, Vector3(i, 0, 0) if i % 2 == 0 else null)
		ids[p.get_instance_id()] = true
		svc._players[i] = p
		svc._stop(i)
	# Assert : un lecteur 2D et un lecteur 3D suffisent, jamais plus que la limite de voix
	assert_int(ids.size()).is_less_equal(2)
	assert_int(ids.size()).is_less_equal(MAX_VOICES)


func test_burst_never_keeps_more_players_than_the_voice_limit() -> void:
	var svc := _service()
	var stream := AudioStreamWAV.new()
	for i in BURST:
		svc._players[i] = svc._make_player({}, stream, Vector3.ZERO)
	for i in BURST:
		svc._stop(i)
	await get_tree().process_frame
	assert_int(svc.get_child_count()).is_less_equal(MAX_VOICES)
