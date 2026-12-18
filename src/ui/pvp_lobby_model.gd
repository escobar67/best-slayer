extends RefCounted
## Salon 2v2 local du Débordement (plan PvP lot 6), partie pure : quatre emplacements (1 et 3 contre 2 et 4, comme
## `PvpHeroCombat.team_for_slot`), le joueur local en 1, trois bots. Chaque emplacement porte un héros ou, pour un bot,
## « aléatoire » : tiré au lancement d'après la graine (même graine, mêmes héros).
## Exemple : `var c := PvpLobbyModel.defaults("fantassin"); c = PvpLobbyModel.cycle(c, 2, 1, IDS);`
## `MatchSettings.pvp_roster = PvpLobbyModel.resolve(c, 1234, IDS)`

const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

const RANDOM := "random"
const LOCAL_SLOT := 1
const SLOTS := [1, 2, 3, 4]


## Choix d'ouverture : le héros du joueur en 1, les bots en « aléatoire ».
static func defaults(local_hero: String) -> Dictionary:
	return {1: local_hero, 2: RANDOM, 3: RANDOM, 4: RANDOM}


## Équipe d'un emplacement (règle unique : `PvpHeroCombat.team_for_slot`).
static func team(slot: int) -> String:
	return PvpHeroCombat.team_for_slot(slot)


## Clé du libellé d'un emplacement, vu du joueur local : lui, son allié ou un adversaire.
static func slot_label_key(slot: int) -> String:
	if slot == LOCAL_SLOT:
		return "pvp.lobby.you"
	return "pvp.lobby.ally_bot" if team(slot) == team(LOCAL_SLOT) else "pvp.lobby.enemy_bot"


## Informations de l'écran de chargement d'une partie de Débordement : la carte du mode et les quatre joueurs
## (`players` au format de `MatchSettings.players`) ; la difficulté n'existe pas en PvP.
static func loading_info(players: Array) -> Dictionary:
	return {"mode": "debordement", "difficulty": "", "map": "debordement", "players": players, "my_slot": LOCAL_SLOT}


## Emplacements de l'équipe `team_id`, dans l'ordre.
static func team_slots(team_id: String) -> Array:
	return SLOTS.filter(func(s: int) -> bool: return team(s) == team_id)


## Choix possibles de l'emplacement `slot` : les héros jouables `playable` pour le joueur local, « aléatoire » puis
## tous les héros `heroes` pour un bot.
static func options(slot: int, heroes: Array, playable: Array) -> Array:
	if slot == LOCAL_SLOT:
		return playable.duplicate() if not playable.is_empty() else heroes.duplicate()
	var out: Array = [RANDOM]
	out.append_array(heroes)
	return out


## Choix suivant (`step` = 1) ou précédent (−1) de l'emplacement `slot` ; renvoie une copie de `choices`.
static func cycle(choices: Dictionary, slot: int, step: int, heroes: Array, playable: Array = []) -> Dictionary:
	var out := choices.duplicate()
	var list := options(slot, heroes, playable)
	if list.is_empty():
		return out
	var at := list.find(str(out.get(slot, "")))
	out[slot] = list[posmod(maxi(at, 0) + step if at >= 0 else 0, list.size())]
	return out


## Liste des joueurs de la partie (format de `MatchSettings.players`) : les « aléatoire » sont tirés d'après `seed`,
## parmi les héros pas encore pris tant qu'il en reste. Aucune horloge, aucun hasard global.
static func resolve(choices: Dictionary, seed: int, heroes: Array) -> Array:
	var taken: Array = []
	for slot: int in SLOTS:
		var id := str(choices.get(slot, RANDOM))
		if id != RANDOM:
			taken.append(id)
	var out: Array = []
	for slot: int in SLOTS:
		var id := str(choices.get(slot, RANDOM))
		if id == RANDOM:
			var pool := heroes.filter(func(h: String) -> bool: return not taken.has(h))
			if pool.is_empty():
				pool = heroes.duplicate()
			id = str(pool[_pick(seed, slot, pool.size())]) if not pool.is_empty() else ""
			taken.append(id)
		out.append({"slot": slot, "hero_id": id, "is_local": slot == LOCAL_SLOT, "bot": slot != LOCAL_SLOT})
	return out


## Indice tiré pour l'emplacement `slot` (mélange entier de la graine, stable d'une machine à l'autre).
static func _pick(seed: int, slot: int, count: int) -> int:
	var x := (seed & 0x7fffffff) * 31 + slot * 7919
	x = (x ^ (x >> 13)) * 1274126177
	x = x ^ (x >> 16)
	return posmod(x, maxi(count, 1))
