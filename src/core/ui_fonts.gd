extends RefCounted
## Polices de l'interface (Marcellus SC + Barlow Semi Condensed depuis le 2026-12-11 ; Cinzel + Inter avant), sans dépendance : utilisable depuis
## `src/core` (chiffres de dégâts) comme depuis `src/ui/ui_theme.gd`, qui les répartit dans le thème.
## Fichiers, licences et crédits : `assets/ui/fonts/CREDITS.md`. Exemple :
##   const UiFonts := preload("res://src/core/ui_fonts.gd")
##   label3d.font = UiFonts.number()

const DIR := "res://assets/ui/fonts/"

static var _cache := {}


## Typographie unique du jeu depuis le 2026-12-11 (décision de Juan David : Cinzel + Inter « trop casual, pas dignes
## d'un jeu AAA » ; choix « Gravé + condensé », dans l'esprit de God of War) : Marcellus SC, capitales gravées, pour
## les titres et libellés courts ; Barlow Semi Condensed pour les boutons, la lecture et les chiffres (tabulaires),
## dans les deux styles d'interface. Inter reste en secours pour les signes absents (→, ◆, ♥). Cinzel, Pirata One et
## Oxanium ne sont plus affichées ; leurs fichiers restent dans `assets/ui/fonts/`.

## Titres, grands titres, noms de boss, annonces : Marcellus SC (même police que `celeste_title`).
static func title() -> Font:
	return celeste_title()


## Libellés courts (onglets, touches, intitulés) : Marcellus SC (même police que `celeste_tech`). Pas pour un
## bouton de plus de trois mots : `celeste_button` (Barlow Semi Condensed).
static func tech() -> Font:
	return celeste_tech()


## Barlow Semi Condensed gras, chiffres tabulaires : chiffres qui bougent hors des plaques du HUD (dégâts au-dessus des ennemis,
## objets ramassés, compteurs du style classique) ; un total qui change ne « danse » pas.
static func number() -> Font:
	return _font("number", "BarlowSemiCondensed-Bold.ttf", 0, 0, {"tnum": 1})


## Marcellus SC : titres et libellés courts en capitales gravées espacées (chiffres à lire : police des chiffres). Ses
## minuscules sont des petites capitales : « Lancer une partie » s'affiche en capitales sans changer le texte traduit.
static func celeste_title() -> Font:
	return _font("celeste_title", "MarcellusSC-Regular.ttf", 0, 2)


## Marcellus SC plus serré : libellés courts (onglets, intitulés) ; les boutons sont en Barlow (`celeste_button`).
static func celeste_tech() -> Font:
	return _font("celeste_tech", "MarcellusSC-Regular.ttf", 0, 1)


## Barlow Semi Condensed demi-gras légèrement espacé : texte des boutons. Les capitales gravées, plus larges,
## débordent des boutons longs (« Héberger une coop (en ligne) », noms de héros) ; elles restent aux titres.
static func celeste_button() -> Font:
	return _font("celeste_button", "BarlowSemiCondensed-SemiBold.ttf", 0, 1)


## Barlow Semi Condensed demi-gras, chiffres tabulaires, légèrement espacé : chiffres du HUD Céleste (vague, chrono, compteurs).
static func celeste_number() -> Font:
	return _font("celeste_number", "BarlowSemiCondensed-SemiBold.ttf", 0, 1, {"tnum": 1})


## Barlow Semi Condensed, chiffres tabulaires : descriptions, aides, statistiques détaillées. Police par défaut du thème.
static func body() -> Font:
	return _font("body", "BarlowSemiCondensed-Medium.ttf", 0, 0, {"tnum": 1})


## Secours pour les signes absents des polices du jeu (→, ◆, ♥) : Inter.
static func symbols() -> Font:
	return _font("symbols", "Inter-Variable.ttf", 500, 0)


static func _font(key: String, file: String, weight: int, spacing: int, features := {}) -> Font:
	if _cache.has(key):
		return _cache[key]
	var ts := TextServerManager.get_primary_interface()
	var f := FontVariation.new()
	f.base_font = load(DIR + file)
	if weight > 0:   # 0 = police non variable
		f.variation_opentype = {ts.name_to_tag("wght"): weight}
	f.spacing_glyph = spacing
	var feats := {}
	for k: String in features:
		feats[ts.name_to_tag(k)] = features[k]
	f.opentype_features = feats
	# Signes absents (→, ◆, ♥) : repris de la police de lecture puis d'Inter plutôt que d'une police du système
	if key == "body":
		f.fallbacks = [symbols()]
	elif key != "symbols":
		f.fallbacks = [body(), symbols()]
	_cache[key] = f
	return f
