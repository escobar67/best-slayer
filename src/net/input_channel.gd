extends RefCounted
## Canal des entrées d'un invité vers l'hôte (ADR-0015 point 4 ; plan multijoueur E10a, E19) : RPC NON FIABLE ORDONNÉ
## sur le canal 2. Chaque paquet porte les `frames_per_packet` DERNIÈRES trames de l'invité (net.json, 9) : une rafale de
## 8 paquets perdus de suite est encore rattrapée par le paquet suivant (perte en rafales du Wi-Fi, mesurée au harnais le
## 2026-11-22). Fonctions pures et deux petites classes, testées sans réseau (`tests/unit/net/input_channel_test.gd`).
##
## Format d'un paquet (v2, E19) : nombre de trames N u8 (1 à MAX_FRAMES), tick de la plus ancienne u32 (compteur de
## l'invité ; les suivantes ont les ticks qui suivent), puis N trames de FRAME_BYTES octets, de la plus ancienne à la plus
## récente : direction x et y en s8 (±127 = ±1), lacet u16 (tour complet sur 65 536 pas, ±0,003°), boutons u8 (fronts
## montants), boutons tenus u8, puis la visée (viseur fixe, 2026-12-02) : lacet visé u16 et tangage visé s16 (±32 767 =
## ±π/2). 9 trames = 95 octets. L'hôte renumérote et borne chaque trame
## (`MatchServer.sanitize_frame`) : rien de ce que l'invité écrit n'est cru (tick, boutons inconnus, direction trop
## longue, lacet).
##
## Exemple :
##   var tx := InputChannel.Sender.new()                    # invité
##   net.rpc_id(1, "_rpc_input", tx.push(frame))            # à chaque tick
##   var rx := InputChannel.Receiver.new()                  # hôte, un par emplacement
##   rx.receive(packet)                                     # trames nouvelles seulement, dans l'ordre
##   var f := rx.pop()                                      # une par tick (null : rien de neuf, le héros répète)

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
## Chemin de ce script : les classes internes l'appellent par `load(SCRIPT_PATH)` (en Godot 4.7.2, une classe interne
## qui appelle directement une fonction statique du script englobant bloque l'analyseur).
const SCRIPT_PATH := "res://src/net/input_channel.gd"

## Canal ENet des entrées (ADR-0015 point 2 : 0 fiable, 1 instantanés, 2 entrées).
const CHANNEL := 2
## Octets de l'en-tête d'un paquet (nombre de trames, tick de la première) et d'une trame encodée.
const HEADER_BYTES := 5
const FRAME_BYTES := 10
## Trames au plus dans un paquet (au-delà, paquet illisible : protection de l'hôte).
const MAX_FRAMES := 16
## Un tick plus ancien de plus de RESET_GAP ticks que le dernier reçu = compteur de l'invité remis à zéro (nouveau
## héros) : il est accepté et repart de là, au lieu de passer pour un doublon pour toujours.
const RESET_GAP := 600
## Trames au plus en attente chez l'hôte, quoi qu'envoie l'invité (des ticks alternés loin l'un de l'autre passent la
## déduplication par RESET_GAP) : au-delà, les plus anciennes sont fusionnées dans la suivante (relecture SEC-002).
const MAX_PENDING := 2 * MAX_FRAMES


## Paquet des trames `frames` (dans l'ordre donné, ticks qui se suivent : seule la suite de ticks consécutifs qui finit
## par la dernière trame est gardée, au plus MAX_FRAMES). Fonction pure.
static func encode(frames: Array) -> PackedByteArray:
	if frames.is_empty():
		return PackedByteArray()
	var first := frames.size() - 1
	while first > 0 and frames.size() - first < MAX_FRAMES \
			and int(frames[first - 1].get("tick")) == int(frames[first].get("tick")) - 1:
		first -= 1
	var count := frames.size() - first
	var out := PackedByteArray()
	out.resize(HEADER_BYTES + count * FRAME_BYTES)
	out[0] = count
	out.encode_u32(1, int(frames[first].get("tick")) & 0xFFFFFFFF)
	var o := HEADER_BYTES
	for i in range(first, frames.size()):
		var f: RefCounted = frames[i]
		var mv: Vector2 = f.get("move")
		out.encode_s8(o, _q8(mv.x))
		out.encode_s8(o + 1, _q8(mv.y))
		out.encode_u16(o + 2, _q16_yaw(float(f.get("yaw"))))
		out[o + 4] = int(f.get("buttons")) & 0xFF
		out[o + 5] = int(f.get("held")) & 0xFF
		var aim_yaw := float(f.get("aim_yaw"))
		out.encode_u16(o + 6, _q16_yaw(aim_yaw if is_finite(aim_yaw) else float(f.get("yaw"))))   # sans visée : le lacet
		out.encode_s16(o + 8, _q16_pitch(float(f.get("aim_pitch"))))
		o += FRAME_BYTES
	return out


