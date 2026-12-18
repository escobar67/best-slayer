extends GdUnitTestSuite
## Barres de vie des monstres du Débordement (juge visuel PvP du 2026-12-16 : « barre ennemie » rouge ou rose ; DA :
## rouge réservé au corps à corps) : monstre des vagues = ivoire éteint (`pvp.json > enemy_bar > fill`), envoi = couleur
## relative de l'équipe qui l'envoie (`colors`), jamais une teinte rouge.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Horloge hors Brèche (1:40) : partie calme.
const CLOCK_CALM := 100.0
## Attente maximale de la sortie d'un monstre (ticks : 5 s).
const SPAWN_TICKS := 300
const FAUCHEUR := {"type": "faucheur", "elite": false, "affix": ""}
## Teinte (0..1) au-dessous ou au-dessus de laquelle une couleur saturée se lit rouge (≈ ±25° autour de 0).
const RED_HUE_SPAN := 0.07
## Saturation au-delà de laquelle une teinte compte comme couleur (et non comme un gris).
const COLORED := 0.3

var arena: Node
var fixture: RefCounted


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


func _start() -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", CLOCK_CALM)
	add_child(arena)
	await Fixture.wait_heroes(get_tree(), arena.get_node("MatchServer"), 4)
	await get_tree().physics_frame
	return arena.get_node("DebordementDirector")


func _spawn(director: Node, entry: Dictionary) -> Node:
	var before := get_tree().get_nodes_in_group("enemy")
	var drill := Rules.fanal_pos(str(entry["_zone"]), director.get("layout"))
	(director.get("wave_manager") as Node).call("spawn_pvp", entry, Vector3(drill.x * 0.6, 0.1, 0.0))
	for i in SPAWN_TICKS:   # le monstre sort après sa lueur d'arrivée (`marker_time`)
		await get_tree().physics_frame
		for e: Node in get_tree().get_nodes_in_group("enemy"):
			if not before.has(e):
				return e
	return null


func _is_red(c: Color) -> bool:
	return c.s > COLORED and (c.h < RED_HUE_SPAN or c.h > 1.0 - RED_HUE_SPAN)


func test_wave_monster_bar_is_neutral_and_never_red() -> void:
	var director: Node = await _start()
	director.set("auto_send_teams", [] as Array[String])
	var entry := FAUCHEUR.duplicate()
	entry["_zone"] = "bleu"
	var enemy := await _spawn(director, entry)
	assert_object(enemy).is_not_null()
	var colors: Dictionary = enemy.get_node("HealthBar3D").call("colors")
	var cfg: Dictionary = ((GameData.get_domain("pvp")["modes"] as Dictionary)["debordement"] as Dictionary)["enemy_bar"]
	assert_that(colors["fill"]).is_equal(Color(str(cfg["fill"])))
	for key: String in ["fill", "trail", "empty"]:
		assert_bool(_is_red(colors[key])).override_failure_message("%s rouge" % key).is_false()


func test_sent_monster_bar_wears_the_sender_team_colour() -> void:
	var director: Node = await _start()
	director.set("auto_send_teams", [] as Array[String])
	var mine := str(director.call("local_team_now"))
	var theirs := Rules.other(mine)
	var entry := FAUCHEUR.duplicate()
	entry["_zone"] = mine
	entry["_sent_by"] = theirs
	var enemy := await _spawn(director, entry)
	assert_object(enemy).is_not_null()
	var fill: Color = (enemy.get_node("HealthBar3D").call("colors") as Dictionary)["fill"]
	assert_that(fill).is_equal(Color(str(director.call("team_color", theirs))))
	assert_bool(_is_red(fill)).is_false()
