extends SceneTree
## Références du réseau pour le portage Unreal : fait tourner les codecs et la prédiction de src/net sur des cas fixes
## et écrit Private/Net/Tests/BSNetGodotGolden.h, comparé par le test BestSlayer.Net.GodotGolden.
## Lancer : godot --headless --path . -s unreal/tools/net_golden.gd

const Snap := preload("res://src/net/snapshot_codec.gd")
const Inputs := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Prediction := preload("res://src/net/prediction.gd")
const Pvp := preload("res://src/net/pvp_state_codec.gd")
const Rewind := preload("res://src/net/pvp_rewind.gd")
const Interp := preload("res://src/net/interpolation_buffer.gd")
const Clock := preload("res://src/net/net_clock.gd")
const Session := preload("res://src/net/net_session.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/Net/Tests/BSNetGodotGolden.h"

var rng := RandomNumberGenerator.new()
var rows: Array[String] = []
var cfg: Dictionary


func _init() -> void:
	rng.seed = 24680
	cfg = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/net.json"))
	_snapshots()
	_inputs()
	_acks()
	_pvp()
	_predictions()
	_time()
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("// Généré par unreal/tools/net_golden.gd depuis src/net : ne pas modifier.\n#pragma once\n\n#include \"CoreMinimal.h\"\n\n"
		+ "namespace BSNetGodotGolden\n{\n\tstruct FCase\n\t{\n\t\tconst TCHAR* Kind;\n\t\tTArray<double> In;\n\t\tTArray<double> Out;\n\t};\n\n"
		+ "\tinline const TArray<FCase>& Cases()\n\t{\n\t\tstatic const TArray<FCase> All = {\n" + "".join(rows) + "\t\t};\n\t\treturn All;\n\t}\n}\n")
	f.close()
	print("net_golden : %d cas" % rows.size())
	quit()


func _list(a: Array) -> String:
	var parts: Array[String] = []
	for v in a:
		parts.append(String.num_scientific(float(v)) if float(v) != roundf(float(v)) else str(int(v)))
	return ", ".join(parts)


func _add(kind: String, input: Array, output: Array) -> void:
	rows.append("\t\t\t{ TEXT(\"%s\"), { %s }, { %s } },\n" % [kind, _list(input), _list(output)])


func _r(lo: float, hi: float) -> float:
	return rng.randf_range(lo, hi)


func _v(m: float) -> Vector3:
	return Vector3(_r(-m, m), _r(-m * 0.3, m * 0.3), _r(-m, m))


func _snapshots() -> void:
	for c in 12:
		var heroes: Array = []
		var ents: Array = []
		var tick := rng.randi_range(0, 2000000000)
		var input: Array = [tick, c % 5, (c * 9) % 100]
		for i in c % 5:
			var p := _v(70.0)   # déborde des bornes exprès
			var h := {"slot": i + 1, "pos": p, "yaw": _r(-9.0, 9.0), "hp": _r(0, 900), "hp_max": _r(100, 900), "flags": rng.randi_range(0, 63),
				"ult": _r(-0.1, 1.1), "dash_cd": _r(0, 1), "skill_cd": _r(0, 1)}
			heroes.append(h)
			input.append_array([h.slot, p.x, p.y, p.z, h.yaw, h.hp, h.hp_max, h.flags, h.ult, h.dash_cd, h.skill_cd])
		for i in (c * 9) % 100:
			var p := _v(60.0)
			var e := {"id": rng.randi_range(1, 65535), "pos": p, "yaw": _r(-9.0, 9.0), "hp_ratio": _r(0, 1), "state": rng.randi_range(0, 9)}
			ents.append(e)
			input.append_array([e.id, p.x, p.y, p.z, e.yaw, e.hp_ratio, e.state])
		_add("Snapshot", input, Array(Snap.encode(tick, heroes, ents, Snap.hash_of(ents), Snap.bounds_from(cfg))))


func _inputs() -> void:
	for c in 10:
		var frames: Array = []
		var input: Array = [c + 1]
		for i in c + 1:
			var mv := Vector2(_r(-1, 1), _r(-1, 1)).limit_length(1.0)
			var f: RefCounted = InputFrame.make(100 + i, mv, _r(-4, 4), rng.randi_range(0, 63), rng.randi_range(0, 63))
			f.call("with_aim", _r(-4, 4), _r(-1.5, 1.5))
			frames.append(f)
			input.append_array([f.tick, f.move.x, f.move.y, f.yaw, f.buttons, f.held, f.aim_yaw, f.aim_pitch])
		_add("Input", input, Array(Inputs.encode(frames)))


func _acks() -> void:
	for c in 12:
		var p := _v(60.0)
		var v := _v(20.0)
		var a: Array = [rng.randi_range(0, 100000), p.x, p.y, p.z, v.x, v.y, v.z, rng.randi_range(0, 300), rng.randi_range(0, 7), _r(0, 9),
			rng.randi_range(0, 9), rng.randi_range(-1, 4), rng.randi_range(0, 90), rng.randi_range(0, 900), rng.randi_range(0, 60), rng.randi_range(-1, 60)]
		_add("Ack", a, Array(Prediction.encode_ack(a[0], p, v, a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15])))


