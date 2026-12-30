extends RefCounted
## Événements fiables de l'hôte (ADR-0015 point 5 ; plan multijoueur E13, E15) : regroupés en UN RPC fiable par
## instantané (canal 0) : apparitions et disparitions d'entités, morts, tirs, gemmes, butin, actions des héros, état des
## boss, état de la partie. Les COUPS (nombreux) sont serrés à 12 octets chacun (`pack_hit`). L'invité ne recalcule
## rien : il crée ou retire des répliques et déclenche LOCALEMENT sons et effets (ADR-0005 : jamais d'effet visuel sur le
## réseau). Chaque événement est un petit tableau [type, …] ; l'invité vérifie les types de chaque champ (`valid`).
## Les scènes et scripts sont désignés par un NUMÉRO de liste blanche, jamais par un chemin venu du réseau.

const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const WorldProps := preload("res://src/net/world_props.gd")
const EventMirror := preload("res://src/net/event_mirror.gd")

## [E_ENEMY, id, genre, pos, pv_max, élite, affixe, affixe2, mult_pv] ; en Débordement, deux champs de plus :
## [..., marque PvP (`ENEMY_PVP_*`), échelle visuelle] (barre sans rouge, couleur de l'envoyeur, taille du mini-boss).
const E_ENEMY := 1
## Marque PvP d'un monstre (E_ENEMY, 10e champ) : monstre du Débordement, envoyé par « rouge » ou « bleu », mini-boss.
const ENEMY_PVP := 1
const ENEMY_PVP_BY_ROUGE := 2
const ENEMY_PVP_BY_BLEU := 4
const ENEMY_PVP_MINIBOSS := 8
## Échelle visuelle au plus d'un monstre répliqué (mini-boss ×1,3 aujourd'hui).
const ENEMY_SCALE_MAX := 4.0
## [E_GONE, id] : l'entité a quitté la partie (fin de l'animation de mort, sortie, ramassage).
const E_GONE := 2
## [E_KILL, victime, tueur, manière] (références : id > 0 entité, −emplacement héros, 0 aucun ; manière : KILL_*).
const E_KILL := 3
## Manières de mourir : coup mortel, mèche du Pétard (il explose), chute hors de l'arène.
const KILL_HIT := 0
const KILL_FUSE := 1
const KILL_FALL := 2
## [E_SHOT, id, pos, direction, vitesse, taille, type de dégâts, durée, renvoyé]
const E_SHOT := 4
## [E_GEM, id, pos, valeur]
const E_GEM := 5
## [E_LOOT, id, pos, ressource, valeur, emplacement]
const E_LOOT := 6
## [E_HERO, emplacement, action (HERO_*), argument]
const E_HERO := 7
## [E_BOSS, id, état, attaque, durée de préparation]
const E_BOSS := 8
## [E_STATUS, tick, phase, vague, vagues au total, éliminations, série, secondes avant la vague suivante (−1 hors pause),
## emplacements que la pause attend (bits 1 << emplacement), surplus de pause à plusieurs en s (horloge de rythme,
## MatchServer.break_bonus_ticks)] (protocole 4 : pause à plusieurs)
const E_STATUS := 9
## Bit libre de l'état de pause, utilisé pour synchroniser la musique du boss final.
const STATUS_FINAL_BOSS := 1
## Portes des vagues (R9b, 2026-12-02), dans les bits libres de l'état de pause à partir de ce rang : 16 bits de portes
## annoncées puis 16 bits de portes ouvertes (WaveManager.gate_status, 16 depuis le 2026-12-20).
const STATUS_GATES_SHIFT := 8
## [E_DECO, id, description (WorldProps.describe), transformation globale, visible] : marque au sol ou accessoire de boss.
const E_DECO := 10
## [E_XF, octets] : transformations, visibilité et opacité du décor qui a changé (WorldProps.pack_update).
const E_XF := 11
## [E_HAZARD, id, pos, rayon, avertissement, durée, explosion, couleur, opacité active, âge, son] : zone dangereuse.
const E_HAZARD := 12
## [E_EGG, id, pos, côté du cube (0 : œuf), rayon, délai d'éclosion, âge, description du visuel] : œuf ou cube de boss.
const E_EGG := 13
## [E_MARKER, id, pos, couleur, rayon, progression, sauveteur présent] : stèle de réanimation (création ou progression).
const E_MARKER := 14
## [E_DOWNS, [{slot, seconds_left, revive, pos}…]] : héros à terre de l'équipe (MatchServer.downed), HUD de l'invité.
const E_DOWNS := 15
## [E_FX, genre ("ring"), pos, rayon, couleur, durée] : effet visuel d'un boss rejoué localement (ADR-0005).
## [E_FX, genre (BossImpactFx.KINDS : "disc", "sector", "rect", "wall", "shock"), paramètres] : impact ou onde de choc d'un boss.
const E_FX := 16
## Genres d'impacts de boss rejoués par paramètres (= BossImpactFx.KINDS) et taille maximale de leurs paramètres.
const FX_KINDS := ["disc", "sector", "rect", "wall", "shock"]
const FX_ARGS_MAX := 12
## [E_EVT, genre, arguments] : événement aléatoire ou Faille annoncé par l'hôte (EventMirror.KINDS, EventMirror.valid).
const E_EVT := 17
## [E_POI, id, pos, titre, genre ("altar" | "merchant" | "rift"), couleur, socle] : point d'intérêt d'un événement.
const E_POI := 18
## [E_TEAM, [[emplacement, niveau, offres en attente]…]] : portraits des alliés chez l'invité (MatchServer.team_info,
## plan multijoueur E22). Envoyé quand la liste change.
const E_TEAM := 19
## [E_FRAMES, emplacement, tick de la dernière trame, paquet InputChannel] : trames appliquées au héros de cet emplacement
## chez l'hôte depuis l'envoi précédent (retour du test coop du 2026-12-03 : les invités ne voyaient pas les attaques des
## autres). L'invité les rejoue sur la réplique de ce héros au tick d'affichage, en présentation seulement
## (`player.gd > puppet` : slashs, croissants de Sévère, coups de pied) ; position, PV et dégâts restent ceux de l'hôte.
const E_FRAMES := 20
## [E_PVP, octets] : état du mode Débordement (`PvpStateCodec`), 5 fois par seconde au plus et seulement s'il change
## (protocole 6, lot 10 du plan PvP). L'invité le range dans `debordement_mirror.gd`.
const E_PVP := 21
## [E_PVP_EVT, genre, arguments] : événement ponctuel du Débordement (envoi parti ou refusé, malédiction posée ou levée,
## cadeau ouvert, boss commun apparu, vaincu ou retiré, Brèche datée) ; genres et formes : `PVP_EVENTS`.
const E_PVP_EVT := 22
## Genres d'événements ponctuels du Débordement et forme de leurs arguments, une lettre par argument : s = texte court
## (≤ PVP_TEXT_MAX), i = entier (|i| ≤ PVP_INT_MAX), f = nombre fini (|f| ≤ PVP_NUM_MAX), b = booléen. Mêmes genres et
## mêmes tailles que `DebordementMirror.EVENTS`. Bornes propres au mode : une Rancune ou un or de fin de partie
## dépassent les 1 000 des impacts de boss (`_fx_args`) et ne doivent pas être jetés.
## « breach » : [ouverte, annonce, tick de l'hôte où le changement prend effet] (collision des Brèches, lot 10).
## « send_pending » : [équipe, envoi, affixe, emplacement du demandeur, prix, demandé à, jusqu'à] (envoi vide : plus rien
## en attente) ; « send_affix » : [équipe, envoi, affixe] ; « miniboss_incoming » : [envoyeur, visée, x, z, délai].
const PVP_EVENTS := {"send_launched": "ssi", "send_resolved": "ssbs", "curse_changed": "ssbs", "gift_resolved": "ssib",
	"boss_appeared": "si", "boss_defeated": "sff", "boss_withdrew": "", "breach": "bbi", "send_pending": "sssifff",
	"send_affix": "sss", "miniboss_incoming": "ssfff"}
