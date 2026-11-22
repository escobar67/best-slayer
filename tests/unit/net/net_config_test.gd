extends GdUnitTestSuite
## Plan multijoueur E08 : `assets/data/net.json` est déclaré dans le manifeste, chargé par GameData (domaine « net »)
## et ses valeurs restent dans des plages qui ont un sens (ADR-0015 « Précisions », ADR-0016 points 3, 6 et 11).

const InputChannel := preload("res://src/net/input_channel.gd")
const GameData := preload("res://src/core/game_data.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")

var cfg: Dictionary


func before_test() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	cfg = GameData.get_domain("net")


func test_net_domain_loads_from_the_manifest() -> void:
	# Arrange : le manifeste lu tel quel
	var manifest: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/data_manifest.json"))
	# Act / Assert
	assert_str(str((manifest["files"] as Dictionary).get("net", ""))).is_equal("net.json")
	assert_bool((manifest["required"] as Dictionary).has("net")).is_true()
	assert_bool(cfg.is_empty()).is_false()
	assert_bool(GameData.get_errors().filter(func(e: String) -> bool: return e.contains("net")).is_empty()).is_true()


func test_plan_values_are_the_decided_defaults() -> void:
	# Valeurs fixées par le plan et les ADR (60 s de grâce, 3 / 8 s de coupure, 20 / 15 instantanés, 0,6 du montant…)
	assert_float(float(cfg["reconnect_grace_s"])).is_equal(60.0)
	assert_int(int(cfg["timeout_min_ms"])).is_equal(3000)
	# 15 s (ADR-0016 point 6, 2026-11-22) : un PC lent figé plus de 8 s au premier affichage d'un ennemi était coupé
	assert_int(int(cfg["timeout_max_ms"])).is_equal(15000)
	assert_int(int(cfg["snapshot_hz"])).is_equal(20)
	assert_int(int(cfg["snapshot_hz_fallback"])).is_equal(15)
	assert_float(float(cfg["host_upload_share"])).is_equal(0.6)
	assert_int(int(cfg["jitter_buffer_ticks"])).is_equal(3)
	assert_float(float(cfg["interp_delay_ms"])).is_equal(100.0)
	assert_float(float(cfg["time_dilation_max"])).is_equal(0.05)
	assert_float(float(cfg["rewind_max_ms"])).is_equal(250.0)
	assert_int(int(cfg["max_players"])).is_equal(4)
	# 45 s (et non 20) depuis la relecture sécurité du 2026-11-22 : un PC lent se fige longtemps à sa première image
	assert_float(float(cfg["ready_timeout_s"])).is_equal(45.0)


func test_values_stay_in_meaningful_ranges() -> void:
	assert_int(int(cfg["port"])).is_between(1024, 65535)
	assert_int(int(cfg["max_players"])).is_between(2, MatchServerScript.MAX_SLOTS)
	assert_float(float(cfg["auth_timeout_s"])).is_between(1.0, 30.0)
	assert_float(float(cfg["connect_timeout_s"])).is_greater(float(cfg["auth_timeout_s"]))
	assert_float(float(cfg["ready_timeout_s"])).is_between(5.0, 120.0)
	assert_int(int(cfg["refusal_linger_ms"])).is_between(50, 2000)
	assert_int(int(cfg["auth_messages_max"])).is_between(2, 16)
	assert_int(int(cfg["spare_connections"])).is_between(1, 16)
	assert_int(int(cfg["timeout_min_ms"])).is_less(int(cfg["timeout_max_ms"]))
	assert_int(int(cfg["timeout_limit"])).is_between(1, 1000)
	# Le chargement synchronisé tolère un PC figé bien plus longtemps qu'en partie (vu : 10 s en rendu logiciel)
	assert_int(int(cfg["loading_timeout_ms"])).is_greater_equal(4 * int(cfg["timeout_max_ms"]))
	# Instantanés envoyés sur un tick entier (60 Hz) ; le repli est plus lent
	for key in ["snapshot_hz", "snapshot_hz_fallback"]:
		assert_int(60 % int(cfg[key])).override_failure_message("%s doit diviser 60" % key).is_equal(0)
	assert_int(int(cfg["snapshot_hz_fallback"])).is_less(int(cfg["snapshot_hz"]))
	assert_float(float(cfg["host_upload_share"])).is_between(0.1, 1.0)
	assert_int(int(cfg["jitter_buffer_ticks"])).is_between(1, 10)
	# Délai d'interpolation = au moins 2 périodes d'instantané (ADR-0015 « Précisions »)
	assert_float(float(cfg["interp_delay_ms"])).is_greater_equal(2.0 * 1000.0 / float(cfg["snapshot_hz"]))
	assert_float(float(cfg["time_dilation_max"])).is_between(0.0, 0.1)
	# La compensation couvre au moins le retard d'affichage de l'invité (interpolation + tampon de gigue)
	assert_float(float(cfg["rewind_max_ms"])).is_greater_equal(float(cfg["interp_delay_ms"])
		+ float(cfg["jitter_buffer_ticks"]) * 1000.0 / 60.0)
	# Redondance des entrées : couvrir une rafale de 8 paquets perdus (E19), sans dépasser un paquet lisible par l'hôte
	assert_int(int(cfg["input_frames_per_packet"])).is_between(9, InputChannel.MAX_FRAMES)
	# Le tampon d'un invité prédit garde la rafale rattrapée sans fusion, et l'attente couvre la rafale
	assert_int(int(cfg["prediction_jitter_buffer_ticks"])).is_greater_equal(int(cfg["input_frames_per_packet"]))
	assert_int(int(cfg["prediction_hold_max_ticks"])).is_greater_equal(int(cfg["input_frames_per_packet"]) - 1)
	assert_int(int(cfg["prediction_jitter_buffer_ticks"])).is_less_equal(InputChannel.MAX_PENDING)
	# La limite de débit des entrées laisse passer le rythme normal (60 paquets par seconde) avec de la marge
	assert_int(int(cfg["input_packets_per_s_max"])).is_greater_equal(90)
	assert_int(int(cfg["reliable_rpcs_per_s_max"])).is_between(5, 200)
	assert_float(float(cfg["replica_snap_m"])).is_between(0.5, 20.0)
