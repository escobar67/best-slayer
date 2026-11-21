# PROTOTYPE - NOT FOR PRODUCTION
# Question: 2 instances ENet 127.0.0.1, poignée de main RPC, coût des instantanés/entrées (ADR-0015)
# Date: 2026-11-21
extends Node

const SERVER_INFO := {"protocol": 1, "data_version": "3", "content_hash": "abc123", "gen_version": 1}
const N_H := 4
const N_E := 60
const N_P := 30
const N_ALL := 94
const REC := 12
const HDR := 7
const INP_SZ := 10

var is_server := false
var mode := "packed"
var hz := 20
var dur := 8.0
var moving_pct := 100
var gen := 1
var inp_mode := "1"
var port := 24680
var peer: ENetMultiplayerPeer
var tick := 0
var running := false
var client_id := 0
var t0 := 0
var boot_t := 0
var snap_i := 0
var last_sent := {}
# stats instantanés (client)
var n_snaps := 0
var sum_payload := 0
var max_payload := 0
var last_tick := -1
var lost := 0
var reorder := 0
var last_arr := 0
var max_gap_ms := 0.0
var max_err := 0.0
var state := {}
var hist: Array = []
# stats entrées (serveur)
var in_pkts := 0
var in_bytes_payload := 0
var in_seen := {}
var in_min := 1 << 30
var in_max := -1

func _ready() -> void:
	boot_t = Time.get_ticks_msec()
	for a in OS.get_cmdline_user_args():
		if a == "--server": is_server = true
		elif a.begins_with("--mode="): mode = a.substr(7)
		elif a.begins_with("--hz="): hz = int(a.substr(5))
		elif a.begins_with("--dur="): dur = float(a.substr(6))
		elif a.begins_with("--moving="): moving_pct = int(a.substr(9))
		elif a.begins_with("--gen="): gen = int(a.substr(6))
		elif a.begins_with("--inp="): inp_mode = a.substr(6)
		elif a.begins_with("--port="): port = int(a.substr(7))
	peer = ENetMultiplayerPeer.new()
	var err: int
	if is_server:
		err = peer.create_server(port, 4)
	else:
		err = peer.create_client("127.0.0.1", port)
	say("create %s -> err=%d  mode=%s hz=%d moving=%d%% inp=%s gen=%d" % ["server" if is_server else "client", err, mode, hz, moving_pct, inp_mode, gen])
	multiplayer.multiplayer_peer = peer
	multiplayer.peer_connected.connect(func(id: int) -> void:
		say("peer_connected %d" % id)
		if not is_server:
			hello.rpc_id(1, {"protocol": 1, "data_version": "3", "content_hash": "abc123", "gen_version": gen}))
	multiplayer.peer_disconnected.connect(func(id: int) -> void: say("peer_disconnected %d" % id))
	multiplayer.connection_failed.connect(func() -> void:
		say("connection_failed"); get_tree().quit(2))
	multiplayer.server_disconnected.connect(func() -> void:
		say("server_disconnected"); if running: get_tree().quit(2))

func say(s: String) -> void:
	print("[%s %6.2fs] %s" % ["SRV" if is_server else "CLI", (Time.get_ticks_msec() - boot_t) / 1000.0, s])

# ---------- modèle d'entités déterministe ----------
func ent_id(k: int) -> int:
	if k < N_H: return 1 + k
	if k < N_H + N_E: return 100 + (k - N_H)
	return 1000 + (k - N_H - N_E)

func id_k(id: int) -> int:
	if id < 100: return id - 1
	if id < 1000: return N_H + id - 100
	return N_H + N_E + id - 1000

# retourne [x, y, z, yaw, hp, etat]
func ent_state(k: int, t: int) -> Array:
	var s := t / 60.0
	if k < N_H:
		var a := s * 0.5 + k * TAU / 4.0
		var r := 6.0 + k
		return [r * cos(a), 0.0, r * sin(a), a + PI / 2.0, 1000 - (t / 30 + k) % 200, 0]
	if k < N_H + N_E:
		var j := k - N_H
		var cx := fposmod(j * 7.3, 40.0) - 20.0
		var cz := fposmod(j * 11.1, 40.0) - 20.0
		var rad := 3.0 + (j % 5)
		var w := 0.8 + (j % 3) * 0.3
		var moving := j < N_E * moving_pct / 100
		var ts := s if moving else 0.0
		var a := ts * w + j
		return [cx + rad * cos(a), 0.0, cz + rad * sin(a), a + PI / 2.0, 500 - 10 * ((t / 300 + j) % 10), (t / 180 + j) % 4]
	var p := k - N_H - N_E
	var life := 90
	var age := (t + p * 3) % life
	var ang := p * 0.9
	return [-30.0 + cos(ang) * age * 0.3, 1.0, -30.0 + sin(ang) * age * 0.3, ang, life - age, 0]

