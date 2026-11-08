extends GdUnitTestSuite
## Couvre : ADR-0007 — `Rng.stream` refuse les appels qui ne viennent pas du serveur.

const Rng := preload("res://src/core/rng.gd")


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func test_server_can_draw() -> void:
	Rng.authority_override = 1
	Rng.begin_match(42)
	assert_object(Rng.stream("combat")).is_not_null()


func test_client_is_refused() -> void:
	Rng.begin_match(42)
	Rng.authority_override = 0
	assert_object(Rng.stream("combat")).is_null()
	assert_bool(Rng.is_authority()).is_false()


func test_offline_solo_peer_is_server() -> void:
	Rng.authority_override = -1
	assert_bool(Rng.is_authority()).is_true()
