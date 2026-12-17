extends RefCounted
## État du mode Débordement envoyé par l'hôte aux invités (lot 10 du plan PvP ; GDD `multijoueur-pvp.md` D2, D5 ;
## ADR-0015 point 5) : chrono, PV et pression des deux Foreuses, Rancune par équipe, Brèches (ouvertes, annoncées,
## indice, temps restant), boss commun, malédictions, menu des envois, mort subite, vainqueur et motif.
## Fonctions PURES : rien ne touche la scène. L'hôte l'encode 5 fois par seconde et ne l'envoie que s'il a changé
## (`change_key`) ; l'invité le décode et le range dans `debordement_mirror.gd`. Tout nombre est borné à l'écriture ;
## un paquet de mauvaise taille ou de mauvaise version donne {} (ignoré par l'invité).
##
## Exemple :
##   var bytes := PvpStateCodec.encode(state)          # hôte, `debordement_director.gd > net_state()`
##   var state := PvpStateCodec.decode(bytes)          # invité ; {} si illisible

## Version du format (premier octet) : à incrémenter si un champ change.
const VERSION := 1
const TEAMS: Array[String] = ["rouge", "bleu"]
## Malédictions connues, dans l'ordre des bits (pvp.json > curses).
const CURSES: Array[String] = ["curse_fog", "curse_heavy"]
## Motifs de refus d'un envoi (octet par entrée du menu) ; 0 = envoi possible.
const REASONS: Array[String] = ["", "locked", "active", "cooldown", "cap", "full", "funds", "unknown"]
## Motifs de fin de partie.
const END_REASONS: Array[String] = ["", "foreuse", "timeout", "abandoned"]
## Entrées de menu au plus par équipe.
const MENU_MAX := 16

const F_SUDDEN := 1
const F_FINISHED := 2
const F_BREACH_OPEN := 4
const F_BREACH_WARN := 8
const F_BOSS_ALIVE := 16

const HEAD_BYTES := 22
const TEAM_BYTES := 15
const BOSS_BYTES := 16


## État vide de référence (toutes les clés présentes) : forme attendue par `encode` et rendue par `decode`.
static func blank() -> Dictionary:
	var teams := {}
	for team in TEAMS:
		teams[team] = {"hp": 0.0, "hp_max": 0.0, "alive": 0.0, "rancune": 0.0, "curses": {}, "menu": []}
	return {"clock": 0.0, "wave": 0, "threshold": 0.0, "sudden": false, "finished": false, "breach_open": false,
		"breach_warn": false, "breach_index": -1, "breach_left": 0.0, "next_boss": -1, "teams": teams,
		"boss": {"alive": false, "hp": 0.0, "hp_max": 0.0, "damage": {"rouge": 0.0, "bleu": 0.0}}, "winner": "", "reason": ""}


## Octets de l'état `state` (forme de `blank`). Clés absentes : valeurs de `blank`.
static func encode(state: Dictionary) -> PackedByteArray:
	var s := blank()
	s.merge(state, true)
	var menu_size := 0
	for team in TEAMS:
		menu_size = maxi(menu_size, mini(((s["teams"] as Dictionary).get(team, {}) as Dictionary).get("menu", []).size(), MENU_MAX))
	var out := PackedByteArray()
	out.resize(HEAD_BYTES + TEAMS.size() * (TEAM_BYTES + menu_size) + BOSS_BYTES)
	var boss: Dictionary = s["boss"]
	var flags := (F_SUDDEN if bool(s["sudden"]) else 0) | (F_FINISHED if bool(s["finished"]) else 0) \
		| (F_BREACH_OPEN if bool(s["breach_open"]) else 0) | (F_BREACH_WARN if bool(s["breach_warn"]) else 0) \
		| (F_BOSS_ALIVE if bool(boss.get("alive", false)) else 0)
	out[0] = VERSION
	out[1] = flags
	out.encode_u32(2, _u(float(s["clock"]) * 10.0, 0xFFFFFFFF))
	out.encode_u16(6, _u(float(s["wave"]), 65535))
	out.encode_u16(8, _u(float(s["threshold"]) * 10.0, 65535))
	out.encode_s8(10, clampi(int(s["breach_index"]), -1, 127))
	out.encode_u16(11, _u(float(s["breach_left"]) * 10.0, 65535))
	out.encode_s8(13, clampi(int(s["next_boss"]), -1, 127))
	out[14] = TEAMS.find(str(s["winner"])) + 1
	out[15] = maxi(END_REASONS.find(str(s["reason"])), 0)
	out[16] = menu_size
	var o := HEAD_BYTES
	for team in TEAMS:
		var t: Dictionary = (s["teams"] as Dictionary).get(team, {})
		out.encode_u16(o, _u(float(t.get("hp", 0.0)) * 10.0, 65535))
		out.encode_u16(o + 2, _u(float(t.get("hp_max", 0.0)) * 10.0, 65535))
		out.encode_u16(o + 4, _u(float(t.get("alive", 0.0)) * 10.0, 65535))
		out.encode_u32(o + 6, _u(float(t.get("rancune", 0.0)) * 10.0, 0xFFFFFFFF))
		var curses: Dictionary = t.get("curses", {})
		var bits := 0
		for i in CURSES.size():
			if curses.has(CURSES[i]):
				bits |= 1 << i
				out.encode_u16(o + 11 + 2 * i, _u(float(curses[CURSES[i]]) * 10.0, 65535))
		out[o + 10] = bits
		var menu: Array = t.get("menu", [])
		for i in menu_size:
			# fermé par défaut : un motif inconnu du codec (ou une entrée manquante) vaut « unknown », jamais « envoi possible »
			var code := REASONS.find(str(menu[i])) if i < menu.size() else -1
			out[o + TEAM_BYTES + i] = code if code >= 0 else REASONS.find("unknown")
		o += TEAM_BYTES + menu_size
	out.encode_u32(o, _u(float(boss.get("hp", 0.0)), 0xFFFFFFFF))
	out.encode_u32(o + 4, _u(float(boss.get("hp_max", 0.0)), 0xFFFFFFFF))
	var dmg: Dictionary = boss.get("damage", {})
	out.encode_u32(o + 8, _u(float(dmg.get("rouge", 0.0)), 0xFFFFFFFF))
	out.encode_u32(o + 12, _u(float(dmg.get("bleu", 0.0)), 0xFFFFFFFF))
	return out


