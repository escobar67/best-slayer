extends Node
## Profil & sauvegarde (GDD Profil & sauvegarde) — version MVP locale.
## user://profile.json : statistiques, historique (20 dernières parties), déblocages.
## Écriture atomique (.tmp → vérification → rotation de 3 secours → renommage) et lecture robuste.
## Un marqueur « partie en cours » permet de compter un abandon (quitter / planter) comme une défaite.

const GameData := preload("res://src/core/game_data.gd")
const MetaModel := preload("res://src/core/meta_model.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")

signal profile_loaded
signal save_failed(reason: String)
## Écriture réussie du profil (icône de sauvegarde, GDD R13).
signal saved(reason: String)
## Message non technique pour le joueur : profil restauré depuis un secours, recréé, ouvert en lecture seule…
signal load_notice(message: String)

const SCHEMA_VERSION := 3
## Migrations en chaîne (ADR-0009) : version de départ → fonction pure qui renvoie le profil migré.
const MIGRATIONS := {1: "migrate_v1_to_v2", 2: "migrate_v2_to_v3"}
const DEFAULT_BACKUPS := 3
const DEFAULT_HISTORY_SIZE := 20
## Préfixe des modes qui comptent dans le profil (les parties multijoueur n'écrivent rien, GDD R8).
const SOLO_MODE_PREFIX := "arena_solo"

var dir := "user://"
var profile := {}
var read_only := false
## Nombre de secours et taille de l'historique (assets/data/progression.json, bloc « profile »).
var backup_count := DEFAULT_BACKUPS
var history_size := DEFAULT_HISTORY_SIZE
## Identifiant de la partie en cours (graine + horodatage du marqueur) : une partie n'est comptée qu'une fois (CA-05).
var _current_match_id := ""
var _current_mode := SOLO_MODE_PREFIX
var _pending_gold := 0
## Mutateurs de la partie en cours (historique, GDD Mutateurs de partie R8)
var _current_mutators: Array = []
var _owns_lock := false
## Bilan de méta-progression de la dernière partie enregistrée (PM, objectifs, rang, déblocages) : lu par
## l'écran de fin. Vide tant qu'aucune partie solo n'est terminée (GDD Méta-progression, UI Requirements).
var last_meta_report := {}
## Partie EN RÉSEAU en cours (coop ou PVP, plan multijoueur E27) : identifiant, "" hors réseau. Voir `begin_multi`.
var _multi_id := ""
## Fichier de la progression de méta de la partie en réseau, noté à chaque fin de vague (dossier du profil).
const MULTI_RUN_FILE := "multi_run.json"


## Messages `load_notice` émis avant que l'interface n'existe (chargement au démarrage) : l'indicateur de
## sauvegarde les lit puis vide la liste (`take_pending_notices()`).
var pending_notices: Array[String] = []


func _init() -> void:
	load_notice.connect(func(m: String) -> void: pending_notices.append(m))


## Renvoie et vide les messages en attente.
func take_pending_notices() -> Array[String]:
	var out := pending_notices.duplicate()
	pending_notices.clear()
	return out


func _ready() -> void:
	_read_config()
	load_profile()
	# Profil en lecture seule (une autre instance du jeu tient le verrou, ex. deux fenêtres pour tester la coop) : ses
	# marqueurs de partie en cours appartiennent à cette instance, on n'y touche pas (audit du 2026-12-04, point 31)
	if not read_only:
		_check_abandon()
		launch_leftover(RejoinTicket.read(), int(Time.get_unix_time_from_system()),
			RejoinTicket.window_s(GameData.get_domain("net")))
	var heartbeat := Timer.new()
	heartbeat.name = "LockHeartbeat"
	heartbeat.wait_time = LOCK_HEARTBEAT
	heartbeat.process_mode = Node.PROCESS_MODE_ALWAYS   # aussi pendant une pause ou un écran de cartes
	heartbeat.timeout.connect(_touch_lock)
	add_child(heartbeat)
	heartbeat.start()


func _exit_tree() -> void:
	release_lock()


func _read_config() -> void:
	var prog: Dictionary = GameData.get_domain("progression")
	var cfg: Dictionary = prog.get("profile", {}) if typeof(prog.get("profile", {})) == TYPE_DICTIONARY else {}
	backup_count = clampi(int(cfg.get("backup_count", DEFAULT_BACKUPS)), 1, 9)
	history_size = clampi(int(cfg.get("history_size", DEFAULT_HISTORY_SIZE)), 1, 200)


