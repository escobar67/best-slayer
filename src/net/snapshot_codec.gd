extends RefCounted
## Codec d'instantanés compact (ADR-0015 point 5, ADR-0016 point 9 ; plan multijoueur E12) : l'hôte décrit 20 fois par
## seconde les héros et les entités répliquées (ennemis, boss) dans UN datagramme de moins de `MAX_BYTES` (1 200 o, MTU
## d'un tunnel Tailscale). Fonctions pures, testées seules (`tests/unit/net/snapshot_codec_test.gd`).
## Format mesuré par le prototype `reseau-2-instances` : 12 octets par entité, positions quantifiées sur 16 bits sur
## TOUTE l'arène (`net.json > snapshot_bounds_*`, hors plage = bornée, piège vu par le prototype), pas de vitesse pour
## les ennemis (l'interpolation suffit). Les entités sont créées et retirées par des événements fiables (E15) : un
## instantané ne décrit que leur état.
## Règle « must » : un instantané dont le tick est ≤ au dernier appliqué est jeté (`is_newer`).
##
## En-tête (12 o) : tick u32, drapeaux u8 (bit 0 : empreinte présente), héros u8, entités u16, empreinte u32.
## Héros (20 o)   : emplacement u8, x y z u16, cap u16, PV u16, PV max u16, drapeaux u8 (HERO_*), jauge d'ultime u8,
##                  recharge du dash u8, recharge de la compétence u8 (parts de 0 à 255), 3 octets libres.
## Entité (12 o)  : identifiant réseau u16, x y z u16, cap u8, PV u16 (part des PV max, 0 à 65 535), état u8
##                  (phase d'IA d'un ennemi, état d'un boss).
##
## Exemple :
##   var bytes := SnapshotCodec.encode(tick, heroes, entities, SnapshotCodec.hash_of(entities))
##   var snap := SnapshotCodec.decode(bytes)   # {"tick", "hash" (−1 sans), "heroes": [...], "entities": [...]}

const HEADER_BYTES := 12
const HERO_BYTES := 20
const ENTITY_BYTES := 12
## Taille au plus d'un instantané (octets) : un seul datagramme, sous la MTU de 1 280 du tunnel WireGuard.
const MAX_BYTES := 1200
const MAX_HEROES := 4
const FLAG_HASH := 1
## Drapeaux d'un héros.
const HERO_DEAD := 1
const HERO_DASHING := 2
const HERO_ATTACKING := 4
const HERO_ABSENT := 8
## Invulnérable (dash, réapparition, coup reçu…) ; clignote (invulnérabilité après un coup ou une réapparition).
const HERO_INVULN := 16
const HERO_BLINK := 32
## Furtif (Cape de fumée, P-Furtif) : chaque écran en déduit l'allure du héros (`pvp_stealth.gd`).
const HERO_STEALTH := 64
## Bornes par défaut de la quantification (net.json > snapshot_bounds_min / max).
const DEFAULT_MIN := Vector3(-64.0, -16.0, -64.0)
const DEFAULT_MAX := Vector3(64.0, 48.0, 64.0)


## Bornes de quantification lues dans net.json : {"min": Vector3, "max": Vector3}.
static func bounds_from(cfg: Dictionary) -> Dictionary:
	var lo: Variant = cfg.get("snapshot_bounds_min")
	var hi: Variant = cfg.get("snapshot_bounds_max")
	if lo is Array and hi is Array and (lo as Array).size() == 3 and (hi as Array).size() == 3:
		return {"min": Vector3(float(lo[0]), float(lo[1]), float(lo[2])), "max": Vector3(float(hi[0]), float(hi[1]), float(hi[2]))}
	return {"min": DEFAULT_MIN, "max": DEFAULT_MAX}


## Valeur `v` de [lo, hi] sur 16 bits (bornée hors plage). Pure.
static func q16(v: float, lo: float, hi: float) -> int:
	if not is_finite(v):
		v = lo
	return clampi(roundi((v - lo) / (hi - lo) * 65535.0), 0, 65535)


