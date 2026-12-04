extends RefCounted
## Ouverture automatique du port de l'hôte par UPnP (plan multijoueur E28 ; Q9 A : UPnP, et Tailscale / ZeroTier quand
## la connexion directe est impossible). `UPNP.discover` bloque jusqu'à `upnp_discover_ms` : tout se fait dans un FIL,
## le jeu continue. La redirection a une durée finie (`upnp_lease_s` : un plantage ne la laisse pas ouverte pour
## toujours) et est supprimée en quittant (`stop`), elle aussi dans un fil (audit point 72 : la box met 1 à 3 s à
## répondre, le jeu gelait). Une adresse externe privée (deux box en série) ou partagée par l'opérateur (CGNAT,
## 100.64.0.0/10) rend la connexion directe impossible : on le dit au lieu d'ouvrir un port inutile.
## API vérifiée en Godot 4.7.2 (ClassDB) : discover(timeout, ttl, filtre) -> int, get_gateway() -> UPNPDevice,
## query_external_address() -> String, add_port_mapping(port, port_interne, desc, proto, durée) -> int,
## delete_port_mapping(port, proto) -> int ; 0 = UPNP_RESULT_SUCCESS.
##
## Exemple :
##   var helper := UpnpHelper.new()
##   helper.start(24680, GameData.get_domain("net"))
##   # … à chaque image : if helper.poll(): print(helper.status, " ", helper.public_address)
##   helper.stop()   # en quittant : redirection supprimée dans un fil, sans attente
##   UpnpHelper.reap(cfg.upnp_stop_wait_ms)   # en fermant le jeu : attente bornée des fils restants

const DirectLobby := preload("res://src/net/direct_lobby.gd")

## Fils encore à rejoindre (recherche finie en tâche de fond, suppression de redirection) : partagés par toutes les
## aides, car le salon lâche son aide dès `stop` alors que le fil peut encore tourner. Rejoints par `reap`.
static var _pending: Array[Thread] = []

## Résultat ("" tant que la recherche dure) : "open" (port ouvert, `public_address` à donner), "cgnat" (adresse
## partagée par l'opérateur), "double_nat" (box derrière une autre box), "no_upnp" (pas de box UPnP), "failed" (la box
## a refusé la redirection, ou pas d'adresse externe).
var status := ""
var public_address := ""
## Fabrique de l'objet UPnP (`UPNP.new()` ; un test pose un faux qui a les mêmes méthodes).
var make_upnp: Callable = func() -> Object: return UPNP.new()
var _thread: Thread
## État partagé avec le fil de recherche (le fil ne référence que lui, jamais l'aide : elle peut disparaître avant lui).
var _job: Job
var _port := 0
var _mapped := false
var _upnp: Object


## État d'une recherche, partagé entre le fil principal et le fil de recherche (sous `mutex`).
class Job extends RefCounted:
	var mutex := Mutex.new()
	var result := {}
	var finished := false
	var stop_requested := false


## Lance la recherche et la redirection de `port` (UDP) dans un fil, réglée par `cfg` (domaine net).
func start(port: int, cfg: Dictionary) -> void:
	if _thread != null:
		return
	reap(0)
	_port = port
	status = ""
	_job = Job.new()
	_thread = Thread.new()
	_thread.start(_work.bind(_job, make_upnp, port, int(cfg.get("upnp_discover_ms", 2000)),
		int(cfg.get("upnp_lease_s", 7200)), str(cfg.get("upnp_description", "Best Slayer"))))


## Corps du fil de recherche. Si le salon a été quitté pendant la recherche (`stop_requested`), la redirection
## éventuellement ouverte est supprimée ici même, dans le fil.
static func _work(job: Job, factory: Callable, port: int, discover_ms: int, lease_s: int, description: String) -> void:
	var upnp: Object = factory.call()
	var r := run(upnp, port, discover_ms, lease_s, description)
	r["upnp"] = upnp
	job.mutex.lock()
	job.result = r
	job.finished = true
	var remove_now := job.stop_requested and bool(r.get("mapped", false))
	job.mutex.unlock()
	if remove_now:
		upnp.call("delete_port_mapping", port, "UDP")


## Corps du fil de suppression : `delete_port_mapping` attend la réponse de la box (1 à 3 s sur une vraie box).
static func _remove(upnp: Object, port: int) -> void:
	upnp.call("delete_port_mapping", port, "UDP")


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
	_job.mutex.lock()
	var r := _job.result.duplicate()
	_job.mutex.unlock()
	status = str(r.get("status", "failed"))
	public_address = str(r.get("address", "")) if status == "open" else ""
	_mapped = bool(r.get("mapped", false))
	_upnp = r.get("upnp") as Object
	return true


## En quittant le salon : supprime la redirection ouverte SANS bloquer (audit point 72). Recherche encore en cours : le
## fil de recherche supprimera lui-même la redirection en finissant. Sinon la suppression part dans un fil à elle.
## Les fils sont rejoints plus tard par `reap` (à chaque `start`, et en fermant le jeu avec une attente bornée).
func stop() -> void:
	if _thread != null:
		_job.mutex.lock()
		_job.stop_requested = true
		var finished := _job.finished
		var r := _job.result.duplicate()
		_job.mutex.unlock()
		if finished:
			_thread.wait_to_finish()   # fil déjà fini : immédiat
			_mapped = bool(r.get("mapped", false))
			_upnp = r.get("upnp") as Object
		else:
			_pending.append(_thread)   # il supprimera lui-même la redirection
			_mapped = false
			_upnp = null
		_thread = null
	if _mapped and _upnp != null:
		var t := Thread.new()
		t.start(_remove.bind(_upnp, _port))
		_pending.append(t)
	_mapped = false
	_upnp = null
	_job = null


## Rejoint les fils UPnP finis ; attend au plus `max_wait_ms` (au total) ceux qui tournent encore (0 : aucune attente).
## Un fil encore vivant après ce délai est abandonné proprement : gardé dans la liste (rejoint au prochain appel), jamais
## attendu sans fin ; si le jeu se ferme avant la réponse de la box, la redirection expire seule (`upnp_lease_s`).
## Renvoie le nombre de fils encore en cours.
static func reap(max_wait_ms := 0) -> int:
	var deadline := Time.get_ticks_msec() + maxi(max_wait_ms, 0)
	var left: Array[Thread] = []
	for t: Thread in _pending:
		while t.is_alive() and Time.get_ticks_msec() < deadline:
			OS.delay_msec(5)
		if t.is_alive():
			left.append(t)
		else:
			t.wait_to_finish()
	_pending = left
	return left.size()
