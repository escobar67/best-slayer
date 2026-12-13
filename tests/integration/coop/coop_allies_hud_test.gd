extends GdUnitTestSuite
## Plan multijoueur E22 : portraits des alliés en haut à droite (héros, vie, niveau, offres, à terre + délai) et nom de
## chaque allié au-dessus de son héros, à sa couleur de joueur (GDD HUD de combat R1, GDD Multijoueur PVE L5 et offres
## 14). Vraie arène, 2 héros (local en emplacement 1) ; rien en solo.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const HudAlliesScript := preload("res://src/ui/hud_allies.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start(players: Array, team_mode: String, count: int) -> void:
	fixture.call("begin", players, team_mode)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, count)


func _allies() -> Control:
	for c in arena.find_children("*", "Control", true, false):
		if c.get_script() == HudAlliesScript:
			return c as Control
	return null


func test_ally_portrait_shows_hero_level_life_and_a_name_above_the_ally() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop", 2)
	var allies := _allies()
	assert_object(allies).is_not_null()
	var ally := server.call("hero_in_slot", 2) as Node3D
	# Act
	allies.call("refresh")
	# Assert : un portrait (J2), pas de portrait pour le joueur local
	assert_bool(allies.visible).is_true()
	var card := allies.get_node_or_null("Ally2") as Control
	assert_object(card).is_not_null()
	assert_object(allies.get_node_or_null("Ally1")).is_null()
	var title := card.find_child("Name", true, false) as Label
	assert_str(title.text).is_equal(tr("hud.ally.name").format({"slot": 2, "hero": "Brèche"}))
	assert_object(title.get_theme_color("font_color")).is_equal(PlayerColors.of(2, GameData.get_domain("arena_waves")))
	assert_str((card.find_child("Level", true, false) as Label).text).is_equal(tr("hud.ally.level").format({"level": 1}))
	assert_float((card.find_child("Health", true, false) as ProgressBar).value).is_equal_approx(1.0, 0.001)
	assert_bool((card.find_child("Offers", true, false) as Label).visible).is_false()
	assert_bool((card.find_child("State", true, false) as Label).visible).is_false()
	# Nom au-dessus de l'allié, à sa couleur, et rien au-dessus du héros local
	var tag := ally.get_node_or_null("AllyTag") as Label3D
	assert_object(tag).is_not_null()
	assert_object(tag.modulate).is_equal(PlayerColors.of(2, GameData.get_domain("arena_waves")))
	assert_object((server.call("hero_in_slot", 1) as Node).get_node_or_null("AllyTag")).is_null()


func test_downed_ally_shows_its_delay_on_the_portrait() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop", 2)
	var allies := _allies()
	# Act : l'allié tombe
	(server.call("hero_in_slot", 2) as Node).call("_die")
	await get_tree().process_frame
	allies.call("refresh")
	# Assert
	var card := allies.get_node("Ally2") as Control
	var state := card.find_child("State", true, false) as Label
	assert_bool(state.visible).is_true()
	assert_str(state.text).contains(tr("hud.ally.down").get_slice("{", 0))
	assert_float((card.find_child("Health", true, false) as ProgressBar).value).is_equal(0.0)


func test_ally_with_pending_offers_shows_a_gold_diamond() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop", 2)
	var allies := _allies()
	# Act : l'hôte lit 2 offres en attente pour J2 (team_info)
	var info: Dictionary = server.call("team_info")
	allies.set("server", null)
	var fake := TeamProbe.new(server, {2: {"level": int(info[2]["level"]), "offers": 2}})
	add_child(fake)
	allies.set("server", fake)
	allies.call("refresh")
	# Assert
	var offers := allies.get_node("Ally2").find_child("Offers", true, false) as Label
	assert_bool(offers.visible).is_true()
	assert_str(offers.text).is_equal(tr("hud.ally.offers").format({"count": 2}))
	fake.queue_free()


func test_nothing_in_solo() -> void:
	# Arrange
	await _start([{"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false}], "solo", 1)
	var allies := _allies()
	# Act
	allies.call("refresh")
	# Assert : aucun portrait. Depuis le chantier « voir son héros dans la mêlée » (2026-11-23), le héros local est
	# cerné en solo aussi (src/vfx/hero_readability.gd), à la couleur J1, et non plus laissé sans contour.
	assert_bool(allies.visible).is_false()
	assert_int(allies.get_child_count()).is_equal(0)
	for i in 8:
		await get_tree().process_frame
	var waves: Dictionary = GameData.get_domain("arena_waves")
	for m: BaseMaterial3D in (server.call("hero_in_slot", 1) as Node).get("_model_mats"):
		assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)
		# Teinte du joueur ; l'opacité est adoucie par feedback.json > hero_readability.outline_alpha (2026-11-23)
		assert_object(Color(m.stencil_color, 1.0)).is_equal(PlayerColors.of(1, waves))


## Matériaux du modèle de `hero` (ceux que `PaintedLook.stylize` a dupliqués pour lui).
func _model_mats(hero: Node) -> Array:
	return hero.get("_model_mats")


func test_every_hero_gets_an_outline_of_its_player_colour_in_coop() -> void:
	# Arrange : deux héros, le local en J1
	await _start(Fixture.party(1, 1, false), "coop", 2)
	var allies := _allies()
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var thickness := float((waves["player_outline"] as Dictionary)["thickness"])
	# Act
	allies.call("refresh")
	# Assert : contour sur chaque matériau du modèle de chaque héros (le sien compris), à sa couleur
	for slot in [1, 2]:
		var mats := _model_mats(server.call("hero_in_slot", slot) as Node)
		assert_bool(mats.is_empty()).is_false()
		for m: BaseMaterial3D in mats:
			assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)
			# Teinte du joueur ; opacité adoucie par feedback.json > hero_readability.outline_alpha (2026-11-23)
			assert_object(Color(m.stencil_color, 1.0)).is_equal(PlayerColors.of(slot, waves))
			assert_float(m.stencil_outline_thickness).is_equal_approx(thickness, 0.0001)
	# Les deux héros ne partagent aucun matériau (le contour de l'un ne colore pas l'autre)
	var shared := _model_mats(server.call("hero_in_slot", 1) as Node).filter(func(m: Variant) -> bool:
		return _model_mats(server.call("hero_in_slot", 2) as Node).has(m))
	assert_array(shared).is_empty()


## Serveur de lecture : celui de la partie, avec d'autres offres en attente (le HUD ne fait que lire).
class TeamProbe extends Node:
	var inner: Node
	var team: Dictionary

	func _init(p_inner: Node, p_team: Dictionary) -> void:
		inner = p_inner
		team = p_team

	func heroes() -> Array:
		return inner.call("heroes")

	func is_solo() -> bool:
		return false

	func downed() -> Array:
		return inner.call("downed")

	func team_info() -> Dictionary:
		return team
