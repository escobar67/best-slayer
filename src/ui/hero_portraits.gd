extends RefCounted
## Portraits des héros (planches de concept) pour les écrans de sélection et de chargement : un `AtlasTexture` par
## héros, rogné dans la planche du roster (le Fantassin a sa planche à part). Affichage seulement.
##
## Exemple : `$Portrait.texture = HeroPortraits.portrait("severe")`

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ROSTER_CONCEPT := preload("res://assets/ui/roster/roster_eres_faille.png")
const FANTASSIN_CONCEPT := preload("res://assets/ui/roster/fantassin_turnaround.png")
## Zone du héros dans sa planche, en pixels (resserrée par rapport à l'écran de lancement : pas de bout de voisin).
const REGIONS := {
	"fantassin": Rect2(36, 6, 777, 790),
	"breche": Rect2(0, 65, 506, 903),
	"severe": Rect2(512, 10, 496, 965),
	"demain_9": Rect2(1040, 103, 495, 872),
}


## Portrait du héros `id` (id inconnu : le Fantassin).
static func portrait(id: String) -> AtlasTexture:
	var hero_id := Roster.valid_id(id)
	var tex := AtlasTexture.new()
	tex.atlas = FANTASSIN_CONCEPT if hero_id == "fantassin" else ROSTER_CONCEPT
	tex.region = REGIONS[hero_id]
	return tex
