extends GdUnitTestSuite
## Plan multijoueur E28 : ouverture automatique du port de l'hôte (UPnP simulé : aucune requête réseau). Port ouvert et
## adresse publique ; adresse externe partagée (CGNAT) ou privée (deux box) : pas de redirection, message Tailscale ;
## pas de box UPnP ; redirection refusée ; la recherche se fait dans un fil et la redirection est supprimée en quittant.

const UpnpHelper := preload("res://src/net/upnp_helper.gd")

const PORT := 24680
const CFG := {"upnp_discover_ms": 50, "upnp_lease_s": 7200, "upnp_description": "Best Slayer"}


## Box UPnP simulée (mêmes méthodes que UPNP) : note les appels.
class FakeUpnp extends RefCounted:
	var discover_result := 0
	var valid := true
	var external := "82.64.10.20"
	var map_result := 0
	var discover_delay_ms := 0
	var delete_delay_ms := 0
	var calls: Array = []

	func discover(timeout: int, ttl: int, filter: String) -> int:
		calls.append(["discover", timeout, ttl, filter])
		if discover_delay_ms > 0:
			OS.delay_msec(discover_delay_ms)
		return discover_result

	func get_gateway() -> Object:
		var g := FakeGateway.new()
		g.valid = valid
		return g

	func query_external_address() -> String:
		return external

	func add_port_mapping(port: int, internal: int, desc: String, proto: String, duration: int) -> int:
		calls.append(["add", port, internal, desc, proto, duration])
		return map_result

	func delete_port_mapping(port: int, proto: String) -> int:
		if delete_delay_ms > 0:
			OS.delay_msec(delete_delay_ms)   # box lente : la vraie suppression prend 1 à 3 s
		calls.append(["delete", port, proto])
		return 0


class FakeGateway extends RefCounted:
	var valid := true

	func is_valid_gateway() -> bool:
		return valid


func test_public_address_opens_the_port_for_a_finite_time() -> void:
	# Arrange
	var box := FakeUpnp.new()
	# Act
	var r := UpnpHelper.run(box, PORT, 50, 7200)
	# Assert
	assert_dict(r).is_equal({"status": "open", "address": "82.64.10.20", "mapped": true})
	assert_array(box.calls[1]).is_equal(["add", PORT, PORT, "Best Slayer", "UDP", 7200])


func test_shared_or_private_external_address_opens_nothing() -> void:
	for pair: Array in [["100.72.3.4", "cgnat"], ["192.168.1.1", "double_nat"], ["10.0.0.1", "double_nat"]]:
		# Arrange
		var box := FakeUpnp.new()
		box.external = str(pair[0])
		# Act
		var r := UpnpHelper.run(box, PORT, 50, 7200)
		# Assert : connexion directe impossible, aucun port ouvert
		assert_str(str(r["status"])).is_equal(str(pair[1]))
		assert_int(box.calls.size()).is_equal(1)


func test_no_gateway_and_refused_mapping_are_told_apart() -> void:
	var none := FakeUpnp.new()
	none.discover_result = 27   # UPNP_RESULT_NO_DEVICES
	assert_str(str(UpnpHelper.run(none, PORT, 50, 7200)["status"])).is_equal("no_upnp")
	var invalid := FakeUpnp.new()
	invalid.valid = false
	assert_str(str(UpnpHelper.run(invalid, PORT, 50, 7200)["status"])).is_equal("no_upnp")
	var refused := FakeUpnp.new()
	refused.map_result = 718   # ConflictInMappingEntry
	assert_dict(UpnpHelper.run(refused, PORT, 50, 7200)).is_equal({"status": "failed", "address": "", "mapped": false})


