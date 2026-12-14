extends RefCounted
## Polices de l'interface (Cormorant + Source Sans 3 depuis le 2026-12-14 ; Marcellus SC + Barlow avant, Cinzel + Inter encore avant), sans dépendance : utilisable depuis
## `src/core` (chiffres de dégâts) comme depuis `src/ui/ui_theme.gd`, qui les répartit dans le thème.
## Fichiers, licences et crédits : `assets/ui/fonts/CREDITS.md`. Exemple :
##   const UiFonts := preload("res://src/core/ui_fonts.gd")
##   label3d.font = UiFonts.number()

const DIR := "res://assets/ui/fonts/"
## Typographie du 2026-12-14 (choix d'un agent DA extérieur demandé par Juan David : « digne d'un jeu AAA ») : un serif
## noble réservé aux titres (Cormorant), une sans-serif humaniste neutre pour tout le reste (Source Sans 3), chiffres
## alignés (`lnum`) et de même largeur (`tnum`) au HUD. Schéma de LoL (Beaufort + Spiegel), Elden Ring, Diablo IV.
## Cormorant ne descend pas sous ~24 px (ses déliés disparaissent) : en dessous, police de lecture.
const SERIF := "Cormorant-Variable.ttf"
const SANS := "SourceSans3-Variable.ttf"

static var _cache := {}


## Typographie unique du jeu depuis le 2026-12-14 (dans les deux styles d'interface) : Cormorant pour les titres,
## Source Sans 3 pour tout le reste. Inter reste en secours pour les signes absents (→, ◆, ♥). Historique : Cinzel +
## Inter (2026-12-02), Marcellus SC + Barlow Semi Condensed (2026-12-11, petites capitales partout jugées kitsch le
## 2026-12-14) ; les anciens fichiers restent dans `assets/ui/fonts/`.

## Titres, grands titres, noms de boss, annonces : Cormorant (même police que `celeste_title`).
static func title() -> Font:
	return celeste_title()


## Libellés courts (onglets, touches, intitulés) : Source Sans 3 (même police que `celeste_tech`). Pas pour un
## bouton de plus de trois mots : `celeste_button` (Source Sans 3).
static func tech() -> Font:
	return celeste_tech()


## Source Sans 3 gras, chiffres tabulaires : chiffres qui bougent hors des plaques du HUD (dégâts au-dessus des ennemis,
## objets ramassés, compteurs du style classique) ; un total qui change ne « danse » pas.
static func number() -> Font:
	return _font("number", SANS, 700, 0, {"tnum": 1, "lnum": 1})


## Cormorant demi-gras, chiffres alignés : grands titres, noms de héros et de boss, entrées du menu principal.
static func celeste_title() -> Font:
	return _font("celeste_title", SERIF, 600, 1, {"lnum": 1})


## Source Sans 3 demi-gras légèrement espacé : libellés courts (onglets, intitulés).
static func celeste_tech() -> Font:
	return _font("celeste_tech", SANS, 600, 1, {"lnum": 1})


## Source Sans 3 demi-gras : texte des boutons.
static func celeste_button() -> Font:
	return _font("celeste_button", SANS, 600, 0, {"lnum": 1})


## Source Sans 3 demi-gras, chiffres tabulaires : chiffres du HUD (vague, chrono, compteurs).
static func celeste_number() -> Font:
	return _font("celeste_number", SANS, 600, 0, {"tnum": 1, "lnum": 1})


## Source Sans 3, chiffres tabulaires : descriptions, aides, statistiques détaillées. Police par défaut du thème.
static func body() -> Font:
	return _font("body", SANS, 450, 0, {"tnum": 1, "lnum": 1})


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
