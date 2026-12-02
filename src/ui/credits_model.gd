extends RefCounted
## Modèle de l'écran de crédits (accueil > Crédits) : lit `assets/ui/credits.json`, le valide et met en forme les
## lignes affichées. Les licences du moteur (Godot et ses composants tiers) sont passées en paramètre, lues par l'écran
## avec `Engine.get_copyright_info()` / `get_license_info()` : le modèle reste testable sans moteur particulier.
## Affichage seulement : aucun état de jeu.

const GameData := preload("res://src/core/game_data.gd")
const DEFAULT_PATH := "res://assets/ui/credits.json"
## Au-delà de cette longueur, les auteurs (listes de contributeurs d'une banque) passent sur leur propre ligne au lieu
## d'allonger le titre de l'entrée.
const AUTHOR_INLINE_MAX := 48


## Données de crédits (dictionnaire vide si le fichier manque ou est illisible).
static func load_data(path: String = DEFAULT_PATH) -> Dictionary:
	return GameData.load_json(path)


## Sections dans l'ordre du fichier ; chaque section : `id`, `title`, `entries`.
static func sections(data: Dictionary) -> Array:
	var raw: Variant = data.get("sections", [])
	return raw if raw is Array else []


## Erreurs de structure, en codes lisibles par les tests et le journal (`no_sections`, `bad_section`,
## `no_title:<section>`, `no_entries:<section>`, `no_name:<section>`, `missing_license:<nom>`, `missing_notice:<nom>`).
static func validate(data: Dictionary) -> Array[String]:
	var errors: Array[String] = []
	if not (data.get("sections") is Array) or (data["sections"] as Array).is_empty():
		errors.append("no_sections")
		return errors
	for s: Variant in data["sections"]:
		if not (s is Dictionary):
			errors.append("bad_section")
			continue
		var sid := str((s as Dictionary).get("id", "?"))
		if str((s as Dictionary).get("title", "")).strip_edges().is_empty():
			errors.append("no_title:" + sid)
		var entries: Variant = (s as Dictionary).get("entries", [])
		if not (entries is Array) or (entries as Array).is_empty():
			errors.append("no_entries:" + sid)
			continue
		for e: Variant in entries:
			if not (e is Dictionary) or str((e as Dictionary).get("name", "")).strip_edges().is_empty():
				errors.append("no_name:" + sid)
				continue
			if bool((e as Dictionary).get("required", false)):
				for key: String in ["license", "notice"]:
					if str((e as Dictionary).get(key, "")).strip_edges().is_empty():
						errors.append("missing_%s:%s" % [key, str(e["name"])])
	return errors


## Toutes les mentions exigées par une licence (texte exact), dans l'ordre d'affichage.
static func required_notices(data: Dictionary) -> PackedStringArray:
	var out := PackedStringArray()
	for s: Variant in sections(data):
		for e: Variant in (s as Dictionary).get("entries", []):
			if e is Dictionary and bool(e.get("required", false)):
				out.append(str(e.get("notice", "")))
	return out


## Lignes d'une entrée, de la plus visible à la plus discrète : `title` (nom, auteur court), `authors` (liste longue
## d'auteurs, sinon vide), `role`, `license` (licence et
## adresse), `notice` (mention exacte). `license_label` : gabarit traduit (`credits.license`, « Licence : %s »).
## Les champs absents donnent des chaînes vides.
static func entry_lines(entry: Dictionary, license_label := "%s") -> Dictionary:
	var name := str(entry.get("name", ""))
	var author := str(entry.get("author", ""))
	var license := str(entry.get("license", ""))
	var url := str(entry.get("url", ""))
	var inline := author.length() <= AUTHOR_INLINE_MAX
	var license_line := (license_label % license) if not license.is_empty() else ""
	if not url.is_empty():
		license_line = url if license_line.is_empty() else license_line + "  ·  " + url
	return {
		"title": name if author.is_empty() or not inline else name + " — " + author,
		"authors": "" if inline else author,
		"role": str(entry.get("role", "")),
		"license": license_line,
		"notice": str(entry.get("notice", "")),
	}


## Textes de licence livrés avec le jeu (`license_files` : {title, path}), lus en entier : tableau de {title, text}.
## Un fichier absent est sauté (signalé par `missing_license_files`).
static func license_files(data: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for f: Variant in data.get("license_files", []):
		if f is Dictionary and FileAccess.file_exists(str(f.get("path", ""))):
			out.append({"title": str(f.get("title", "")), "text": FileAccess.get_file_as_string(str(f["path"])).strip_edges()})
	return out


## Chemins de `license_files` introuvables (garde-fou des tests : un texte de licence doit être livré).
static func missing_license_files(data: Dictionary) -> PackedStringArray:
	var out := PackedStringArray()
	for f: Variant in data.get("license_files", []):
		var path := str((f as Dictionary).get("path", "")) if f is Dictionary else ""
		if not FileAccess.file_exists(path):
			out.append(path)
	return out


## Composants du moteur mis en forme depuis `Engine.get_copyright_info()` : `name`, `copyright` (lignes « © … »
## de toutes les parties, sans doublon) et `licenses` (identifiants, sans doublon).
static func engine_components(copyright_info: Array) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for c: Variant in copyright_info:
		if not (c is Dictionary):
			continue
		var holders := PackedStringArray()
		var licenses := PackedStringArray()
		for p: Variant in (c as Dictionary).get("parts", []):
			if not (p is Dictionary):
				continue
			for h: Variant in (p as Dictionary).get("copyright", []):
				var line := "© " + str(h)
				if not holders.has(line):
					holders.append(line)
			var lic := str((p as Dictionary).get("license", ""))
			if not lic.is_empty() and not licenses.has(lic):
				licenses.append(lic)
		out.append({"name": str((c as Dictionary).get("name", "")), "copyright": "\n".join(holders), "licenses": ", ".join(licenses)})
	return out


## Textes de licence du moteur, triés par identifiant (`Engine.get_license_info()`) : tableau de {id, text}.
static func engine_license_texts(license_info: Dictionary) -> Array[Dictionary]:
	var keys := license_info.keys()
	keys.sort()
	var out: Array[Dictionary] = []
	for k: Variant in keys:
		out.append({"id": str(k), "text": str(license_info[k]).strip_edges()})
	return out
