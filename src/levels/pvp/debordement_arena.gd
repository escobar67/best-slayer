extends Node3D
## Arène du mode Débordement (PvP, GDD multijoueur-pvp.md D2 ; 2026-12-13) : la cour de La Fonderie agrandie à 60 × 60 m
## (`arena_debordement.json`), coupée par un mur bas, avec la fosse du boss commun au centre, les Brèches et deux
## Fanaux (`debordement_layout.gd`). Le directeur de vagues crée le directeur du mode et l'interface (`_setup_versus`).
##
## Scène d'essai : lancée seule depuis l'éditeur (F6), sans liste de joueurs, elle pose une partie 2v2 locale : toi
## (emplacement 1, équipe rouge) + un allié bot contre deux bots (équipe bleue, qui envoient aussi des monstres).
## `two_vs_two` faux : duel 1v1. `pvp_clock_offset_s` : commencer plus loin dans la partie (ex. 140 = Brèche dans 10 s,
## 1190 = mort subite dans 10 s). Lancée depuis le salon 2v2 du menu (`MatchSettings.pvp_roster`, plan PvP lot 6), elle
## joue les équipes choisies ; une liste de joueurs déjà posée par ailleurs (`MatchSettings.players`) est gardée telle quelle.

const GameData := preload("res://src/core/game_data.gd")
const DebordementLayout := preload("res://src/levels/pvp/debordement_layout.gd")
const DebordementYard := preload("res://src/levels/pvp/debordement_yard.gd")
const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")

## Vrai : 2v2 (1 et 3 rouges contre 2 et 4 bleus) ; faux : duel 1v1 (scène d'essai seulement).
@export var two_vs_two := true
## Héros des bots, dans l'ordre des emplacements 2, 3, 4 (scène d'essai seulement).
@export var bot_heroes: Array[String] = ["breche", "severe", "demain_9"]
## Décalage de l'horloge du mode pour les essais (s).
@export var pvp_clock_offset_s := 0.0

var _test_roster := false
var _prev_mode := ""
## Liste posée par cette arène depuis le salon, et héros local d'avant (rendus à la sortie).
var _lobby_roster: Array = []
var _prev_hero := ""
## Difficulté du solo, rendue à la sortie : le Débordement se joue toujours en « normal ».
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
	MatchSettings.mode = "debordement"


func _ready() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var data: Dictionary = GameData.get_domain("arena_debordement")
	var terrain := get_node_or_null("Terrain")
	var decor: Node = terrain.get("decor") if terrain != null else null
	var mats := {}
	if decor != null:
		mats = {"steel": decor.get("steel"), "rust": decor.get("rust"), "decor": decor}
	var layout := DebordementLayout.new()
	add_child(layout)
	layout.build(data.get("layout", {}), (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}),
		float(data.get("half", 30.0)), mats)
	layout.set_meta("half", float(data.get("half", 30.0)))
	# objets au sol de la cour (voies de wagonnets, éclats) : sans collision, fusionnés (`arena_debordement.json > yard`)
	if decor != null:
		var fer := PvpFurniture.material("fer", (data.get("layout", {}) as Dictionary).get("materials", {}))
		DebordementYard.build(layout, data.get("yard", {}),
			{"rail": fer, "sleeper": decor.get("rust"), "debris": decor.get("stone")})


func _exit_tree() -> void:
	if _test_roster:
		MatchSettings.reset_players()
	elif not _lobby_roster.is_empty():
		# Seulement si la liste est encore la nôtre (une arène relancée a pu déjà poser la sienne)
		if is_same(MatchSettings.players, _lobby_roster):
			MatchSettings.reset_players()
			MatchSettings.hero = _prev_hero
	if _prev_difficulty != "":
		MatchSettings.difficulty = _prev_difficulty
	MatchSettings.mode = _prev_mode if _prev_mode != "debordement" else "complete"