func test_search_runs_in_a_thread_and_the_mapping_is_removed_on_leave() -> void:
	# Arrange
	var box := FakeUpnp.new()
	var helper := UpnpHelper.new()
	helper.make_upnp = func() -> Object: return box
	# Act
	helper.start(PORT, CFG)
	var done := false
	for i in 120:
		if helper.poll():
			done = true
			break
		await get_tree().process_frame
	helper.stop()
	await _wait_for_delete(box)
	# Assert
	assert_bool(done).is_true()
	assert_str(helper.status).is_equal("open")
	assert_str(helper.public_address).is_equal("82.64.10.20")
	assert_array(box.calls.back()).is_equal(["delete", PORT, "UDP"])


func test_leaving_during_the_search_still_removes_the_mapping() -> void:
	# Arrange
	var box := FakeUpnp.new()
	var helper := UpnpHelper.new()
	helper.make_upnp = func() -> Object: return box
	helper.start(PORT, CFG)
	# Act : départ tout de suite (la recherche est peut-être encore en cours)
	helper.stop()
	await _wait_for_delete(box)
	# Assert
	assert_array(box.calls.back()).is_equal(["delete", PORT, "UDP"])


## Audit point 72 : quitter le salon ne gèle plus le jeu pendant que la box supprime la redirection (1 à 3 s).
func test_leaving_returns_at_once_while_a_slow_box_removes_the_mapping() -> void:
	# Arrange : port ouvert, box qui met 500 ms à supprimer la redirection
	var box := FakeUpnp.new()
	box.delete_delay_ms = 500
	var helper := UpnpHelper.new()
	helper.make_upnp = func() -> Object: return box
	helper.start(PORT, CFG)
	for i in 120:
		if helper.poll():
			break
		await get_tree().process_frame
	# Act
	var t0 := Time.get_ticks_msec()
	helper.stop()
	var elapsed := Time.get_ticks_msec() - t0
	await _wait_for_delete(box)
	# Assert : la main revient tout de suite, la redirection est quand même supprimée ensuite
	assert_int(elapsed).is_less(50)
	assert_array(box.calls.back()).is_equal(["delete", PORT, "UDP"])
	assert_int(UpnpHelper.reap(0)).is_equal(0)


func test_leaving_during_a_slow_search_returns_at_once_and_removes_the_mapping_later() -> void:
	# Arrange : recherche de la box qui dure 300 ms
	var box := FakeUpnp.new()
	box.discover_delay_ms = 300
	var helper := UpnpHelper.new()
	helper.make_upnp = func() -> Object: return box
	helper.start(PORT, CFG)
	# Act
	var t0 := Time.get_ticks_msec()
	helper.stop()
	var elapsed := Time.get_ticks_msec() - t0
	helper = null   # le salon lâche l'aide : le fil continue seul
	await _wait_for_delete(box)
	# Assert
	assert_int(elapsed).is_less(50)
	assert_array(box.calls.back()).is_equal(["delete", PORT, "UDP"])


func test_closing_the_game_waits_a_bounded_time_for_the_removal() -> void:
	# Arrange : box qui met 500 ms à supprimer, fermeture du jeu qui n'attend que 50 ms
	var box := FakeUpnp.new()
	box.delete_delay_ms = 500
	var helper := UpnpHelper.new()
	helper.make_upnp = func() -> Object: return box
	helper.start(PORT, CFG)
	for i in 120:
		if helper.poll():
			break
		await get_tree().process_frame
	helper.stop()
	# Act
	var t0 := Time.get_ticks_msec()
	var left := UpnpHelper.reap(50)
	var elapsed := Time.get_ticks_msec() - t0
	# Assert : borne tenue, le fil encore en cours est abandonné proprement (gardé, rejoint plus tard)
	assert_int(left).is_equal(1)
	assert_int(elapsed).is_less(300)
	await _wait_for_delete(box)
	assert_int(UpnpHelper.reap(0)).is_equal(0)


## Attend (au plus ~3 s) que la suppression faite dans un fil soit notée par la box simulée.
func _wait_for_delete(box: FakeUpnp) -> void:
	for i in 300:
		if not box.calls.is_empty() and box.calls.back()[0] == "delete":
			break
		await get_tree().create_timer(0.01).timeout
	UpnpHelper.reap(1000)
