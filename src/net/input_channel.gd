extends RefCounted
## Canal des entrées d'un invité vers l'hôte (ADR-0015 point 4 ; plan multijoueur E10a) : RPC NON FIABLE ORDONNÉ sur le
## canal 2. Chaque paquet porte les `frames_per_packet` (3) DERNIÈRES trames de l'invité : une trame perdue est
## presque toujours rattrapée par l'un des deux paquets suivants (mesuré par le prototype : 2,6 ko/s montants).
## Fonctions pures et deux petites classes, testées sans réseau (`tests/unit/net/input_channel_test.gd`).
##
## Format d'un paquet : 1 octet = nombre de trames N (1 à MAX_FRAMES), puis N trames de FRAME_BYTES octets, de la plus
## ancienne à la plus récente : tick u32 (compteur de l'invité), direction x et y en s8 (±127 = ±1), lacet f32,
## boutons u8 (fronts montants), boutons tenus u8. L'hôte renumérote et borne chaque trame (`MatchServer.sanitize_frame`) :
## rien de ce que l'invité écrit n'est cru (tick, boutons inconnus, direction trop longue, lacet non fini).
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
## Octets d'une trame encodée.
const FRAME_BYTES := 12
## Trames au plus dans un paquet (au-delà, paquet illisible : protection de l'hôte).
const MAX_FRAMES := 8
## Un tick plus ancien de plus de RESET_GAP ticks que le dernier reçu = compteur de l'invité remis à zéro (nouveau
## héros) : il est accepté et repart de là, au lieu de passer pour un doublon pour toujours.
const RESET_GAP := 600
## Trames au plus en attente chez l'hôte, quoi qu'envoie l'invité (des ticks alternés loin l'un de l'autre passent la
## déduplication par RESET_GAP) : au-delà, les plus anciennes sont fusionnées dans la suivante (relecture SEC-002).
const MAX_PENDING := 2 * MAX_FRAMES


## Paquet des trames `frames` (dans l'ordre donné). Fonction pure.
static func encode(frames: Array) -> PackedByteArray:
	var count := mini(frames.size(), MAX_FRAMES)
	var out := PackedByteArray()
	out.resize(1 + count * FRAME_BYTES)
	out[0] = count
	var o := 1
	for i in range(frames.size() - count, frames.size()):
		var f: RefCounted = frames[i]
		var mv: Vector2 = f.get("move")
		out.encode_u32(o, int(f.get("tick")) & 0xFFFFFFFF)
		out.encode_s8(o + 4, _q8(mv.x))
		out.encode_s8(o + 5, _q8(mv.y))
		out.encode_float(o + 6, float(f.get("yaw")))
		out[o + 10] = int(f.get("buttons")) & 0xFF
		out[o + 11] = int(f.get("held")) & 0xFF
		o += FRAME_BYTES
	return out


## Trames d'un paquet, de la plus ancienne à la plus récente ; [] si le paquet est illisible (taille ou nombre faux).
static func decode(bytes: PackedByteArray) -> Array:
	if bytes.is_empty():
		return []
	var count := int(bytes[0])
	if count < 1 or count > MAX_FRAMES or bytes.size() != 1 + count * FRAME_BYTES:
		return []
	var out: Array = []
	var o := 1
	for i in count:
		out.append(InputFrame.make(int(bytes.decode_u32(o)),
			Vector2(float(bytes.decode_s8(o + 4)) / 127.0, float(bytes.decode_s8(o + 5)) / 127.0),
			bytes.decode_float(o + 6), int(bytes[o + 10]), int(bytes[o + 11])))
		o += FRAME_BYTES
	return out


## Trame telle que l'hôte la lira après le réseau (direction sur 8 bits, lacet en flottant 32 bits). Le héros prédit de
## l'invité simule CELLE-CI (E19) : sinon l'arrondi de la direction écarte l'invité de l'hôte de quelques millimètres
## à chaque tick. Fonction pure.
static func as_received(frame: RefCounted) -> RefCounted:
	var out: Array = decode(encode([frame]))
	return out[0] if not out.is_empty() else frame


static func _q8(v: float) -> int:
	if not is_finite(v):
		return 0
	return clampi(roundi(v * 127.0), -127, 127)


## Côté invité : garde les dernières trames et fabrique le paquet du tick.
class Sender extends RefCounted:
	## Trames par paquet (net.json > input_frames_per_packet).
	var frames_per_packet := 3
	var _history: Array = []

	## Ajoute la trame du tick et renvoie le paquet à envoyer (les `frames_per_packet` dernières trames).
	func push(frame: RefCounted) -> PackedByteArray:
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
	var _buffer: Array = []

	## Lit un paquet : garde ses trames nouvelles. Renvoie leur nombre (0 pour un paquet illisible ou déjà vu).
	func receive(bytes: PackedByteArray) -> int:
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
			last_tick = t
			_buffer.append(f)
			added += 1
		while _buffer.size() > MAX_PENDING:
			_merge_oldest()
		received += added
		return added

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