func q16(v: float) -> int:
	return clampi(roundi((v + 64.0) / 128.0 * 65535.0), 0, 65535)

func dq16(q: int) -> float:
	return q / 65535.0 * 128.0 - 64.0

func quant(k: int, t: int) -> PackedInt32Array:
	var s := ent_state(k, t)
	var yaw: float = s[3]
	return PackedInt32Array([q16(s[0]), q16(s[1]), q16(s[2]), int(fposmod(yaw, TAU) / TAU * 256.0) & 255, clampi(int(s[4]), 0, 65535), int(s[5]) & 255])

# ---------- poignée de main ----------
@rpc("any_peer", "call_remote", "reliable")
func hello(info: Dictionary) -> void:
	if not multiplayer.is_server(): return
	var id := multiplayer.get_remote_sender_id()
	var reason := ""
	for k in SERVER_INFO:
		if info.get(k) != SERVER_INFO[k]:
			reason += "%s: client=%s serveur=%s; " % [k, str(info.get(k)), str(SERVER_INFO[k])]
	if reason == "":
		say("hello de %d ACCEPTE" % id)
		hello_result.rpc_id(id, true, "")
		client_id = id
		t0 = Time.get_ticks_usec()
		_pop_all()
		tick = 0
		running = true
	else:
		say("hello de %d REFUSE: %s" % [id, reason])
		hello_result.rpc_id(id, false, reason)
		get_tree().create_timer(0.3).timeout.connect(func() -> void: peer.disconnect_peer(id))
		get_tree().create_timer(1.5).timeout.connect(func() -> void: get_tree().quit(0))

@rpc("authority", "call_remote", "reliable")
func hello_result(ok: bool, reason: String) -> void:
	say("hello_result ok=%s reason='%s'" % [ok, reason])
	if ok:
		t0 = Time.get_ticks_usec()
		_pop_all()
		running = true
	else:
		print("RESULT handshake=REFUSED reason=", reason)
		get_tree().create_timer(1.0).timeout.connect(func() -> void: get_tree().quit(0))

func _pop_all() -> Array:
	var h := peer.host
	return [h.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_DATA), h.pop_statistic(ENetConnection.HOST_TOTAL_SENT_DATA),
		h.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_PACKETS), h.pop_statistic(ENetConnection.HOST_TOTAL_SENT_PACKETS)]

# ---------- boucle 60 Hz ----------
func _physics_process(_dt: float) -> void:
	if (Time.get_ticks_msec() - boot_t) / 1000.0 > dur + 20.0:
		say("garde-fou temps"); get_tree().quit(3)
	if not running: return
	tick += 1
	if is_server:
		if tick % (60 / hz) == 0: send_snapshot()
		if (Time.get_ticks_usec() - t0) / 1e6 >= dur: finish_server()
	else:
		send_input()

func send_snapshot() -> void:
	snap_i += 1
	var key := (snap_i - 1) % hz == 0
	match mode:
		"naive":
			var ents: Array = []
			for k in N_ALL:
				var s := ent_state(k, tick)
				ents.append({"id": ent_id(k), "pos": Vector3(s[0], s[1], s[2]), "yaw": s[3], "hp": s[4], "st": s[5]})
			snap_naive.rpc_id(client_id, tick, ents)
		"packed", "delta":
			var recs: Array = []
			for k in N_ALL:
				var q := quant(k, tick)
				if mode == "delta" and not key and k >= N_H and k < N_H + N_E and last_sent.get(k) == q:
					continue
				last_sent[k] = q
				recs.append([ent_id(k), q])
			var b := PackedByteArray()
			b.resize(HDR + recs.size() * REC)
			b.encode_u32(0, tick)
			b.encode_u8(4, 1 if key else 0)
			b.encode_u16(5, recs.size())
			var o := HDR
			for r in recs:
				var q: PackedInt32Array = r[1]
				b.encode_u16(o, r[0]); b.encode_u16(o + 2, q[0]); b.encode_u16(o + 4, q[1]); b.encode_u16(o + 6, q[2])
				b.encode_u8(o + 8, q[3]); b.encode_u16(o + 9, q[4]); b.encode_u8(o + 11, q[5])
				o += REC
			snap_packed.rpc_id(client_id, b)

@rpc("authority", "call_remote", "unreliable_ordered", 1)
func snap_naive(t: int, ents: Array) -> void:
	var payload := var_to_bytes([t, ents]).size()
	var err := 0.0
	for e in ents:
		var s := ent_state(id_k(e["id"]), t)
		err = maxf(err, (e["pos"] as Vector3).distance_to(Vector3(s[0], s[1], s[2])))
	on_snap(t, payload, err)

