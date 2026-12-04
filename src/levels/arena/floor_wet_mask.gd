extends RefCounted
## Masque radial de l'humidité du sol des arènes (audit du 2026-12-04, point 15 ; bible artistique §6 : sol mat au
## centre pour que cercles et télégraphes ressortent, pas de reflet du boss au milieu de la mêlée).
## Humidité effective à la distance `r` du centre (plan XZ) :
##   mix(min(amount, center), amount, smoothstep(inner, outer, r))
## — au plus `center` au centre, la valeur pleine (`amount`) au-delà de `outer`. Même formule dans les shaders
## `arena_floor.gdshader` (Cour) et `radome/radome_asphalt.gdshader` (flaques du Radôme), uniformes `wet_center`,
## `wet_inner`, `wet_outer`. Réglages : `arena_layout.json > floor_wet_mask`, `arena_radome.json > decor_detail >
## puddles` (center, inner, outer). Sans réglage : pas de masque (humidité uniforme, comme avant).

## Masque neutre : `center` ≥ toute humidité, donc min(amount, center) = amount partout
const NEUTRAL := {"center": 1.0, "inner": 0.0, "outer": 1.0}


## Réglages du masque complétés par le masque neutre ; `outer` toujours strictement au-delà de `inner`
## (smoothstep n'est pas défini sinon). Exemple : {"center": 0.1} → {"center": 0.1, "inner": 0.0, "outer": 1.0}.
static func normalized(mask: Dictionary) -> Dictionary:
	var c := float(mask.get("center", NEUTRAL["center"]))
	var i := float(mask.get("inner", NEUTRAL["inner"]))
	var o := maxf(float(mask.get("outer", NEUTRAL["outer"])), i + 0.001)
	return {"center": c, "inner": i, "outer": o}


## Humidité effective à `radius` m du centre pour une humidité pleine `amount`.
## Exemple : at(0.0, 0.72, {"center": 0.1, "inner": 10.0, "outer": 22.0}) = 0.1 ; at(30.0, …) = 0.72.
static func at(radius: float, amount: float, mask: Dictionary) -> float:
	var m := normalized(mask)
	var t := smoothstep(float(m["inner"]), float(m["outer"]), radius)
	return lerpf(minf(amount, float(m["center"])), amount, t)


## Pousse le masque dans les uniformes `wet_center`, `wet_inner`, `wet_outer` d'un matériau de sol.
static func apply(mat: ShaderMaterial, mask: Dictionary) -> void:
	if mat == null:
		return
	var m := normalized(mask)
	mat.set_shader_parameter("wet_center", float(m["center"]))
	mat.set_shader_parameter("wet_inner", float(m["inner"]))
	mat.set_shader_parameter("wet_outer", float(m["outer"]))
