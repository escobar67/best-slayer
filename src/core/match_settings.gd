extends Node
## Réglages de la prochaine partie, choisis dans le menu principal (GDD Menus & hub R3).
## mode : "complete" (20 vagues, boss à 10 et 20 min, boss final) ou "tranche" (8 vagues puis un boss).

var mode := "complete"
## 0 = graine aléatoire
var seed := 0
var hero := "fantassin"
## Partie suspendue à reprendre (rempli par le menu principal)
var resume := {}


func _ready() -> void:
	# Héros choisi au Vestiaire lors d'une session précédente (GDD Menus & hub R4 ; mémorisé dans le profil)
	var profile := get_node_or_null("/root/ProfileService")
	if profile != null:
		hero = str(profile.call("selected_hero", hero))