## Chemin d'un fichier du profil. Un dossier vide (réglage de test mal rendu) retombe sur « user:// » : jamais
## d'écriture relative dans le dossier courant (le dépôt, en ligne de commande).
func path(name: String) -> String:
	return base_dir().path_join(name)


## Dossier du profil réellement utilisé : `dir`, ou « user:// » s'il est vide.
func base_dir() -> String:
	return dir if dir != "" else "user://"


func new_profile() -> Dictionary:
	var p := _blank_profile()
	p["meta"] = MetaModel.new_block(str(p["profile_id"]), GameData.get_domain("meta"))
	return p


func _blank_profile() -> Dictionary:
	return {
		"schema_version": SCHEMA_VERSION,
		"profile_id": uuid_v4(),
		"created_at": Time.get_datetime_string_from_system(true),
		"saved_at": "",
		"unlocks": ["fantassin"],
		"cosmetics": [],
		"titles": [],
		"stats": {"played": 0, "won": 0, "lost": 0, "abandoned": 0, "kills": 0, "time_played": 0.0,
			"best_time": 0.0, "best_level": 0, "damage_dealt": 0},
		"history": [],
		"last_match_id": "",
		"save_count": 0,
	}


## Identifiant de profil au format UUID v4 texte (CA-01) : 16 octets aléatoires, bits de version et de variante.
## Exemple : `ProfileService.uuid_v4()` → "3f2b6c1e-9a4d-4e7b-8c21-0d5e6f7a8b9c".
static func uuid_v4() -> String:
	var b := Crypto.new().generate_random_bytes(16)
	b[6] = (b[6] & 0x0f) | 0x40
	b[8] = (b[8] & 0x3f) | 0x80
	var h := b.hex_encode()
	return "%s-%s-%s-%s-%s" % [h.substr(0, 8), h.substr(8, 4), h.substr(12, 4), h.substr(16, 4), h.substr(20, 12)]


## Migration v1 → v2 : dégâts cumulés, mode et version des données dans l'historique (GDD F3). Pure.
static func migrate_v1_to_v2(p: Dictionary) -> Dictionary:
	var out := p.duplicate(true)
	var st: Dictionary = out.get("stats", {})
	if not st.has("damage_dealt"):
		st["damage_dealt"] = 0
	out["stats"] = st
	for entry: Variant in out.get("history", []):
		if typeof(entry) == TYPE_DICTIONARY:
			(entry as Dictionary).merge({"mode": SOLO_MODE_PREFIX, "data_version": 0, "damage_dealt": 0})
	if not out.has("last_match_id"):
		out["last_match_id"] = ""
	if not out.has("save_count"):
		out["save_count"] = 0
	out["schema_version"] = 2
	return out


## Migration v2 → v3 : bloc `meta` (GDD Méta-progression). Un profil qui a déjà joué garde tous les héros.
static func migrate_v2_to_v3(p: Dictionary) -> Dictionary:
	var out := MetaModel.migrate_profile(p, GameData.get_domain("meta"))
	out["schema_version"] = 3
	return out


## Applique les migrations en chaîne jusqu'au schéma courant. Un schéma plus récent est renvoyé tel quel.
static func migrate(p: Dictionary) -> Dictionary:
	var out := p
	var v := int(out.get("schema_version", 1))
	while v < SCHEMA_VERSION and MIGRATIONS.has(v):
		match v:
			1:
				out = migrate_v1_to_v2(out)
			2:
				out = migrate_v2_to_v3(out)
			_:
				break
		v = int(out.get("schema_version", v + 1))
	return out


func unlock(id: String) -> void:
	var list: Array = profile.get("unlocks", [])
	if not list.has(id):
		list.append(id)
		profile["unlocks"] = list
		save("unlock")


## Mémorise le héros choisi au Vestiaire (préférence d'affichage, pas une puissance — GDD Menus & hub R4).
func select_hero(id: String) -> void:
	if str(profile.get("selected_hero", "")) == id:
		return
	profile["selected_hero"] = id
	save("select_hero")


func selected_hero(fallback: String = "fantassin") -> String:
	var id := str(profile.get("selected_hero", ""))
	return id if id != "" else fallback


## Équipe un titre possédé ("" = aucun) : affichage seul, aucune puissance (GDD Méta-progression Core Rule 2).
func equip_title(id: String) -> void:
	if id != "" and not (profile.get("titles", []) as Array).has(id):
		return
	var meta := MetaModel.block(profile, GameData.get_domain("meta"))
	if str(meta.get("title", "")) == id:
		return
	meta["title"] = id
	profile["meta"] = meta
	save("title")


