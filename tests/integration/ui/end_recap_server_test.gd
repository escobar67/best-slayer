extends GdUnitTestSuite
## Récapitulatif de fin de partie (2026-12-02) : le serveur de partie compte les dégâts de chaque joueur par étiquette
## de coup, la reprise d'une partie suspendue les garde, et l'écran de fin affiche le bloc à droite du bilan.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const EndScreen := preload("res://src/ui/hud_end_screen.gd")
const Recap := preload("res://src/ui/end_recap_model.gd")

var fixture: RefCounted
var root: Node3D
var server: Node
var heroes: Array[Node3D] = []


func before_test() -> void:
	fixture = Fixture.new()
	heroes.clear()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame
	fixture.call("end")


## Deux héros (emplacements 1 et 2) et un serveur de partie coop démarré.
func _bench() -> void:
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	root = Node3D.new()
	add_child(root)
	for i in 2:
		var h := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
		h.set("use_roster_selection", false)
		h.set("hero_id", "fantassin")
		h.set("is_local", i == 0)
		h.set("slot", i + 1)
		h.name = "Hero%d" % (i + 1)
		root.add_child(h)
		h.global_position = Vector3(4.0 * i, 0.1, 0.0)
		heroes.append(h)
	await get_tree().physics_frame
	server = MatchServerScript.new()
	server.name = "MatchServer"
	root.add_child(server)
	server.set_physics_process(false)
	server.call("start", "complete", DifficultyRules.apply(GameData.get_domain("arena_waves"), "normal"), Fixture.SEED, "coop")


func _hit(source: Node, tag: String, dealt: int, team := "hero") -> void:
	var packet: RefCounted = DamagePacket.make(float(dealt), Vector3.ZERO)
	packet.set("team", team)
	packet.set("source", source)
	packet.set("tag", tag)
	packet.set("final_damage", dealt)
	var target := Node3D.new()   # faux ennemi : le serveur ne lit que le paquet
	target.add_to_group("enemy")
	root.add_child(target)
	Combat.events().hit_landed.emit(packet, target)


func test_damage_is_counted_per_player_and_per_hit_tag() -> void:
	# Arrange
	await _bench()
	# Act
	_hit(heroes[0], "combo", 10)
	_hit(heroes[0], "combo", 15)
	_hit(heroes[0], "blade", 30)
	_hit(heroes[1], "finisher", 40)
	_hit(null, "trap", 99)                     # source inconnue : total d'équipe seulement
	_hit(heroes[0], "combo", 50, "enemy")      # coup d'ennemi : jamais compté
	# Assert
	assert_dict(server.call("damage_sources", 1) as Dictionary).is_equal({"combo": 25, "blade": 30})
	assert_dict(server.call("damage_sources", 2) as Dictionary).is_equal({"finisher": 40})
	assert_dict(server.call("damage_sources", 3) as Dictionary).is_empty()
	assert_int(int(server.get("damage_dealt"))).is_equal(25 + 30 + 40 + 99)


func test_a_new_match_starts_from_an_empty_recap() -> void:
	# Arrange
	await _bench()
	_hit(heroes[0], "combo", 10)
	# Act
	server.call("start", "complete", DifficultyRules.apply(GameData.get_domain("arena_waves"), "normal"), Fixture.SEED, "coop")
	# Assert
	assert_dict(server.call("damage_sources", 1) as Dictionary).is_empty()


## Reprise d'une partie suspendue (solo) : la sauvegarde passe par JSON, les nombres reviennent en flottants.
func test_restore_keeps_the_saved_damage_sources() -> void:
	# Arrange
	await _bench()
	var saved: Variant = JSON.parse_string(JSON.stringify({"damage_dealt": 70, "damage_sources": {"combo": 40, "blade": 30}}))
	# Act
	server.call("restore", saved)
	_hit(heroes[0], "combo", 5)
	# Assert
	var sources: Dictionary = server.call("damage_sources", 1)
	assert_int(int(sources["combo"])).is_equal(45)
	assert_int(int(sources["blade"])).is_equal(30)


