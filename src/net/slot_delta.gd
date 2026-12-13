extends RefCounted
## État d'emplacement envoyé par l'hôte à un invité (`net_tick.gd > _send_slot_states`, plan multijoueur E16) : seules
## les clés de premier niveau qui ont changé partent, plus de dictionnaire complet (≈ 2 ko avec la forge) à chaque
## gemme d'XP. Mesure du 2026-12-06 (`tools/net/run_two.sh match 30`, Cour) : l'état d'emplacement coûtait 2 à
## 8 ko/s sur un budget de 40 ko/s. L'invité applique déjà l'état clé par clé (`match_server.apply_remote_state`,
## `replica_world.apply_slot_state`), une clé absente garde sa dernière valeur.
## Fonctions pures, testées seules (`tests/unit/net/slot_delta_test.gd`).
##
## Exemple :
##   var delta := SlotDelta.diff(_slot_states.get(slot, {}), st)   # {} si rien n'a changé
##   if not delta.is_empty(): _rpc_slot.rpc_id(pid, delta)


## Clés lues ensemble par l'invité (barre d'XP : `xp_changed(xp, needed, level)`) : si l'une change, toutes partent.
const GROUPS: Array = [["xp", "needed", "level"]]


## Clés de `cur` dont la valeur diffère de `prev` (ou absentes de `prev`), avec leurs groupes complets.
## `prev` vide (premier envoi, reprise, relances à renvoyer) : tout `cur`. Une clé disparue de `cur` n'est pas
## signalée : l'invité garde sa dernière valeur, comme avant (aucune clé de l'état n'est retirée en cours de partie).
static func diff(prev: Dictionary, cur: Dictionary) -> Dictionary:
	if prev.is_empty():
		return cur.duplicate()
	var out := {}
	for key: Variant in cur:
		if not prev.has(key) or prev[key] != cur[key]:
			out[key] = cur[key]
	for group: Array in GROUPS:
		if group.any(func(k: Variant) -> bool: return out.has(k)):
			for k: Variant in group:
				if cur.has(k):
					out[k] = cur[k]
	return out
