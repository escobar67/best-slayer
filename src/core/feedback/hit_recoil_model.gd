extends RefCounted
## Recul visuel d'un ennemi touché (impact commun du 2026-11-26, GDD Feedback & juice « Impact commun ») : logique pure.
## Le corps visuel recule de quelques centimètres dans le sens du coup puis revient ; la position simulée, la
## collision et le recul de gameplay (`knockback`) ne changent pas (ADR-0005).
##
## Exemple :
##   HitRecoilModel.offset({"light": 0.07, "heavy": 0.14, "area": 0.05}, Vector3(0, 0, 2), Vector3.ZERO, false, false)
##   # → Vector3(0, 0, -0.07) : 7 cm vers l'arrière de la cible, à l'opposé de l'attaquant
## `lift` ajoute un petit sursaut vertical (part du recul) : la caméra est derrière le héros, donc un recul « vers
## l'arrière » est surtout en profondeur et se voit à peine à l'écran (mesuré le 2026-11-26 : 0,7 px pour 5 cm).


## Recul à appliquer au corps (mètres, repère du monde ; à plat sauf le sursaut `lift`). `heavy` = critique ou coup lourd, `area` = coup de
## zone (prioritaire : une explosion pousse moins net qu'une lame). `elite` multiplie par `elite_mult` (gabarit plus
## lourd). Vector3.ZERO si la cible est sur l'origine du coup ou si la clé manque.
static func offset(cfg: Dictionary, origin: Vector3, target_pos: Vector3, heavy: bool, area: bool,
		elite := false) -> Vector3:
	var d := target_pos - origin
	d.y = 0.0
	if cfg.is_empty() or d.length() < 0.05:
		return Vector3.ZERO
	var amount := float(cfg.get("area" if area else ("heavy" if heavy else "light"), 0.0))
	if elite:
		amount *= float(cfg.get("elite_mult", 0.5))
	amount = clampf(amount, 0.0, float(cfg.get("max_m", 0.25)))
	return d.normalized() * amount + Vector3.UP * amount * float(cfg.get("lift", 0.0))


## Priorité de lisibilité de la particule commune (feedback.json > hit_common > particle_priority : "P3" ou "P4").
## P4 par défaut : sans `hit_common`, les étincelles gardent leur ancienne priorité.
static func particle_priority(cfg: Dictionary) -> int:
	return 3 if str(cfg.get("particle_priority", "P4")) == "P3" else 4