func test_end_screen_shows_the_recap_next_to_the_summary() -> void:
	# Arrange
	var screen: Control = auto_free(EndScreen.new())
	add_child(screen)
	var hero: Dictionary = GameData.get_domain("hero_fantassin")
	var cfg: Dictionary = GameData.get_domain("hud").get("end_recap", {})
	var picked := [{"id": "gant_surcharge", "name": "Gant de surcharge", "rarity": "rare", "special": "overcharge_chain"}]
	var recap := Recap.build({"combo": 300, "blade": 200, "chain": 100}, cfg, hero, picked)
	# Act
	screen.call("show_recap", recap, Color.CYAN, GameData.get_domain("loot_items").get("rarities", {}), cfg)
	# Assert
	var panel: Control = screen.get("recap_panel")
	assert_bool(panel.visible).is_true()
	var rows: Array = (panel.get("sources_box") as Node).get_children()
	assert_int(rows.size()).is_equal(3)
	assert_str(((rows[0] as Node).get_child(0) as Label).text).is_equal(str(hero["attack"]["name"]))
	assert_float(((rows[0] as Node).get_child(1) as ProgressBar).value).is_equal_approx(0.5, 0.001)
	assert_str(((rows[0] as Node).get_child(2) as Label).text).is_equal("50 %")
	assert_str(((rows[2] as Node).get_child(0) as Label).text).is_equal("Gant de surcharge (objet)")
	# Rareté écrite en toutes lettres à côté du nom (lecture sans la couleur)
	# Carte d'objet (écran refait le 2026-12-10) : [emblème, textes (rareté, nom, raison), part des dégâts]
	var card_row := (panel.get("items_box") as Node).get_child(0).get_child(0)
	var texts := card_row.get_child(1)
	assert_str((texts.get_child(0) as Label).text).is_equal("RARE")
	assert_str((texts.get_child(1) as Label).text).is_equal("Gant de surcharge")
	assert_object((card_row.get_child(0).get_child(0) as TextureRect).texture).is_not_null()
	assert_int((panel.get("items_box") as Node).get_child_count()).is_equal(1)


func test_end_screen_keeps_the_recap_hidden_without_damage() -> void:
	# Arrange
	var screen: Control = auto_free(EndScreen.new())
	add_child(screen)
	# Act
	screen.call("show_recap", Recap.build({}, {}, {}, []), Color.CYAN, {}, {})
	# Assert
	assert_bool((screen.get("recap_panel") as Control).visible).is_false()


# --- Vraie arène : chemin HUD → écran de fin, et reprise d'une partie suspendue ---------------------------

var arena: Node


func _open_arena() -> Node3D:
	MatchSettings.mutators = "off"
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	return get_tree().get_first_node_in_group("player") as Node3D


func _close_arena() -> void:
	MatchSettings.resume = {}
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")


func _arena_hit(hero: Node, tag: String, dealt: int) -> void:
	var packet: RefCounted = DamagePacket.make(float(dealt), Vector3.ZERO)
	packet.set("team", "hero")
	packet.set("source", hero)
	packet.set("tag", tag)
	packet.set("final_damage", dealt)
	var target := Node3D.new()
	target.add_to_group("enemy")
	arena.add_child(target)
	Combat.events().hit_landed.emit(packet, target)


## Fin de partie réelle (serveur) : le HUD lit les dégâts du héros local et les nomme d'après SON kit.
func test_real_match_end_shows_the_local_hero_recap() -> void:
	# Arrange
	var hero := await _open_arena()
	var kit: Dictionary = GameData.get_domain("hero_" + str(hero.get("hero_id")))
	_arena_hit(hero, "blade", 300)
	_arena_hit(hero, "combo", 100)
	# Act
	arena.get_node("MatchServer").call("win")
	await get_tree().process_frame
	# Assert
	var screen: Control = arena.get_node("HUD").get("end_screen")
	var panel: Control = screen.get("recap_panel")
	assert_bool(panel.visible).is_true()
	var first: Node = (panel.get("sources_box") as Node).get_child(0)
	assert_str((first.get_child(0) as Label).text).is_equal(Recap.piece_label("skill", kit))
	assert_str((first.get_child(2) as Label).text).is_equal("75 %")
	await _close_arena()


## Suspension puis reprise (sauvegarde JSON du profil) : la répartition d'avant la pause est gardée.
func test_suspend_and_resume_keep_the_damage_sources() -> void:
	# Arrange
	var hero := await _open_arena()
	var waves: Node = arena.get_node("WaveManager")
	_arena_hit(hero, "combo", 120)
	_arena_hit(hero, "blade", 80)
	waves.current_wave = 2
	waves.call("_enter", waves.Phase.BREAK)
	# Act
	assert_bool(waves.call("suspend")).is_true()
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	get_tree().paused = false
	MatchSettings.resume = saved
	hero = await _open_arena()
	await get_tree().physics_frame
	# Assert
	var sources: Dictionary = arena.get_node("MatchServer").call("damage_sources", 1)
	assert_int(int(sources.get("combo", 0))).is_equal(120)
	assert_int(int(sources.get("blade", 0))).is_equal(80)
	await _close_arena()
