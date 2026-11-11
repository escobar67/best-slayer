extends Node3D
## Scène de test de « La Fonderie », premier biome (moodboard « Arène industrielle »).
## Géométrie jouable dans la scène (Geometry), habillage en périphérie (Decor, fonderie_decor.gd).
## Même héros, même contrôleur et même caméra qu'en partie ; un Bastion sert à vérifier que le héros
## et le plus gros ennemi circulent partout (GDD Arène procédurale, règle 4b : passages ≥ 3 m).
##
## Touches de test : B = faire apparaître un Bastion de plus · R = replacer le héros au point d'apparition ·
## F6 = Contremaître · F7 = Mère-Crachat · F8 = Grand Recycleur.
## Échap = libérer la souris (un clic la reprend).

const Rng := preload("res://src/core/rng.gd")
const BastionScene := preload("res://src/gameplay/enemies/bastion.tscn")
const BOSSES := {
	KEY_F6: preload("res://src/gameplay/bosses/contremaitre.tscn"),
	KEY_F7: preload("res://src/gameplay/bosses/mere_crachat.tscn"),
	KEY_F8: preload("res://src/gameplay/bosses/grand_recycleur.tscn"),
}

## Demi-côté de la cour jouable (face intérieure du muret). 48 × 48 m = 2 304 m² bruts (GDD F1 : 1 400–2 400).
const HALF := 24.0
## Largeur minimale d'un passage jouable (héros + Bastion), GDD Arène procédurale règle 4b.
const MIN_PASSAGE := 3.0
## Hauteur maximale d'un obstacle dans la cour (GDD règle 7 : visibilité caméra).
const MAX_OBSTACLE_HEIGHT := 2.5

## Le héros ne subit aucun dégât (test de géométrie, pas d'équilibrage).
@export var hero_invulnerable := true
## Fait apparaître un Bastion au démarrage, au point d'apparition le plus éloigné du héros.
@export var spawn_bastion := true
@export var return_to_menu := false

@onready var player: CharacterBody3D = $Player
var _boss_encounter: Node3D


func _ready() -> void:
	Rng.begin_match(20261110)   # Rng de présentation (critiques du héros) ; aucune partie réelle ici
	get_tree().paused = false
	player.set("hub_mode", hero_invulnerable)
	_reset_hero()
	if spawn_bastion:
		get_tree().create_timer(1.0).timeout.connect(_spawn_bastion)


func _unhandled_input(event: InputEvent) -> void:
	if event.is_action_pressed("ui_cancel"):
		if return_to_menu and Input.mouse_mode == Input.MOUSE_MODE_VISIBLE:
			get_tree().change_scene_to_file("res://src/ui/main_menu.tscn")
			return
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE   # un clic dans la fenêtre reprend la souris
		return
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
		return
	if BOSSES.has(key.physical_keycode):
		_spawn_test_boss(BOSSES[key.physical_keycode])
		return
	match key.physical_keycode:
		KEY_B:
			_spawn_bastion()
		KEY_R:
			_reset_hero()


func hero_spawns() -> Array[Marker3D]:
	return _markers("HeroSpawns")


func enemy_spawns() -> Array[Marker3D]:
	return _markers("EnemySpawns")


func _markers(group_name: String) -> Array[Marker3D]:
	var out: Array[Marker3D] = []
	for n in get_node("Markers/" + group_name).get_children():
		if n is Marker3D:
			out.append(n)
	return out


func _reset_hero() -> void:
	var spawn := hero_spawns()[0]
	player.global_position = spawn.global_position + Vector3(0, 0.1, 0)
	player.velocity = Vector3.ZERO


func _spawn_bastion() -> void:
	_spawn_at_far_marker(BastionScene, self)


func _spawn_test_boss(scene: PackedScene) -> void:
	if is_instance_valid(_boss_encounter):
		_boss_encounter.free()
	_boss_encounter = Node3D.new()
	add_child(_boss_encounter)
	_spawn_at_far_marker(scene, _boss_encounter)


func _spawn_at_far_marker(scene: PackedScene, host: Node3D) -> void:
	var far: Marker3D = null
	var best := -1.0
	for m in enemy_spawns():
		var d := m.global_position.distance_to(player.global_position)
		if d > best:
			best = d
			far = m
	var actor := scene.instantiate() as Node3D
	if host == _boss_encounter:
		actor.set("arena_edge", HALF)
	actor.position = host.to_local(far.global_position + Vector3.UP * 0.1)
	host.add_child(actor)
