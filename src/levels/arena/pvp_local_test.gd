extends Node3D
## Scène de test « Débordement local » (PvP, prototype du 2026-12-13) : l'arène normale avec le héros du joueur (emplacement 1,
## équipe rouge) contre des bots pilotés par `scripted_input.gd` : un adversaire bleu (emplacement 2) et, en 2v2, un allié
## rouge (3) et un second adversaire bleu (4). Mode d'équipe « pvp » : le directeur de vagues pose les équipes
## (`PvpHeroCombat.team_for_slot`) et les coups entre héros d'équipes différentes passent par `pvp.json > combat`.
## Sans réseau, lançable depuis l'éditeur (F6). Les réglages sont retirés à la sortie, comme `coop_local_test.gd`.
## Limites du prototype : une seule arène partagée (pas encore deux moitiés), pas de Rancune ni d'envois à l'écran.

## Vrai : 2v2 (1 et 3 rouges contre 2 et 4 bleus) ; faux : duel 1v1.
@export var two_vs_two := true
## Héros des bots, dans l'ordre des emplacements 2, 3, 4.
@export var bot_heroes: Array[String] = ["breche", "severe", "demain_9"]


func _enter_tree() -> void:
	var players: Array = [{"slot": 1, "hero_id": MatchSettings.hero, "is_local": true, "bot": false}]
	var count := 3 if two_vs_two else 1
	for i in count:
		players.append({"slot": i + 2, "hero_id": bot_heroes[i % bot_heroes.size()], "is_local": false, "bot": true})
	MatchSettings.players = players
	MatchSettings.team_mode = "pvp"


func _exit_tree() -> void:
	MatchSettings.reset_players()