func _pvp() -> void:
	for c in 8:
		var s: Dictionary = Pvp.blank()
		s.clock = _r(0, 2000); s.wave = c; s.threshold = _r(0, 60); s.sudden = c % 2 == 0; s.finished = c % 3 == 0
		s.breach_open = c % 4 == 1; s.breach_warn = c % 4 == 2; s.breach_index = c - 1; s.breach_left = _r(0, 60); s.next_boss = c % 4 - 1
		var input: Array = [s.clock, s.wave, s.threshold, int(s.sudden), int(s.finished), int(s.breach_open), int(s.breach_warn), s.breach_index, s.breach_left, s.next_boss]
		for team: String in Pvp.TEAMS:
			var fog := _r(0, 12) if c % 2 == 1 else -1.0
			var heavy := _r(0, 12) if c % 3 == 1 else -1.0
			var curses := {}
			if fog >= 0.0:
				curses["curse_fog"] = fog
			if heavy >= 0.0:
				curses["curse_heavy"] = heavy
			var menu: Array = []
			var codes: Array = []
			for i in 6:
				codes.append(rng.randi_range(0, 7))
				menu.append(Pvp.REASONS[codes[i]])
			s.teams[team] = {"hp": _r(0, 1200), "hp_max": 1200.0, "alive": _r(0, 60), "rancune": _r(0, 5000), "curses": curses, "menu": menu}
			input.append_array([s.teams[team].hp, 1200.0, s.teams[team].alive, s.teams[team].rancune, fog, heavy])
			input.append_array(codes)
		s.boss = {"alive": c > 3, "hp": _r(0, 11000), "hp_max": 11400.0, "damage": {"rouge": _r(0, 9000), "bleu": _r(0, 9000)}}
		s.winner = ["", "rouge", "bleu"][c % 3]
		s.reason = Pvp.END_REASONS[c % 4]
		input.append_array([int(s.boss.alive), s.boss.hp, 11400.0, s.boss.damage.rouge, s.boss.damage.bleu, c % 3, c % 4])
		var bytes: PackedByteArray = Pvp.encode(s)
		_add("Pvp", input, Array(bytes))
		_add("PvpKey", Array(bytes), Array(Pvp.change_key(bytes)))


