extends RefCounted
## Identifiants réseau des entités répliquées (ADR-0015 point 9 ; plan multijoueur E12) : 16 bits, attribués par
## l'hôte, jamais 0, jamais réutilisés tant que l'entité vit, puis seulement après avoir fait le tour (un identifiant
## libéré n'est pas redonné aussitôt : un événement ou un instantané en retard ne peut pas viser un nouvel ennemi).
##
## Exemple : var ids := NetIds.new(); var id := ids.take(); …; ids.release(id)

const MAX_ID := 65535

var _next := 1
var _used := {}


## Nouvel identifiant (1 à 65 535), ou 0 si tous sont pris.
func take() -> int:
	for i in MAX_ID:
		var id := _next
		_next = _next % MAX_ID + 1
		if not _used.has(id):
			_used[id] = true
			return id
	return 0


func release(id: int) -> void:
	_used.erase(id)


func in_use() -> int:
	return _used.size()