const PVP_TEXT_MAX := 48
const PVP_INT_MAX := 2147483647
const PVP_NUM_MAX := 1.0e9
## Taille au plus d'un état du Débordement (octets).
const PVP_STATE_MAX := 128
const POI_KINDS: Array[String] = ["altar", "merchant", "rift"]

## Actions de héros rejouées par l'invité (signaux de player.gd, présentation seulement).
const HERO_ATTACK := 1
const HERO_DASH := 2
const HERO_JUMP := 3
const HERO_SKILL := 4
const HERO_ULTIMATE := 5
const HERO_SPECIAL := 6
## Transformation gagnée (argument : identifiant) ; rejouée par `apply_replica_transformation` (visuel seulement).
const HERO_TRANSFORM := 7
## Joueur parti de la partie (sa réplique disparaît) ; argument ignoré.
const HERO_LEFT := 8
const HERO_SIGNALS := {HERO_ATTACK: "attacked", HERO_DASH: "dashed", HERO_JUMP: "jumped", HERO_SKILL: "skill_used",
	HERO_ULTIMATE: "ultimate_used", HERO_SPECIAL: "special_attack", HERO_TRANSFORM: "transformation_gained", HERO_LEFT: ""}

## Liste blanche des scènes répliquées (genre = indice). Ennemis puis boss.
const SCENES: Array[String] = ["", "res://src/gameplay/enemies/enemy.tscn", "res://src/gameplay/enemies/enemy_ranged.tscn",
	"res://src/gameplay/enemies/tank.tscn", "res://src/gameplay/enemies/petard.tscn",
	"res://src/gameplay/bosses/contremaitre.tscn", "res://src/gameplay/bosses/mere_crachat.tscn",
	"res://src/gameplay/bosses/grand_recycleur.tscn", "res://src/gameplay/bosses/astrarique.tscn",
	"res://src/gameplay/enemies/fissureur.tscn",
	"res://src/gameplay/enemies/soigneur.tscn",
	"res://src/gameplay/enemies/volant.tscn"]   # ajoutés en fin de liste : les indices existants ne bougent pas
