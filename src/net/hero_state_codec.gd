extends RefCounted
## État des héros envoyé par l'hôte aux invités (plan multijoueur E10a, AVANT le codec d'instantanés d'E12) : à
## `snapshot_hz` par seconde (net.json, 20), RPC NON FIABLE ORDONNÉ sur le canal 1. L'invité ne simule aucun héros
## (pas de prédiction en J1) : il place chaque héros là où l'hôte le dit (`player.gd > apply_replica_state`).
## Provisoire et volontairement simple : positions en float32 (≈ 22 octets par héros, 4 héros = 92 octets) ; E12
## (`snapshot_codec.gd`, quantification 16 bits, ennemis, projectiles) le remplacera. Les ennemis ne sont PAS
## répliqués à cette étape (E13).
## Règle « must » d'ADR-0016 point 9, déjà appliquée ici : tout état dont le tick est ≤ au dernier appliqué est jeté.
##
## Format : tick u32, nombre de héros u8, puis par héros : emplacement u8, position x, y, z (f32), cap du corps (f32,
## radians), PV u16 (arrondis), PV max u16, drapeaux u8 (bit 0 : à terre).
##
## Exemple :
##   var bytes := HeroStateCodec.encode(server.tick, HeroStateCodec.collect(server.heroes()))   # hôte
##   var state := HeroStateCodec.decode(bytes)        # invité : {"tick": int, "heroes": [{slot, pos, yaw, hp, hp_max, dead}]}

## Octets de l'en-tête et d'un héros.
const HEADER_BYTES := 5
const HERO_BYTES := 22
## Héros au plus dans un message (MatchServer.MAX_SLOTS).
const MAX_HEROES := 4
const FLAG_DEAD := 1


## État des héros `heroes` (nœuds player.gd inscrits) pour l'envoi. Fonction de lecture, sans effet.
static func collect(heroes: Array) -> Array:
	var out: Array = []
	for h: Variant in heroes:
		if not is_instance_valid(h) or not (h is Node3D):
			continue
		var hero := h as Node3D
		var body := hero.get("body") as Node3D
		out.append({"slot": int(hero.get("slot")), "pos": hero.global_position,
			"yaw": body.rotation.y if body != null else hero.rotation.y,
			"hp": float(hero.get("health")), "hp_max": float(hero.get("max_health")), "dead": bool(hero.get("_dead"))})
	return out


## Message du tick `tick` pour les héros `states` (forme de `collect`). Fonction pure.
static func encode(tick: int, states: Array) -> PackedByteArray:
	var count := mini(states.size(), MAX_HEROES)
	var out := PackedByteArray()
	out.resize(HEADER_BYTES + count * HERO_BYTES)
	out.encode_u32(0, tick & 0xFFFFFFFF)
	out[4] = count
	var o := HEADER_BYTES
	for i in count:
		var s: Dictionary = states[i]
		var pos: Vector3 = s.get("pos", Vector3.ZERO)
		out[o] = clampi(int(s.get("slot", 0)), 0, 255)
		out.encode_float(o + 1, pos.x)
		out.encode_float(o + 5, pos.y)
		out.encode_float(o + 9, pos.z)
		out.encode_float(o + 13, float(s.get("yaw", 0.0)))
		out.encode_u16(o + 17, clampi(roundi(float(s.get("hp", 0.0))), 0, 65535))
		out.encode_u16(o + 19, clampi(roundi(float(s.get("hp_max", 0.0))), 0, 65535))
		out[o + 21] = FLAG_DEAD if bool(s.get("dead", false)) else 0
		o += HERO_BYTES
	return out


## Message décodé : {"tick": int, "heroes": [{"slot", "pos", "yaw", "hp", "hp_max", "dead"}]} ; {} s'il est illisible
## (taille fausse, trop de héros, valeur non finie).
static func decode(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() < HEADER_BYTES:
		return {}
	var count := int(bytes[4])
	if count > MAX_HEROES or bytes.size() != HEADER_BYTES + count * HERO_BYTES:
		return {}
	var heroes: Array = []
	var o := HEADER_BYTES
	for i in count:
		var pos := Vector3(bytes.decode_float(o + 1), bytes.decode_float(o + 5), bytes.decode_float(o + 9))
		var yaw := bytes.decode_float(o + 13)
		if not (pos.is_finite() and is_finite(yaw)):
			return {}
		heroes.append({"slot": int(bytes[o]), "pos": pos, "yaw": yaw, "hp": float(bytes.decode_u16(o + 17)),
			"hp_max": float(bytes.decode_u16(o + 19)), "dead": int(bytes[o + 21]) & FLAG_DEAD != 0})
		o += HERO_BYTES
	return {"tick": int(bytes.decode_u32(0)), "heroes": heroes}


## Vrai si un état du tick `tick` doit être appliqué après le dernier appliqué `last_tick` (−1 : aucun). Un état plus
## ancien ou du même tick est jeté (ADR-0016 point 9 : ordre non garanti sous Steam, doublons). Fonction pure.
static func is_newer(tick: int, last_tick: int) -> bool:
	return tick > last_tick