## Rejeu libre (sans décor) : 40 pas notés, puis 12 accusés, dont écarts, reculs, blocages et élans verticaux.
func _predictions() -> void:
	for c in 24:
		var pr: RefCounted = Prediction.new()
		pr.call("configure", cfg)
		pr.set("gravity", 24.0)
		pr.set("lock_decel_floor", 60.0)
		pr.set("lock_decel_air", 18.0)
		var input: Array = []
		var output: Array = []
		var pos := Vector3.ZERO
		var hist: Array = []
		for t in range(1, 41):
			var v := _v(8.0)
			var pre := _v(0.05) if t % 7 == 0 else Vector3.ZERO
			pos += pre + v * Prediction.DT
			var lock := maxi(20 - t, 0) if c % 4 == 3 else 0
			pr.call("record", t, v, true, pos, t % 4, 40 - t, 90 - t, pre, Vector3.ZERO, lock, v, -1)
			hist.append(pos)
			input.append_array([v.x, v.y, v.z, pre.x, pre.y, pre.z, pos.x, pos.y, pos.z, lock])
		for k in 12:
			var t := 2 + k * 3
			var kind := (c + k) % 6
			var off := Vector3.ZERO
			if kind == 1:
				off = _v(0.004)
			elif kind == 2:
				off = _v(0.2)
			elif kind == 3:
				off = _v(3.0)
			var ack := {"tick": t, "pos": (hist[t - 1] as Vector3) + off, "vel": _v(6.0) if kind != 1 else Vector3.ZERO,
				"stagger": 12 if kind == 4 else 0, "flags": 1 if kind != 5 else 0, "lock": 9 if kind == 2 else 0}
			var r: Dictionary = pr.call("reconcile", ack, pos)
			input.append_array([t, ack.pos.x, ack.pos.y, ack.pos.z, ack.vel.x, ack.vel.y, ack.vel.z, ack.stagger, ack.flags, ack.lock])
			if r.is_empty():
				output.append_array([0, pos.x, pos.y, pos.z, 0, 0, 0, 0, 0, 0])
			else:
				pos = r.pos
				output.append_array([1, r.pos.x, r.pos.y, r.pos.z, r.vel.x, r.vel.y, r.vel.z, r.stagger, int(r.snap), int(r.get("carried", false))])
		_add("Reconcile", input, output)


func _time() -> void:
	for rtt in [0.0, 20.0, 45.0, 80.0, 120.0, 250.0, 400.0]:
		for hz in [10, 15, 20]:
			_add("Rewind", [rtt, hz], [Rewind.interp_ms(cfg, hz), Rewind.rewind_ms(rtt, cfg, hz), Rewind.ticks_for(rtt, cfg, hz)])
	for c in [[0.0, 0.0], [30.0, 5.0], [120.0, 20.0], [301.0, 7.0]]:
		_add("Lead", c, [Clock.lead_ticks(c[0], c[1])])
	for e in [-9.0, -2.0, 0.0, 1.5, 12.0]:
		_add("Dilation", [e, 0.05], [Clock.dilation(e, 0.05)])
	var b: RefCounted = Interp.new()
	var input: Array = []
	var output: Array = []
	for t in [10, 13, 16, 19, 25]:
		var p := _v(20.0)
		var y := _r(-3.1, 3.1)
		b.call("push", t, p, y)
		input.append_array([t, p.x, p.y, p.z, y])
	for t in [9.0, 13.0, 14.2, 17.9, 20.5, 25.0, 40.0]:
		var s: Dictionary = b.call("sample", t)
		input.append(t)
		output.append_array([s.pos.x, s.pos.y, s.pos.z, cos(s.yaw), sin(s.yaw)])
	_add("Interp", input, output)
	var hz := int(cfg.snapshot_hz)
	var bad := 0
	var good := 0
	var seq: Array = []
	var res: Array = []
	for i in 60:
		var loss := 0.2 if i < 8 or i in [30, 31] else 0.0
		var rtt := 400 if i in range(12, 20) else 40
		var r: Dictionary = Session.send_rate(hz, loss, rtt, bad, good, cfg)
		hz = int(r.hz); bad = int(r.bad_s); good = int(r.good_s)
		seq.append_array([loss, rtt])
		res.append(hz)
	_add("Rate", seq, res)
