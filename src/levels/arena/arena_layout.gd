extends RefCounted
## Disposition du relief de l'arène (GDD Arène procédurale, chantier « vraie arène » du 2026-11-14).
## Logique pure : la graine et les réglages (`assets/data/arena_layout.json`) entrent, une liste d'éléments sort.
## Même graine ⇒ même disposition (CA-01). Le centre reste plat et dégagé ; chaque relief se gravit à pied (pente
## ≤ `max_slope_deg`) ou se contourne (obstacles bas). La construction (collisions, maillages) est dans
## `arena_terrain.gd`.
##
## Exemple :
##   var layout := ArenaLayout.generate(ArenaLayout.arena_seed(Rng.master_seed()), GameData.get_domain("arena_layout"))
##   var y := ArenaLayout.ground_height(layout, Vector2(3.0, -14.0))   # fond d'un bassin : négatif

const GameRng := preload("res://src/core/game_rng.gd")
const RngScript := preload("res://src/core/rng.gd")

const OCTO := "octo"
const SQUARE := "square"
## Version du générateur de relief (GDD Arène procédurale R8, CA-04) : à incrémenter dès qu'une même graine ne donne
## plus la même disposition. Vérifiée par la poignée de main réseau (`src/net/handshake.gd`, plan multijoueur E11a) :
## un invité d'un autre générateur verrait une autre arène que l'hôte.
const GEN_VERSION := 1


## Graine du relief, dérivée de la graine maître (flux « arena », ADR-0007) sans consommer le flux partagé :
## un client qui connaît la graine maître construit la même arène, et l'ordre des tirages de jeu ne change pas.
static func arena_seed(master: int) -> int:
	return RngScript.derive_stream_seed(master, "arena")


## Disposition complète : {"seed": int, "features": Array[Dictionary]}. Types d'éléments :
##   dais    {pos: Vector2, shape, top_half, height, run, steps, rot}
##   pit     {pos, radius, depth, rim}
##   plinth  {pos, size: Vector3, rot}
##   stump   {pos, radius, height, rot}
##   terrace {side: ±1, inner_edge, height, run, steps, half_length}   (fixes : est et ouest)
static func generate(seed_value: int, cfg: Dictionary) -> Dictionary:
	var rng := GameRng.new(seed_value)
	var placed: Array = []
	var features: Array = []
	var tcfg: Dictionary = cfg.get("terraces", {})
	if not tcfg.is_empty():
		for side: float in [-1.0, 1.0]:
			features.append({"kind": "terrace", "side": side, "inner_edge": float(tcfg.get("inner_edge", 26.2)),
				"height": float(tcfg.get("height", 0.8)), "steps": int(tcfg.get("steps", 4)),
				"run": int(tcfg.get("steps", 4)) * float(tcfg.get("tread", 0.42)),
				"half_length": float(tcfg.get("half_length", 21.0))})
	# Socles face à face de part et d'autre du centre (référence : deux socles bas drapés)
	var pcfg: Dictionary = cfg.get("plinths", {})
	var psize: Array = pcfg.get("size", [3.4, 0.9, 1.6])
	var size := Vector3(float(psize[0]), float(psize[1]), float(psize[2]))
	var base_angle := rng.range_f(0.0, TAU)
	for i in int(pcfg.get("count", 2)):
		var fp := Vector2(size.x, size.z).length() * 0.5
		for attempt in int(cfg.get("attempts", 60)):
			var a := base_angle + PI * i + rng.range_f(-0.35, 0.35)
			var r := rng.range_f(float(pcfg.get("radius_min", 13.5)), float(pcfg.get("radius_max", 17.0)))
			var pos := Vector2(cos(a), sin(a)) * r
			if _fits(pos, fp, placed, cfg):
				var f := {"kind": "plinth", "pos": pos, "size": size, "rot": -a + PI * 0.5 + rng.range_f(-0.2, 0.2)}
				features.append(f)
				placed.append([pos, fp])
				break
	var dcfg: Dictionary = cfg.get("daises", {})
	for i in rng.int_range(int(dcfg.get("count_min", 2)), int(dcfg.get("count_max", 3))):
		var steps := int(dcfg.get("steps", 3))
		var run := steps * float(dcfg.get("tread", 0.45))
		var top_half := rng.range_f(float(dcfg.get("top_min", 3.6)), float(dcfg.get("top_max", 5.6))) * 0.5
		var max_h := run * tan(deg_to_rad(float(cfg.get("max_slope_deg", 30.0))))
		var height := minf(rng.range_f(float(dcfg.get("height_min", 0.45)), float(dcfg.get("height_max", 0.7))), max_h)
		var shape: String = OCTO if rng.chance(0.5) else SQUARE
		var fp := (top_half + run) * (1.0 if shape == OCTO else sqrt(2.0))
		var rot := rng.range_f(0.0, PI * 0.5)
		var pos := _place(rng, fp, placed, cfg)
		if pos != Vector2.INF:
			features.append({"kind": "dais", "pos": pos, "shape": shape, "top_half": top_half, "height": height,
				"run": run, "steps": steps, "rot": rot})
			placed.append([pos, fp])
	var kcfg: Dictionary = cfg.get("pits", {})
	for i in rng.int_range(int(kcfg.get("count_min", 1)), int(kcfg.get("count_max", 2))):
		var radius := rng.range_f(float(kcfg.get("radius_min", 2.4)), float(kcfg.get("radius_max", 3.4)))
		var depth := rng.range_f(float(kcfg.get("depth_min", 0.3)), float(kcfg.get("depth_max", 0.45)))
		var rim := maxf(float(kcfg.get("rim", 1.4)), depth / tan(deg_to_rad(float(cfg.get("max_slope_deg", 30.0)))))
		var fp := radius + rim
		var pos := _place(rng, fp, placed, cfg)
		if pos != Vector2.INF:
			features.append({"kind": "pit", "pos": pos, "radius": radius, "depth": depth, "rim": rim})
			placed.append([pos, fp])
	var scfg: Dictionary = cfg.get("stumps", {})
	for i in rng.int_range(int(scfg.get("count_min", 2)), int(scfg.get("count_max", 4))):
		var radius := float(scfg.get("radius", 0.55))
		var height := rng.range_f(float(scfg.get("height_min", 0.5)), float(scfg.get("height_max", 1.1)))
		var rot := rng.range_f(0.0, TAU)
		var pos := _place(rng, radius, placed, cfg)
		if pos != Vector2.INF:
			features.append({"kind": "stump", "pos": pos, "radius": radius, "height": height, "rot": rot})
			placed.append([pos, radius])
	return {"seed": seed_value, "features": features}