## Consignes de première fois déjà montrées (drapeaux « une seule fois », ex. « pvp.debordement.defend ») : liste
## `guides_seen` du profil, absente d'un ancien profil (= aucune). Copie : la modifier ne change pas le profil.
func guides_seen() -> Array:
	return (profile.get("guides_seen", []) as Array).duplicate()


func guide_seen(flag: String) -> bool:
	return (profile.get("guides_seen", []) as Array).has(flag)


## Note la consigne `flag` comme montrée et sauvegarde ; sans effet si elle l'était déjà (aucune écriture).
func mark_guide_seen(flag: String) -> void:
	var list: Array = profile.get("guides_seen", [])
	if flag == "" or list.has(flag):
		return
	list.append(flag)
	profile["guides_seen"] = list
	save("guide")


func is_unlocked(id: String) -> bool:
	return (profile.get("unlocks", []) as Array).has(id)


# --- Verrou (une seule instance écrit le profil) ----------------------------------------------

## Le jeu ouvert réécrit son verrou toutes les LOCK_HEARTBEAT s ; un verrou plus vieux que LOCK_STALE s est
## abandonné même si son numéro de processus existe (audit 2026-11-15 : après un plantage ou un redémarrage, Windows
## peut redonner ce numéro à un autre programme, et le profil restait en lecture seule, sans plus rien enregistrer).
const LOCK_HEARTBEAT := 60.0
const LOCK_STALE := 180.0


func _acquire_lock() -> bool:
	var lock := path("profile.lock")
	var me := OS.get_process_id()
	if FileAccess.file_exists(lock):
		var parts := FileAccess.get_file_as_string(lock).strip_edges().split(" ", false)
		var other := int(parts[0]) if parts.size() > 0 else 0
		var stamp := float(parts[1]) if parts.size() > 1 else float(FileAccess.get_modified_time(lock))
		var fresh := Time.get_unix_time_from_system() - stamp < LOCK_STALE
		if other > 0 and other != me and fresh and pid_alive(other):
			return false
	_owns_lock = true
	_write_lock()
	return true


## Réécrit le verrou (numéro de processus et heure) : le profil est toujours tenu par ce jeu.
func _touch_lock() -> void:
	if not _owns_lock:
		return
	# Un autre jeu a repris le verrou (ce jeu est resté figé plus de LOCK_STALE s, par exemple en veille) :
	# on lui laisse le profil plutôt que d'écrire à deux.
	if FileAccess.file_exists(path("profile.lock")):
		var parts := FileAccess.get_file_as_string(path("profile.lock")).strip_edges().split(" ", false)
		var holder := int(parts[0]) if parts.size() > 0 else 0
		if holder > 0 and holder != OS.get_process_id():
			_owns_lock = false
			read_only = true
			load_notice.emit("Le jeu a été ouvert ailleurs : ce profil passe en lecture seule.")
			return
	_write_lock()


func _write_lock() -> void:
	var f := FileAccess.open(path("profile.lock"), FileAccess.WRITE)
	if f:
		f.store_string("%d %d" % [OS.get_process_id(), int(Time.get_unix_time_from_system())])
		f.close()


## Vrai si le processus `pid` tourne encore. Sous Linux, `OS.is_process_running` ne voit que les processus
## enfants (Godot 4.7 : « not a child of the calling process ») : on lit /proc à la place.
static func pid_alive(pid: int) -> bool:
	if pid <= 0:
		return false
	if DirAccess.dir_exists_absolute("/proc/self"):
		return DirAccess.dir_exists_absolute("/proc/%d" % pid)
	return OS.is_process_running(pid)


func release_lock() -> void:
	if _owns_lock and FileAccess.file_exists(path("profile.lock")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path("profile.lock")))
	_owns_lock = false