## Types de dégâts (couleur des chiffres et des étincelles) ; inconnu = physique.
const DAMAGE_TYPES: Array[String] = ["physique", "feu", "foudre", "faille", "acide", "givre", "poison", "saignement"]
const HIT_BYTES := 12
const HIT_CRIT := 1
const HIT_AREA := 2
const HIT_SOFT := 4
const HIT_HERO_TEAM := 8
## La cible est un héros (le champ cible porte son emplacement) ; sinon un identifiant d'entité (1 à 65 535).
const HIT_TARGET_HERO := 16
## Bits 5 à 7 des drapeaux : emplacement (1 à 7) du héros qui frappe, 0 = pas un héros (chiffres de dégâts : chacun ne
## voit que les siens, décision de Juan David du 2026-12-04).
const HIT_ATTACKER_SHIFT := 5
const HIT_ATTACKER_MASK := 0xE0


## Drapeaux `flags` avec l'emplacement du héros qui frappe (hors bornes 1 à 7 : aucun). Pure.
static func with_attacker(flags: int, slot: int) -> int:
	return (flags & ~HIT_ATTACKER_MASK) | ((slot << HIT_ATTACKER_SHIFT) & HIT_ATTACKER_MASK if slot >= 1 and slot <= 7 else 0)


## Emplacement du héros qui frappe lu dans les drapeaux d'un coup (0 : pas un héros). Pure.
static func attacker_of(flags: int) -> int:
	return (flags & HIT_ATTACKER_MASK) >> HIT_ATTACKER_SHIFT


