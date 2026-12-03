extends RefCounted
## Écrasement du corps visuel d'un ennemi touché (2026-12-03, feedback local ADR-0005) — logique pure.
## Garde le volume : Y × (1 − a), X et Z × 1/√(1 − a). S'ajoute sans conflit au recul (`body.position`) et à la
## bascule (`body.rotation`) de feedback_service.gd : seule `body.scale` change. Réglages : feedback.json >
## hit_common > squash {light, heavy, in_s, back_s} (clé absente = pas d'écrasement).
##
##   var s := HitSquash.scale_for(HitSquash.amount(cfg, true))   # ≈ (1.066, 0.88, 1.066)

const MAX_AMOUNT := 0.3   # au-delà, l'écrasement casserait la silhouette


## Ampleur de l'écrasement (0..MAX_AMOUNT) d'un coup normal ou lourd (critique, renforcé, heavy_tags).
static func amount(cfg: Dictionary, heavy: bool) -> float:
	return clampf(float(cfg.get("heavy" if heavy else "light", 0.0)), 0.0, MAX_AMOUNT)


## Facteur d'échelle à volume constant pour l'ampleur `a` (0 = Vector3.ONE).
static func scale_for(a: float) -> Vector3:
	var y := 1.0 - clampf(a, 0.0, MAX_AMOUNT)
	var xz := 1.0 / sqrt(y)
	return Vector3(xz, y, xz)


## Ampleur de pic d'un nouveau coup pendant un écrasement en cours (revue 2026-12-03) : jamais moins que l'écrasement
## déjà appliqué, pour qu'une rafale (4 coups/s) ne fasse pas rebondir le corps à l'échelle de repos.
##   HitSquash.peak(0.10, 0.06) == 0.10
static func peak(current: float, hit: float) -> float:
	return clampf(maxf(current, hit), 0.0, MAX_AMOUNT)


## Point de départ (0..1, part du pic `top`) de l'aller d'un écrasement relancé : repart du facteur courant.
static func start_fraction(current: float, top: float) -> float:
	return 0.0 if top <= 0.0 else clampf(current / top, 0.0, 1.0)


## Échelle du corps : repos (`rest`, gabarit de l'ennemi) × pop d'apparition (`pop`, 0.1 → 1) × écrasement `a`.
## L'écrasement multiplie l'échelle de base au lieu de la remplacer : un coup pendant le pop ne fait pas sauter
## l'ennemi à pleine taille.
static func body_scale(rest: float, pop: float, a: float) -> Vector3:
	return scale_for(a) * rest * pop