func load_profile() -> void:
	read_only = not _acquire_lock()
	if read_only:
		load_notice.emit("Le jeu est déjà ouvert : ce profil est en lecture seule.")
	var candidates: Array[String] = ["profile.json"]
	for k in range(1, backup_count + 1):
		candidates.append("profile.json.bak%d" % k)
	for candidate in candidates:
		var data := _read_valid(path(candidate))
		if not data.is_empty():
			if int(data.get("schema_version", 0)) > SCHEMA_VERSION:
				read_only = true
				profile = data
				load_notice.emit("Ce profil vient d'une version plus récente du jeu : il est ouvert en lecture seule.")
			else:
				var before := int(data.get("schema_version", 1))
				profile = migrate(data)
				if before < SCHEMA_VERSION:
					save("migration")
			if candidate != "profile.json":
				load_notice.emit("Ta sauvegarde était abîmée : la copie de secours la plus récente a été restaurée.")
			profile_loaded.emit()
			return
	if FileAccess.file_exists(path("profile.json")):
		var corrupt := path("profile.corrupt-%d.json" % Time.get_unix_time_from_system())
		DirAccess.copy_absolute(ProjectSettings.globalize_path(path("profile.json")), ProjectSettings.globalize_path(corrupt))
		load_notice.emit("Ta sauvegarde était illisible : un nouveau profil a été créé (l'ancien fichier est conservé).")
	profile = new_profile()
	save("new_profile")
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
	return decode_big_ints(data)


## Préfixe des entiers 64 bits écrits en texte (JSON ne garde que 53 bits exacts : une graine
## 8593334250505234209 relue deviendrait 8593334250505234432 — mauvais code de graine, reprise faussée).
const BIG_INT_PREFIX := "#i64:"
const _MAX_SAFE_INT := 9007199254740992


## Remplace récursivement les entiers au-delà de 2^53 par « #i64:<valeur> ». Pur.
## Exemple : `encode_big_ints({"seed": -4611686018427387904})` → `{"seed": "#i64:-4611686018427387904"}`.
static func encode_big_ints(v: Variant) -> Variant:
	match typeof(v):
		TYPE_INT:
			return BIG_INT_PREFIX + str(v) if v > _MAX_SAFE_INT or v < -_MAX_SAFE_INT else v
		TYPE_DICTIONARY:
			var d := {}
			for k: Variant in v:
				d[k] = encode_big_ints(v[k])
			return d
		TYPE_ARRAY:
			var a := []
			for e: Variant in v:
				a.append(encode_big_ints(e))
			return a
	return v


## Inverse de `encode_big_ints`. Pur.
static func decode_big_ints(v: Variant) -> Variant:
	match typeof(v):
		TYPE_STRING:
			var s: String = v
			if s.begins_with(BIG_INT_PREFIX) and s.substr(BIG_INT_PREFIX.length()).is_valid_int():
				return s.substr(BIG_INT_PREFIX.length()).to_int()
		TYPE_DICTIONARY:
			var d := {}
			for k: Variant in v:
				d[k] = decode_big_ints(v[k])
			return d
		TYPE_ARRAY:
			var a := []
			for e: Variant in v:
				a.append(decode_big_ints(e))
			return a
	return v


static func checksum(data: Dictionary) -> String:
	return JSON.stringify(data, "", true).sha256_text()


func save(reason: String = "") -> bool:
	if read_only:
		return false
	profile["saved_at"] = Time.get_datetime_string_from_system(true)
	profile["save_count"] = int(profile.get("save_count", 0)) + 1
	# Normalise les nombres (un JSON relu donne des flottants) pour une somme de contrôle stable ;
	# les entiers 64 bits (graines) passent en texte pour ne pas perdre de précision.
	var normal: Dictionary = JSON.parse_string(JSON.stringify(encode_big_ints(profile)))
	profile = decode_big_ints(normal)
	var out := normal.duplicate(true)
	out["checksum"] = checksum(normal)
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
	# Audit 2026-12-04, point 32 : chaque renommage est vérifié ; « Sauvegardé » n'est annoncé que si le profil
	# a bien pris la place de l'ancien. Un secours qui ne tourne pas n'empêche pas la sauvegarde (avertissement).
	var d := DirAccess.open(base_dir())
	if d == null:
		save_failed.emit("Impossible d'ouvrir le dossier de sauvegarde")
		return false
	for k in range(backup_count, 1, -1):
		if d.file_exists("profile.json.bak%d" % (k - 1)):
			var bak_err := d.rename("profile.json.bak%d" % (k - 1), "profile.json.bak%d" % k)
			if bak_err != OK:
				push_warning("Secours profile.json.bak%d non décalé (erreur %d)" % [k - 1, bak_err])
	if d.file_exists("profile.json"):
		var keep_err := d.rename("profile.json", "profile.json.bak1")
		if keep_err != OK:
			push_warning("Secours profile.json.bak1 non écrit (erreur %d)" % keep_err)
	if not _replace(d, "profile.json.tmp", "profile.json"):
		save_failed.emit("Impossible de remplacer la sauvegarde")
		return false
	saved.emit(reason)
	return true


