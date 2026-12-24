extends SceneTree
## Écrit les valeurs de référence du VRAI jeu Godot pour le corps des ennemis (BSEnemyBodyGolden.h) : variante d'aspect,
## façon de mourir, plan de mort (crowd_variety.gd, enemy_variety.gd) et recul au coup (hit_recoil_model.gd).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . -s unreal/tools/cloud-tests/modules/corps.golden.gd -- <fichier de sortie absolu>
## Repère : celui de Godot (x droite, z arrière), comme BSEnemyBodyFx.

const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")
const HitRecoilModel := preload("res://src/core/feedback/hit_recoil_model.gd")

const TYPES: Array[String] = ["faucheur", "tireur", "tank", "petard", "fissureur"]


func _initialize() -> void:
	var out := OS.get_cmdline_user_args()[0] if not OS.get_cmdline_user_args().is_empty() else "user://BSEnemyBodyGolden.h"
	var fb: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	var cfg := CrowdVariety.config(fb)
	var lines: PackedStringArray = [
		"// Généré par unreal/tools/cloud-tests/modules/corps.golden.gd (Godot 4.7, vrai jeu) : ne pas modifier.",
		"#pragma once", "namespace BSEnemyBodyGolden {"]
	var ids: Array[int] = []
	for k in 40:
		ids.append(1000 + k * 7919)
	ids.append_array([31415926535, -42, 987654321987, 27917287424, 9223372036854775])
	lines.append("inline constexpr long long Ids[] = {%s};" % ", ".join(ids.map(func(i: int) -> String: return "%dLL" % i)))
	lines.append("inline constexpr int IdCount = %d;" % ids.size())
	lines.append("inline const char* const Types[] = {%s};" % ", ".join(TYPES.map(func(t: String) -> String: return "\"%s\"" % t)))
	lines.append("inline constexpr int TypeCount = %d;" % TYPES.size())
	# Variante : [type][id] = {indice de nom dans la liste du type, r, g, b, rugosité, sx, sy, sz}
	lines.append("struct FLook { const char* Name; double R, G, B, Rough, Sx, Sy, Sz; };")
	lines.append("inline const FLook Looks[%d][%d] = {" % [TYPES.size(), ids.size()])
	for t in TYPES:
		var row: PackedStringArray = []
		for id in ids:
			var v := EnemyVariety.look(cfg, id, t)
			var c: Color = v["tint"]
			var s: Vector3 = v["scale"]
			row.append("{\"%s\", %.9f, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f}" % [v["name"], c.r, c.g, c.b, v["roughness_add"], s.x, s.y, s.z])
		lines.append("\t{%s}," % ", ".join(row))
	lines.append("};")
	# Façon de mourir : [id] = {normal, lourd} (indice dans DEATH_STYLES)
	lines.append("inline constexpr int Styles[][2] = {")
	for id in ids:
		lines.append("\t{%d, %d}," % [EnemyVariety.DEATH_STYLES.find(EnemyVariety.death_style(cfg, id, false)),
			EnemyVariety.DEATH_STYLES.find(EnemyVariety.death_style(cfg, id, true))])
	lines.append("};")
	# Plan de mort : coups venus de directions différentes ; [cas] = {id, px, pz, fx, fz, lourd, yaw, pushx, pushz, slide, tip, slide_s}
	lines.append("inline constexpr double Plans[][12] = {")
	var k := 0
	for id in ids:
		var ang := float(k) * 0.77
		var at := Vector3(cos(ang) * 3.0, 0.0, sin(ang) * 3.0)
		var origin := Vector3.ZERO if k % 7 != 3 else at   # coup sans origine connue : ni face ni glissade
		var face := Vector3(sin(ang * 1.9), 0.0, -cos(ang * 1.9))
		var heavy := k % 3 == 0
		var p := CrowdVariety.death_plan(cfg, id, at, origin, face, heavy)
		var push: Vector3 = p["push"]
		var dir := at - origin
		lines.append("\t{%d.0, %.9f, %.9f, %.9f, %.9f, %d.0, %.9f, %.9f, %.9f, %.9f, %.9f, %.9f}," % [id, dir.x, dir.z, face.x, face.z,
			1 if heavy else 0, p["yaw"], push.x, push.z, p["slide_m"], p["tip"], p["slide_s"]])
		k += 1
	lines.append("};")
	# Recul : [cas] = {dx, dz, lourd, zone, élite, ox, oy, oz}
	var rc: Dictionary = (fb.get("hit_common", {}) as Dictionary).get("recoil", {})
	lines.append("inline constexpr double Recoils[][8] = {")
	for i in 12:
		var d := Vector3(cos(i * 1.3), 0.0, sin(i * 1.3)) * (0.5 + i * 0.3)
		var heavy := i % 2 == 0
		var area := i % 5 == 1
		var elite := i % 3 == 2
		var o := HitRecoilModel.offset(rc, Vector3.ZERO, d, heavy, area, elite)
		lines.append("\t{%.9f, %.9f, %d.0, %d.0, %d.0, %.9f, %.9f, %.9f}," % [d.x, d.z, int(heavy), int(area), int(elite), o.x, o.y, o.z])
	lines.append("};")
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSEnemyBodyGolden : %d identifiants écrits dans %s" % [ids.size(), out])
	quit()
