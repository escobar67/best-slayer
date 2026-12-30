extends RefCounted
## Où sont les plaques de métal encastrées dans le sol des arènes (2026-12-30) : le même tirage que le shader
## `pbr_floor.gdshader`, en entiers, pour que le bruit de pas du héros tombe juste. Logique pure, présentation seulement.
##
##   FloorInlay.is_metal(Vector2(18.0, 2.0), GameData.get_domain("arena_fonderie")["floor"])   # → vrai sur une plaque

## Le corps du sol qui porte des plaques entre dans ce groupe, avec son bloc de données en métadonnée `META`.
const GROUP := &"sol_a_plaques"
const META := &"floor_cfg"


## Tirage 0..1 de la case (ix, iz) : copie de `cell_hash` du shader (entiers 32 bits non signés).
static func cell_hash(ix: int, iz: int) -> float:
	var h := ((ix + 4096) * 374761393 + (iz + 4096) * 668265263) & 0xFFFFFFFF
	h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
	h ^= h >> 16
	return float(h & 0xFFFF) / 65535.0


## Vrai si le point `p` (x, z du monde) est sur une plaque de métal du sol décrit par `cfg` (`arena_*.json > floor`).
static func is_metal(p: Vector2, cfg: Dictionary) -> bool:
	var chance := float(cfg.get("inlay_chance", 0.0))
	if chance <= 0.0:
		return false
	var size := float(cfg.get("inlay_cell", 4.0))
	var cell := (p / size).floor()
	var c := (cell + Vector2(0.5, 0.5)) * size
	if maxf(absf(c.x), absf(c.y)) <= float(cfg.get("inlay_clear_half", 12.0)):
		return false
	var d := (p - c).abs()
	return maxf(d.x, d.y) < float(cfg.get("inlay_size", 2.4)) * 0.5 and cell_hash(int(cell.x), int(cell.y)) < chance
