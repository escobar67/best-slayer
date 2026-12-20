extends GdUnitTestSuite
## GDD Vagues & apparitions R9b, F6b (portes des vagues, 2026-12-02) dans l'arène réelle (Cour), MatchServer à 60 Hz :
## les portes de la vague 1 sont annoncées pendant la préparation, les ennemis sortent de ces portes, les portes se
## referment, puis la pause annonce d'autres portes pour la vague suivante.

const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var wm: Node3D
var server: Node
var announced_gates: Array = []
var announces: Array = []


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	wm = arena.get_node("WaveManager") as Node3D
	announced_gates = []
	announces = []
	wm.connect("gates_announced", func(points: Array) -> void: announced_gates.append(points.duplicate()))
	wm.connect("spawn_announced", func(_entry: Dictionary, pos: Vector3) -> void: announces.append(pos))
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _frames(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func _gate_nodes() -> Array:
	return get_tree().get_nodes_in_group(&"wave_gate").filter(func(n: Node) -> bool: return arena.is_ancestor_of(n))


func test_gates_are_announced_during_prep_and_enemies_come_out_of_them() -> void:
	await _frames(3)
	assert_int(int(server.phase)).is_equal(0)   # PREP
	assert_int(announced_gates.size()).is_equal(1)
	var gates: Array = announced_gates[0]
	assert_int(gates.size()).is_equal(3)   # vague 1 en solo : trois portes (2026-12-20)
	assert_int(_gate_nodes().size()).is_equal(3)
	assert_bool(bool(_gate_nodes()[0].get("announcing"))).is_true()
	wm.call("_start_next_wave")
	await _frames(120)
	assert_int(announces.size()).is_greater(0)
	var cfg: Dictionary = wm.get("cfg")
	var reach := float(cfg["gates"]["spread"]) + float(cfg["group_radius"]) + 0.01
	for pos: Vector3 in announces:
		var near := false
		for g: Vector3 in gates:
			near = near or SpawnPlacer.flat_distance(pos, g) <= reach
		assert_bool(near).override_failure_message("apparition en %s loin des portes %s" % [pos, gates]).is_true()


## Retour de Juan David (2026-12-20) : les groupes sortent à tour de rôle de chacune des portes ouvertes, pas d'une
## seule. Trois groupes de suite (point d'arrivée tiré comme pour un vrai groupe) → trois portes différentes.
func test_successive_groups_come_out_of_every_open_gate() -> void:
	# Arrange : vague 1 lancée, ses portes ouvertes
	await _frames(3)
	wm.call("_start_next_wave")
	await _frames(1)
	var cfg: Dictionary = wm.get("cfg")
	var pts := WaveGates.points(cfg)
	var open: Array = wm.get("_gate_ids")
	var reach := float(cfg["gates"]["spread"]) + 0.01
	# Act
	var used := {}
	for k in open.size():
		var pos: Vector3 = wm.call("_pick_gate_position")
		for i in open:
			if SpawnPlacer.flat_distance(pos, pts[int(i)]) <= reach:
				used[i] = true
	# Assert
	assert_int(open.size()).is_equal(WaveGates.count(1, 1, cfg))
	assert_int(used.size()).override_failure_message("groupes sortis de %d porte(s) sur %d" % [used.size(), open.size()]) \
		.is_equal(open.size())


func test_next_wave_gets_other_gates_announced_in_the_break() -> void:
	await _frames(3)
	var first: Array = announced_gates[0]
	wm.call("_start_next_wave")
	await _frames(30)
	# fin de vague forcée : la pause annonce les portes de la vague 2, jamais celles de la vague 1
	wm.set("_phase_time", float((wm.get("cfg") as Dictionary)["wave_duration"]))
	await _frames(4)
	assert_int(int(server.phase)).is_equal(2)   # BREAK
	assert_int(announced_gates.size()).is_equal(2)
	var second: Array = announced_gates[1]
	for g: Vector3 in second:
		assert_bool(first.has(g)).override_failure_message("porte %s reprise" % g).is_false()
	var announcing := _gate_nodes().filter(func(n: Node) -> bool: return bool(n.get("announcing")))
	assert_int(announcing.size()).is_equal(second.size())


func test_gates_close_once_the_queue_is_empty() -> void:
	await _frames(3)
	wm.call("_start_next_wave")
	await _frames(90)   # premiers ennemis sortis et vivants : la vague continue
	# trois portes dès la vague 1 (2026-12-20)
	assert_int(_gate_nodes().size()).is_equal(WaveGates.count(1, 1, wm.get("cfg")))
	(wm.get("_queue") as Array).clear()
	await _frames(2)
	assert_int(int(server.phase)).is_equal(1)   # WAVE
	assert_array(_gate_nodes()).is_empty()
	# fondu de fermeture, implosion de la déchirure (`look.fx.linger_s`, portails AAA du 2026-12-10) puis libération
	var look: Dictionary = (wm.get("cfg") as Dictionary)["gates"]["look"]
	var linger := float((look.get("fx", {}) as Dictionary).get("linger_s", 0.0))
	await _frames(int((float(look.get("close_time", 0.5)) + linger) * 60.0) + 20)
	var left := arena.find_children("*", "Node3D", true, false).filter(func(n: Node) -> bool:
		return n.get_script() == preload("res://src/vfx/wave_gate_marker.gd"))
	assert_array(left).is_empty()


## Coop en réseau : l'état des portes part chez les invités dans l'état de la partie (bits 0-7 annoncées, 8-15 ouvertes).
func test_gate_status_packs_announced_then_open_gates() -> void:
	await _frames(3)
	var ids: Array = (wm.get("_next_gate_ids") as Array).duplicate()
	assert_int(ids.size()).is_equal(WaveGates.count(1, 1, wm.get("cfg")))
	var bits := 0
	for i in ids:
		bits |= 1 << int(i)
	assert_int(int(wm.call("gate_status"))).is_equal(bits)
	wm.call("_start_next_wave")
	await _frames(1)
	assert_int(int(wm.call("gate_status"))).is_equal(bits << int(wm.get("GATE_BITS")))



## Son jumeau des portes (2026-12-02) : la porte annoncée joue `gate_announce`, puis `gate_open` quand la vague part,
## une seule fois chacun, dans la vraie partie (le service audio est muet sans écran : on lit `played`).
func test_gate_plays_its_announce_then_its_open_sound_once_each() -> void:
	await _frames(3)
	var gate: Node = _gate_nodes()[0]
	await _frames(10)   # la préparation continue : pas de second son d'annonce
	assert_array(Array(gate.get("played"))).is_equal(["gate_announce"])
	wm.call("_start_next_wave")
	await _frames(30)
	assert_array(Array(gate.get("played"))).is_equal(["gate_announce", "gate_open"])


## Pause sautée (reprise d'une partie suspendue) : la porte est tirée au départ de la vague et s'ouvre aussitôt ; on
## n'entend que l'ouverture, pas une annonce de 2 s par-dessus.
func test_gate_drawn_at_wave_start_only_plays_the_open_sound() -> void:
	await _frames(3)
	wm.call("_close_gates")
	(wm.get("_next_gate_ids") as Array).clear()   # pause sautée : rien de tiré d'avance (tableau typé : vider)
	wm.call("_start_next_wave")
	await _frames(2)
	var gates := _gate_nodes()
	assert_int(gates.size()).is_greater(0)
	for gate: Node in gates:
		assert_array(Array(gate.get("played"))).is_equal(["gate_open"])


## Invité d'une coop en réseau : `mirror_gates` rejoue l'annonce puis l'ouverture de l'hôte, chacune une fois.
func test_guest_mirror_plays_announce_then_open_once() -> void:
	await _frames(3)
	wm.call("_close_gates")
	wm.set("_replica", true)
	wm.call("mirror_gates", 1 << 2)            # porte 2 annoncée
	wm.call("mirror_gates", 1 << 2)            # même état reçu à nouveau : rien
	var gate: Node = (wm.get("_mirror_gates") as Dictionary)[2]
	assert_array(Array(gate.get("played"))).is_equal(["gate_announce"])
	var shift := int(wm.get("GATE_BITS"))
	wm.call("mirror_gates", (1 << 2) << shift)     # vague : porte 2 ouverte
	wm.call("mirror_gates", (1 << 2) << shift)
	assert_array(Array(gate.get("played"))).is_equal(["gate_announce", "gate_open"])


func test_every_gate_point_has_a_slab_and_the_lit_gate_is_a_tear_that_opens() -> void:
	# Arrange : déchirures et dalles gravées (avis extérieur du 2026-12-05), plus de portail permanent
	var cfg: Dictionary = wm.get("cfg")
	var points: Array = cfg["gate_points"]
	var mine := func(n: Node) -> bool: return arena.is_ancestor_of(n)
	var slabs := get_tree().get_nodes_in_group(&"wave_gate_slab").filter(mine)
	var portals := get_tree().get_nodes_in_group(&"wave_gate_portal").filter(mine)
	# Act : la porte de la vague 1 s'annonce pendant la préparation
	await _frames(3)
	# Assert : une dalle par point, basse (on marche dessus), aucune collision ; aucun portail de pierre
	# dalle aux seuls points du bord (2026-12-20 : les portes de l'intérieur laissent le centre dégagé)
	var min_r := float(cfg["gate_slabs"].get("min_radius", 0.0))
	var edge := points.filter(func(p: Array) -> bool: return Vector2(float(p[0]), float(p[1])).length() >= min_r)
	assert_int(edge.size()).is_less(points.size())
	assert_int(slabs.size()).is_equal(edge.size())
	assert_int(portals.size()).is_equal(0)
	for sl: Node3D in slabs:
		assert_float(float(sl.call("thickness"))).is_less(0.1)
		assert_int(sl.find_children("*", "CollisionObject3D", true, false).size()).is_equal(0)
	var gates := _gate_nodes()
	assert_int(gates.size()).is_greater(0)
	var g := gates[0] as Node3D
	assert_bool(bool(g.call("is_tear"))).is_true()
	assert_object(g.get_node_or_null("Tear")).is_not_null()
	assert_object(g.get_node_or_null("Arch")).is_null()
	var on_slab := slabs.any(func(sl: Node3D) -> bool: return sl.global_position.distance_to(g.global_position) < 0.01)
	assert_bool(on_slab).is_equal(Vector2(g.global_position.x, g.global_position.z).length() >= min_r)
	# elle s'ouvre en open_time s (à peine commencée au bout de 3 images, ouverte une seconde plus tard)
	assert_float(float(g.call("opening"))).is_less(0.5)
	await _frames(int(float(cfg["gates"]["look"]["open_time"]) * 60.0) + 10)
	assert_float(float(g.call("opening"))).is_equal_approx(1.0, 0.001)


## Faille (2026-12-05, plafond porté à 4 portes le 2026-12-20) : au début de la vague, les portes annoncées sont
## complétées jusqu'à `max_count`, toutes affichées.
func test_rift_wave_twelve_opens_up_to_the_gate_cap() -> void:
	await _frames(3)
	wm.call("_close_gates")
	var announced: Array[int] = [0, 2]   # deux portes annoncées pendant la pause (tirage de la vague 12 en solo)
	wm.set("_next_gate_ids", announced)
	wm.call("_prepare_gates", false)   # affiche les deux portes annoncées
	assert_int(_gate_nodes().size()).is_equal(2)
	wm.set("_rift_wave", true)
	wm.set("current_wave", 12)
	wm.call("_open_gates")
	for i in announced:
		assert_bool(Array(wm.get("_gate_ids")).has(i)).is_true()
	var cap := int((wm.get("cfg") as Dictionary)["gates"]["max_count"])
	assert_int(Array(wm.get("_gate_ids")).size()).is_equal(cap)
	assert_int(_gate_nodes().size()).is_equal(cap)
	wm.set("_rift_wave", false)


## Avis extérieur du 2026-12-05 (priorité 1) : chaque groupe qui sort joue le son d'apparition (spawn_sound), une seule
## fois par groupe, et jamais en rafale quand une porte enchaîne les groupes au même endroit.
func test_each_group_plays_one_spawn_sound_without_bursts() -> void:
	await _frames(3)
	var cfg: Dictionary = wm.get("cfg")
	var sc: Dictionary = cfg["spawn_sound"]
	assert_bool(GameData.get_domain("audio")["events"].has(str(sc["event"]))).is_true()
	wm.call("_start_next_wave")
	await _frames(120)
	var played: Array = Array(wm.get("group_sounds_played"))
	assert_int(played.size()).is_greater(0)
	assert_int(played.size()).is_less_equal(announces.size())   # au plus un son par ennemi annoncé, jamais plus
	assert_str(str(played[0])).is_equal(str(sc["event"]))


## Le même groupe au même endroit, deux fois de suite dans `min_gap` : un seul son ; ailleurs : un second son.
func test_spawn_sound_merges_close_groups_only() -> void:
	await _frames(3)
	var before := Array(wm.get("group_sounds_played")).size()
	wm.call("_announce_group_sound", Vector3(0.0, 0.0, -20.0))
	wm.call("_announce_group_sound", Vector3(1.0, 0.0, -20.0))
	assert_int(Array(wm.get("group_sounds_played")).size() - before).is_equal(1)
	wm.call("_announce_group_sound", Vector3(0.0, 0.0, 20.0))
	assert_int(Array(wm.get("group_sounds_played")).size() - before).is_equal(2)