## Remplace `target` par `tmp` dans `d` (supprime l'ancien `target` s'il existe). Renvoie false si une étape échoue :
## l'appelant signale alors l'échec au lieu d'annoncer un succès (audit 2026-12-04, point 32).
## Exemple : `_replace(DirAccess.open(base_dir()), "suspend.json.tmp", "suspend.json")`.
static func _replace(d: DirAccess, tmp: String, target: String) -> bool:
	if d.file_exists(target) and d.remove(target) != OK:
		return false
	return d.rename(tmp, target) == OK


# --- Suspension (solo, entre deux vagues) — GDD Profil R10 – R12, F4 ---------------------------

func has_suspend() -> bool:
	return FileAccess.file_exists(path("suspend.json"))


func suspend_info() -> Dictionary:
	if not has_suspend():
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path("suspend.json")))
	return decode_big_ints(parsed) if typeof(parsed) == TYPE_DICTIONARY else {}


func save_suspend(data: Dictionary) -> bool:
	var normal: Dictionary = JSON.parse_string(JSON.stringify(encode_big_ints(data)))
	normal["checksum"] = checksum(normal)
	# Écriture atomique sans secours : .tmp → relecture → renommage (ADR-0009)
	var tmp := path("suspend.json.tmp")
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		save_failed.emit("Impossible d'écrire la partie suspendue")
		return false
	f.store_string(JSON.stringify(normal))
	f.close()
	if _read_valid(tmp).is_empty():
		save_failed.emit("Partie suspendue illisible après écriture")
		return false
	var d := DirAccess.open(base_dir())
	if d == null or not _replace(d, "suspend.json.tmp", "suspend.json"):
		save_failed.emit("Impossible d'enregistrer la partie suspendue")
		return false
	_clear_marker()  # une partie suspendue n'est pas un abandon
	return true


## Lit la partie suspendue et SUPPRIME le fichier avant la reprise (R11 : pas de rechargement en boucle).
## Renvoie {} si le fichier est abîmé ou vient d'autres données de jeu ; dans ce cas, la partie compte
## comme une défaite (abandon).
func take_suspend(current_data_version: int, current_hash: String) -> Dictionary:
	var data := _read_valid(path("suspend.json"))
	var raw := suspend_info()
	if FileAccess.file_exists(path("suspend.json")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path("suspend.json")))
	if data.is_empty() or int(data.get("data_version", -1)) != current_data_version \
			or str(data.get("content_hash", "")) != current_hash:
		# CA-11 : défaite enregistrée avec la graine et le héros du fichier, même abîmé
		var src: Dictionary = data if not data.is_empty() else raw
		_current_match_id = ""
		_current_mode = str(src.get("mode", SOLO_MODE_PREFIX))
		if not is_solo_mode(_current_mode):
			_current_mode = SOLO_MODE_PREFIX
		record_match("abandoned", 0.0, 0, 0, int(src.get("seed", 0)), str(src.get("hero", "")))
		if current_data_version >= 0:
			load_notice.emit("La partie suspendue ne peut pas être reprise (fichier modifié ou autre version du jeu) : elle compte comme une défaite.")
		return {}
	# La partie reprise est de nouveau « en cours » : un plantage la comptera comme un abandon (CA-10)
	begin_match(int(data.get("seed", 0)), str(data.get("mode", SOLO_MODE_PREFIX)), str(data.get("hero", "")))
	return data


# --- Parties -----------------------------------------------------------------------------

## Mutateurs de la partie en cours, gardés dans l'historique (GDD Mutateurs de partie R8). Aucune récompense liée.
func set_match_mutators(ids: Array) -> void:
	_current_mutators = ids.duplicate()


func begin_match(seed: int, mode: String, hero: String) -> void:
	_current_mode = mode
	last_meta_report = {}
	if not is_solo_mode(mode):
		_current_match_id = ""
		return   # multijoueur : ni marqueur ni statistique (GDD R8)
	var started := Time.get_datetime_string_from_system(true)
	_current_match_id = "%d@%s" % [seed, started]
	var f := FileAccess.open(path("match_in_progress.json"), FileAccess.WRITE)
	if f:
		f.store_string(JSON.stringify({"seed": seed, "mode": mode, "hero": hero, "started": started,
			"match_id": _current_match_id}))


static func is_solo_mode(mode: String) -> bool:
	return mode.begins_with(SOLO_MODE_PREFIX)


## « Or gagné » de la partie qui se termine (GDD Monnaies & matériaux, règle 6) : annoncé par le MatchServer
## juste avant `record_match`, qui l'ajoute à la statistique cumulée `stats.gold_earned`.
func note_gold_earned(amount: int) -> void:
	_pending_gold = maxi(amount, 0)


