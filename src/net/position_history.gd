extends RefCounted
## Historique de positions pour la compensation de latence (ADR-0015 point 6, `net.json > rewind_max_ms`, 250 ms en coop PVE).
## Le serveur y note, à chaque tick, la position de chaque entité ; pour résoudre le coup d'un invité qui a visé au tick
## `T_visé`, il relit les positions de ce tick-là (`at`) au lieu de celles d'aujourd'hui. Le rembobinage est borné :
## jamais plus de `rewind_max_ms` en arrière, jamais avant le plus vieux tick gardé. Logique pure : rien ne touche la scène.
## L'application à `HitQuery` (déplacer les corps le temps de la requête) n'est PAS branchée : elle demande un essai à
## deux postes avec latence simulée (étape 6 du plan, voir `production/audits/2026-12-13-nuit.md`).
##
## Exemple : var h := PositionHistory.new(250, 60)
##   h.record(tick, {42: Vector3(1, 0, 2)})
##   var past := h.at(tick - 9, tick)    # positions d'il y a 150 ms, bornées à 250 ms

var _ticks_kept := 0
var _tick_ms := 0.0
var _ticks: Array[int] = []
var _frames: Array[Dictionary] = []


## `rewind_max_ms` : plafond de l'historique ; `hz` : ticks par seconde du serveur.
func _init(rewind_max_ms: float = 250.0, hz: int = 60) -> void:
	_tick_ms = 1000.0 / float(maxi(hz, 1))
	_ticks_kept = int(ceil(rewind_max_ms / _tick_ms)) + 1


## Note les positions (`id -> Vector3`) du tick `tick`. Les ticks doivent croître ; un tick déjà noté est remplacé.
func record(tick: int, positions: Dictionary) -> void:
	if not _ticks.is_empty() and tick <= _ticks[-1]:
		if tick == _ticks[-1]:
			_frames[-1] = positions.duplicate()
		return
	_ticks.append(tick)
	_frames.append(positions.duplicate())
	while _ticks.size() > _ticks_kept:
		_ticks.pop_front()
		_frames.pop_front()


## Nombre de ticks gardés.
func kept() -> int:
	return _ticks_kept


## Plus ancien tick relisible depuis le tick courant `now` (plafond de rembobinage).
func oldest_allowed(now: int) -> int:
	return now - (_ticks_kept - 1)


## Positions au tick `tick` vu du tick courant `now` : le tick demandé est ramené dans [now − plafond, now], puis on prend
## l'image notée la plus proche en arrière (sinon la plus ancienne gardée). Vide si rien n'est noté.
func at(tick: int, now: int) -> Dictionary:
	if _ticks.is_empty():
		return {}
	var wanted := clampi(tick, oldest_allowed(now), now)
	var best := 0
	for i in _ticks.size():
		if _ticks[i] <= wanted:
			best = i
		else:
			break
	return _frames[best]


## Position d'une entité au tick `tick` (voir `at`), ou `fallback` si elle n'y était pas.
func position_of(id: int, tick: int, now: int, fallback := Vector3.ZERO) -> Vector3:
	return at(tick, now).get(id, fallback)
