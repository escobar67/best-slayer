extends RefCounted
## Registre « déjà touché » d'une attaque (ADR-0004) : une attaque touche une cible au plus une fois.
## `reset()` entre l'aller et le retour de la lame.

var _ids := {}


func try_register(node: Object) -> bool:
	var id := node.get_instance_id()
	if _ids.has(id):
		return false
	_ids[id] = true
	return true


func has(node: Object) -> bool:
	return _ids.has(node.get_instance_id())


func reset() -> void:
	_ids.clear()


func size() -> int:
	return _ids.size()