## Trames d'un paquet, de la plus ancienne à la plus récente ; [] si le paquet est illisible (taille ou nombre faux).
static func decode(bytes: PackedByteArray) -> Array:
	if bytes.is_empty():
		return []
	var count := int(bytes[0])
	if count < 1 or count > MAX_FRAMES or bytes.size() != HEADER_BYTES + count * FRAME_BYTES:
		return []
	var tick := int(bytes.decode_u32(1))
	var out: Array = []
	var o := HEADER_BYTES
	for i in count:
		out.append(InputFrame.make(tick + i,
			Vector2(float(bytes.decode_s8(o)) / 127.0, float(bytes.decode_s8(o + 1)) / 127.0),
			float(bytes.decode_u16(o + 2)) / 65536.0 * TAU - PI, int(bytes[o + 4]), int(bytes[o + 5])).call("with_aim",
			float(bytes.decode_u16(o + 6)) / 65536.0 * TAU - PI, float(bytes.decode_s16(o + 8)) / 32767.0 * PI * 0.5))
		o += FRAME_BYTES
	return out


## Trame telle que l'hôte la lira après le réseau (direction sur 8 bits, lacet sur 16 bits). Le héros prédit de
## l'invité simule CELLE-CI (E19) : sinon l'arrondi de la direction écarte l'invité de l'hôte de quelques millimètres
## à chaque tick. Fonction pure.
static func as_received(frame: RefCounted) -> RefCounted:
	var out: Array = decode(encode([frame]))
	return out[0] if not out.is_empty() else frame


static func _q8(v: float) -> int:
	if not is_finite(v):
		return 0
	return clampi(roundi(v * 127.0), -127, 127)


## Lacet ramené dans [−π, π) puis sur 16 bits (un lacet non fini vaut 0).
static func _q16_yaw(yaw: float) -> int:
	if not is_finite(yaw):
		yaw = 0.0
	return roundi((wrapf(yaw, -PI, PI) + PI) / TAU * 65536.0) & 0xFFFF


## Tangage visé borné à ±π/2 puis sur 16 bits signés (un tangage non fini vaut 0).
static func _q16_pitch(pitch: float) -> int:
	if not is_finite(pitch):
		pitch = 0.0
	return clampi(roundi(pitch / (PI * 0.5) * 32767.0), -32767, 32767)


## Côté invité : garde les dernières trames et fabrique le paquet du tick.
class Sender extends RefCounted:
	## Trames par paquet (net.json > input_frames_per_packet).
	var frames_per_packet := 9
	var _history: Array = []

	## Ajoute la trame du tick et renvoie le paquet à envoyer (les `frames_per_packet` dernières trames). Un tick qui ne
	## suit pas le précédent (nouveau héros, compteur remis à zéro) repart d'un historique vide.
	func push(frame: RefCounted) -> PackedByteArray:
		if not _history.is_empty() and int(frame.get("tick")) != int(_history[-1].get("tick")) + 1:
			_history.clear()
		_history.append(frame)
		while _history.size() > clampi(frames_per_packet, 1, MAX_FRAMES):
			_history.pop_front()
		return load(SCRIPT_PATH).encode(_history)


