extends GdUnitTestSuite
## Plan multijoueur E07 : corrections « joueur 1 » restantes.
## - Marques de Rouille PAR Fantassin (GDD Héros & compétences CA-12 ; GDD Multijoueur PVE, Edge Cases « Deux
##   Fantassins ») : chacun garde et n'arrache que les siennes, seul le héros local voit les siennes.
## - Une partie coop n'écrit rien dans le profil : ni marqueur de partie en cours, ni statistique solo, ni « or gagné »
##   en attente (GDD Profil R8, `ProfileService.is_solo_mode`).
## - Bilan de fin par joueur : éliminations et dégâts du joueur local, en plus de ceux de l'équipe.
## - Délai de réapparition PVP lu dans les données (`arena_waves.json > pvp_respawn`, GDD Gestion F4).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")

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


## Sol plat et `ids.size()` héros (emplacements 1..n, le premier local). `team_mode` vide : pas de serveur.
func _bench(ids: Array, team_mode := "coop") -> void:
	fixture.call("begin", Fixture.party(1, ids.size() - 1, false), team_mode if team_mode != "" else "coop")
	root = Node3D.new()
	add_child(root)
	var ground := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(80.0, 1.0, 80.0)
	shape.shape = box
	ground.add_child(shape)
	ground.position = Vector3(0.0, -0.5, 0.0)
	root.add_child(ground)
	for i in ids.size():
		var h := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
		h.set("use_roster_selection", false)
		h.set("hero_id", str(ids[i]))
		h.set("is_local", i == 0)
		h.set("slot", i + 1)
		h.name = "Hero%d" % (i + 1)
		root.add_child(h)
		h.global_position = Vector3(4.0 * i, 0.1, 0.0)
		heroes.append(h)
	await get_tree().physics_frame
	if team_mode == "":
		return
	server = MatchServerScript.new()
	server.name = "MatchServer"
	root.add_child(server)
	server.set_physics_process(false)
	var cfg := DifficultyRules.apply(GameData.get_domain("arena_waves"), "normal")
	server.call("start", "complete", cfg, Fixture.SEED, team_mode)


func _enemy() -> Node3D:
	var e := Node3D.new()
	e.name = "Enemy"
	root.add_child(e)
	e.add_to_group("enemy")
	e.global_position = Vector3(0.0, 0.1, -6.0)
	return e


func _marks(enemy: Node, slot: int) -> int:
	var label := enemy.get_node_or_null("RustMarks" if slot <= 1 else "RustMarks%d" % slot)
	return int(label.get("count")) if label != null else 0


# --- Marques de Rouille par héros (CA-12) --------------------------------------------------------------

## A marque un ennemi, la lame de B le touche : les marques de A restent, B ne fait que ses dégâts de base (0 de bonus).
func test_two_fantassins_keep_their_own_rust_marks() -> void:
	# Arrange
	await _bench(["fantassin", "fantassin"], "")
	var enemy := _enemy()
	for i in 3:
		heroes[0].call("_add_rust", enemy)
	# Act
	var bonus_b := float(heroes[1].call("rust_rip", enemy, true))
	# Assert
	assert_float(bonus_b).is_equal(0.0)
	assert_int(_marks(enemy, 1)).is_equal(3)
	# B pose les siennes, A arrache seulement les siennes
	heroes[1].call("_add_rust", enemy)
	var bonus_a := float(heroes[0].call("rust_rip", enemy, false))
	assert_float(bonus_a).is_greater(0.0)
	assert_int(_marks(enemy, 1)).is_equal(0)
	assert_int(_marks(enemy, 2)).is_equal(1)


## Chacun ne voit que ses propres marques : celles du Fantassin distant existent mais ne s'affichent pas ici.
func test_only_the_local_fantassin_marks_are_shown() -> void:
	# Arrange
	await _bench(["fantassin", "fantassin"], "")
	var enemy := _enemy()
	# Act
	heroes[0].call("_add_rust", enemy)
	heroes[1].call("_add_rust", enemy)
	# Assert
	assert_bool((enemy.get_node("RustMarks") as Label3D).visible).is_true()
	assert_bool((enemy.get_node("RustMarks2") as Label3D).visible).is_false()
	assert_int(_marks(enemy, 2)).is_equal(1)


# --- Profil : une partie coop n'écrit rien ------------------------------------------------------------

func test_coop_match_writes_no_marker_nor_solo_stats() -> void:
	# Arrange
	var played := 0
	# Act : démarrage, or gagné, puis défaite d'équipe
	await _bench(["fantassin", "breche"])
	played = int(ProfileService.profile["stats"]["played"])
	server.call("grant", 1, {"gold": 120})
	server.call("lose", "team_wiped")
	# Assert
	assert_str(str(server.call("profile_mode"))).is_equal("arena_coop_complete")
	assert_bool(FileAccess.file_exists(ProfileService.path("match_in_progress.json"))).is_false()
	assert_int(int(ProfileService.profile["stats"]["played"])).is_equal(played)
	assert_int((ProfileService.profile["history"] as Array).size()).is_equal(0)
	assert_int(int(ProfileService.get("_pending_gold"))).is_equal(0)


