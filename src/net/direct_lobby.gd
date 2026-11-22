extends RefCounted
## « Se trouver » sans plateforme (ADR-0016 point 1, `LobbyService` ; plan multijoueur E10a) : l'hôte écoute sur un
## port, l'invité saisit l'adresse de l'hôte (IP du réseau local, IP publique avec port ouvert, ou nom / IP d'un réseau
## privé Tailscale / ZeroTier), avec ou sans port. Plus tard, `SteamLobby` (salons, invitations) prendra le relais
## derrière la même interface.
##
## Exemple :
##   DirectLobby.parse_target("192.168.1.20:24680", 24680)   # {"ok": true, "address": "192.168.1.20", "port": 24680}
##   DirectLobby.parse_target("[::1]", 24680)                # IPv6 entre crochets : {"ok": true, "address": "::1", ...}
##   DirectLobby.parse_target("mon-pc:99999", 24680)         # {"ok": false, "reason": "bad_port"}

## Ports utilisables (au-dessous de 1024 : ports réservés du système).
const PORT_MIN := 1024
const PORT_MAX := 65535


## Ce que l'hôte ouvre : {"port": int, "max_players": int} d'après net.json (port `port_override` s'il est > 0).
static func host_config(cfg: Dictionary, port_override := 0) -> Dictionary:
	var out := cfg.duplicate()
	out["port"] = port_override if port_override > 0 else int(cfg.get("port", 24680))
	out["max_players"] = int(cfg.get("max_players", 4))
	return out


## L'invité n'envoie pas d'invitation : seulement une adresse.
static func can_invite() -> bool:
	return false


## Adresse saisie → {"ok": true, "address": String, "port": int} ou {"ok": false, "reason": "empty" | "bad_port" |
## "bad_address"}. `default_port` quand le texte n'en donne pas. Accepte « hôte », « hôte:port », « [IPv6] »,
## « [IPv6]:port » et une IPv6 nue. Fonction pure (ne résout pas le nom).
static func parse_target(text: String, default_port: int) -> Dictionary:
	var t := text.strip_edges()
	if t.is_empty():
		return {"ok": false, "reason": "empty"}
	var address := t
	var port_text := ""
	if t.begins_with("["):
		var close := t.find("]")
		if close < 0:
			return {"ok": false, "reason": "bad_address"}
		address = t.substr(1, close - 1)
		var rest := t.substr(close + 1)
		if rest.begins_with(":"):
			port_text = rest.substr(1)
		elif not rest.is_empty():
			return {"ok": false, "reason": "bad_address"}
	elif t.count(":") == 1:
		address = t.get_slice(":", 0)
		port_text = t.get_slice(":", 1)
	# Plusieurs « : » sans crochets : IPv6 nue, sans port
	if address.is_empty() or address.contains(" ") or address.contains("/"):
		return {"ok": false, "reason": "bad_address"}
	var port := default_port
	if not port_text.is_empty():
		if not port_text.is_valid_int():
			return {"ok": false, "reason": "bad_port"}
		port = int(port_text)
	if port < PORT_MIN or port > PORT_MAX:
		return {"ok": false, "reason": "bad_port"}
	return {"ok": true, "address": address, "port": port}


## Genre d'une adresse IPv4 : "loopback", "link_local", "private" (10/8, 172.16/12, 192.168/16), "cgnat" (100.64/10 :
## opérateur partagé, ou réseau privé Tailscale), "public", ou "" (pas une IPv4). Pure.
static func ipv4_kind(address: String) -> String:
	var parts := address.split(".")
	if parts.size() != 4:
		return ""
	var b: Array[int] = []
	for p in parts:
		if not p.is_valid_int() or int(p) < 0 or int(p) > 255:
			return ""
		b.append(int(p))
	if b[0] == 127:
		return "loopback"
	if b[0] == 169 and b[1] == 254:
		return "link_local"
	if b[0] == 10 or (b[0] == 172 and b[1] >= 16 and b[1] <= 31) or (b[0] == 192 and b[1] == 168):
		return "private"
	if b[0] == 100 and b[1] >= 64 and b[1] <= 127:
		return "cgnat"
	return "public"


## Adresses de ce PC à donner aux amis, parmi `addresses` (IP.get_local_addresses()) : les IPv4 du réseau local, puis
## celles d'un réseau privé (Tailscale 100.64/10), sans boucle locale ni lien local, sans doublon. Pure.
static func shareable_addresses(addresses: Array) -> Array[String]:
	var lan: Array[String] = []
	var tunnel: Array[String] = []
	for a: Variant in addresses:
		var text := str(a)
		match ipv4_kind(text):
			"private", "public":
				if not lan.has(text):
					lan.append(text)
			"cgnat":
				if not tunnel.has(text):
					tunnel.append(text)
	lan.sort()
	tunnel.sort()
	return lan + tunnel