## result : "won", "lost" ou "abandoned". Enregistré une seule fois par partie (même `match_id`, CA-05).
## `extra` : mesures de la partie pour la méta-progression (wave, max_streak, bosses_killed, best_boss_time,
## respawns_used…) ; les clés inconnues sont ignorées.
func record_match(result: String, duration: float, kills: int, level: int, seed: int, hero: String,
		damage_dealt: int = 0, extra: Dictionary = {}) -> void:
	if not is_solo_mode(_current_mode):
		return
	if _current_match_id != "" and str(profile.get("last_match_id", "")) == _current_match_id:
		return
	if profile.is_empty():
		return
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
	st["damage_dealt"] = int(st.get("damage_dealt", 0)) + maxi(damage_dealt, 0)
	st["gold_earned"] = int(st.get("gold_earned", 0)) + _pending_gold   # clé optionnelle, absente des anciens profils
	_pending_gold = 0
	_record_hero_stats(hero, result, duration, kills, level)
	var history: Array = profile["history"]
	history.push_front({"seed": seed, "hero": hero, "result": result, "duration": snappedf(duration, 0.1),
		"kills": kills, "level": level, "mode": _current_mode, "damage_dealt": maxi(damage_dealt, 0),
		"data_version": GameData.data_version, "mutators": _current_mutators.duplicate(),
		"date": Time.get_datetime_string_from_system(true)})
	while history.size() > history_size:
		history.pop_back()
	if _current_match_id != "":
		profile["last_match_id"] = _current_match_id
	# Méta-progression : PM, objectifs, rang, déblocages (aucune puissance — GDD Méta-progression F1, F2)
	var run := extra.duplicate()
	run.merge({"result": result, "hero": hero, "duration": duration, "kills": kills, "level": level,
		"damage_dealt": damage_dealt}, true)
	last_meta_report = MetaModel.apply_match(profile, run, GameData.get_domain("meta"))
	history[0]["pm"] = int(last_meta_report["pm_gained"])
	# Marqueur effacé seulement une fois la partie bien comptée sur le disque (point 31 : sinon, un échec ou un profil
	# en lecture seule perdait la partie en cours d'une autre instance)
	if save("match_" + result):
		_clear_marker()


## Statistiques par héros (Tableau des records, GDD Menus & hub R5) : clé optionnelle `hero_stats`, absente des
## profils plus anciens (lue comme vide, pas de migration nécessaire). Le taux de victoire est calculé à l'affichage.
func _record_hero_stats(hero: String, result: String, duration: float, kills: int, level: int) -> void:
	if hero == "":
		return
	var all: Dictionary = profile.get("hero_stats", {}) if typeof(profile.get("hero_stats")) == TYPE_DICTIONARY else {}
	var h: Dictionary = all.get(hero, {"played": 0, "won": 0, "kills": 0, "best_time": 0.0, "best_level": 0})
	h["played"] = int(h.get("played", 0)) + 1
	h["kills"] = int(h.get("kills", 0)) + kills
	h["best_level"] = maxi(int(h.get("best_level", 0)), level)
	if result == "won":
		h["won"] = int(h.get("won", 0)) + 1
		if float(h.get("best_time", 0.0)) <= 0.0 or duration < float(h.get("best_time", 0.0)):
			h["best_time"] = duration
	all[hero] = h
	profile["hero_stats"] = all


# --- Parties en réseau (plan multijoueur E27 ; Q7 A, décision 9 de design/multijoueur/technique.md) ---------------
# Chaque poste garde les gains de méta de SON joueur : la progression (mesures de `MatchServer.meta_run`) est notée à
# chaque fin de vague dans `multi_run.json`, puis appliquée UNE fois à la fin de la partie (fin normale, hôte parti) ou,
# si le jeu a été coupé, au lancement suivant (défaite : les objectifs atteints jusqu'à la dernière vague comptent).
# Ni marqueur d'abandon, ni statistique solo, ni historique (GDD Profil R8, R13) : le solo garde son unique écriture à
# `match_ended` (ADR-0009, ADR-0011, précisions du 2026-11-22).

## Début d'une partie en réseau (`match_id` : graine et heure de lancement de l'hôte). Une progression restée d'une
## partie précédente est d'abord appliquée.
func begin_multi(match_id: String) -> void:
	_check_multi_leftover()
	_multi_id = match_id
	last_meta_report = {}


