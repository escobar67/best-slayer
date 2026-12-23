extends SceneTree
## Sorties de référence du vrai jeu Godot pour les tests BestSlayer.Core.Golden* : texte des nombres, somme de contrôle,
## maîtrise, profil après une suite de parties, empreinte des données. À relancer si meta.json, le format du profil ou
## Godot change, depuis un projet vide relié au dépôt (sans import ni autoload) :
##   P=$(mktemp -d); printf 'config_version=5\n' > $P/project.godot; for d in src assets unreal; do ln -s "$PWD/$d" $P/$d; done
##   Godot_v4.7.2 --headless --path $P -s unreal/tools/cloud-tests/modules/core.golden.gd
## Écrit unreal/BestSlayer/Source/BestSlayer/Private/Core/Tests/BSCoreGodotGolden.h.

const Profile := preload("res://src/core/profile_service.gd")
const Meta := preload("res://src/core/meta_model.gd")
const Settings := preload("res://src/core/settings_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/Core/Tests/BSCoreGodotGolden.h"

## Parties jouées à la suite : [résultat, héros, graine, durée, éliminations, niveau, dégâts, or, mesures].
const MATCHES := [
	["lost", "fantassin", 42, 131.26, 48, 6, 15320, 85, {"wave": 4, "max_streak": 12, "bosses_killed": 0, "best_boss_time": 0.0, "respawns_used": 2}],
	["won", "severe", 8593334250505234209, 612.94, 187, 14, 98211, 640, {"wave": 20, "max_streak": 44, "bosses_killed": 3, "best_boss_time": 47.3, "respawns_used": 0}],
	["abandoned", "breche", -4611686018427387904, 55.05, 9, 2, 1200, 10, {"wave": 1, "max_streak": 5, "bosses_killed": 0, "best_boss_time": 0.0, "respawns_used": 0}],
	["won", "breche", 7, 598.349999, 201, 16, 120400, 702, {"wave": 20, "max_streak": 61, "bosses_killed": 3, "best_boss_time": 71.2, "respawns_used": 1}],
	["lost", "demain_9", 1, 300.0, 75, 9, 40000, 210, {"wave": 9, "max_streak": 20, "bosses_killed": 1, "best_boss_time": 58.0, "respawns_used": 3}],
	["won", "demain_9", 99, 640.5, 160, 15, 88000, 500, {"wave": 20, "max_streak": 30, "bosses_killed": 3, "best_boss_time": 40.0, "respawns_used": 0}],
	["won", "fantassin", 123456789, 580.15, 220, 17, 130000, 800, {"wave": 20, "max_streak": 66, "bosses_killed": 3, "best_boss_time": 39.9, "respawns_used": 0}],
]


func _initialize() -> void:
	var out: Array[String] = ["// Généré par unreal/tools/cloud-tests/modules/core.golden.gd (vrai Godot 4.7.2) : ne pas modifier.",
		"#pragma once", "#include \"CoreMinimal.h\"", "namespace BSCoreGodotGolden", "{"]
	out.append("struct FNumber { double Value; const char* Text; };")
	out.append("inline const FNumber Numbers[] = {")
	for v: float in [0.0, 1.0, -1.0, 3.0, 0.1, 0.2 + 0.1, 1.0 / 3.0, 2.0 / 3.0, 612.94, 598.349999, 1450.3, 123456.789, 0.001, 0.00012345,
			1.5e-7, 9.999999999999999, 99999.99999999999, 1e10, 1e14, 123456789012345.0, 1e15, 9007199254740992.0, 1e17, 1e21, -0.05, 0.7, 47.3,
			580.1500000000001, 1766396400.25, 100.0, 1234567.0, 0.30000000000000004, 5e-10, 2.5e-15]:
		out.append("\t{%s, %s}," % ["%.1f" % v if absf(v) >= 1e15 else var_to_str(v), _c(JSON.stringify(v))])
	out.append("};")

	var sample := {"zeta": 1, "alpha": [1, 2.5, true, null, "é\"\\\n\t/"], "vide": {}, "liste": [], "Beta": {"b": -3, "a": 0.1}, "graine": "#i64:8593334250505234209"}
	out.append("inline const char* const SampleCompact = %s;" % _c(JSON.stringify(sample, "", true)))
	out.append("inline const char* const SampleIndented = %s;" % _c(JSON.stringify(sample, "\t", true)))
	out.append("inline const char* const SampleSha = %s;" % _c(Profile.checksum(sample)))

	var cfg: Dictionary = GameData.get_domain("meta")
	var ranks: Array[String] = []
	for r in 52:
		ranks.append(str(Meta.rank_threshold(r, cfg)))
	out.append("inline const int32 RankThresholds[] = {%s};" % ", ".join(ranks))

	# Vrai service de profil, dans un dossier à part, identifiant fixé pour que les objectifs actifs soient connus
	var dir := OS.get_cache_dir().path_join("bs-core-golden-%d" % OS.get_process_id())
	DirAccess.make_dir_recursive_absolute(dir)
	var s: Node = Profile.new()
	s.dir = dir
	s._read_config()
	s.load_profile()
	s.profile["profile_id"] = "3f2b6c1e-9a4d-4e7b-8c21-0d5e6f7a8b9c"
	s.profile["meta"] = Meta.new_block(s.profile["profile_id"], cfg)
	out.append("inline const char* const ProfileId = %s;" % _c(s.profile["profile_id"]))
	out.append("struct FMatch { const char* Result; const char* Hero; int64 Seed; double Duration; int32 Kills; int32 Level; int64 Damage; int64 Gold;")
	out.append("\tint32 Wave; int32 MaxStreak; int32 Bosses; double BestBoss; int32 Respawns; const char* After; };")
	out.append("/** After : meta, stats, hero_stats, unlocks et titles du profil après la partie, clés triées. */")
	out.append("inline const FMatch Matches[] = {")
	for m: Array in MATCHES:
		var x: Dictionary = m[8]
		s._current_match_id = "%d@golden" % m[2]
		s._current_mode = "arena_solo"
		s.note_gold_earned(m[7])
		s.record_match(m[0], m[3], m[4], m[5], m[2], m[1], m[6], x)
		var after := {}
		for k: String in ["meta", "stats", "hero_stats", "unlocks", "titles"]:
			after[k] = s.profile[k]
		var seed_text := "INT64_MIN_HALF" if m[2] == -4611686018427387904 else "%dLL" % m[2]
		out.append("\t{%s, %s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s, %d,\n\t\t%s}," % [_c(m[0]), _c(m[1]), seed_text.replace("INT64_MIN_HALF", "-4611686018427387904LL"),
			var_to_str(m[3]), m[4], m[5], m[6], m[7], x["wave"], x["max_streak"], x["bosses_killed"], var_to_str(x["best_boss_time"]), x["respawns_used"],
			_c(JSON.stringify(after, "", true))])
	out.append("};")
	out.append("/** Fichier profile.json tel que Godot l'écrit, avec sa somme de contrôle. */")
	out.append("inline const char* const ProfileFile = %s;" % _c(FileAccess.get_file_as_string(dir.path_join("profile.json"))))
	out.append("inline const char* const RunLimits = %s;" % _c(JSON.stringify(Profile.run_limits(), "", true)))
	s.free()

	out.append("struct FScale { int32 Height; double Wanted; double Applied; };")
	out.append("inline const FScale Scales[] = {")
	for h: int in [720, 1080, 1440, 2160, 4320]:
		for w: float in [0.5, 0.8, 1.0]:
			out.append("\t{%d, %s, %s}," % [h, var_to_str(w), var_to_str(Settings.effective_scale_3d(h, w))])
	out.append("};")

	# Empreinte d'un petit jeu de données : fins de ligne Windows et fichier sans schema_version compris
	var data := dir.path_join("data")
	DirAccess.make_dir_recursive_absolute(data)
	_put(data.path_join("data_manifest.json"), "{\"schema_version\": 1, \"data_version\": 12, \"files\": {\"zeta\": \"z.json\", \"alpha\": \"a.json\", \"sans\": \"s.json\"}}")
	_put(data.path_join("z.json"), "{\r\n\"schema_version\": 1, \"nom\": \"Forge\"\r\n}")
	_put(data.path_join("a.json"), "{\n\"schema_version\": 2, \"x\": 0.5\n}")
	_put(data.path_join("s.json"), "{\"x\": 1}")
	GameData.load_all(data)
	out.append("inline const char* const DataHash = %s;" % _c(GameData.content_hash))
	GameData.reset()
	out.append("}")
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("\n".join(out) + "\n")
	f.close()
	print("écrit : ", OUT)
	quit()


func _put(path: String, text: String) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


## Texte C++ : octets hors ASCII en octal (trois chiffres, sans ambiguïté avec le caractère suivant), morceaux courts (MSVC refuse au-delà de 16 Ko).
func _c(s: String) -> String:
	var parts: Array[String] = []
	var cur := ""
	for b: int in s.to_utf8_buffer():
		match b:
			34: cur += "\\\""
			92: cur += "\\\\"
			10: cur += "\\n"
			9: cur += "\\t"
			_: cur += String.chr(b) if b >= 32 and b < 127 else "\\%03o" % b
		if cur.length() > 2000:
			parts.append("\"" + cur + "\"")
			cur = ""
	parts.append("\"" + cur + "\"")
	return "\n\t\t".join(parts)
