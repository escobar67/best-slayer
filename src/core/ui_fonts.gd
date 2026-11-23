extends RefCounted
## Polices de l'interface (typographie « occulte futuriste », 2026-11-15), sans dépendance : utilisable depuis
## `src/core` (chiffres de dégâts) comme depuis `src/ui/ui_theme.gd`, qui les répartit dans le thème.
## Fichiers, licences et crédits : `assets/ui/fonts/CREDITS.md`. Exemple :
##   const UiFonts := preload("res://src/core/ui_fonts.gd")
##   label3d.font = UiFonts.number()

const DIR := "res://assets/ui/fonts/"

static var _cache := {}


## Pirata One : titres, grands titres, noms de boss, annonces. À garder au-dessus de 22 px.
static func title() -> Font:
	return _font("title", "PirataOne-Regular.ttf", 0, 1)


## Oxanium demi-gras : boutons, onglets, libellés courts.
static func tech() -> Font:
	return _font("tech", "Oxanium-Variable.ttf", 600, 0)


## Oxanium gras : chiffres qui bougent (dégâts, ressources, chronomètre, compteurs) ; chiffres de même largeur.
static func number() -> Font:
	return _font("number", "Oxanium-Variable.ttf", 700, 0)


## Cinzel (style Céleste, 2026-11-23) : titres, boutons, libellés courts en capitales espacées. Ses minuscules sont
## des petites capitales : « Lancer une partie » s'affiche en capitales sans changer le texte traduit.
static func celeste_title() -> Font:
	return _font("celeste_title", "Cinzel-Variable.ttf", 500, 2)


## Cinzel demi-gras plus serré : boutons et libellés courts du style Céleste.
static func celeste_tech() -> Font:
	return _font("celeste_tech", "Cinzel-Variable.ttf", 600, 1)


## Inter demi-gras légèrement espacé : texte des boutons du style nouveau. Cinzel, plus large, débordait des boutons
## longs (« Héberger une coop (en ligne) », noms de héros) ; il reste pour les titres et les libellés courts.
static func celeste_button() -> Font:
	return _font("celeste_button", "Inter-Variable.ttf", 600, 0)


## Inter demi-gras, chiffres tabulaires, légèrement espacé : chiffres du HUD Céleste (vague, chrono, compteurs).
static func celeste_number() -> Font:
	return _font("celeste_number", "Inter-Variable.ttf", 600, 1, {"tnum": 1})


## Inter, chiffres tabulaires : descriptions, aides, statistiques détaillées. Police par défaut du thème.
static func body() -> Font:
	return _font("body", "Inter-Variable.ttf", 500, 0, {"tnum": 1})


static func _font(key: String, file: String, weight: int, spacing: int, features := {}) -> Font:
	if _cache.has(key):
		return _cache[key]
	var ts := TextServerManager.get_primary_interface()
	var f := FontVariation.new()
	f.base_font = load(DIR + file)
	if weight > 0:   # 0 = police non variable (Pirata One)
		f.variation_opentype = {ts.name_to_tag("wght"): weight}
	f.spacing_glyph = spacing
	var feats := {}
	for k: String in features:
		feats[ts.name_to_tag(k)] = features[k]
	f.opentype_features = feats
	# Signes absents de Pirata One et d'Oxanium (→, …) : repris d'Inter plutôt que d'une police du système
	if key != "body":
		f.fallbacks = [body()]
	_cache[key] = f
	return f
