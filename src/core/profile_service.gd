extends Node
## Profil & sauvegarde (GDD Profil & sauvegarde) — version MVP locale.
## user://profile.json : statistiques, historique (20 dernières parties), déblocages.
## Écriture atomique (.tmp → vérification → rotation de 3 secours → renommage) et lecture robuste.
## Un marqueur « partie en cours » permet de compter un abandon (quitter / planter) comme une défaite.

signal profile_loaded
signal save_failed(reason: String)

const SCHEMA_VERSION := 1
const BACKUPS := 3
const HISTORY_SIZE := 20

var dir := "user://"
var profile := {}
var read_only := false


func _ready() -> void:
	load_profile()
	_check_abandon()


func path(name: String) -> String:
	return dir.path_join(name)


func new_profile() -> Dictionary:
	return {
		"schema_version": SCHEMA_VERSION,
		"profile_id": Crypto.new().generate_random_bytes(8).hex_encode(),
		"created_at": Time.get_datetime_string_from_system(true),
		"saved_at": "",
		"unlocks": ["fantassin"],
		"cosmetics": [],
		"titles": [],
		"stats": {"played": 0, "won": 0, "lost": 0, "abandoned": 0, "kills": 0, "time_played": 0.0,
			"best_time": 0.0, "best_level": 0},
		"history": [],
	}


func load_profile() -> void:
	read_only = false
	for candidate in ["profile.json", "profile.json.bak1", "profile.json.bak2", "profile.json.bak3"]:
		var data := _read_valid(path(candidate))
		if not data.is_empty():
			profile = data
			if int(profile.get("schema_version", 0)) > SCHEMA_VERSION:
				read_only = true
			profile_loaded.emit()
			return
	if FileAccess.file_exists(path("profile.json")):
		var corrupt := path("profile.corrupt-%d.json" % Time.get_unix_time_from_system())
		DirAccess.copy_absolute(ProjectSettings.globalize_path(path("profile.json")), ProjectSettings.globalize_path(corrupt))
	profile = new_profile()
	save()
	profile_loaded.emit()


## F1 — JSON lisible, schéma connu, somme de contrôle correcte.
func _read_valid(file_path: String) -> Dictionary:
	if not FileAccess.file_exists(file_path):
		return {}
	var text := FileAccess.get_file_as_string(file_path)
	var parsed: Variant = JSON.parse_string(text)
	if typeof(parsed) != TYPE_DICTIONARY:
		return {}
	var data: Dictionary = parsed
	var stored := str(data.get("checksum", ""))
	data.erase("checksum")
	if stored != checksum(data):
		return {}
	return data


static func checksum(data: Dictionary) -> String:
	return JSON.stringify(data, "", true).sha256_text()


func save() -> bool:
	if read_only:
		return false
	profile["saved_at"] = Time.get_datetime_string_from_system(true)
	# Normalise les nombres (un JSON relu donne des flottants) pour une somme de contrôle stable
	profile = JSON.parse_string(JSON.stringify(profile))
	var out := profile.duplicate(true)
	out["checksum"] = checksum(profile)
	var tmp := path("profile.json.tmp")
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		save_failed.emit("Impossible d'écrire la sauvegarde")
		return false
	f.store_string(JSON.stringify(out, "\t", true))
	f.close()
	if _read_valid(tmp).is_empty():
		save_failed.emit("Sauvegarde illisible après écriture")
		return false
	var d := DirAccess.open(dir)
	for k in range(BACKUPS, 1, -1):
		if d.file_exists("profile.json.bak%d" % (k - 1)):
			d.rename("profile.json.bak%d" % (k - 1), "profile.json.bak%d" % k)
	if d.file_exists("profile.json"):
		d.rename("profile.json", "profile.json.bak1")
	d.rename("profile.json.tmp", "profile.json")
	return true


# --- Suspension (solo, entre deux vagues) — GDD Profil R10 – R12, F4 ---------------------------

func has_suspend() -> bool:
	return FileAccess.file_exists(path("suspend.json"))


func suspend_info() -> Dictionary:
	if not has_suspend():
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path("suspend.json")))
	return parsed if typeof(parsed) == TYPE_DICTIONARY else {}


func save_suspend(data: Dictionary) -> bool:
	var normal: Dictionary = JSON.parse_string(JSON.stringify(data))
	normal["checksum"] = checksum(normal)
	var f := FileAccess.open(path("suspend.json"), FileAccess.WRITE)
	if f == null:
		save_failed.emit("Impossible d'écrire la partie suspendue")
		return false
	f.store_string(JSON.stringify(normal))
	f.close()
	_clear_marker()  # une partie suspendue n'est pas un abandon
	return true


## Lit la partie suspendue et SUPPRIME le fichier avant la reprise (R11 : pas de rechargement en boucle).
## Renvoie {} si le fichier est abîmé ou vient d'autres données de jeu ; dans ce cas, la partie compte
## comme une défaite (abandon).
func take_suspend(current_data_version: int, current_hash: String) -> Dictionary:
	var data := _read_valid(path("suspend.json"))
	if FileAccess.file_exists(path("suspend.json")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path("suspend.json")))
	if data.is_empty() or int(data.get("data_version", -1)) != current_data_version \
			or str(data.get("content_hash", "")) != current_hash:
		record_match("abandoned", 0.0, 0, 0, int(data.get("seed", 0)), str(data.get("hero", "")))
		return {}
	return data


# --- Parties -----------------------------------------------------------------------------

func begin_match(seed: int, mode: String, hero: String) -> void:
	var f := FileAccess.open(path("match_in_progress.json"), FileAccess.WRITE)
	if f:
		f.store_string(JSON.stringify({"seed": seed, "mode": mode, "hero": hero,
			"started": Time.get_datetime_string_from_system(true)}))


## result : "won", "lost" ou "abandoned". Enregistré une seule fois par partie.
func record_match(result: String, duration: float, kills: int, level: int, seed: int, hero: String) -> void:
	var st: Dictionary = profile["stats"]
	st["played"] = int(st["played"]) + 1
	match result:
		"won":
			st["won"] = int(st["won"]) + 1
			if float(st["best_time"]) <= 0.0 or duration < float(st["best_time"]):
				st["best_time"] = duration
		"abandoned":
			st["abandoned"] = int(st["abandoned"]) + 1
			st["lost"] = int(st["lost"]) + 1
		_:
			st["lost"] = int(st["lost"]) + 1
	st["kills"] = int(st["kills"]) + kills
	st["time_played"] = float(st["time_played"]) + duration
	st["best_level"] = maxi(int(st["best_level"]), level)
	var history: Array = profile["history"]
	history.push_front({"seed": seed, "hero": hero, "result": result, "duration": snappedf(duration, 0.1),
		"kills": kills, "level": level, "date": Time.get_datetime_string_from_system(true)})
	while history.size() > HISTORY_SIZE:
		history.pop_back()
	_clear_marker()
	save()


func _clear_marker() -> void:
	if FileAccess.file_exists(path("match_in_progress.json")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path("match_in_progress.json")))


## R9 — une partie restée « en cours » au lancement compte comme une défaite (abandon).
func _check_abandon() -> void:
	var marker := path("match_in_progress.json")
	if not FileAccess.file_exists(marker):
		return
	var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(marker))
	var info: Dictionary = data if typeof(data) == TYPE_DICTIONARY else {}
	record_match("abandoned", 0.0, 0, 0, int(info.get("seed", 0)), str(info.get("hero", "")))
