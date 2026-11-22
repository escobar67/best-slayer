extends GdUnitTestSuite
## ADR-0016 point 11 (relecture du 2026-11-22) : l'hôte passe à 15 instantanés/s quand un lien sature (perte ou ping
## au-delà des seuils de net.json pendant 3 s de suite) et revient à 20/s après 10 s saines ; une seconde isolée ne
## change rien.

const NetSession := preload("res://src/net/net_session.gd")
const GameData := preload("res://src/core/game_data.gd")


func _cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("net")


## Fait passer `seconds` secondes de mesures (perte, ping) ; renvoie les débits successifs.
func _run(seconds: Array) -> Array:
	var cfg := _cfg()
	var st := {"hz": int(cfg["snapshot_hz"]), "bad_s": 0, "good_s": 0}
	var out: Array = []
	for m: Array in seconds:
		st = NetSession.send_rate(int(st["hz"]), float(m[0]), int(m[1]), int(st["bad_s"]), int(st["good_s"]), cfg)
		out.append(int(st["hz"]))
	return out


func test_three_bad_seconds_fall_back_and_ten_good_seconds_come_back() -> void:
	# Arrange : 3 s de 8 % de perte, puis 10 s saines
	var seconds: Array = [[0.08, 40], [0.08, 40], [0.08, 40]]
	for i in 10:
		seconds.append([0.0, 40])
	# Act
	var rates := _run(seconds)
	# Assert
	assert_array(rates.slice(0, 3)).is_equal([20, 20, 15])
	assert_int(int(rates[11])).is_equal(15)
	assert_int(int(rates[12])).is_equal(20)


func test_a_high_ping_also_falls_back_but_one_bad_second_does_not() -> void:
	assert_array(_run([[0.0, 400], [0.0, 400], [0.0, 400]])).is_equal([20, 20, 15])
	assert_array(_run([[0.2, 40], [0.0, 40], [0.2, 40], [0.0, 40]])).is_equal([20, 20, 20, 20])