## Vrai si le billet de retour `ticket` (`rejoin_ticket.gd`, lu au lancement) a eu un signe de vie il y a moins de
## `grace_s` (`RejoinTicket.window_s`) à `now_unix` : le jeu vient d'être relancé pendant une partie en réseau dont le joueur peut reprendre sa
## place. Sa progression notée attend alors (`resume_multi`) au lieu d'être comptée perdue tout de suite : sinon,
## comptée une fois au lancement puis une seconde fois à la fin de la partie reprise. Pure.
static func rejoin_pending(ticket: Dictionary, now_unix: int, grace_s: float) -> bool:
	if not (ticket.get("alive") is float or ticket.get("alive") is int):
		return false
	var age := now_unix - int(ticket["alive"])
	return age >= 0 and age <= grace_s


## Lancement : une partie en réseau restée notée (jeu coupé) est comptée perdue tout de suite, sauf si son billet de
## retour `ticket` est encore frais à `now_unix` (fenêtre `window_s`) : elle attend alors le retour du joueur.
func launch_leftover(ticket: Dictionary, now_unix: int, window_s: float) -> void:
	if not rejoin_pending(ticket, now_unix, window_s):
		_check_multi_leftover()


## Retour dans la partie en réseau `match_id` après un redémarrage du jeu (billet de retour) : la progression notée
## avant l'arrêt est reprise et ne compte qu'une fois, à la fin ; une progression d'une AUTRE partie est d'abord
## comptée perdue (comme `begin_multi`).
func resume_multi(match_id: String) -> void:
	var info: Variant = JSON.parse_string(FileAccess.get_file_as_string(path(MULTI_RUN_FILE))) \
		if FileAccess.file_exists(path(MULTI_RUN_FILE)) else null
	if match_id != "" and info is Dictionary and str((info as Dictionary).get("match_id", "")) == match_id:
		_multi_id = match_id
		last_meta_report = {}
		return
	begin_multi(match_id)


## Retour refusé ou abandonné : une progression restée d'une partie en réseau est comptée perdue maintenant (sans
## attendre le prochain lancement). Sans effet pendant une partie en réseau.
func settle_multi_leftover() -> void:
	if _multi_id == "":
		_check_multi_leftover()


## Identifiant de la partie en réseau en cours (vide hors partie) : gardé dans le billet de retour de l'invité.
func multi_id() -> String:
	return _multi_id


## Vrai pendant une partie en réseau (entre `begin_multi` et `record_multi`).
func multi_active() -> bool:
	return _multi_id != ""


## Note la progression de méta du joueur de ce poste (fin de vague). Rien hors partie en réseau.
func note_multi_progress(run: Dictionary) -> void:
	if _multi_id == "" or read_only:
		return
	var tmp := path(MULTI_RUN_FILE + ".tmp")
	var f := FileAccess.open(tmp, FileAccess.WRITE)
	if f == null:
		return
	f.store_string(JSON.stringify({"match_id": _multi_id, "run": bound_run(clean_run(run), run_limits())}))
	f.close()
	var d := DirAccess.open(base_dir())
	if d == null or not _replace(d, MULTI_RUN_FILE + ".tmp", MULTI_RUN_FILE):
		save_failed.emit("Impossible de noter la progression de la partie en réseau")


## Fin d'une partie en réseau pour le joueur de ce poste : gains de méta appliqués une seule fois (`result` : "won",
## "lost" ; "abandoned" s'il a quitté lui-même : aucun gain, comme en solo). Renvoie le bilan (aussi dans
## `last_meta_report`) ; {} hors partie en réseau ou déjà comptée.
func record_multi(result: String, run: Dictionary) -> Dictionary:
	if _multi_id == "":
		return {}
	var id := _multi_id
	_multi_id = ""
	if profile.is_empty() or str(profile.get("last_multi_match_id", "")) == id:
		_clear_multi_run()
		return {}
	var r := bound_run(clean_run(run), run_limits())   # mesures venues de l'hôte : bornées (audit point 71)
	r["result"] = result
	last_meta_report = MetaModel.apply_match(profile, r, GameData.get_domain("meta"))
	profile["last_multi_match_id"] = id
	if save("multi_" + result):
		_clear_multi_run()   # progression notée gardée tant que la partie n'est pas comptée sur le disque (point 31)
	return last_meta_report


## Mesures de partie gardées : nombres et textes seulement (elles peuvent venir de l'hôte). Pure.
static func clean_run(run: Dictionary) -> Dictionary:
	var out := {}
	for k: Variant in run:
		var v: Variant = run[k]
		if k is String and (v is int or v is float or (v is String and (v as String).length() <= 64)):
			out[k] = v
	return out


