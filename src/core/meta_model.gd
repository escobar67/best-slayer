extends RefCounted
## Méta-progression — logique pure (GDD design/gdd/meta-progression.md, ADR-0008, ADR-0009).
## Aucune puissance : ce modèle ne produit que des points de maîtrise (PM), un rang, des objectifs accomplis et
## des déblocages de variété (héros, titres). Il ne lit ni n'écrit aucun fichier : `cfg` est le domaine `meta`
## de GameData (assets/data/meta.json), `profile` le dictionnaire du profil.
##
## Exemple :
##   var cfg := GameData.get_domain("meta")
##   MetaModel.match_pm("won", 70, cfg)        # → {"raw": 100, "gained": 100, "capped": false}
##   MetaModel.rank_for(300, cfg)              # → 2  (100 × 2^1,5 = 283)

const DEFAULT_PM_MAX := 120
const DEFAULT_RANK_BASE := 100.0
const DEFAULT_RANK_EXPONENT := 1.5
const DEFAULT_RANK_MAX := 50


# --- F1 : points de maîtrise d'une partie --------------------------------------------------------

## F1 — `PM = min(pm_max, objectifs + bonus de victoire)`. `objectives_pm` = somme des valeurs des objectifs
## actifs atteints. Une partie abandonnée rapporte 0 PM ; une défaite ne reçoit pas le bonus de victoire.
## Renvoie {"raw": int, "gained": int, "capped": bool, "victory_bonus": int}.
## Exemple : `match_pm("won", 200, {"pm_max": 120, "victory_bonus": 30})` → gained 120, capped true.
static func match_pm(result: String, objectives_pm: int, cfg: Dictionary) -> Dictionary:
	if result == "abandoned":
		return {"raw": 0, "gained": 0, "capped": false, "victory_bonus": 0}
	var bonus := maxi(int(cfg.get("victory_bonus", 0)), 0) if result == "won" else 0
	var raw := maxi(objectives_pm, 0) + bonus
	var cap := maxi(int(cfg.get("pm_max", DEFAULT_PM_MAX)), 0)
	return {"raw": raw, "gained": mini(raw, cap), "capped": raw > cap, "victory_bonus": bonus}


# --- F2 : rang de maîtrise -----------------------------------------------------------------------

## Rang maximal (meta.json > rank.max).
static func rank_max(cfg: Dictionary) -> int:
	return maxi(int(_rank_cfg(cfg).get("max", DEFAULT_RANK_MAX)), 0)


## F2 — PM cumulés nécessaires pour atteindre `rank` : `base × rank^exponent`, arrondi. Rang 0 = 0 PM.
## Exemple : `rank_threshold(4, cfg)` → 800.
static func rank_threshold(rank: int, cfg: Dictionary) -> int:
	if rank <= 0:
		return 0
	var r := _rank_cfg(cfg)
	return roundi(float(r.get("base", DEFAULT_RANK_BASE)) * pow(float(rank), float(r.get("exponent", DEFAULT_RANK_EXPONENT))))


## Rang atteint avec `pm_total` PM cumulés : le plus grand rang dont le palier est atteint, borné à `rank.max`.
## Monotone : plus de PM ne donne jamais un rang plus bas.
static func rank_for(pm_total: int, cfg: Dictionary) -> int:
	var rank := 0
	var top := rank_max(cfg)
	while rank < top and rank_threshold(rank + 1, cfg) <= pm_total:
		rank += 1
	return rank


## Avancement vers le rang suivant : {"rank", "floor", "next", "ratio"} ; `ratio` vaut 1 au rang maximal.
static func rank_progress(pm_total: int, cfg: Dictionary) -> Dictionary:
	var rank := rank_for(pm_total, cfg)
	var floor_pm := rank_threshold(rank, cfg)
	if rank >= rank_max(cfg):
		return {"rank": rank, "floor": floor_pm, "next": floor_pm, "ratio": 1.0}
	var next_pm := rank_threshold(rank + 1, cfg)
	var span := maxi(next_pm - floor_pm, 1)
	return {"rank": rank, "floor": floor_pm, "next": next_pm, "ratio": clampf(float(pm_total - floor_pm) / span, 0.0, 1.0)}


static func _rank_cfg(cfg: Dictionary) -> Dictionary:
	var r: Variant = cfg.get("rank", {})
	return r if typeof(r) == TYPE_DICTIONARY else {}