@rpc("authority", "call_remote", "unreliable_ordered", 1)
func snap_packed(b: PackedByteArray) -> void:
	var t := b.decode_u32(0)
	var n := b.decode_u16(5)
	var o := HDR
	for i in n:
		state[b.decode_u16(o)] = [b.decode_u16(o + 2), b.decode_u16(o + 4), b.decode_u16(o + 6)]
		o += REC
	var err := 0.0
	for id in state:
		var s := ent_state(id_k(id), t)
		var q: Array = state[id]
		var e1 := Vector3(dq16(q[0]), dq16(q[1]), dq16(q[2])).distance_to(Vector3(s[0], s[1], s[2]))
		if e1 > 1.0 and OS.get_environment("DBG") != "": say("err %.2f id=%d t=%d q=%s s=%s" % [e1, id, t, q, s])
		err = maxf(err, e1)
	on_snap(t, b.size(), err)

func on_snap(t: int, payload: int, err: float) -> void:
	var now := Time.get_ticks_usec()
	n_snaps += 1
	sum_payload += payload
	max_payload = maxi(max_payload, payload)
	max_err = maxf(max_err, err)
	var step := 60 / hz
	if last_tick >= 0:
		var d := t - last_tick
		if d <= 0: reorder += 1
		elif d > step: lost += d / step - 1
		max_gap_ms = maxf(max_gap_ms, (now - last_arr) / 1000.0)
	last_tick = maxi(last_tick, t)
	last_arr = now

# ---------- entrées client -> serveur ----------
func send_input() -> void:
	var s := tick / 60.0
	var f := PackedByteArray()
	f.resize(INP_SZ)
	f.encode_u32(0, tick)
	f.encode_s8(4, int(sin(s * 2.0) * 127.0))
	f.encode_s8(5, int(cos(s * 2.0) * 127.0))
	f.encode_s16(6, int(s * 1000.0) & 0x7fff)
	f.encode_u16(8, tick & 0xF)
	hist.append(f)
	if hist.size() > 3: hist.pop_front()
	var pkt := PackedByteArray()
	match inp_mode:
		"1": pkt = f
		"3r":
			for h in hist: pkt.append_array(h)
		"3g":
			if tick % 3 != 0: return
			for h in hist: pkt.append_array(h)
	inp.rpc_id(1, pkt)

@rpc("any_peer", "call_remote", "unreliable_ordered", 2)
func inp(b: PackedByteArray) -> void:
	if not multiplayer.is_server(): return
	in_pkts += 1
	in_bytes_payload += b.size()
	for i in b.size() / INP_SZ:
		var t := b.decode_u32(i * INP_SZ)
		in_seen[t] = true
		in_min = mini(in_min, t)
		in_max = maxi(in_max, t)

# ---------- fin ----------
func finish_server() -> void:
	running = false
	var el := (Time.get_ticks_usec() - t0) / 1e6
	var st := _pop_all()
	var p := peer.get_peer(client_id)
	var missing := (in_max - in_min + 1) - in_seen.size()
	print("RESULT side=server elapsed=%.2f snaps_sent=%d enet_sent_Bps=%.0f enet_recv_Bps=%.0f enet_sent_pkts_ps=%.1f enet_recv_pkts_ps=%.1f | input_pkts=%d (%.1f/s) input_payload_B/pkt=%.1f distinct_ticks=%d missing_ticks=%d | rtt_ms=%d loss_stat=%d" % [
		el, snap_i, st[1] / el, st[0] / el, st[3] / el, st[2] / el, in_pkts, in_pkts / el, in_bytes_payload / maxf(in_pkts, 1), in_seen.size(), missing,
		p.get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME), p.get_statistic(ENetPacketPeer.PEER_PACKET_LOSS)])
	finish.rpc_id(client_id)
	get_tree().create_timer(0.7).timeout.connect(func() -> void: get_tree().quit(0))

@rpc("authority", "call_remote", "reliable")
func finish() -> void:
	running = false
	var el := (Time.get_ticks_usec() - t0) / 1e6
	var st := _pop_all()
	var p := peer.get_peer(1)
	print("RESULT side=client mode=%s hz=%d moving=%d inp=%s elapsed=%.2f snaps=%d payload_avg=%.0fB payload_max=%dB enet_DOWN_Bps=%.0f enet_UP_Bps=%.0f down_pkts_ps=%.1f up_pkts_ps=%.1f lost=%d reorder=%d max_gap_ms=%.0f max_pos_err_m=%.4f rtt_ms=%d loss_stat=%d" % [
		mode, hz, moving_pct, inp_mode, el, n_snaps, sum_payload / maxf(n_snaps, 1), max_payload, st[0] / el, st[1] / el, st[2] / el, st[3] / el,
		lost, reorder, max_gap_ms, max_err, p.get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME), p.get_statistic(ENetPacketPeer.PEER_PACKET_LOSS)])
	get_tree().quit(0)
