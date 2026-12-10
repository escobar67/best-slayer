extends RefCounted
## Service de données d'équilibrage (ADR-0001, GDD Données d'équilibrage).
## Règle du projet : les valeurs d'équilibrage vivent dans assets/data/, pas dans le code.
##
## Utilisation :
##   GameData.load_all()                       # une fois au démarrage
##   GameData.get_domain("progression")        # dictionnaire en lecture seule
##   GameData.get_state()                      # State.READY ou State.DEGRADED
## `load_json(path)` est l'ancienne API, conservée tant que les appelants n'ont pas migré.

enum State { NOT_LOADED, READY, DEGRADED }

const Loc := preload("res://src/core/loc.gd")
const DEFAULT_DIR := "res://assets/data/"
const MANIFEST_NAME := "data_manifest.json"

static var data_version: int = 0
static var content_hash: String = ""

static var _state: State = State.NOT_LOADED
static var _domains := {}
static var _errors: Array[String] = []
static var _bad_files: Array[String] = []  # noms des fichiers en cause (message au joueur, audit point 63)
static var _cache := {}  # ancienne API load_json
static var _read_counts := {}  # chemin -> nombre de lectures disque (audit point 63)


## Charge le manifeste et tous les domaines, les valide, calcule l'empreinte.
## Ne s'arrête jamais en silence : chaque problème est ajouté à get_errors() et affiché.
static func load_all(dir: String = DEFAULT_DIR) -> State:
	reset()
	if not dir.ends_with("/"):
		dir += "/"
	var manifest := _read_json(dir + MANIFEST_NAME)
	if manifest.is_empty():
		_fail("Manifeste introuvable ou invalide : " + dir + MANIFEST_NAME, dir + MANIFEST_NAME)
		_state = State.DEGRADED
		return _state
	if not _has_schema_version(manifest):
		_fail("Le manifeste n'a pas de schema_version entier.", MANIFEST_NAME)
	if not _type_ok(manifest.get("data_version"), "integer"):
		_fail("Le manifeste n'a pas de data_version entier.", MANIFEST_NAME)
	else:
		data_version = int(manifest["data_version"])
	var files: Variant = manifest.get("files")
	if not (files is Dictionary):
		_fail("Le manifeste n'a pas de table « files ».", MANIFEST_NAME)
		_state = State.DEGRADED
		return _state
	var required: Dictionary = manifest.get("required", {})
	var hasher := HashingContext.new()
	hasher.start(HashingContext.HASH_SHA256)
	var names: Array = (files as Dictionary).keys()
	names.sort()
	for domain: String in names:
		var file_name: String = str(files[domain])
		var path := dir + file_name
		var text := _read_text(path)
		if text.is_empty():
			_fail("Fichier de données introuvable ou vide : " + path, path)
			continue
		var parsed := _parse(text, path)
		if parsed.is_empty():
			continue
		if not _has_schema_version(parsed):
			_fail("Fichier sans schema_version entier : " + path, path)
			continue
		_check_required(domain, parsed, required.get(domain, {}), path)
		_domains[domain] = Loc.localize_data(parsed)   # textes traduits si la langue n'est pas le français
		hasher.update(domain.to_utf8_buffer())
		hasher.update(text.replace("\r\n", "\n").to_utf8_buffer())
	_check_unlisted_files(dir, files as Dictionary)
	content_hash = hasher.finish().hex_encode()
	for domain: String in _domains:
		_freeze(_domains[domain])
	_state = State.READY if _errors.is_empty() else State.DEGRADED
	return _state


## Recharge les données si elles étaient déjà chargées (changement de langue : les textes sont traduits au chargement).
static func reload_if_loaded() -> void:
	if _state != State.NOT_LOADED:
		load_all()


static func get_state() -> State:
	return _state


static func get_errors() -> Array[String]:
	return _errors.duplicate()


## Noms des fichiers de données illisibles ou invalides lors du dernier load_all() (ordre de détection).
static func get_degraded_files() -> Array[String]:
	return _bad_files.duplicate()


## Message à montrer au joueur quand les données sont dégradées (audit point 63), vide sinon.
## `template` est le texte traduit avec un `%s` qui reçoit la liste des fichiers en cause.
static func degraded_notice(template: String) -> String:
	if _state != State.DEGRADED:
		return ""
	var files := ", ".join(_bad_files) if not _bad_files.is_empty() else MANIFEST_NAME
	return template % files