## Tirage d'une position libre dans l'anneau [centre dégagé ; feature_ring_max] ; Vector2.INF si aucune.
static func _place(rng: GameRng, fp: float, placed: Array, cfg: Dictionary) -> Vector2:
	var rmin := float(cfg.get("center_clear_radius", 12.0)) + fp
	var rmax := float(cfg.get("feature_ring_max", 24.0))
	for attempt in int(cfg.get("attempts", 60)):
		var a := rng.range_f(0.0, TAU)
		var r := rng.range_f(rmin, maxf(rmin, rmax))
		var pos := Vector2(cos(a), sin(a)) * r
		if _fits(pos, fp, placed, cfg):
			return pos
	return Vector2.INF


## Vrai si un élément d'emprise `fp` (rayon) tient en `pos` : hors du centre, dans l'aire de jeu, loin des
## terrasses et à `min_gap` au moins de tout autre élément (passage pour le héros et un Tank).
static func _fits(pos: Vector2, fp: float, placed: Array, cfg: Dictionary) -> bool:
	var gap := float(cfg.get("min_gap", 3.0))
	if pos.length() - fp < float(cfg.get("center_clear_radius", 12.0)):
		return false
	var half := float(cfg.get("half_size", 30.0))
	var tcfg: Dictionary = cfg.get("terraces", {})
	var x_limit := float(tcfg.get("inner_edge", half)) - gap if not tcfg.is_empty() else half - gap
	if absf(pos.x) + fp > x_limit or absf(pos.y) + fp > half - gap:
		return false
	for other: Array in placed:
		if pos.distance_to(other[0]) < fp + float(other[1]) + gap:
			return false
	return true


## Emprise (rayon du cercle englobant, plan XZ) d'un élément.
static func footprint(f: Dictionary) -> float:
	match str(f["kind"]):
		"dais":
			return (float(f["top_half"]) + float(f["run"])) * (1.0 if f["shape"] == OCTO else sqrt(2.0))
		"pit":
			return float(f["radius"]) + float(f["rim"])
		"plinth":
			var s: Vector3 = f["size"]
			return Vector2(s.x, s.z).length() * 0.5
		"stump":
			return float(f["radius"])
	return 0.0


## Pente des rampes d'un élément en degrés (0 pour un obstacle à flancs droits).
static func slope_deg(f: Dictionary) -> float:
	match str(f["kind"]):
		"dais", "terrace":
			return rad_to_deg(atan2(float(f["height"]), float(f["run"])))
		"pit":
			return rad_to_deg(atan2(float(f["depth"]), float(f["rim"])))
	return 0.0


## Hauteur du sol (hors estrades et obstacles, qui ont leur propre collision) : 0, ou négative dans un bassin.
static func ground_height(layout: Dictionary, p: Vector2) -> float:
	var y := 0.0
	for f: Dictionary in layout.get("features", []):
		if f["kind"] != "pit":
			continue
		var d := p.distance_to(f["pos"])
		var r := float(f["radius"])
		var rim := float(f["rim"])
		if d >= r + rim:
			continue
		var depth := float(f["depth"])
		var t := clampf((d - r) / rim, 0.0, 1.0)
		y = minf(y, -depth * (1.0 - t))
	return y


## Contour d'une estrade agrandi de `offset` (0 = plateau du sommet), en coordonnées monde XZ, sens trigonométrique.
static func dais_outline(f: Dictionary, offset: float) -> PackedVector2Array:
	var pts := PackedVector2Array()
	var half := float(f["top_half"]) + offset
	var center: Vector2 = f["pos"]
	var rot := float(f["rot"])
	if f["shape"] == OCTO:
		# octogone régulier d'apothème `half`
		var r := half / cos(PI / 8.0)
		for k in 8:
			var a := rot + PI / 8.0 + k * TAU / 8.0
			pts.append(center + Vector2(cos(a), sin(a)) * r)
	else:
		for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]:
			pts.append(center + (c * half).rotated(rot))
	return pts


## Empreinte texte de la disposition (tests de déterminisme, journal).
static func signature(layout: Dictionary) -> String:
	var parts: PackedStringArray = []
	for f: Dictionary in layout.get("features", []):
		var keys := f.keys()
		keys.sort()
		var line := PackedStringArray()
		for k in keys:
			var v: Variant = f[k]
			if v is float:
				line.append("%s=%.4f" % [k, v])
			elif v is Vector2:
				line.append("%s=(%.4f,%.4f)" % [k, (v as Vector2).x, (v as Vector2).y])
			else:
				line.append("%s=%s" % [k, str(v)])
		parts.append(",".join(line))
	return "|".join(parts)
