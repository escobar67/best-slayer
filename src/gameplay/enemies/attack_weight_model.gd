extends RefCounted
## Poids des attaques ennemies (2026-11-26, GDD Feedback & juice « Attaques ennemies pesantes ») : logique pure.
## Pose ajoutée au modèle d'un ennemi selon sa phase d'IA : anticipation (il se ramasse et recule le buste pendant la
## préparation), frappe (il bascule d'un coup vers l'avant), récupération (il reste penché, déséquilibré, puis se
## redresse lentement). Présentation seule (ADR-0005) : les durées de phase de l'IA ne changent pas.
##
## Exemple :
##   var cfg := {"lean_back_deg": 12, "crouch_m": 0.12, "strike_lean_deg": 18}
##   AttackWeightModel.pose(Phase.WINDUP, 1.0, cfg)   # → {"lean": -12°, "crouch": 0.12} en radians / mètres

const Phase := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase


## Pose cible `{lean (rad, + = vers l'avant), crouch (m, + = plus bas), tremble (0..1)}` pour la phase `phase`
## avancée de `t` (0..1). `cfg` = réglages du type (feedback.json > enemy_weight > types > <id>, fusionnés aux défauts).
static func pose(phase: int, t: float, cfg: Dictionary) -> Dictionary:
	t = clampf(t, 0.0, 1.0)
	var back := deg_to_rad(float(cfg.get("lean_back_deg", 0.0)))
	var fwd := deg_to_rad(float(cfg.get("strike_lean_deg", 0.0)))
	var crouch := float(cfg.get("crouch_m", 0.0))
	match phase:
		Phase.WINDUP:
			# Montée lente puis armement serré en fin de préparation (ease-in : le gros du geste à la fin)
			var k := t * t
			return {"lean": -back * k, "crouch": crouch * k, "tremble": float(cfg.get("windup_tremble", 0.0)) * k}
		Phase.ACTIVE:
			return {"lean": fwd, "crouch": crouch * 0.3, "tremble": 0.0}
		Phase.RECOVER:
			# Déséquilibre tenu un instant (recover_hold, part de la récupération) puis retour en douceur
			var hold := clampf(float(cfg.get("recover_hold", 0.35)), 0.0, 0.95)
			var r := 0.0 if t <= hold else (t - hold) / (1.0 - hold)
			var k := 1.0 - (1.0 - (1.0 - r) * (1.0 - r))   # ease-out vers 0
			return {"lean": fwd * float(cfg.get("recover_lean", 0.7)) * k, "crouch": crouch * 0.3 * k, "tremble": 0.0}
	return {"lean": 0.0, "crouch": 0.0, "tremble": 0.0}


## Réglages d'un type : défauts (`enemy_weight > defaults`) recouverts par `enemy_weight > types > <id>`.
## Vide si le bloc manque (aucun poids ajouté, ancien comportement).
static func config_for(weight: Dictionary, enemy_id: String) -> Dictionary:
	if weight.is_empty() or not bool(weight.get("enabled", true)):
		return {}
	var out: Dictionary = (weight.get("defaults", {}) as Dictionary).duplicate()
	out.merge((weight.get("types", {}) as Dictionary).get(enemy_id, {}), true)
	return out


## Vitesse de lecture du clip `attack` pendant la récupération : le retour au repos est ralenti (`recover_rate`,
## 1 = inchangé) pour un geste lourd. Toujours > 0.
static func recover_rate(cfg: Dictionary) -> float:
	return clampf(float(cfg.get("recover_rate", 1.0)), 0.2, 2.0)
