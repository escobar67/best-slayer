extends GdUnitTestSuite
## Audit du 2026-12-04, point 76 : en partie locale (coop sur un PC, héros créés avant `MatchServer.start`), le relief
## de l'arène doit venir de la graine de la PARTIE, jamais de la graine de présentation laissée dans `Rng` par le hub
## (`hub.gd`, 20261108). Même graine de partie ⇒ même relief quelle que soit la graine du hub ; deux graines ⇒ deux reliefs.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
## Graines de présentation laissées dans Rng avant le chargement (celle du hub, puis une autre).
const HUB_SEED := 20261108
const OTHER_PRESENTATION_SEED := 20261110
const MATCH_SEED_A := 20261204
const MATCH_SEED_B := 20261205

var fixture: RefCounted
var arena: Node


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	get_tree().paused = false
	await _close_arena()
	fixture.call("end")


## Charge l'arène en coop locale (un héros + un bot) avec `match_seed`, après que `presentation_seed` a été semée dans
## Rng (hub) ; renvoie la signature du relief construit au chargement.
func _relief_after_launch(presentation_seed: int, match_seed: int) -> String:
	await _close_arena()
	fixture.call("end")
	fixture.call("begin", Fixture.party(1, 1, true), "coop")
	MatchSettings.seed = match_seed
	Rng.begin_match(presentation_seed)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var relief := ArenaLayout.signature(arena.get_node("Terrain").get("layout"))   # relief construit au chargement
	await Fixture.wait_heroes(get_tree(), arena.get_node("MatchServer"), 2)   # partie démarrée avant de la refermer
	return relief


func _close_arena() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	await get_tree().process_frame


func _expected(match_seed: int) -> String:
	var cfg: Dictionary = GameData.get_domain("arena_layout")
	return ArenaLayout.signature(ArenaLayout.generate(ArenaLayout.arena_seed(match_seed), cfg))


func test_local_coop_relief_comes_from_match_seed_not_hub_seed() -> void:
	var relief := await _relief_after_launch(HUB_SEED, MATCH_SEED_A)
	assert_str(relief).is_equal(_expected(MATCH_SEED_A))


func test_same_match_seed_same_relief_whatever_hub_seed() -> void:
	var first := await _relief_after_launch(HUB_SEED, MATCH_SEED_A)
	var second := await _relief_after_launch(OTHER_PRESENTATION_SEED, MATCH_SEED_A)
	assert_str(second).is_equal(first)


func test_two_match_seeds_two_reliefs() -> void:
	var first := await _relief_after_launch(HUB_SEED, MATCH_SEED_A)
	var second := await _relief_after_launch(HUB_SEED, MATCH_SEED_B)
	assert_str(second).is_not_equal(first)
