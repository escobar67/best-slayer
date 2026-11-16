extends RefCounted
## Version du build alpha (assets/data/alpha.json) : libellé du menu titre et lien « Signaler un bug ».
## Fonctions pures (testables) + `load_info()` qui lit le fichier directement (il est aussi déclaré dans le manifeste,
## domaine « alpha », pour la validation GameData ; le lire à part garde le bouton fonctionnel même en état dégradé).

const PATH := "res://assets/data/alpha.json"


## Lit alpha.json ; renvoie {} si le fichier manque ou est invalide (le menu affiche alors « version inconnue »).
static func load_info(path: String = PATH) -> Dictionary:
	if not FileAccess.file_exists(path):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	return parsed if parsed is Dictionary else {}


## Identifiant compact du build, ex. « 0.1.0-b1-d19 » (envoyé avec le rapport de bug).
static func version_id(info: Dictionary, data_version: int) -> String:
	var v := str(info.get("version", "?"))
	return "%s-b%d-d%d" % [v, int(info.get("build", 0)), data_version]


## Libellé affiché au menu titre. `fmt` reçoit (version, build, data_version) : la traduction « menu.version_label »
## donne par exemple « Alpha 0.1.0 · build 1 · données v19 ». Fichier absent : version « ? » et build 0.
static func label(info: Dictionary, data_version: int, fmt: String = "Alpha %s · build %d · données v%d") -> String:
	return fmt % [str(info.get("version", "?")), int(info.get("build", 0)), data_version]


## URL du formulaire de bug avec la version en paramètre ; "" si aucune URL n'est configurée (bouton masqué).
static func bug_url(info: Dictionary, data_version: int) -> String:
	var base := str(info.get("bug_report_url", "")).strip_edges()
	if base.is_empty():
		return ""
	var param := str(info.get("bug_report_version_param", "version")).strip_edges()
	if param.is_empty():
		param = "version"
	var sep := "&" if base.contains("?") else "?"
	return "%s%s%s=%s" % [base, sep, param.uri_encode(), version_id(info, data_version).uri_encode()]