## Coup serré : cible u16 (identifiant d'entité, ou emplacement si HIT_TARGET_HERO), dégâts u16, type u8, drapeaux u8,
## origine x y z (u16 quantifiés). `target_ref` : référence réseau (id > 0 entité, −emplacement héros). Pure.
static func pack_hit(out: PackedByteArray, target_ref: int, amount: int, type: String, flags: int, origin: Vector3,
		bounds := {}) -> void:
	var o := out.size()
	out.resize(o + HIT_BYTES)
	var lo: Vector3 = bounds.get("min", SnapshotCodec.DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", SnapshotCodec.DEFAULT_MAX)
	out.encode_u16(o, clampi(absi(target_ref), 0, 65535))
	out.encode_u16(o + 2, clampi(amount, 0, 65535))
	out[o + 4] = maxi(DAMAGE_TYPES.find(type), 0)
	out[o + 5] = (flags & ~HIT_TARGET_HERO | (HIT_TARGET_HERO if target_ref < 0 else 0)) & 0xFF
	out.encode_u16(o + 6, SnapshotCodec.q16(origin.x, lo.x, hi.x))
	out.encode_u16(o + 8, SnapshotCodec.q16(origin.y, lo.y, hi.y))
	out.encode_u16(o + 10, SnapshotCodec.q16(origin.z, lo.z, hi.z))


## Coups d'un paquet : [{target, amount, type, flags, origin}] ; [] si la taille ne tombe pas juste. Pure.
static func unpack_hits(bytes: PackedByteArray, bounds := {}) -> Array:
	if bytes.size() % HIT_BYTES != 0:
		return []
	var lo: Vector3 = bounds.get("min", SnapshotCodec.DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", SnapshotCodec.DEFAULT_MAX)
	var out: Array = []
	for o in range(0, bytes.size(), HIT_BYTES):
		var target := int(bytes.decode_u16(o))
		out.append({"target": -target if int(bytes[o + 5]) & HIT_TARGET_HERO != 0 else target, "amount": int(bytes.decode_u16(o + 2)),
			"type": DAMAGE_TYPES[mini(int(bytes[o + 4]), DAMAGE_TYPES.size() - 1)], "flags": int(bytes[o + 5]) & ~HIT_TARGET_HERO,
			"origin": Vector3(SnapshotCodec.dq16(bytes.decode_u16(o + 6), lo.x, hi.x),
				SnapshotCodec.dq16(bytes.decode_u16(o + 8), lo.y, hi.y), SnapshotCodec.dq16(bytes.decode_u16(o + 10), lo.z, hi.z))})
	return out


## Vrai si l'événement `e` a la forme attendue pour son type (l'invité ignore tout le reste). Pure.
static func valid(e: Variant) -> bool:
	if not (e is Array) or (e as Array).is_empty() or not ((e as Array)[0] is int):
		return false
	var a: Array = e
	match int(a[0]):
		E_ENEMY:
			if a.size() == 11 and not (a[9] is int and int(a[9]) >= 0 and int(a[9]) <= 15 and (a[10] is float or a[10] is int)
					and float(a[10]) > 0.0 and float(a[10]) <= ENEMY_SCALE_MAX):
				return false
			return (a.size() == 9 or a.size() == 11) and a[1] is int and a[2] is int and int(a[2]) > 0 \
				and int(a[2]) < SCENES.size() and a[3] is Vector3 and (a[4] is float or a[4] is int) and a[5] is bool \
				and a[6] is String and a[7] is String and (a[8] is float or a[8] is int)
		E_GONE:
			return a.size() == 2 and a[1] is int
		E_FRAMES:
			return a.size() == 4 and a[1] is int and int(a[1]) >= 1 and int(a[1]) <= 8 and a[2] is int \
				and a[3] is PackedByteArray and not InputChannel.decode(a[3]).is_empty()
		E_KILL:
			return a.size() == 4 and a[1] is int and a[2] is int and a[3] is int and int(a[3]) >= KILL_HIT \
				and int(a[3]) <= KILL_FALL
		E_EVT:
			return a.size() == 3 and EventMirror.valid(a[1], a[2])
		E_POI:
			return a.size() == 7 and a[1] is int and a[2] is Vector3 and a[3] is String and (a[3] as String).length() <= 64 \
				and a[4] is String and POI_KINDS.has(a[4]) and a[5] is Color and a[6] is bool
		E_FX:
			if a.size() == 3:
				return a[1] is String and FX_KINDS.has(a[1]) and a[2] is Array and _fx_args(a[2])
			return a.size() == 6 and a[1] is String and a[1] == "ring" and a[2] is Vector3 and _nums(a, [3, 5]) \
				and a[4] is Color and float(a[3]) >= 0.0 and float(a[3]) <= WorldProps.MAX_SIZE and float(a[5]) >= 0.0 \
				and float(a[5]) <= 5.0
		E_SHOT:
			return a.size() == 9 and a[1] is int and a[2] is Vector3 and a[3] is Vector3 and (a[4] is float or a[4] is int) \
				and (a[5] is float or a[5] is int) and a[6] is String and (a[7] is float or a[7] is int) and a[8] is bool
		E_GEM:
			return a.size() == 4 and a[1] is int and a[2] is Vector3 and a[3] is int
		E_LOOT:
			return a.size() == 6 and a[1] is int and a[2] is Vector3 and a[3] is String and a[4] is int and a[5] is int
		E_HERO:
			return a.size() == 4 and a[1] is int and a[2] is int and HERO_SIGNALS.has(int(a[2]))
		E_BOSS:
			return a.size() == 5 and a[1] is int and a[2] is int and a[3] is String and (a[4] is float or a[4] is int)
		E_STATUS:
			return a.size() == 10 and a[1] is int and a[2] is int and a[3] is int and a[4] is int and a[5] is int \
				and a[6] is int and a[7] is int and a[8] is int and a[9] is int
		E_DECO:
			return a.size() == 5 and a[1] is int and WorldProps.valid_desc(a[2]) and a[3] is Transform3D and a[4] is bool
		E_XF:
			return a.size() == 2 and a[1] is PackedByteArray
		E_HAZARD:
			return a.size() == 11 and a[1] is int and a[2] is Vector3 and _nums(a, [3, 4, 5, 8, 9]) and a[6] is bool \
				and a[7] is Color and a[10] is String and float(a[3]) <= WorldProps.MAX_SIZE
		E_EGG:
			return a.size() == 8 and a[1] is int and a[2] is Vector3 and _nums(a, [3, 4, 5, 6]) \
				and WorldProps.valid_desc(a[7])
		E_DOWNS:
			if a.size() != 2 or not (a[1] is Array) or (a[1] as Array).size() > 8:
				return false
			for d: Variant in a[1]:
				if not (d is Dictionary and (d as Dictionary).get("slot") is int and _nums_of(d, ["seconds_left", "revive"])
						and (d as Dictionary).get("pos") is Vector3):
					return false
			return true
		E_MARKER:
			return a.size() == 7 and a[1] is int and a[2] is Vector3 and a[3] is Color and _nums(a, [4, 5]) and a[6] is bool
		E_PVP:
			return a.size() == 2 and a[1] is PackedByteArray and (a[1] as PackedByteArray).size() <= PVP_STATE_MAX
		E_PVP_EVT:
			return a.size() == 3 and a[1] is String and PVP_EVENTS.has(a[1]) and a[2] is Array \
				and pvp_args(str(PVP_EVENTS[a[1]]), a[2])
		E_TEAM:
			if a.size() != 2 or not (a[1] is Array) or (a[1] as Array).size() > 8:
				return false
			for t: Variant in a[1]:
				if not (t is Array and (t as Array).size() == 3 and t[0] is int and t[1] is int and t[2] is int
						and int(t[0]) >= 1 and int(t[0]) <= 8 and int(t[1]) >= 0 and int(t[1]) <= 999
						and int(t[2]) >= 0 and int(t[2]) <= 99):
					return false
			return true
	return false


## Paramètres d'un impact de boss : au plus FX_ARGS_MAX valeurs simples (nombres finis bornés, vecteurs, textes courts,
## booléens) ; jamais un objet ni un tableau imbriqué.
static func _fx_args(args: Array) -> bool:
	if args.size() > FX_ARGS_MAX:
		return false
	for v: Variant in args:
		if v is float or v is int:
			if not is_finite(float(v)) or absf(float(v)) > 1000.0:
				return false
		elif v is Vector3:
			if not (v as Vector3).is_finite():
				return false
		elif v is String:
			if (v as String).length() > 32:
				return false
		elif not (v is bool):
			return false
	return true


## Vrai si `args` a la forme `shape` (une lettre par argument, voir `PVP_EVENTS`). Pure.
static func pvp_args(shape: String, args: Array) -> bool:
	if args.size() != shape.length():
		return false
	for i in args.size():
		var v: Variant = args[i]
		match shape[i]:
			"s":
				if not (v is String) or (v as String).length() > PVP_TEXT_MAX:
					return false
			"i":
				if not (v is int) or absi(int(v)) > PVP_INT_MAX:
					return false
			"f":
				if not (v is float or v is int) or not is_finite(float(v)) or absf(float(v)) > PVP_NUM_MAX:
					return false
			"b":
				if not (v is bool):
					return false
			_:
				return false
	return true


static func _nums(a: Array, indices: Array) -> bool:
	for i: int in indices:
		if not (a[i] is float or a[i] is int):
			return false
	return true


static func _nums_of(d: Dictionary, keys: Array) -> bool:
	for k: String in keys:
		if not (d.get(k) is float or d.get(k) is int):
			return false
	return true


## Marque PvP d'un monstre (`ENEMY_PVP_*`) d'après ses métas posées par `wave_manager.gd > _tag_versus_enemy` ; 0 hors
## Débordement. Pure (ne lit que les métas). Exemple : envoyé par « bleu », mini-boss → 1 | 4 | 8 = 13.
static func enemy_pvp_flags(n: Object) -> int:
	if n == null or not n.has_meta("pvp_zone"):
		return 0
	var flags := ENEMY_PVP
	match str(n.get_meta("pvp_sent_by", "")):
		"rouge":
			flags |= ENEMY_PVP_BY_ROUGE
		"bleu":
			flags |= ENEMY_PVP_BY_BLEU
	if bool(n.get_meta("pvp_miniboss", false)):
		flags |= ENEMY_PVP_MINIBOSS
	return flags


## Envoyeur lu dans une marque PvP (« » : monstre des vagues). Pure.
static func enemy_pvp_sender(flags: int) -> String:
	if flags & ENEMY_PVP_BY_ROUGE:
		return "rouge"
	if flags & ENEMY_PVP_BY_BLEU:
		return "bleu"
	return ""