## État lu dans `bytes` (forme de `blank`), ou {} si la version, la taille ou un indice ne correspond pas.
static func decode(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() < HEAD_BYTES or int(bytes[0]) != VERSION:
		return {}
	var menu_size := int(bytes[16])
	if menu_size > MENU_MAX or bytes.size() != HEAD_BYTES + TEAMS.size() * (TEAM_BYTES + menu_size) + BOSS_BYTES:
		return {}
	var winner := int(bytes[14])
	var reason := int(bytes[15])
	if winner > TEAMS.size() or reason >= END_REASONS.size():
		return {}
	var flags := int(bytes[1])
	var s := blank()
	s["sudden"] = flags & F_SUDDEN != 0
	s["finished"] = flags & F_FINISHED != 0
	s["breach_open"] = flags & F_BREACH_OPEN != 0
	s["breach_warn"] = flags & F_BREACH_WARN != 0
	s["clock"] = float(bytes.decode_u32(2)) / 10.0
	s["wave"] = int(bytes.decode_u16(6))
	s["threshold"] = float(bytes.decode_u16(8)) / 10.0
	s["breach_index"] = int(bytes.decode_s8(10))
	s["breach_left"] = float(bytes.decode_u16(11)) / 10.0
	s["next_boss"] = int(bytes.decode_s8(13))
	s["winner"] = TEAMS[winner - 1] if winner > 0 else ""
	s["reason"] = END_REASONS[reason]
	var o := HEAD_BYTES
	for team in TEAMS:
		var curses := {}
		for i in CURSES.size():
			if int(bytes[o + 10]) & (1 << i) != 0:
				curses[CURSES[i]] = float(bytes.decode_u16(o + 11 + 2 * i)) / 10.0
		var menu: Array = []
		for i in menu_size:
			var code := int(bytes[o + TEAM_BYTES + i])
			if code >= REASONS.size():
				return {}
			menu.append(REASONS[code])
		s["teams"][team] = {"hp": float(bytes.decode_u16(o)) / 10.0, "hp_max": float(bytes.decode_u16(o + 2)) / 10.0,
			"alive": float(bytes.decode_u16(o + 4)) / 10.0, "rancune": float(bytes.decode_u32(o + 6)) / 10.0,
			"curses": curses, "menu": menu}
		o += TEAM_BYTES + menu_size
	s["boss"] = {"alive": flags & F_BOSS_ALIVE != 0, "hp": float(bytes.decode_u32(o)), "hp_max": float(bytes.decode_u32(o + 4)),
		"damage": {"rouge": float(bytes.decode_u32(o + 8)), "bleu": float(bytes.decode_u32(o + 12))}}
	return s


## Clé de changement d'un paquet : le paquet sans les durées qui s'écoulent seules (chrono, temps restant des Brèches et
## des malédictions) ramenées à la seconde. Deux paquets de même clé ne valent pas un nouvel envoi : l'invité fait
## avancer le chrono lui-même entre deux envois.
static func change_key(bytes: PackedByteArray) -> PackedByteArray:
	var key := bytes.duplicate()
	if key.size() < HEAD_BYTES:
		return key
	key.encode_u32(2, int(key.decode_u32(2)) / 10)
	key.encode_u16(11, int(key.decode_u16(11)) / 10)
	var menu_size := mini(int(key[16]), MENU_MAX)
	var o := HEAD_BYTES
	for _team in TEAMS:
		if o + TEAM_BYTES > key.size():
			break
		for i in CURSES.size():
			key.encode_u16(o + 11 + 2 * i, int(key.decode_u16(o + 11 + 2 * i)) / 10)
		o += TEAM_BYTES + menu_size
	return key


static func _u(v: float, hi: int) -> int:
	return clampi(roundi(v), 0, hi) if is_finite(v) else 0
