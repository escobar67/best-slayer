extends StaticBody3D
## Héros factice pour les tests d'intégration de l'IA ennemie : corps sur le calque des héros (2), dans le groupe
## « player », profil de combat minimal ; il compte les coups reçus. `invulnerable` simule le dash.

var _dead := false
var invulnerable := false
## Un coup reçu = {"amount": int, "type": String, "tag": String}
var hits: Array = []


func _init() -> void:
	collision_layer = 2
	collision_mask = 0
	var shape := CollisionShape3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = 0.4
	capsule.height = 1.8
	shape.shape = capsule
	shape.position.y = 0.9
	add_child(shape)


func _ready() -> void:
	add_to_group("player")


func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": invulnerable, "dead": _dead, "team": "hero"}


## Gemmes d'XP : le héros factice ne ramasse rien.
func get_pickup_radius() -> float:
	return 0.0


func add_xp(_amount: int) -> void:
	pass


func on_damage(final: int, packet: RefCounted) -> void:
	hits.append({"amount": final, "type": packet.type, "tag": packet.tag})
