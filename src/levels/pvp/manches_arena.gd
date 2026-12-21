extends Node3D
## Arène du mode « Manches de la Faille » (PvP, GDD multijoueur-pvp.md D7 ; choix de Juan David du 2026-12-20) : la
## cour de La Fonderie telle quelle (48 m, centre dégagé, îlots bas). Le directeur de vagues crée le directeur des
## manches (`manches_director.gd`, avec le rideau de la Faille et la Braise du centre) et son interface (`_setup_versus`).
##
## Scène d'essai : lancée seule depuis l'éditeur (F6), sans liste de joueurs, elle pose une partie 2v2 locale : toi
## (emplacement 1, équipe rouge) + un allié bot contre deux bots (équipe bleue). `two_vs_two` faux : duel 1v1.
## Lancée depuis le salon PvP du menu (`MatchSettings.pvp_roster`, mode choisi « manches »), elle joue les équipes
## choisies ; une liste de joueurs déjà posée par ailleurs (`MatchSettings.players`) est gardée telle quelle.


## Vrai : 2v2 (1 et 3 rouges contre 2 et 4 bleus) ; faux : duel 1v1 (scène d'essai seulement).
@export var two_vs_two := true
## Héros des bots, dans l'ordre des emplacements 2, 3, 4 (scène d'essai seulement).
@export var bot_heroes: Array[String] = ["breche", "severe", "demain_9"]

var _test_roster := false
var _prev_mode := ""
var _lobby_roster: Array = []
var _prev_hero := ""
var _prev_difficulty := ""


func _enter_tree() -> void:
	if not (MatchSettings.pvp_roster as Array).is_empty():
		_lobby_roster = (MatchSettings.pvp_roster as Array).duplicate(true)
		MatchSettings.players = _lobby_roster
		_prev_hero = str(MatchSettings.hero)
		for e: Dictionary in _lobby_roster:
			if bool(e.get("is_local", false)):
				MatchSettings.hero = str(e.get("hero_id", MatchSettings.hero))
	elif (MatchSettings.players as Array).is_empty():
		_test_roster = true
		var players: Array = [{"slot": 1, "hero_id": MatchSettings.hero, "is_local": true, "bot": false}]
		for i in (3 if two_vs_two else 1):
			players.append({"slot": i + 2, "hero_id": bot_heroes[i % bot_heroes.size()], "is_local": false, "bot": true})
		MatchSettings.players = players
	MatchSettings.team_mode = "pvp"
	_prev_difficulty = str(MatchSettings.difficulty)
	MatchSettings.difficulty = "normal"
	_prev_mode = str(MatchSettings.mode)
	MatchSettings.mode = "manches"


func _exit_tree() -> void:
	if _test_roster:
		MatchSettings.reset_players()
	elif not _lobby_roster.is_empty():
		if is_same(MatchSettings.players, _lobby_roster):
			MatchSettings.reset_players()
			MatchSettings.hero = _prev_hero
	if _prev_difficulty != "":
		MatchSettings.difficulty = _prev_difficulty
	MatchSettings.mode = _prev_mode if _prev_mode != "manches" else "complete"