static func dq16(q: int, lo: float, hi: float) -> float:
	return lo + float(q) / 65535.0 * (hi - lo)


## Entités au plus après `heroes` héros pour tenir dans MAX_BYTES.
static func max_entities(heroes: int) -> int:
	return (MAX_BYTES - HEADER_BYTES - heroes * HERO_BYTES) / ENTITY_BYTES


## Instantané du tick `tick`. `heroes` : [{slot, pos, yaw, hp, hp_max, flags, ult, dash_cd, skill_cd}] ; `entities` : [{id, pos, yaw, hp_ratio
## (0 à 1), state}] par priorité décroissante (au-delà de `max_entities`, les dernières sont coupées). `fingerprint` :
## empreinte d'état (−1 : aucune). Pure.
static func encode(tick: int, heroes: Array, entities: Array, fingerprint := -1, bounds := {}) -> PackedByteArray:
	var lo: Vector3 = bounds.get("min", DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", DEFAULT_MAX)
	var hn := mini(heroes.size(), MAX_HEROES)
	var en := mini(entities.size(), max_entities(hn))
	var out := PackedByteArray()
	out.resize(HEADER_BYTES + hn * HERO_BYTES + en * ENTITY_BYTES)
	out.encode_u32(0, tick & 0xFFFFFFFF)
	out[4] = FLAG_HASH if fingerprint >= 0 else 0
	out[5] = hn
	out.encode_u16(6, en)
	out.encode_u32(8, maxi(fingerprint, 0) & 0xFFFFFFFF)
	var o := HEADER_BYTES
	for i in hn:
		var h: Dictionary = heroes[i]
		out[o] = clampi(int(h.get("slot", 0)), 0, 255)
		_put_pos(out, o + 1, h.get("pos", Vector3.ZERO), lo, hi)
		out.encode_u16(o + 7, q16(fposmod(float(h.get("yaw", 0.0)), TAU), 0.0, TAU))
		out.encode_u16(o + 9, clampi(roundi(float(h.get("hp", 0.0))), 0, 65535))
		out.encode_u16(o + 11, clampi(roundi(float(h.get("hp_max", 0.0))), 0, 65535))
		out[o + 13] = int(h.get("flags", 0)) & 0xFF
		out[o + 14] = _q8(float(h.get("ult", 0.0)))
		out[o + 15] = _q8(float(h.get("dash_cd", 0.0)))
		out[o + 16] = _q8(float(h.get("skill_cd", 0.0)))
		o += HERO_BYTES
	for i in en:
		var e: Dictionary = entities[i]
		out.encode_u16(o, int(e.get("id", 0)) & 0xFFFF)
		_put_pos(out, o + 2, e.get("pos", Vector3.ZERO), lo, hi)
		out[o + 8] = int(fposmod(float(e.get("yaw", 0.0)), TAU) / TAU * 256.0) & 0xFF
		out.encode_u16(o + 9, hp_q(float(e.get("hp_ratio", 0.0))))
		out[o + 11] = int(e.get("state", 0)) & 0xFF
		o += ENTITY_BYTES
	return out


## Instantané décodé : {"tick", "hash" (−1 sans empreinte), "heroes": [{slot, pos, yaw, hp, hp_max, flags, ult, dash_cd,
## skill_cd}],
## "entities": [{id, pos, yaw, hp_q (0 à 65 535), hp_ratio, state}]} ; {} si la taille ne correspond pas. Pure.
static func decode(bytes: PackedByteArray, bounds := {}) -> Dictionary:
	if bytes.size() < HEADER_BYTES or bytes.size() > MAX_BYTES:
		return {}
	var hn := int(bytes[5])
	var en := int(bytes.decode_u16(6))
	if hn > MAX_HEROES or bytes.size() != HEADER_BYTES + hn * HERO_BYTES + en * ENTITY_BYTES:
		return {}
	var lo: Vector3 = bounds.get("min", DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", DEFAULT_MAX)
	var heroes: Array = []
	var entities: Array = []
	var o := HEADER_BYTES
	for i in hn:
		heroes.append({"slot": int(bytes[o]), "pos": _get_pos(bytes, o + 1, lo, hi),
			"yaw": dq16(bytes.decode_u16(o + 7), 0.0, TAU), "hp": float(bytes.decode_u16(o + 9)),
			"hp_max": float(bytes.decode_u16(o + 11)), "flags": int(bytes[o + 13]), "ult": float(bytes[o + 14]) / 255.0,
			"dash_cd": float(bytes[o + 15]) / 255.0, "skill_cd": float(bytes[o + 16]) / 255.0})
		o += HERO_BYTES
	for i in en:
		var q := int(bytes.decode_u16(o + 9))
		entities.append({"id": int(bytes.decode_u16(o)), "pos": _get_pos(bytes, o + 2, lo, hi),
			"yaw": float(bytes[o + 8]) / 256.0 * TAU, "hp_q": q, "hp_ratio": float(q) / 65535.0, "state": int(bytes[o + 11])})
		o += ENTITY_BYTES
	return {"tick": int(bytes.decode_u32(0)), "hash": int(bytes.decode_u32(8)) if int(bytes[4]) & FLAG_HASH != 0 else -1,
		"heroes": heroes, "entities": entities}


static func _q8(ratio: float) -> int:
	return clampi(roundi(clampf(ratio, 0.0, 1.0) * 255.0), 0, 255)


## Part des PV max sur 16 bits (celle de l'instantané et de l'empreinte). Pure.
static func hp_q(ratio: float) -> int:
	return clampi(roundi(clampf(ratio, 0.0, 1.0) * 65535.0), 0, 65535)


## Empreinte d'état (E13e) : FNV-1a 32 bits des paires (identifiant, PV quantifiés) triées par identifiant. Deux postes
## qui voient les mêmes ennemis vivants avec les mêmes PV ont la même empreinte. `pairs` : [[id, hp_q], …]. Pure.
static func fingerprint(pairs: Array) -> int:
	var sorted := pairs.duplicate()
	sorted.sort_custom(func(a: Array, b: Array) -> bool: return int(a[0]) < int(b[0]))
	var h := 2166136261
	for p: Array in sorted:
		for v: int in [int(p[0]) & 0xFFFF, int(p[1]) & 0xFFFF]:
			for shift in [0, 8]:
				h = ((h ^ ((v >> shift) & 0xFF)) * 16777619) & 0xFFFFFFFF
	return h


## Empreinte des entités d'un instantané à encoder (forme de `encode`). Pure.
static func hash_of(entities: Array) -> int:
	var pairs: Array = []
	for e: Dictionary in entities:
		pairs.append([int(e.get("id", 0)), hp_q(float(e.get("hp_ratio", 0.0)))])
	return fingerprint(pairs)


## Vrai si un instantané du tick `tick` doit être appliqué après le dernier appliqué `last_tick` (−1 : aucun). Pure.
static func is_newer(tick: int, last_tick: int) -> bool:
	return tick > last_tick


static func _put_pos(out: PackedByteArray, o: int, p: Vector3, lo: Vector3, hi: Vector3) -> void:
	out.encode_u16(o, q16(p.x, lo.x, hi.x))
	out.encode_u16(o + 2, q16(p.y, lo.y, hi.y))
	out.encode_u16(o + 4, q16(p.z, lo.z, hi.z))


static func _get_pos(b: PackedByteArray, o: int, lo: Vector3, hi: Vector3) -> Vector3:
	return Vector3(dq16(b.decode_u16(o), lo.x, hi.x), dq16(b.decode_u16(o + 2), lo.y, hi.y), dq16(b.decode_u16(o + 4), lo.z, hi.z))
