extends Node
## Scène de mesure de performance (feuille de route, jalon M0) : ouvre-la dans Godot et lance-la avec F6
## (« Lancer la scène actuelle »). Elle joue la Cour des Astres puis le Radôme 12 avec 60 ennemis autour du héros,
## mesure les images/s réelles (V-Sync coupée), le temps GPU et les appels de dessin, puis écrit le rapport dans
## `production/qa/perf/`. Ligne de commande : <godot> --path . res://tests/perf/arena_60_enemies.tscn -- <héros> <ennemis>

const PerfDriver := preload("res://tests/perf/perf_driver.gd")

## Héros joué pendant la mesure (fantassin, severe, breche, demain_9).
@export var hero := "fantassin"
## Nombre d'ennemis à la fin de la montée (la moitié d'abord, puis tous).
@export_range(1, 200) var enemies := 60
## Cartes mesurées, dans l'ordre (identifiants de `assets/data/arena_maps.json`).
@export var maps: PackedStringArray = ["cour", "radome"]
## Durée mesurée de chaque phase, en secondes (après 1,5 s de mise en route).
@export_range(2.0, 60.0) var seconds_per_phase := 6.0
## Ferme le jeu à la fin (utile en ligne de commande).
@export var quit_when_done := false


func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var driver: Node = PerfDriver.new()
	driver.name = "PerfDriver"
	driver.hero = str(args[0]) if args.size() > 0 else hero
	driver.enemies = int(args[1]) if args.size() > 1 else enemies
	driver.maps = maps
	driver.seconds_per_phase = float(args[2]) if args.size() > 2 and args[2].is_valid_float() else seconds_per_phase
	driver.quit_when_done = quit_when_done or args.has("--quit")
	get_tree().root.add_child.call_deferred(driver)
