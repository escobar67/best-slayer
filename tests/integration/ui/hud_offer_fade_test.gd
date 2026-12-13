extends GdUnitTestSuite
## Régression audit point 42 : le HUD de combat (texte et icônes) transparaissait sous l'écran d'amélioration
## (« Niveau 1 » sous « NIVEAU 2 ! », la liste d'objets sur l'aide). Il s'efface en fondu à l'ouverture de l'écran et
## revient à sa fermeture, en solo (jeu en pause) comme en coop (bande, sans pause).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const LevelUpUI := preload("res://src/ui/levelup_ui.gd")
const Rng := preload("res://src/core/rng.gd")

## Attente au-delà des fondus de hud.json > offer_screen (secondes, horloge réelle, pause comprise).
const FADE_WAIT_S := 0.8

var fixture: RefCounted
var arena: Node
var hud: CanvasLayer
var ui: Node
var player: Node


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	if fixture != null:
		fixture.call("end")
		fixture = null


func _start_solo() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	_bind()


func _start_coop() -> void:
	fixture = Fixture.new()
	var players: Array = Fixture.party(1, 1, false)
	fixture.call("begin", players, "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	await Fixture.wait_heroes(get_tree(), arena.get_node("MatchServer"), players.size())
	await get_tree().process_frame
	_bind()


func _bind() -> void:
	hud = arena.get_node("HUD") as CanvasLayer
	ui = arena.get_node("LevelUpUI")
	player = arena.get_node("Player")


func _settle() -> void:
	await get_tree().create_timer(FADE_WAIT_S, true).timeout
	await get_tree().process_frame


## Opacités des éléments visés : racine (icônes, objets, alertes) et textes posés hors de la racine.
func _alphas() -> Array[float]:
	var out: Array[float] = []
	for c: CanvasItem in [hud.get("root"), hud.get("level_label"), hud.get("items_label"), hud.get("wave_label"),
			hud.get("kills_label"), hud.get("health_bar"), hud.get("xp_bar")]:
		out.append(c.modulate.a)
	return out


func test_solo_offer_fades_hud_out_and_choice_brings_it_back() -> void:
	# Arrange
	await _start_solo()
	await _settle()
	var before := _alphas()
	assert_float(before[0]).is_greater(0.4)
	# Act : montée de niveau, écran ouvert (jeu en pause)
	player.emit_signal("leveled_up", 2)
	await _settle()
	# Assert : texte et icônes du HUD effacés
	assert_bool(bool(ui.call("is_offer_open"))).is_true()
	for a in _alphas():
		assert_float(a).is_equal_approx(0.0, 0.01)
	# Act : choix d'une carte, l'écran se ferme
	ui.set("_is_unlocked", true)
	ui.call("_pick", 0)
	await _settle()
	# Assert : le HUD revient à son opacité d'avant
	assert_bool(bool(ui.call("is_offer_open"))).is_false()
	var after := _alphas()
	for i in after.size():
		assert_float(after[i]).is_equal_approx(before[i], 0.01)


func test_coop_band_fades_hud_without_pause_and_escape_restores_it() -> void:
	# Arrange
	await _start_coop()
	player.call("add_xp", int(player.call("xp_needed")))
	await _settle()
	var before := _alphas()
	var ev := InputEventAction.new()
	ev.action = LevelUpUI.open_action()
	ev.pressed = true
	# Act : bande ouverte, sans pause
	ui.call("_input", ev)
	await _settle()
	# Assert
	assert_bool(bool(ui.get("_band"))).is_true()
	assert_bool(get_tree().paused).is_false()
	for a in _alphas():
		assert_float(a).is_equal_approx(0.0, 0.01)
	# Act : Échap remet l'offre en réserve
	var cancel := InputEventAction.new()
	cancel.action = &"ui_cancel"
	cancel.pressed = true
	ui.call("_input", cancel)
	await _settle()
	# Assert
	assert_bool(bool(ui.get("_open"))).is_false()
	var after := _alphas()
	for i in after.size():
		assert_float(after[i]).is_equal_approx(before[i], 0.01)
