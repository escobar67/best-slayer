extends RefCounted
## Poignée de main versionnée (ADR-0015 point 3, ADR-0016 point 3 ; plan multijoueur E11a) : fonctions PURES, sans
## réseau, testées seules (`tests/unit/net/handshake_compat_test.gd`).
## L'invité envoie son « bonjour » par `SceneMultiplayer.send_auth` ; l'hôte le vérifie dans `auth_callback` et
## n'appelle `complete_auth` qu'après acceptation : AUCUN RPC n'est échangé avant (ADR-0016, règle « must »).
##
## Format du bonjour : 2 octets = version du PROTOCOLE (entier 16 bits, PREMIER champ, toujours lisible même si la
## suite du format change, pour refuser proprement un client plus ancien ou plus récent), puis un dictionnaire
## encodé par `var_to_bytes` (jamais d'objet : `bytes_to_var` sans objets, `allow_object_decoding` reste faux) :
##   data_version (int), content_hash (String), gen_version (int), version_id (String, BuildInfo), transport (String),
##   hero_id (String, héros choisi par l'invité ; l'hôte le valide), et pour une reconnexion rejoin_slot (int) +
##   rejoin_secret (PackedByteArray, 16 octets) + rejoin_cold (bool, vrai si le jeu de l'invité a redémarré : il n'a
##   plus l'arène et doit la recharger avant de reprendre sa place).
## Réponse de l'hôte : 2 octets de protocole, 1 octet accepté (1) ou refusé (0), puis un dictionnaire
##   {code, guest, host} pour un refus (motif + valeurs de l'invité et de l'hôte), {slot, secret} pour une acceptation.
## Ordre des vérifications : protocole, data_version, content_hash, gen_version, version du jeu (version_id).
##
## Exemple :
##   var hello := Handshake.encode_hello(Handshake.local_info("fantassin"))    # côté invité
##   var verdict := Handshake.check(Handshake.decode_hello(hello), Handshake.local_info(""))   # côté hôte
##   verdict  # {"ok": false, "code": "data_version", "guest": "28", "host": "29"}

const GameData := preload("res://src/core/game_data.gd")
const BuildInfo := preload("res://src/core/build_info.gd")
const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")

## Version du protocole réseau : à incrémenter dès qu'un message (bonjour, RPC, codec) change de format.
## 2 (2026-11-22, E22 à E26) : salon (héros, prêt, mode, difficulté), événement E_TEAM, reconnexion.
## 3 (2026-11-22) : retour après un redémarrage du jeu (`rejoin_cold`), marques de Rouille de l'invité, mutateurs et
## état du héros dans « go ».
## 4 (2026-11-22, retours du premier test entre amis) : pause à plusieurs dans l'état de la partie (E_STATUS : secondes,
## joueurs attendus, surplus de pause), demandes « offer_shown » / « forge_shown », retour au salon après la partie
## (« Rejouer ensemble » : la session reste ouverte).
## 5 (2026-12-03, retours du test coop à 3) : trames des héros envoyées aux invités (E_FRAMES) pour qu'ils voient les
## attaques des autres joueurs.
## 6 (2026-12-16, lot 10 du plan PvP) : mode Débordement en ligne (réglages avec bots, E_PVP, E_PVP_EVT, demande
## « pvp_send », mesure d'aller-retour `_rpc_ping` / `_rpc_pong`, vainqueur par équipe dans la fin de partie).
## 7 (2026-12-21) : Débordement chez l'invité : demande d'accord, affixe et mini-boss en E_PVP_EVT, demande
## « pvp_confirm », marque PvP et échelle des monstres dans E_ENEMY.
const PROTOCOL_VERSION := 7
## Taille au plus d'un bonjour ou d'une réponse (octets) : au-delà, message illisible (protection de l'hôte).
const MAX_BYTES := 1024
## Taille d'un secret de reconnexion (octets).
const SECRET_BYTES := 16

## Motifs de refus de la vérification des versions, dans l'ordre où ils sont testés.
const VERSION_CODES: Array[String] = ["protocol", "data_version", "content_hash", "gen_version", "game_version"]
## Motifs de refus posés par l'hôte après les versions (voir net_session.gd) et motif d'un message illisible.
const CODE_MALFORMED := "malformed"
const CODE_FULL := "full"
const CODE_IN_PROGRESS := "in_progress"
const CODE_BAD_REJOIN := "bad_rejoin"
## Retour après un redémarrage avec le bon secret, mais la place est encore tenue par l'ancienne liaison (l'hôte n'a pas
## encore vu la coupure) : l'invité garde son billet et réessaie.
const CODE_REJOIN_BUSY := "rejoin_busy"


## Versions de CE poste (bonjour de l'invité, référence de l'hôte). `hero_id` : héros choisi (vide côté hôte).
static func local_info(hero_id: String, transport := "enet") -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return {"protocol": PROTOCOL_VERSION, "data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"gen_version": ArenaLayout.GEN_VERSION, "version_id": BuildInfo.version_id(BuildInfo.load_info(), GameData.data_version),
		"transport": transport, "hero_id": hero_id}


