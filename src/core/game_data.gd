extends RefCounted
## Lecture des fichiers de données JSON du dossier data/ (avec cache).
## Règle du projet : les valeurs d'équilibrage vivent dans data/, pas dans le code.

static var _cache := {}


static func load_json(path: String) -> Dictionary:
	if _cache.has(path):
		return _cache[path]
	var result := {}
	if FileAccess.file_exists(path):
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
		if parsed is Dictionary:
			result = parsed
		else:
			push_error("Fichier de données invalide : " + path)
	else:
		push_error("Fichier de données introuvable : " + path)
	_cache[path] = result
	return result
