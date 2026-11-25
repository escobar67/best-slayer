extends RefCounted
## Portraits des héros (planches de concept) pour les écrans de sélection et de chargement : un `AtlasTexture` par
## héros, rogné dans la planche du roster (le Fantassin a son splash art à part). Affichage seulement.
##
## Exemple : `$Portrait.texture = HeroPortraits.portrait("severe")`

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ROSTER_CONCEPT := preload("res://assets/ui/roster/roster_eres_faille.png")
const FANTASSIN_CONCEPT := preload("res://assets/ui/roster/fantassin_splash.png")
## Zone du héros dans sa planche, en pixels (resserrée par rapport à l'écran de lancement : pas de bout de voisin).
const REGIONS := {
	"fantassin": Rect2(0, 0, 1024, 1536),   # splash art du 2026-11-25 (image entière)
	"breche": Rect2(0, 65, 506, 903),
	"severe": Rect2(512, 10, 496, 965),
	"demain_9": Rect2(1040, 103, 495, 872),
}
## Buste resserré quand le haut du portrait ne suffit pas (le splash du Fantassin est un plein pied vertical).
const BUST_REGIONS := {
	"fantassin": Rect2(200, 10, 700, 480),
}


## Portrait du héros `id` (id inconnu : le Fantassin).
static func portrait(id: String) -> AtlasTexture:
	var hero_id := Roster.valid_id(id)
	var tex := AtlasTexture.new()
	tex.atlas = FANTASSIN_CONCEPT if hero_id == "fantassin" else ROSTER_CONCEPT
	tex.region = REGIONS[hero_id]
	return tex


## Buste du héros `id` (tête et épaules) : le haut de son portrait en pied, rogné sur un format proche du carré, pour
## les cartes et les tuiles où le corps entier serait coupé n'importe où.
static func bust(id: String) -> AtlasTexture:
	var tex := portrait(id)
	var hero_id := Roster.valid_id(id)
	if BUST_REGIONS.has(hero_id):
		tex.region = BUST_REGIONS[hero_id]
		return tex
	var r := tex.region
	tex.region = Rect2(r.position.x, r.position.y, r.size.x, minf(r.size.y, r.size.x * 0.82))
	return tex
