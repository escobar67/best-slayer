extends StaticBody3D
## Objet destructible posé par un boss (GDD Boss scriptés) : œuf-cuve de la Mère-Crachat (attaque `brood`) ou cube de
## ferraille du Grand Recycleur (attaque `cubes`). Les héros peuvent le casser : il est sur la couche des ennemis et
## répond à `Combat.apply`. Un œuf intact à la fin du délai éclot (le boss fait alors naître un Tireur) ; un cube
## (`box_size` > 0) n'éclot jamais et fait obstacle. Valeurs lues dans les données de l'attaque.

signal broken(egg: Node3D)
signal hatched(egg: Node3D)

const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

var health := 60.0
var hatch_time := 4.0
var radius := 0.6
## Côté du cube-obstacle ; 0 pour un œuf.
var box_size := 0.0
var is_dead := false
var _age := 0.0
var _visual: Node3D


## Pose les valeurs de l'attaque et le visuel (modèle d'accessoire ou primitive de repli).
func setup(cfg: Dictionary, visual: Node3D) -> void:
	box_size = float(cfg.get("size", 0.0))
	health = float(cfg.get("health" if box_size > 0.0 else "egg_health", 60.0))
	hatch_time = 0.0 if box_size > 0.0 else float(cfg.get("hatch_time", 4.0))
	radius = float(cfg.get("egg_radius", 0.6))
	_visual = visual
	add_child(visual)


func _ready() -> void:
	collision_layer = HitQuery.LAYER_ENEMY
	collision_mask = 0
	var shape := CollisionShape3D.new()
	if box_size > 0.0:   # cube : fait aussi obstacle (couche du décor)
		collision_layer |= 1
		var cube := BoxShape3D.new()
		cube.size = Vector3.ONE * box_size
		shape.shape = cube
		shape.position.y = box_size * 0.5
		add_child(shape)
		return
	var capsule := CapsuleShape3D.new()
	capsule.radius = radius
	capsule.height = maxf(radius * 2.2, radius * 2.0 + 0.01)
	shape.shape = capsule
	shape.position.y = capsule.height * 0.5
	add_child(shape)


func _physics_process(delta: float) -> void:
	if is_dead or hatch_time <= 0.0:
		return
	_age += delta
	if is_instance_valid(_visual):   # il gigote de plus en plus avant d'éclore (visuel)
		var k := clampf(_age / hatch_time, 0.0, 1.0)
		_visual.scale = Vector3.ONE * (1.0 + 0.10 * k * sin(_age * (8.0 + 14.0 * k)))
	if _age >= hatch_time:
		is_dead = true
		hatched.emit(self)
		queue_free()


## Profil lu par Combat.apply : dans le camp ennemi, sans armure. Jamais déclaré « mort » : ce n'est pas un ennemi,
## sa casse ne doit ni compter comme une élimination ni déclencher les effets « à la mort d'un ennemi ». Une fois
## cassé il devient intouchable jusqu'à sa libération.
func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": is_dead, "dead": false, "team": "enemy"}


## Dégâts finaux reçus (appelé par Combat.apply).
func on_damage(final: int, _packet: RefCounted) -> void:
	if is_dead:
		return
	health -= float(final)
	if health <= 0.0:
		is_dead = true
		broken.emit(self)
		queue_free()
