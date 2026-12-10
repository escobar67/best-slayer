# Audit AAA 2026-12-09, constat 25 : les champs de commentaire (clés commençant par « _ ») de feedback.json,
# d'audio.json, des héros, d'arena_waves, net, hud, arena_fonderie et des autres JSON traités restent
# des notes d'une ligne (bosses, enemies et loot_items compris) ; l'historique des réglages vit dans design/gdd/.
extends GdUnitTestSuite

const DOMAINS: Array[String] = [
	"feedback", "audio",
	"heroes/fantassin", "heroes/severe", "heroes/breche", "heroes/demain_9",
	"arena_waves", "net", "hud", "arena_fonderie",
	"arena_maps", "arena_layout", "arena_radome", "alpha", "currencies", "events", "forge",
	"hero_controller", "meta", "mutators", "stats", "tutorial", "heroes/roles",
	"bosses", "enemies", "loot_items",
]
## Blocs laissés à l'éclairage des arènes (constat 6, autre fil) : chemins ignorés tant que ce fil n'a pas fini.
const SKIPPED_PREFIXES: Array[String] = ["/lighting_"]
## Longueur maximale d'un champ « _… » texte (caractères).
const MAX_DOC_CHARS := 300
const MAX_TOTAL_DOC_CHARS := 9000


## Parcourt un dictionnaire et renvoie les champs « _… » texte sous la forme { chemin : texte }.
func _doc_fields(node: Variant, path: String = "") -> Dictionary:
	var out := {}
	if node is Dictionary:
		for key in node:
			var child_path := "%s/%s" % [path, key]
			if _is_skipped(child_path):
				continue
			if str(key).begins_with("_") and node[key] is String:
				out[child_path] = node[key]
			else:
				out.merge(_doc_fields(node[key], child_path))
	elif node is Array:
		for item in node:
			out.merge(_doc_fields(item, path))
	return out


func _is_skipped(path: String) -> bool:
	for prefix in SKIPPED_PREFIXES:
		if path.begins_with(prefix):
			return true
	return false


func _load(domain: String) -> Variant:
	var file := FileAccess.open("res://assets/data/%s.json" % domain, FileAccess.READ)
	assert_object(file).is_not_null()
	return JSON.parse_string(file.get_as_text())


func test_data_doc_fields_stay_one_line_under_limit() -> void:
	for domain in DOMAINS:
		var fields := _doc_fields(_load(domain))
		assert_int(fields.size()).is_greater(0)
		for path in fields:
			var text: String = fields[path]
			assert_int(text.length()) \
				.override_failure_message("%s.json %s : %d caractères (max %d), déplacer l'historique dans le GDD" % [domain, path, text.length(), MAX_DOC_CHARS]) \
				.is_less_equal(MAX_DOC_CHARS)
			assert_bool(text.contains("\n")).override_failure_message("%s.json %s : plusieurs lignes" % [domain, path]).is_false()


func test_data_doc_fields_total_stays_under_budget() -> void:
	for domain in DOMAINS:
		var total := 0
		for text in _doc_fields(_load(domain)).values():
			total += String(text).length()
		assert_int(total) \
			.override_failure_message("%s.json : %d caractères de notes (max %d)" % [domain, total, MAX_TOTAL_DOC_CHARS]) \
			.is_less_equal(MAX_TOTAL_DOC_CHARS)


func test_audio_doc_voix_is_kept_non_empty() -> void:
	assert_str(str(_load("audio").get("_doc_voix", ""))).is_not_empty()
