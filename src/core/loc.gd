extends RefCounted
## Langue du jeu (constat 17 de l'audit AAA ; ADR-0014 §3). Logique pure et petits points d'entrée statiques :
## choix de la langue (réglage joueur > langue du système > anglais), application au TranslationServer, traduction
## des textes de `assets/data/` au chargement (`GameData.load_all` appelle `localize_data`).
##
## Les textes d'interface passent par `tr("domaine.sens")` (assets/i18n/fr.po et en.po). Les textes de contenu
## (objets, héros, mutateurs…) gardent leur texte français dans les JSON : ce texte sert de msgid (section « données »
## des .po) et `localize_data` le remplace par sa traduction quand la langue n'est pas le français.

## Langues proposées, dans l'ordre de l'option (le nom est écrit dans sa propre langue, jamais traduit).
const LANGUAGES: Array[String] = ["fr", "en"]
const NATIVE_NAMES := {"fr": "Français", "en": "English"}
## Valeur du réglage « suivre la langue du système ».
const AUTO := "auto"
const FALLBACK := "en"
## Variable d'environnement qui force la langue (captures, essais) ; prioritaire sur le réglage.
const ENV_VAR := "BEST_SLAYER_LANG"

## Noms de champs des JSON de données dont la valeur est un texte affiché au joueur.
const TEXT_KEYS: Array[String] = ["name", "label", "desc", "description", "sub", "epithet", "usage", "short",
	"effect", "input", "weapon", "wave_label", "wave_sub", "role", "title", "text", "unlock_condition", "pitch"]
## Champs dont tous les enfants texte sont affichés (listes ou tables de libellés).
const TEXT_CONTAINERS: Array[String] = ["stat_labels", "special_labels", "family_labels", "pitches", "lines", "prefixes", "owners"]


## Langue effective : `setting` (« fr », « en » ou « auto ») sinon langue du système (`os_locale`, ex. « fr_FR »).
## Exemple : `Loc.resolve("auto", "fr_CA")` → « fr » ; `Loc.resolve("auto", "de_DE")` → « en ».
static func resolve(setting: String, os_locale: String) -> String:
	if LANGUAGES.has(setting):
		return setting
	var base := os_locale.split("_")[0].split("-")[0].to_lower()
	return base if LANGUAGES.has(base) else FALLBACK


## Vrai quand le processus est lancé par GdUnit4 : les tests gardent le français (leurs attentes sont en français).
static func is_test_run() -> bool:
	for a in OS.get_cmdline_args() + OS.get_cmdline_user_args():
		if a.to_lower().contains("gdunit"):
			return true
	return false


## Langue à utiliser au démarrage pour le réglage `setting` (variable d'environnement, tests, réglage, système).
static func startup_language(setting: String) -> String:
	var forced := OS.get_environment(ENV_VAR)
	if LANGUAGES.has(forced):
		return forced
	if is_test_run():
		return "fr"
	return resolve(setting, OS.get_locale())


## Langue actuellement appliquée au TranslationServer (« fr » ou « en »).
static func current() -> String:
	return resolve(TranslationServer.get_locale(), TranslationServer.get_locale())


## Change la locale du TranslationServer. Renvoie vrai si la langue a changé (le service de réglages recharge alors
## les données pour qu'elles soient traduites).
static func apply(lang: String) -> bool:
	var target := resolve(lang, lang)
	if target == current():
		return false
	TranslationServer.set_locale(target)
	return true


## Texte d'un nombre décimal (« 1.25 ») dans la langue courante : virgule en français, point sinon.
static func decimal(text: String) -> String:
	return text.replace(".", ",") if current() == "fr" else text


## Signe pourcent collé au nombre selon la langue : « 12 % » en français, « 12% » en anglais.
static func percent_sign() -> String:
	return " %" if current() == "fr" else "%"


## Traduit en place les textes d'un domaine de données (avant gel). Sans effet en français (texte source).
static func localize_data(node: Variant) -> Variant:
	if current() == "fr":
		return node
	return _walk(node, false)


static func _walk(node: Variant, all_text: bool) -> Variant:
	if node is Dictionary:
		var d: Dictionary = node
		for k: Variant in d.keys():
			var v: Variant = d[k]
			var ks := str(k)
			if ks.begins_with("_"):
				continue   # champs de documentation
			if v is String:
				if all_text or TEXT_KEYS.has(ks):
					d[k] = _translate(v)
			elif v is Dictionary or v is Array:
				d[k] = _walk(v, all_text or TEXT_CONTAINERS.has(ks))
		return d
	if node is Array:
		var a: Array = node
		for i in a.size():
			if a[i] is String:
				if all_text:
					a[i] = _translate(a[i])
			elif a[i] is Dictionary or a[i] is Array:
				a[i] = _walk(a[i], all_text)
		return a
	return node


static func _translate(text: String) -> String:
	if text.is_empty() or text.begins_with("res://") or (text.find(" ") == -1 and text.find(".") > 0):
		return text   # chemin ou clé de traduction (« tuto.goal.move ») : traduite à l'affichage
	return TranslationServer.translate(text)
