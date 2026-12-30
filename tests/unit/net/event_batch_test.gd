extends GdUnitTestSuite
## Plan multijoueur E13, E15 / ADR-0015 point 5 : les coups tiennent en 12 octets et reviennent intacts (à la
## quantification près) ; l'invité refuse tout événement dont la forme ou les types ne sont pas ceux attendus, et
## toute scène hors liste blanche.

const EventBatch := preload("res://src/net/event_batch.gd")

const ORIGIN := Vector3(12.25, 1.5, -30.75)
const POS_TOLERANCE := 0.002


func test_hits_round_trip_in_twelve_bytes_each() -> void:
	# Arrange
	var out := PackedByteArray()
	# Act
	EventBatch.pack_hit(out, 17, 245, "feu", EventBatch.HIT_CRIT | EventBatch.HIT_AREA, ORIGIN)
	EventBatch.pack_hit(out, -2, 99999, "inconnu", 0, Vector3.ZERO)
	var hits := EventBatch.unpack_hits(out)
	# Assert
	assert_int(out.size()).is_equal(2 * EventBatch.HIT_BYTES)
	assert_int(hits.size()).is_equal(2)
	assert_int(int(hits[0]["target"])).is_equal(17)
	assert_int(int(hits[0]["amount"])).is_equal(245)
	assert_str(str(hits[0]["type"])).is_equal("feu")
	assert_int(int(hits[0]["flags"])).is_equal(EventBatch.HIT_CRIT | EventBatch.HIT_AREA)
	assert_float((hits[0]["origin"] as Vector3).distance_to(ORIGIN)).is_less_equal(POS_TOLERANCE)
	assert_int(int(hits[1]["target"])).is_equal(-2)
	assert_int(int(hits[1]["amount"])).is_equal(65535)
	assert_str(str(hits[1]["type"])).is_equal("physique")


func test_hit_carries_the_attacking_hero_slot() -> void:
	# Arrange
	var out := PackedByteArray()
	var flags := EventBatch.with_attacker(EventBatch.HIT_CRIT | EventBatch.HIT_HERO_TEAM, 3)
	# Act
	EventBatch.pack_hit(out, 17, 40, "feu", flags, ORIGIN)
	EventBatch.pack_hit(out, -2, 40, "feu", EventBatch.with_attacker(0, 0), ORIGIN)
	EventBatch.pack_hit(out, 18, 40, "feu", EventBatch.with_attacker(EventBatch.HIT_AREA, 9), ORIGIN)
	var hits := EventBatch.unpack_hits(out)
	# Assert : emplacement 3 relu, drapeaux d'origine intacts ; 0 et hors bornes = aucun héros
	assert_int(EventBatch.attacker_of(int(hits[0]["flags"]))).is_equal(3)
	assert_int(int(hits[0]["flags"]) & EventBatch.HIT_CRIT).is_equal(EventBatch.HIT_CRIT)
	assert_int(int(hits[0]["flags"]) & EventBatch.HIT_HERO_TEAM).is_equal(EventBatch.HIT_HERO_TEAM)
	assert_int(int(hits[1]["target"])).is_equal(-2)
	assert_int(EventBatch.attacker_of(int(hits[1]["flags"]))).is_equal(0)
	assert_int(EventBatch.attacker_of(int(hits[2]["flags"]))).is_equal(0)
	assert_int(int(hits[2]["flags"])).is_equal(EventBatch.HIT_AREA)


func test_a_hits_packet_of_wrong_size_is_refused() -> void:
	var out := PackedByteArray()
	EventBatch.pack_hit(out, 1, 1, "physique", 0, Vector3.ZERO)
	out.append(0)
	assert_array(EventBatch.unpack_hits(out)).is_empty()


func test_well_formed_events_are_valid() -> void:
	assert_bool(EventBatch.valid([EventBatch.E_ENEMY, 4, 1, Vector3.ZERO, 40.0, false, "", "", 1.0])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_GONE, 4])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_KILL, 4, -1, EventBatch.KILL_HIT])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_KILL, 4, 0, EventBatch.KILL_FUSE])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_FX, "ring", Vector3.ZERO, 3.0, Color.WHITE, 0.3])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_SHOT, 9, Vector3.ZERO, Vector3.FORWARD, 12.0, 0.3, "acide", 2.0, false])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_GEM, 10, Vector3.ZERO, 3])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_LOOT, 11, Vector3.ZERO, "ferraille", 2, 1])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_HERO, 2, EventBatch.HERO_DASH, 0])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_BOSS, 4, 2, "charge", 0.8])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_STATUS, 600, 1, 2, 10, 33, 4, 7, 4, 12])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_STATUS, 600, 1, 2, 10, 33, 4])).is_false()   # protocole 3 : refusé


func test_malformed_events_and_unknown_scenes_are_refused() -> void:
	assert_bool(EventBatch.valid([EventBatch.E_ENEMY, 4, 0, Vector3.ZERO, 40.0, false, "", "", 1.0])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_ENEMY, 4, EventBatch.SCENES.size(), Vector3.ZERO, 40.0, false, "", "",
		1.0])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_ENEMY, 4, "res://evil.tscn", Vector3.ZERO, 40.0, false, "", "", 1.0])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_GONE, "4"])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_GEM, 10, Vector3.ZERO])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_HERO, 2, 99, 0])).is_false()
	assert_bool(EventBatch.valid([42, 1])).is_false()
	assert_bool(EventBatch.valid([])).is_false()
	assert_bool(EventBatch.valid("E_GONE")).is_false()