func test_solo_match_still_writes_its_marker() -> void:
	# Arrange / Act
	await _bench(["fantassin"], "solo")
	# Assert
	assert_str(str(server.call("profile_mode"))).is_equal("arena_solo_complete")
	assert_bool(FileAccess.file_exists(ProfileService.path("match_in_progress.json"))).is_true()


# --- Bilan de fin par joueur -------------------------------------------------------------------------

## Coups et éliminations crédités au héros qui les porte ; le total d'équipe reste celui de toute l'équipe.
func test_player_stats_credit_the_hero_who_hits_and_kills() -> void:
	# Arrange
	await _bench(["fantassin", "breche"])
	var enemy := _enemy()
	var packet: RefCounted = DamagePacket.make(40.0, Vector3.ZERO)
	packet.set("team", "hero")
	packet.set("source", heroes[1])
	packet.set("final_damage", 40)
	# Act : coup réel (signal global), élimination remise au seul écouteur du serveur (un faux ennemi n'a pas les
	# propriétés que lisent les effets de mort)
	Combat.events().hit_landed.emit(packet, enemy)
	server.call("_on_kill_credit", enemy, heroes[1])
	# Assert
	assert_dict(server.call("player_stats", 2) as Dictionary).is_equal({"kills": 1, "damage": 40, "taken": 0})
	assert_dict(server.call("player_stats", 1) as Dictionary).is_equal({"kills": 0, "damage": 0, "taken": 0})
	assert_int(int(server.get("damage_dealt"))).is_equal(40)


## Régression (audit de parties coop complètes, 2026-11-22) : avec un VRAI ennemi tué par un VRAI coup, l'élimination
## revient au héros qui l'a portée. L'ennemi quitte le groupe « enemy » à sa mort, AVANT l'émission de `killed` :
## chaque joueur finissait à 0 élimination (bilan de fin, objectifs de méta « éliminations » jamais atteints en coop).
func test_a_real_enemy_killed_by_a_real_hit_is_credited_to_the_hero_who_killed_it() -> void:
	# Arrange : un vrai ennemi immobile
	await _bench(["fantassin", "breche"])
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	root.add_child(e)
	e.global_position = Vector3(0.0, 0.1, -6.0)
	e.set_physics_process(false)
	await get_tree().physics_frame
	# Act : coup mortel du héros de l'emplacement 2
	Combat.hit(e, float(e.get("health")) * 10.0 + 1000.0, heroes[1].global_position, 0.0,
		{"source": heroes[1], "team": "hero"})
	# Assert
	assert_bool(bool(e.get("is_dead"))).is_true()
	assert_int(int((server.call("player_stats", 2) as Dictionary)["kills"])).is_equal(1)
	assert_int(int((server.call("player_stats", 1) as Dictionary)["kills"])).is_equal(0)


func test_end_summary_lists_the_local_player_after_the_team() -> void:
	# Act
	var coop := HudModel.end_summary(false, "team_wiped", 300.0, 10, 5, 4, 900, {"kills": 3, "damage": 250})
	var solo := HudModel.end_summary(false, "", 300.0, 10, 5, 4, 900)
	# Assert
	var lines: Array = coop["lines"]
	assert_bool(lines.has(tr("hud.end_team_kills") % 10)).is_true()
	assert_bool(lines.has(tr("hud.end_my_kills") % 3)).is_true()
	assert_bool(lines.has(tr("hud.end_my_damage") % 250)).is_true()
	assert_array(solo["lines"] as Array).is_equal(["Temps : 5:00", "Éliminations : 10", "Niveau : 5", "Vague atteinte : 4",
		"Dégâts infligés : 900"])


# --- T_pvp dans les données (GDD Gestion F4) -------------------------------------------------------------

func test_pvp_respawn_delay_reads_the_data() -> void:
	# Arrange
	await _bench(["fantassin", "breche"], "pvp")
	var cfg: Dictionary = server.get("cfg")
	# Act : valeurs du jeu (GDD : niveau 1 à 0 min → 6,6 s), puis données modifiées
	var from_game := float(server.call("respawn_seconds", heroes[0]))
	cfg["pvp_respawn"] = {"base": 10.0, "per_level": 0.0, "per_minute": 0.0, "max": 99.0}
	var from_data := float(server.call("respawn_seconds", heroes[0]))
	# Assert
	assert_float(from_game).is_equal_approx(6.6, 0.001)
	assert_float(from_data).is_equal_approx(10.0, 0.001)
