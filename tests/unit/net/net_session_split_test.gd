extends GdUnitTestSuite
## Découpe de `net_session.gd` (audit AAA 2026-12-09, constat 24) : poignée de main (`net_auth.gd`), reconnexion et
## reprise (`net_resume.gd`), salon et démarrage (`net_lobby.gd`), boucle à tick fixe et réception (`net_tick.gd`),
## demandes des invités et signaux (`net_requests.gd`), journal et F3 (`net_stats.gd`) sont des modules sans nœud créés
## avec la session. L'état reste sur la session ; ses relais (API publique, RPC) lisent et écrivent le même état.
## Session créée sans arbre ni réseau : les relais marchent hors ligne et rien ne fuit à sa libération.

const NetSession := preload("res://src/net/net_session.gd")
const MODULES := {
	"_auth": "res://src/net/net_auth.gd",
	"_resume": "res://src/net/net_resume.gd",
	"_lobbying": "res://src/net/net_lobby.gd",
	"_ticking": "res://src/net/net_tick.gd",
	"_requests": "res://src/net/net_requests.gd",
	"_stats": "res://src/net/net_stats.gd",
}

var _session: Node


func before_test() -> void:
	_session = NetSession.new()


func after_test() -> void:
	if is_instance_valid(_session):
		_session.free()


func test_session_owns_one_module_per_extracted_part() -> void:
	for key: String in MODULES:
		var module: RefCounted = _session.get(key)
		assert_object(module).is_not_null()
		assert_str((module.get_script() as Script).resource_path).is_equal(MODULES[key])
		assert_object(module.get("_s")).is_same(_session)


func test_rpc_functions_stay_on_the_session_node() -> void:
	# Les RPC se résolvent par le chemin `/root/NetSession` et le nom de la méthode : jamais dans un module
	for path: String in MODULES.values():
		assert_str(FileAccess.get_file_as_string(path)).not_contains("\n@rpc(")
	var rpcs := 0
	for line in FileAccess.get_file_as_string(NetSession.SCRIPT_PATH).split("\n"):
		if line.begins_with("@rpc"):
			rpcs += 1
	assert_int(rpcs).is_equal(26)   # les 24 RPC d'avant la découpe + ping et pong du protocole 6 (lot 10)


func test_lobby_relays_answer_offline_without_touching_the_network() -> void:
	assert_bool(_session.call("choose_hero", "fantassin")).is_false()   # hors salon
	assert_bool(_session.call("set_ready", true)).is_false()
	assert_bool(_session.call("set_lobby_options", "tranche", "normal")).is_false()
	assert_int(int(_session.call("start_match", "tranche", "normal"))).is_equal(ERR_UNAVAILABLE)
	# L'hôte (emplacement 1) est toujours prêt ; un salon vide a tous ses invités prêts
	assert_bool(_session.call("is_ready", 1)).is_true()
	assert_bool(_session.call("all_guests_ready")).is_true()


func test_lobby_relays_read_the_session_state() -> void:
	_session.set("lobby", {2: {"hero_id": "breche"}})
	_session.set("lobby_ready", {2: true})
	assert_bool(_session.call("is_ready", 2)).is_true()
	assert_bool(_session.call("all_guests_ready")).is_true()
	_session.set("lobby_ready", {2: false})
	assert_bool(_session.call("all_guests_ready")).is_false()


func test_reconnect_relays_are_idle_offline() -> void:
	assert_bool(_session.call("is_reconnecting")).is_false()
	assert_float(float(_session.call("reconnect_seconds_left"))).is_equal(0.0)
	_session.call("simulate_cut", 2.0)   # hors partie d'invité : sans effet
	assert_bool(_session.call("is_reconnecting")).is_false()


func test_session_file_stays_under_its_budget() -> void:
	var lines := FileAccess.get_file_as_string(NetSession.SCRIPT_PATH).split("\n").size()
	assert_int(lines).is_less(1600)
