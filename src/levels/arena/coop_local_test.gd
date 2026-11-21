extends Node3D
## Scène de test « coop locale » (plan multijoueur E03c) : l'arène normale avec le héros du joueur (nœud `Player`,
## emplacement 1, héros choisi au menu ou au hub) et 3 bots pilotés par `scripted_input.gd` (emplacements 2 à 4), en
## mode d'équipe « coop ». Sans réseau : tout tourne sur ce PC. Lançable depuis l'éditeur (F6 sur cette scène).
## Les réglages sont posés à l'entrée dans l'arbre (avant le directeur de vagues) et retirés à la sortie, pour qu'une
## partie solo lancée ensuite depuis le menu reste un solo.

## Héros des bots, dans l'ordre des emplacements 2, 3, 4.
@export var bot_heroes: Array[String] = ["breche", "severe", "demain_9"]


func _enter_tree() -> void:
	var players: Array = [{"slot": 1, "hero_id": MatchSettings.hero, "is_local": true, "bot": false}]
	for i in bot_heroes.size():
		players.append({"slot": i + 2, "hero_id": bot_heroes[i], "is_local": false, "bot": true})
	MatchSettings.players = players
	MatchSettings.team_mode = "coop"


func _exit_tree() -> void:
	MatchSettings.reset_players()