## Côté hôte, une instance par emplacement : ne garde que les trames NOUVELLES (tick > dernier reçu), dans l'ordre, et
## les rend une par tick. Petit tampon de gigue (net.json > jitter_buffer_ticks) : au-delà, les trames les plus
## anciennes sont fusionnées dans la suivante (leurs appuis gardés, leur direction remplacée) pour borner le retard
## sans jamais perdre un appui. L'horloge de l'invité (E14) affinera ce tampon.
class Receiver extends RefCounted:
	## Trames au plus en attente avant fusion.
	var buffer_ticks := 3
	## Dernier tick de l'invité accepté (−1 : rien reçu).
	var last_tick := -1
	## Compteurs (journal réseau, F3) : trames acceptées, doublons ignorés, paquets illisibles, trames fusionnées.
	var received := 0
	var duplicates := 0
	var malformed := 0
	var merged := 0
	## Audit point 11 : avance au plus, en ticks, d'une trame sur le tick de l'hôte (net.json > input_max_lead_ticks,
	## 0 = pas de contrôle). Le tick de l'invité (compteur de son héros) n'est pas celui de l'hôte : l'écart
	## « tick de la trame − tick de l'hôte » de référence est pris à la première trame (et à chaque remise à zéro), puis
	## abaissé quand l'invité prend du retard ; une trame au-delà de référence + max_lead_ticks est rejetée (`ahead`,
	## elle reviendra dans les paquets suivants, redondance). Si l'invité reste en avance max_lead_ticks ticks de suite
	## (l'hôte s'est figé et a perdu des ticks), la référence est reprise (`reanchored`) : le budget de pas
	## (`step_credit`) borne de toute façon ce que joue son héros.
	var max_lead_ticks := 0
	## Compteurs (journal réseau) : trames rejetées trop en avance, références reprises, pas de rattrapage refusés.
	var ahead := 0
	var reanchored := 0
	var budget_denied := 0
	## Audit point 11 : pas de rattrapage encore permis au héros (host_inputs, net.json > input_step_budget_margin ;
	## −1 : pas encore initialisé, vaut alors la marge). Au plus N + marge pas sur toute fenêtre de N ticks de l'hôte.
	var step_credit := -1
	var _buffer: Array = []
	var _lead_base := 0
	var _has_lead_base := false
	var _ahead_since := -1

	## Lit un paquet : garde ses trames nouvelles. Renvoie leur nombre (0 pour un paquet illisible ou déjà vu).
	## `host_tick` : tick de l'hôte à la réception (contrôle d'avance, `max_lead_ticks`) ; −1 : pas de contrôle.
	func receive(bytes: PackedByteArray, host_tick := -1) -> int:
		var frames: Array = load(SCRIPT_PATH).decode(bytes)
		if frames.is_empty():
			malformed += 1
			return 0
		var added := 0
		for f: RefCounted in frames:
			var t := int(f.get("tick"))
			if t <= last_tick and t >= last_tick - RESET_GAP:
				duplicates += 1
				continue
			if host_tick >= 0 and max_lead_ticks > 0 and not _lead_ok(t, host_tick):
				continue
			last_tick = t
			_buffer.append(f)
			added += 1
		while _buffer.size() > MAX_PENDING:
			_merge_oldest()
		received += added
		return added

	## Contrôle d'avance d'une trame nouvelle `t` reçue au tick `host_tick` de l'hôte (voir `max_lead_ticks`). Vrai si
	## elle est gardée.
	func _lead_ok(t: int, host_tick: int) -> bool:
		var offset := t - host_tick
		if not _has_lead_base or t < last_tick - RESET_GAP:   # première trame ou compteur de l'invité remis à zéro
			_lead_base = offset
			_has_lead_base = true
		elif offset > _lead_base + max_lead_ticks:
			if _ahead_since < 0:
				_ahead_since = host_tick
			if host_tick - _ahead_since < max_lead_ticks:
				ahead += 1
				return false
			_lead_base = offset   # en avance depuis max_lead_ticks ticks : l'hôte a perdu des ticks, référence reprise
			reanchored += 1
		else:
			_lead_base = mini(_lead_base, offset)
		_ahead_since = -1
		return true

	## Fusionne la plus ancienne trame en attente dans la suivante (ses appuis gardés, sa direction remplacée).
	func _merge_oldest() -> void:
		var old: RefCounted = _buffer.pop_front()
		var nxt: RefCounted = _buffer[0]
		nxt.set("buttons", int(nxt.get("buttons")) | int(old.get("buttons")))
		merged += 1

	## Trame à appliquer à ce tick, ou null s'il n'y a rien de neuf (le héros répète alors sa dernière trame sans ses
	## appuis, `player.gd > _next_frame`).
	func pop() -> RefCounted:
		while _buffer.size() > maxi(buffer_ticks, 1):
			_merge_oldest()
		return _buffer.pop_front() if not _buffer.is_empty() else null

	## Trames en attente.
	func pending() -> int:
		return _buffer.size()
