extends Node3D
## Petite arène d'essai pour l'IA ennemie : un sol plat (calque 1), des murs à la demande, un héros factice.
## Usage : var arena := EnemyTestArena.new(); add_child(arena); arena.spawn(...)

const DummyHero := preload("res://tests/integration/enemies/fixtures/dummy_hero.gd")

const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
	"fissureur": "res://src/gameplay/enemies/fissureur.tscn",
	"soigneur": "res://src/gameplay/enemies/soigneur.tscn",
	"volant": "res://src/gameplay/enemies/volant.tscn",
}

var hero: StaticBody3D


func _ready() -> void:
	add_box(Vector3(0, -0.5, 0), Vector3(80, 1, 80))
	hero = DummyHero.new()
	add_child(hero)


## Ajoute une boîte statique sur le calque du monde (1) : sol, mur, obstacle.
func add_box(center: Vector3, size: Vector3) -> StaticBody3D:
	var b := StaticBody3D.new()
	b.collision_layer = 1
	b.collision_mask = 0
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	shape.shape = box
	b.add_child(shape)
	add_child(b)
	b.global_position = center
	return b


## Fait apparaître un ennemi `type_id` à `at` (Élite et affixe optionnels, posés avant l'entrée dans l'arbre).
func spawn(type_id: String, at: Vector3, elite := false, affix := "") -> Node3D:
	var e := (load(SCENES[type_id]) as PackedScene).instantiate() as Node3D
	e.set("is_elite", elite)
	e.set("affix", affix)
	e.position = at
	add_child(e)
	return e


## Avance la simulation de `n` ticks de physique.
func ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame
