extends RefCounted
## Ouverture automatique du port de l'hôte par UPnP (plan multijoueur E28 ; Q9 A : UPnP, et Tailscale / ZeroTier quand
## la connexion directe est impossible). `UPNP.discover` bloque jusqu'à `upnp_discover_ms` : tout se fait dans un FIL,
## le jeu continue. La redirection a une durée finie (`upnp_lease_s` : un plantage ne la laisse pas ouverte pour
## toujours) et est supprimée en quittant (`stop`). Une adresse externe privée (deux box en série) ou partagée par
## l'opérateur (CGNAT, 100.64.0.0/10) rend la connexion directe impossible : on le dit au lieu d'ouvrir un port inutile.
## API vérifiée en Godot 4.7.2 (ClassDB) : discover(timeout, ttl, filtre) -> int, get_gateway() -> UPNPDevice,
## query_external_address() -> String, add_port_mapping(port, port_interne, desc, proto, durée) -> int,
## delete_port_mapping(port, proto) -> int ; 0 = UPNP_RESULT_SUCCESS.
##
## Exemple :
##   var helper := UpnpHelper.new()
##   helper.start(24680, GameData.get_domain("net"))
##   # … à chaque image : if helper.poll(): print(helper.status, " ", helper.public_address)
##   helper.stop()   # en quittant : redirection supprimée

const DirectLobby := preload("res://src/net/direct_lobby.gd")

## Résultat ("" tant que la recherche dure) : "open" (port ouvert, `public_address` à donner), "cgnat" (adresse
## partagée par l'opérateur), "double_nat" (box derrière une autre box), "no_upnp" (pas de box UPnP), "failed" (la box
## a refusé la redirection, ou pas d'adresse externe).
var status := ""
var public_address := ""
## Fabrique de l'objet UPnP (`UPNP.new()` ; un test pose un faux qui a les mêmes méthodes).
var make_upnp: Callable = func() -> Object: return UPNP.new()
var _thread: Thread
var _mutex := Mutex.new()
var _result := {}
var _port := 0
var _mapped := false
var _upnp: Object


## Lance la recherche et la redirection de `port` (UDP) dans un fil, réglée par `cfg` (domaine net).
func start(port: int, cfg: Dictionary) -> void:
	if _thread != null:
		return
	_port = port
	status = ""
	_thread = Thread.new()
	_thread.start(_work.bind(port, int(cfg.get("upnp_discover_ms", 2000)), int(cfg.get("upnp_lease_s", 7200)),
		str(cfg.get("upnp_description", "Best Slayer"))))


func _work(port: int, discover_ms: int, lease_s: int, description: String) -> void:
	var upnp: Object = make_upnp.call()
	var r := run(upnp, port, discover_ms, lease_s, description)
	r["upnp"] = upnp
	_mutex.lock()
	_result = r
	_mutex.unlock()


## Recherche, classement de l'adresse externe et redirection, sur l'objet `upnp` (bloquant : à appeler dans un fil).
## Renvoie {"status", "address", "mapped"}.
static func run(upnp: Object, port: int, discover_ms: int, lease_s: int, description := "Best Slayer") -> Dictionary:
	var err := int(upnp.call("discover", discover_ms, 2, "InternetGatewayDevice"))
	var gateway: Variant = upnp.call("get_gateway")
	if err != 0 or not (gateway is Object) or not bool((gateway as Object).call("is_valid_gateway")):
		return {"status": "no_upnp", "address": "", "mapped": false}
	var external := str(upnp.call("query_external_address"))
	match DirectLobby.ipv4_kind(external):
		"cgnat":
			return {"status": "cgnat", "address": external, "mapped": false}
		"private", "loopback", "link_local":
			return {"status": "double_nat", "address": external, "mapped": false}
		"":
			return {"status": "failed", "address": "", "mapped": false}
	if int(upnp.call("add_port_mapping", port, port, description, "UDP", lease_s)) != 0:
		return {"status": "failed", "address": "", "mapped": false}
	return {"status": "open", "address": external, "mapped": true}


## Vrai une seule fois, quand la recherche vient de finir (`status` et `public_address` sont alors posés). Sans attente.
func poll() -> bool:
	if _thread == null or _thread.is_alive():
		return false
	_thread.wait_to_finish()
	_thread = null
	_mutex.lock()
	var r := _result.duplicate()
	_mutex.unlock()
	status = str(r.get("status", "failed"))
	public_address = str(r.get("address", "")) if status == "open" else ""
	_mapped = bool(r.get("mapped", false))
	_upnp = r.get("upnp") as Object
	return true


## En quittant : attend la fin de la recherche (au plus `upnp_discover_ms`) et supprime la redirection ouverte.
func stop() -> void:
	if _thread != null:
		_thread.wait_to_finish()
		_thread = null
		_mutex.lock()
		_mapped = bool(_result.get("mapped", false))
		_upnp = _result.get("upnp") as Object
		_mutex.unlock()
	if _mapped and _upnp != null:
		_upnp.call("delete_port_mapping", _port, "UDP")
	_mapped = false
	_upnp = null
