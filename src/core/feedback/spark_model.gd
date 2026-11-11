extends RefCounted
## Étincelles d'impact — logique pure (GDD Feedback & juice R1, R3 : effet P4, purement visuel).
## Décide combien d'étincelles sortent d'un coup, de quelle couleur et dans quelle direction.
##
## Exemple :
##   var plan := SparkModel.plan(cfg, "physique", false, "finisher", false, 1.0)
##   # → {"count": 14, "color": Color, "speed": 9.1, "life": 0.3, "size": 1.3}

## Plan d'une gerbe. `scale` vient du budget de lisibilité (1, 0,5 ou 0). `count` = 0 : ne rien afficher.
static func plan(cfg: Dictionary, type: String, crit: bool, tag: String, on_hero: bool, scale := 1.0) -> Dictionary:
	var out := {"count": 0, "color": Color.WHITE, "speed": 0.0, "life": 0.0, "size": 1.0}
	if cfg.is_empty() or scale <= 0.0:
		return out
	var mult := 1.0
	if crit:
		mult *= float(cfg.get("crit_mult", 1.6))
	if tag == "finisher":
		mult *= float(cfg.get("finisher_mult", 1.8))
	var colors: Dictionary = cfg.get("colors", {})
	var key := "hero_hurt" if on_hero else type
	out["color"] = Color(str(colors.get(key, colors.get("physique", "#FFE9C4"))))
	out["count"] = maxi(roundi(float(cfg.get("count", 7)) * mult * scale), 1)
	out["speed"] = float(cfg.get("speed", 7.0)) * sqrt(mult)
	out["life"] = float(cfg.get("life_s", 0.26))
	out["size"] = sqrt(mult)
	return out


## Direction d'éjection : prolonge le coup (de l'origine vers la cible), à plat ; vers le haut si le coup est sur place.
static func direction(origin: Vector3, target_pos: Vector3) -> Vector3:
	var d := target_pos - origin
	d.y = 0.0
	return d.normalized() if d.length() > 0.05 else Vector3.UP


## Point d'impact : au milieu du corps, sur la face tournée vers l'attaquant.
static func impact_point(target_pos: Vector3, anchor: Vector3, dir: Vector3, surface := 0.35) -> Vector3:
	var mid := target_pos.lerp(anchor, 0.45)
	return mid - Vector3(dir.x, 0.0, dir.z) * surface
