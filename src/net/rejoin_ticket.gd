extends RefCounted
## Billet de retour d'un invité (plan multijoueur, 2026-11-22 ; ADR-0015 §10, GDD Multijoueur PVE « Cas limites ») :
## pendant la partie, l'invité garde sur disque l'adresse de l'hôte, son emplacement et son secret de reconnexion, avec
## l'heure de son dernier signe de vie. Si son jeu plante ou s'il le tue, il le relance, rejoint la même adresse et
## reprend sa place tant que le délai de grâce de l'hôte (`net.json > reconnect_grace_s`) n'est pas dépassé. Effacé à
## toute fin normale (fin de partie, départ, hôte parti, abandon de la reconnexion).
## Le secret ne vaut que pour CETTE partie et CET emplacement (128 bits, ADR-0016) ; le billet reste dans le profil du
## joueur (`user://`), jamais dans un journal.
##
## Exemple :
##   var t := RejoinTicket.make("100.64.0.7:24680", 2, secret, 1763800000, 37)
##   RejoinTicket.usable(t, "100.64.0.7:24680", 1763800030, 60.0, 37)   # {"slot": 2, "secret": secret}

const PATH := "user://net/rejoin.json"
const SECRET_BYTES := 16


## Billet : adresse de l'hôte `target` (forme de `key`), emplacement, secret, dernier signe de vie (s Unix) et
## data_version de la partie. Pure.
static func make(target: String, slot: int, secret: PackedByteArray, alive_unix: int, data_version: int) -> Dictionary:
	return {"target": target, "slot": slot, "secret": secret.hex_encode(), "alive": alive_unix,
		"data_version": data_version}


## Clé d'adresse comparable d'un essai à l'autre : « adresse:port » en minuscules (forme de `DirectLobby.parse_target`).
## Pure.
static func key(target: Dictionary) -> String:
	return ("%s:%d" % [str(target.get("address", "")), int(target.get("port", 0))]).to_lower()


## Ce que le billet `ticket` permet en rejoignant `target` à `now_unix` : {"slot": int, "secret": PackedByteArray} s'il
## vise la même adresse et la même data_version, que l'emplacement est celui d'un invité (≥ 2), que le secret a la bonne
## taille et que le dernier signe de vie date de moins de `grace_s` ; sinon {}. Pure.
static func usable(ticket: Dictionary, target: String, now_unix: int, grace_s: float, data_version: int) -> Dictionary:
	if not (ticket.get("target") is String) or not (ticket.get("slot") is int or ticket.get("slot") is float):
		return {}
	if str(ticket["target"]) != target or int(ticket.get("data_version", -1)) != data_version:
		return {}
	var slot := int(ticket["slot"])
	var hex := str(ticket.get("secret", ""))
	var age := now_unix - int(ticket.get("alive", 0))
	if slot < 2 or hex.length() != SECRET_BYTES * 2 or not hex.is_valid_hex_number() or age < 0 or age > grace_s:
		return {}
	return {"slot": slot, "secret": hex.hex_decode()}


## Fenêtre (s) pendant laquelle un billet vaut, d'après les réglages réseau `net_cfg` : le délai de grâce de l'hôte
## compte depuis la coupure QU'IL VOIT, jusqu'à `timeout_max_ms` après la dernière trame, et le dernier signe de vie
## écrit peut dater d'une période d'écriture (`rejoin_ticket_period_s`) avant l'arrêt. L'hôte reste juge. Pure.
static func window_s(net_cfg: Dictionary) -> float:
	return float(net_cfg.get("reconnect_grace_s", 60.0)) + float(net_cfg.get("timeout_max_ms", 15000)) / 1000.0 \
		+ float(net_cfg.get("rejoin_ticket_period_s", 5.0))


## Écrit le billet dans `path` (dossier créé au besoin), par un fichier temporaire renommé : un arrêt brutal pendant
## l'écriture laisse l'ancien billet entier. Renvoie vrai s'il est écrit.
static func save(ticket: Dictionary, path := PATH) -> bool:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(path.get_base_dir()))
	var tmp := path + ".tmp"
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return false
	f.store_string(JSON.stringify(ticket))
	f.close()
	var from := ProjectSettings.globalize_path(tmp)
	var to := ProjectSettings.globalize_path(path)
	if DirAccess.rename_absolute(from, to) == OK:
		return true
	DirAccess.remove_absolute(to)   # système qui ne remplace pas un fichier existant en renommant
	return DirAccess.rename_absolute(from, to) == OK


## Billet lu dans `path`, ou {} s'il n'existe pas ou est illisible.
static func read(path := PATH) -> Dictionary:
	if not FileAccess.file_exists(path):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	return parsed if parsed is Dictionary else {}


## Efface le billet de `path` (sans effet s'il n'existe pas).
static func clear(path := PATH) -> void:
	if FileAccess.file_exists(path):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