## Nombre de lectures disque d'un fichier depuis le dernier reset() (tests : une seule lecture par fichier).
static func read_count(path: String) -> int:
	return int(_read_counts.get(path, 0))


## Renvoie le domaine demandé, en lecture seule (y compris les sous-dictionnaires).
static func get_domain(domain: String) -> Dictionary:
	if _state == State.NOT_LOADED:
		load_all()  # chargement paresseux avec le dossier par défaut
	if not _domains.has(domain):
		push_error("Domaine de données inconnu : " + domain)
		return {}
	return _domains[domain]


## Compare la version et l'empreinte d'un pair avec les nôtres.
## Renvoie {"ok": bool, "reason": String}.
static func is_compatible(remote_version: int, remote_hash: String) -> Dictionary:
	if remote_version != data_version:
		return {"ok": false, "reason": "data_version différente (locale %d, distante %d)" % [data_version, remote_version]}
	if remote_hash != content_hash:
		return {"ok": false, "reason": "content_hash différent : les données ne sont pas identiques"}
	return {"ok": true, "reason": ""}


## Remet le service à zéro (tests, rechargement en développement).
static func reset() -> void:
	_state = State.NOT_LOADED
	_domains = {}
	_errors = []
	_bad_files = []
	_cache = {}
	_read_counts = {}
	data_version = 0
	content_hash = ""


## Ancienne API : lecture d'un fichier JSON avec cache. À remplacer par get_domain().
static func load_json(path: String) -> Dictionary:
	if _cache.has(path):
		return _cache[path]
	var result := {}
	if FileAccess.file_exists(path):
		_read_counts[path] = read_count(path) + 1
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
		if parsed is Dictionary:
			result = parsed
		else:
			push_error("Fichier de données invalide : " + path)
	else:
		push_error("Fichier de données introuvable : " + path)
	_cache[path] = result
	return result


# --- interne ---------------------------------------------------------------

static func _fail(message: String, path := "") -> void:
	_errors.append(message)
	var file_name := path.get_file()
	if not file_name.is_empty() and not _bad_files.has(file_name):
		_bad_files.append(file_name)
	push_error("[GameData] " + message)


static func _read_text(path: String) -> String:
	if not FileAccess.file_exists(path):
		return ""
	_read_counts[path] = read_count(path) + 1
	return FileAccess.get_file_as_string(path)


static func _read_json(path: String) -> Dictionary:
	var text := _read_text(path)
	if text.is_empty():
		return {}
	return _parse(text, path)


static func _parse(text: String, path: String) -> Dictionary:
	var json := JSON.new()
	if json.parse(text) != OK:
		_fail("JSON invalide dans %s (ligne %d) : %s" % [path, json.get_error_line(), json.get_error_message()], path)
		return {}
	if not (json.data is Dictionary):
		_fail("Le fichier doit contenir un objet JSON : " + path, path)
		return {}
	return json.data


static func _has_schema_version(data: Dictionary) -> bool:
	return data.has("schema_version") and _type_ok(data["schema_version"], "integer")


static func _check_required(domain: String, data: Dictionary, required: Dictionary, path: String) -> void:
	for key: String in required:
		if not data.has(key):
			_fail("%s : clé obligatoire absente « %s » (%s)" % [domain, key, path], path)
		elif not _type_ok(data[key], str(required[key])):
			_fail("%s : « %s » doit être de type %s (%s)" % [domain, key, required[key], path], path)


static func _check_unlisted_files(dir: String, files: Dictionary) -> void:
	var listed := files.values()
	for f: String in DirAccess.get_files_at(dir):
		if f.ends_with(".json") and f != MANIFEST_NAME and not listed.has(f):
			_fail("Fichier de données absent du manifeste : " + dir + f, f)


static func _type_ok(value: Variant, expected: String) -> bool:
	match expected:
		"number":
			return value is float or value is int
		"integer":
			return value is int or (value is float and value == floorf(value))
		"string":
			return value is String
		"array":
			return value is Array
		"dictionary":
			return value is Dictionary
		"bool":
			return value is bool
	return false


static func _freeze(value: Variant) -> void:
	if value is Dictionary:
		for key: Variant in value:
			_freeze(value[key])
		(value as Dictionary).make_read_only()
	elif value is Array:
		for item: Variant in value:
			_freeze(item)
		(value as Array).make_read_only()
