extends SceneTree
## Écrit les valeurs de référence du VRAI jeu Godot pour le Fissureur, le Soigneur et le Volant (BSEnemySpecialsGolden.h).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . -s unreal/tools/cloud-tests/modules/ennemis.golden.gd -- <fichier de sortie absolu>
## Repère : x de Godot → X, z de Godot → Y, y (hauteur) → Z ; mètres.

var rng := RandomNumberGenerator.new()
var lines: PackedStringArray = []


func _initialize() -> void:
	_write.call_deferred()   # après les autoloads, dont ces scripts dépendent


func _v(v: Vector3) -> String:
	return "%.7f, %.7f, %.7f" % [v.x, v.z, v.y]


func _p(r: float, h := 0.0) -> Vector3:
	return Vector3(rng.randf_range(-r, r), rng.randf_range(0.0, h) if h > 0.0 else 0.0, rng.randf_range(-r, r))


func _table(name: String, cols: int, rows: PackedStringArray) -> void:
	lines.append("\tinline constexpr double %s[][%d] = {" % [name, cols])
	for r in rows:
		lines.append("\t\t{%s}," % r)
	lines.append("\t};")


func _write() -> void:
	rng.seed = 20261223
	var types: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))["types"]
	var fis: GDScript = load("res://src/gameplay/enemies/fissureur.gd")
	var soi: GDScript = load("res://src/gameplay/enemies/soigneur.gd")
	var vol: GDScript = load("res://src/gameplay/enemies/volant.gd")
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/ennemis.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Mètres ; X = x de Godot, Y = z de Godot, Z = hauteur.")
	lines.append("")
	lines.append("namespace BSEnemySpecialsGolden")
	lines.append("{")

	var s: Dictionary = types["soigneur"]
	var center := Vector3.ZERO
	var move := {"flee_distance": s["flee_distance"], "flee_speed_mult": s["flee_speed_mult"], "retreat_offset": s["retreat_offset"],
			"keep_distance": s["keep_distance"], "arrive_distance": s["arrive_distance"], "leash_radius": s["leash_radius"], "center": center}
	var rows: PackedStringArray = []
	for i in 80:
		var at := _p(20.0)
		var hero := _p(16.0) if i % 3 != 0 else at + _p(5.0)
		var pack := _p(14.0)
		var allies := i % 2 == 0
		var v: Vector3 = soi.move_velocity(at, hero, true, pack, allies, float(s["speed"]), move)
		rows.append("%s, %s, %s, %d, %s" % [_v(at), _v(hero), _v(pack), int(allies), _v(v)])
	lines.append("\t/** Soigneur : lui, héros, centre des alliés, alliés présents, vitesse voulue. */")
	_table("HealerMove", 13, rows)

	var heal := {"radius": s["heal_radius"], "fraction": s["heal_fraction"], "elite_target_mult": s["elite_target_mult"],
			"cap_fraction": s["heal_cap_fraction"], "min_missing": s["min_missing_fraction"], "max_targets": int(s["max_targets"])}
	rows = []
	for i in 30:
		var cands: Array = []
		var row: PackedStringArray = []
		for k in 6:
			var mx := rng.randf_range(20.0, 400.0)
			var hp := mx * (rng.randf_range(0.05, 1.0) if k != 5 else 1.0)
			var c := {"k": k, "pos": _p(7.0), "health": hp, "max_health": mx, "healed": mx * rng.randf_range(0.0, 0.7),
					"elite": k % 2 == 1, "boss": k == 4 and i % 2 == 0, "dead": false, "hidden": k == 3 and i % 5 == 0}
			cands.append(c)
			row.append("%s, %.7f, %.7f, %.7f, %d, %d" % [_v(c["pos"]), hp, mx, c["healed"], int(c["elite"]), int(bool(c["boss"]) or bool(c["hidden"]))])
		var picks: Array = soi.select_targets(Vector3.ZERO, cands, heal)
		for k in 3:
			row.append("%d" % (int(picks[k]["k"]) if k < picks.size() else -1))
			row.append("%.7f" % (soi.heal_amount(picks[k]["max_health"], picks[k]["health"], picks[k]["healed"], picks[k]["elite"], heal) if k < picks.size() else 0.0))
		rows.append(", ".join(row))
	lines.append("\t/** Soigneur à l'origine : 6 candidats (position, PV, PV max, déjà rendus, Élite, exclu), puis 3 choix (rang, PV rendus). */")
	_table("HealerPick", 54, rows)

	var vd: Dictionary = types["volant"]
	var orbit := {"radius": vd["orbit_radius"], "lead_rad": deg_to_rad(float(vd["orbit_lead_deg"])), "arrive": vd["orbit_arrive"],
			"leash_radius": vd["leash_radius"], "center": center}
	rows = []
	for i in 60:
		var at := _p(20.0)
		var hero := _p(20.0) if i % 4 != 0 else at + _p(1.0)
		var sgn := 1.0 if i % 2 == 0 else -1.0
		rows.append("%s, %s, %.1f, %s" % [_v(at), _v(hero), sgn, _v(vol.orbit_velocity(at, hero, sgn, float(vd["speed"]), orbit))])
	lines.append("\t/** Volant : lui, héros, sens, vitesse d'orbite. */")
	_table("FlyerOrbit", 10, rows)

	rows = []
	for i in 40:
		var from := _p(9.0, 2.0)
		var aim := _p(9.0, 0.5)
		var end: Vector3 = vol.dive_end(from, aim, float(vd["dive_max_distance"]))
		rows.append("%s, %s, %s, %.7f" % [_v(from), _v(aim), _v(end), vol.dive_duration(from, end, float(vd["dive_speed"]), float(vd["dive_min_time"]))])
	lines.append("\t/** Volant : départ, point visé, fin du piqué, durée. */")
	_table("FlyerDive", 10, rows)

	rows = []
	for phase in 6:
		for t: float in [0.1, 1.2, 1.4]:
			var stage: int = vol.stage_of(phase, t, float(vd["ground_time"]))
			var goal: float = vol.target_altitude(stage, float(vd["fly_height"]), float(vd["windup_rise"]))
			var y := rng.randf_range(0.0, 4.0)
			rows.append("%d, %.2f, %.7f, %.7f" % [phase, t, y, vol.vertical_speed(y, goal, float(vd["climb_gain"]), float(vd["max_climb_speed"]), float(vd["max_fall_speed"]))])
	lines.append("\t/** Volant hors piqué : phase, temps dans la phase, hauteur, vitesse verticale. */")
	_table("FlyerClimb", 4, rows)

	var f: Dictionary = types["fissureur"]
	rows = []
	for i in 80:
		var at := _p(6.0)
		var dir := _p(1.0).normalized()
		var origin: Vector3 = fis.zone_origin(fis.zone_center(at, dir, float(f["zone_lead"])), dir, float(f["zone_length"]))
		var t := rng.randf_range(0.0, 0.3)
		var reach: float = fis.fissure_reach(t, float(f["fissure_rush"]), float(f["zone_length"]))
		var p := origin + dir * rng.randf_range(-0.6, 4.6) + dir.cross(Vector3.UP) * rng.randf_range(-1.2, 1.2)
		rows.append("%s, %s, %.7f, %s, %.7f, %d" % [_v(at), _v(dir), t, _v(p), reach, int(fis.in_fissure(p, origin, dir, reach, float(f["zone_width"]) * 0.5))])
	lines.append("\t/** Fissureur : lui, axe, temps depuis l'ouverture, point, longueur ouverte, point dedans. */")
	_table("FissureHit", 12, rows)
	lines.append("}")
	var file := FileAccess.open(OS.get_cmdline_user_args()[0], FileAccess.WRITE)
	file.store_string("\n".join(lines) + "\n")
	file.close()
	quit()