## Mesures de partie qui peuvent être fractionnaires (secondes) ; les autres mesures bornées sont des entiers.
const FRACTIONAL_RUN_METRICS := ["duration", "best_boss_time"]


## Bornes des mesures d'une partie (audit point 71) : `meta.json > run_limits`, resserrées par les règles de jeu
## (vague finale et boss des modes d'`arena_waves.json`, `progression.json > max_level`).
## Exemple : `run_limits()["wave"]` → 20 (vague finale de la partie complète).
static func run_limits() -> Dictionary:
	var out: Dictionary = (GameData.get_domain("meta").get("run_limits", {}) as Dictionary).duplicate()
	var modes: Variant = GameData.get_domain("arena_waves").get("modes", {})
	if modes is Dictionary and not (modes as Dictionary).is_empty():
		var waves := 0
		var bosses := 0
		for m: Variant in (modes as Dictionary).values():
			if m is Dictionary:
				var mode: Dictionary = m
				waves = maxi(waves, int(mode.get("final_wave", 0)))
				var mids: Variant = mode.get("mid_boss_after_waves", mode.get("mid_boss_times", []))
				bosses = maxi(bosses, ((mids as Array).size() if mids is Array else 0) + 1)
		if waves > 0:
			out["wave"] = mini(int(out.get("wave", waves)), waves)
		out["bosses_killed"] = mini(int(out.get("bosses_killed", bosses)), bosses)
	var max_level := int(GameData.get_domain("progression").get("max_level", 0))
	if max_level > 0:
		out["level"] = mini(int(out.get("level", max_level)), max_level)
	return out


## Mesures `run` bornées par `limits` ({mesure: maximum}) : une mesure bornée négative, non numérique ou non entière
## (hors `FRACTIONAL_RUN_METRICS`) est écartée, une mesure au-delà du maximum y est ramenée. Les autres clés passent.
## Pure. Exemple : `bound_run({"wave": 999, "kills": -3}, {"wave": 20, "kills": 10000})` → {"wave": 20}.
static func bound_run(run: Dictionary, limits: Dictionary) -> Dictionary:
	var out := {}
	for k: Variant in run:
		var v: Variant = run[k]
		if not limits.has(k):
			out[k] = v
			continue
		if not (v is int or v is float) or is_nan(float(v)) or float(v) < 0.0:
			continue
		var cap := float(limits[k])
		if k in FRACTIONAL_RUN_METRICS:
			out[k] = minf(float(v), cap)
		elif v is float and (is_inf(float(v)) or float(v) != floorf(float(v))):
			continue
		else:
			out[k] = int(minf(float(v), cap))
	return out


func _clear_multi_run() -> void:
	if FileAccess.file_exists(path(MULTI_RUN_FILE)):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path(MULTI_RUN_FILE)))


## Lancement : une partie en réseau coupée (jeu fermé, plantage, hôte tué) garde les gains de sa dernière vague notée.
func _check_multi_leftover() -> void:
	if not FileAccess.file_exists(path(MULTI_RUN_FILE)):
		return
	var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(path(MULTI_RUN_FILE)))
	var info: Dictionary = data if typeof(data) == TYPE_DICTIONARY else {}
	var run: Variant = info.get("run")
	_multi_id = str(info.get("match_id", ""))
	if _multi_id == "" or not (run is Dictionary):
		_multi_id = ""
		_clear_multi_run()
		return
	record_multi("lost", run)


func _clear_marker() -> void:
	if FileAccess.file_exists(path("match_in_progress.json")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path("match_in_progress.json")))


## R9 — une partie restée « en cours » au lancement compte comme une défaite (abandon).
func _check_abandon() -> void:
	var marker := path("match_in_progress.json")
	if not FileAccess.file_exists(marker):
		return
	# R9 : seulement si aucune suspension VALIDE n'existe (arrêt entre l'écriture de suspend.json et
	# l'effacement du marqueur) ; la reprise ou son refus décidera alors du sort de la partie.
	if not _read_valid(path("suspend.json")).is_empty():
		_clear_marker()
		return
	var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(marker))
	var info: Dictionary = data if typeof(data) == TYPE_DICTIONARY else {}
	_current_mode = str(info.get("mode", SOLO_MODE_PREFIX))
	_current_match_id = str(info.get("match_id", ""))
	record_match("abandoned", 0.0, 0, 0, int(info.get("seed", 0)), str(info.get("hero", "")))
