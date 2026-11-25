extends RefCounted
## Écran de sélection des héros de la coop (salon réseau) : la logique d'affichage, sans nœud. Reçoit la liste des
## joueurs du salon (`NetSession.lobby_players()`) et les emplacements prêts ; rend une ligne par place (jusqu'à
## `max_players`), avec la couleur du joueur, celle du héros et l'état : hôte, verrouillé (prêt), en train de choisir,
## ou place libre. Un même héros peut être pris par plusieurs joueurs (GDD Multijoueur PVE, règle 1).
##
## Exemple : LobbyScreenModel.slots([{"slot": 1, "hero_id": "breche"}], 4, [], 1, waves)[1]["state"] → "empty".

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")

const STATE_HOST := "host"
const STATE_LOCKED := "locked"
const STATE_CHOOSING := "choosing"
const STATE_EMPTY := "empty"


## Une entrée par place : {slot, hero_id, name, hero_color, slot_color, state, me}. Place libre : hero_id vide.
## `ready_slots` : emplacements verrouillés ; l'hôte (emplacement 1) est toujours « hôte ».
static func slots(players: Array, max_players: int, ready_slots: Array, my_slot: int, waves: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var used := {}
	for p: Variant in players:
		if typeof(p) != TYPE_DICTIONARY:
			continue
		var slot := int((p as Dictionary).get("slot", 0))
		var hero_id := Roster.valid_id(str((p as Dictionary).get("hero_id", "")))
		var state := STATE_HOST if slot == 1 else (STATE_LOCKED if ready_slots.has(slot) else STATE_CHOOSING)
		out.append({"slot": slot, "hero_id": hero_id, "name": str(Roster.data(hero_id).get("name", hero_id)),
				"hero_color": Roster.COLORS.get(hero_id, Color.WHITE), "slot_color": PlayerColors.of(slot, waves),
				"state": state, "me": slot == my_slot})
		used[slot] = true
	var next := 1
	while out.size() < max_players:
		while used.has(next):
			next += 1
		out.append({"slot": next, "hero_id": "", "name": "", "hero_color": Color.WHITE,
				"slot_color": PlayerColors.of(next, waves), "state": STATE_EMPTY, "me": false})
		used[next] = true
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
	return out


## Qui a pris quel héros : {hero_id: [emplacements croissants]}.
static func picks(players: Array) -> Dictionary:
	var out := {}
	for p: Variant in players:
		if typeof(p) != TYPE_DICTIONARY:
			continue
		var hero_id := str((p as Dictionary).get("hero_id", ""))
		if hero_id == "":
			continue
		if not out.has(hero_id):
			out[hero_id] = []
		(out[hero_id] as Array).append(int((p as Dictionary).get("slot", 0)))
	for hero_id: String in out:
		(out[hero_id] as Array).sort()
	return out


## Clé de traduction de l'état d'une place.
static func state_key(state: String) -> String:
	return "lobby.state.%s" % state