func test_decor_hazard_egg_marker_and_downs_events_are_validated() -> void:
	var box := {"m": ["box", 1.0, 0.02, 14.0], "c": Color.RED, "u": true, "t": true}
	assert_bool(EventBatch.valid([EventBatch.E_DECO, 3, box, Transform3D.IDENTITY, true])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_DECO, 3, {"m": ["file", "res://x"]}, Transform3D.IDENTITY, true])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_XF, PackedByteArray()])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_HAZARD, 4, Vector3.ZERO, 3.0, 0.8, 4.0, false, Color.GREEN, 0.6, 0.1,
		""])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_HAZARD, 4, Vector3.ZERO, 9999.0, 0.8, 4.0, false, Color.GREEN, 0.6, 0.1,
		""])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_EGG, 5, Vector3.ZERO, 0.0, 0.6, 4.0, 0.5, {"m": ["sphere", 0.6, 1.3]}])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_MARKER, 6, Vector3.ZERO, Color.WHITE, 2.5, 0.25, true])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_MARKER, 6, Vector3.ZERO, "blanc", 2.5, 0.25, true])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_DOWNS, [{"slot": 2, "seconds_left": 4.5, "revive": 0.3,
		"pos": Vector3.ZERO}]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_DOWNS, [{"slot": "2", "seconds_left": 4.5, "revive": 0.3,
		"pos": Vector3.ZERO}]])).is_false()


func test_team_event_carries_small_integers_only() -> void:
	# Portraits des alliés (E22) : [emplacement, niveau, offres en attente] par héros, entiers bornés
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[1, 4, 0], [2, 3, 2]]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, []])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[2, "3", 0]]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[0, 3, 0]]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[2, 3, 500]]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[2, 3]]])).is_false()
	assert_bool(EventBatch.valid([EventBatch.E_TEAM, [[1, 1, 0], [2, 1, 0], [3, 1, 0], [4, 1, 0], [5, 1, 0], [6, 1, 0],
		[7, 1, 0], [8, 1, 0], [1, 1, 0]]])).is_false()


func test_hit_targets_cover_every_network_id_and_hero_slots() -> void:
	# Arrange : une partie longue dépasse l'identifiant 32 767 (≈ 20 identifiants par seconde, 30 min)
	var out := PackedByteArray()
	# Act
	for ref: int in [40000, 65535, 1, -1, -4]:
		EventBatch.pack_hit(out, ref, 5, "physique", 0, Vector3.ZERO)
	var got: Array = []
	for h: Dictionary in EventBatch.unpack_hits(out):
		got.append(int(h["target"]))
	# Assert
	assert_array(got).is_equal([40000, 65535, 1, -1, -4])
	assert_int(int(EventBatch.unpack_hits(out)[3]["flags"]) & EventBatch.HIT_TARGET_HERO).is_equal(0)


func test_debordement_enemy_tag_and_events_are_valid_only_in_bounds() -> void:
	var base := [EventBatch.E_ENEMY, 4, 1, Vector3.ZERO, 40.0, true, "", "", 1.0]
	var flags := EventBatch.ENEMY_PVP | EventBatch.ENEMY_PVP_BY_BLEU | EventBatch.ENEMY_PVP_MINIBOSS
	assert_bool(EventBatch.valid(base + [flags, 1.3])).is_true()
	assert_bool(EventBatch.valid(base + [flags])).is_false()
	assert_bool(EventBatch.valid(base + [flags, 0.0])).is_false()
	assert_bool(EventBatch.valid(base + [flags, EventBatch.ENEMY_SCALE_MAX + 1.0])).is_false()
	assert_bool(EventBatch.valid(base + [16, 1.0])).is_false()
	assert_str(EventBatch.enemy_pvp_sender(flags)).is_equal("bleu")
	assert_str(EventBatch.enemy_pvp_sender(EventBatch.ENEMY_PVP)).is_equal("")
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "send_pending", ["bleu", "pack", "", 2, 34.0, 300.0, 305.0]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "send_affix", ["bleu", "champion", "blinde"]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "miniboss_incoming", ["rouge", "bleu", 4.0, -20.0, 2.5]])).is_true()
	assert_bool(EventBatch.valid([EventBatch.E_PVP_EVT, "miniboss_incoming", ["rouge", "bleu", 4.0, -20.0]])).is_false()


func test_enemy_pvp_flags_read_the_spawn_metas() -> void:
	var n := Node.new()
	assert_int(EventBatch.enemy_pvp_flags(n)).is_equal(0)
	n.set_meta("pvp_zone", "rouge")
	assert_int(EventBatch.enemy_pvp_flags(n)).is_equal(EventBatch.ENEMY_PVP)
	n.set_meta("pvp_sent_by", "rouge")
	n.set_meta("pvp_miniboss", true)
	assert_int(EventBatch.enemy_pvp_flags(n)).is_equal(EventBatch.ENEMY_PVP | EventBatch.ENEMY_PVP_BY_ROUGE
		| EventBatch.ENEMY_PVP_MINIBOSS)
	n.free()