## Bonjour encodé : version du protocole sur 2 octets, puis le reste du dictionnaire `info`.
static func encode_hello(info: Dictionary) -> PackedByteArray:
	var body := {}
	for key in ["data_version", "content_hash", "gen_version", "version_id", "transport", "hero_id"]:
		if info.has(key):
			body[key] = info[key]
	if info.has("rejoin_slot"):
		body["rejoin_slot"] = int(info["rejoin_slot"])
		body["rejoin_secret"] = info.get("rejoin_secret", PackedByteArray())
		body["rejoin_cold"] = bool(info.get("rejoin_cold", false))
	return _with_header(int(info.get("protocol", PROTOCOL_VERSION)), -1, body)


## Bonjour décodé : {"protocol": int, ...champs} ; {"protocol": int} seul si la suite est illisible ou d'un autre
## protocole ; {} si même la version est illisible. Ne crée jamais d'objet.
static func decode_hello(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() < 2 or bytes.size() > MAX_BYTES:
		return {}
	var out := {"protocol": bytes.decode_u16(0)}
	if int(out["protocol"]) != PROTOCOL_VERSION or bytes.size() == 2:
		return out
	var body: Variant = bytes_to_var(bytes.slice(2))
	if not (body is Dictionary):
		return out
	for key: Variant in body:
		if key is String:
			out[key] = body[key]
	return out


## Vérifie le bonjour décodé `hello` contre les versions de l'hôte `host` (même forme que `local_info`).
## Renvoie {"ok": true} ou {"ok": false, "code": motif, "guest": valeur de l'invité, "host": valeur de l'hôte}.
static func check(hello: Dictionary, host: Dictionary) -> Dictionary:
	if hello.is_empty() or not hello.has("protocol"):
		return refusal(CODE_MALFORMED, "", "")
	if int(hello["protocol"]) != int(host.get("protocol", PROTOCOL_VERSION)):
		return refusal("protocol", str(hello["protocol"]), str(host.get("protocol", PROTOCOL_VERSION)))
	if not (hello.get("data_version") is int and hello.get("content_hash") is String and hello.get("gen_version") is int
			and hello.get("version_id") is String):
		return refusal(CODE_MALFORMED, "", "")
	for pair in [["data_version", "data_version"], ["content_hash", "content_hash"], ["gen_version", "gen_version"],
			["game_version", "version_id"]]:
		var key: String = pair[1]
		if str(hello[key]) != str(host.get(key, "")):
			return refusal(pair[0], str(hello[key]), str(host.get(key, "")))
	return {"ok": true, "code": "", "guest": "", "host": ""}


## Dictionnaire de refus (motif `code`, valeurs de l'invité et de l'hôte, pour le message affiché).
static func refusal(code: String, guest: String, host: String) -> Dictionary:
	return {"ok": false, "code": code, "guest": guest, "host": host}


## Réponse d'acceptation : emplacement attribué et secret de reconnexion (au seul invité concerné).
static func encode_accept(slot: int, secret: PackedByteArray) -> PackedByteArray:
	return _with_header(PROTOCOL_VERSION, 1, {"slot": slot, "secret": secret})


## Réponse de refus : motif et valeurs (affichés tels quels chez l'invité).
static func encode_refuse(verdict: Dictionary) -> PackedByteArray:
	return _with_header(PROTOCOL_VERSION, 0, {"code": str(verdict.get("code", CODE_MALFORMED)),
		"guest": str(verdict.get("guest", "")), "host": str(verdict.get("host", ""))})


## Réponse décodée par l'invité : {"ok": true, "slot": int, "secret": PackedByteArray} ou
## {"ok": false, "code", "guest", "host"} (un hôte d'un autre protocole donne le motif « protocol »).
static func decode_reply(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() < 3 or bytes.size() > MAX_BYTES:
		return refusal(CODE_MALFORMED, "", "")
	var protocol := bytes.decode_u16(0)
	if protocol != PROTOCOL_VERSION:
		return refusal("protocol", str(PROTOCOL_VERSION), str(protocol))
	var body: Variant = bytes_to_var(bytes.slice(3)) if bytes.size() > 3 else null
	if not (body is Dictionary):
		return refusal(CODE_MALFORMED, "", "")
	var d: Dictionary = body
	if bytes[2] == 1:
		var secret: Variant = d.get("secret")
		if not (d.get("slot") is int) or not (secret is PackedByteArray) or (secret as PackedByteArray).size() != SECRET_BYTES:
			return refusal(CODE_MALFORMED, "", "")
		return {"ok": true, "slot": int(d["slot"]), "secret": secret}
	return refusal(str(d.get("code", CODE_MALFORMED)), str(d.get("guest", "")), str(d.get("host", "")))


## Clé de traduction du motif `code` (assets/i18n/fr.po, « net.refuse.<code> », paramètres : invité puis hôte).
static func reason_key(code: String) -> String:
	return "net.refuse." + (code if code != "" else CODE_MALFORMED)


static func _with_header(protocol: int, accepted: int, body: Dictionary) -> PackedByteArray:
	var head := PackedByteArray()
	head.resize(2 if accepted < 0 else 3)
	head.encode_u16(0, protocol & 0xFFFF)
	if accepted >= 0:
		head[2] = accepted
	head.append_array(var_to_bytes(body))
	return head
