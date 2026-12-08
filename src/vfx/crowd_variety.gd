extends RefCounted
## Variété des corps à l'écran (fil « Casser la monotonie », 2026-12-08) — logique pure, présentation locale
## (ADR-0005). Constat depuis la caméra de jeu : une vague qui charge marche au pas (le clip `move` repart de 0 pour
## tous au même instant), tous les ennemis meurent du même geste au même endroit, et le héros court droit comme un
## piquet, sans pencher dans ses virages ni à l'élan.
##
## Trois réglages (`feedback.json > crowd_variety`, clé `enabled` à false = ancien comportement) :
## - `loops` : décalage de phase propre à chaque ennemi à l'entrée d'une boucle (idle, move) et vitesse de lecture
##   légèrement différente d'un ennemi à l'autre (idle, move, hit, death ; JAMAIS la préparation ni le coup,
##   calés sur le télégraphe) ;
## - `death` : la dépouille se tourne vers celui qui l'a tuée, bascule en arrière plus ou moins loin, et glisse
##   dans le sens du coup (plus loin sur un coup lourd) ;
## - `hero_lean` : le corps visuel du héros penche dans le sens de son accélération (élan, freinage, virage).
##
## Aucun tirage dans le hasard de partie (`Rng`) : la variété vient d'un hachage de l'identifiant de l'instance.
## Rien ici ne touche la position simulée, les collisions, les dégâts ni le réseau.
##
##   CrowdVariety.unit(12345, 1)                    # -> valeur stable dans [0, 1)
##   CrowdVariety.rate_mult(cfg, 12345, "move")     # -> ex. 0.94 (± loops.rate_jitter)

## Clips dont la vitesse de lecture peut varier d'un ennemi à l'autre (la préparation et le coup ne varient jamais).
const RATE_CLIPS: Array[String] = ["idle", "move", "hit", "death"]
## Clips en boucle qui démarrent à une phase propre à chaque ennemi.
const LOOP_CLIPS: Array[String] = ["idle", "move"]


## Réglages `crowd_variety` de `feedback` (vide si absents ou désactivés).
static func config(feedback: Dictionary) -> Dictionary:
	var c: Variant = feedback.get("crowd_variety", {})
	if not (c is Dictionary) or not bool((c as Dictionary).get("enabled", false)):
		return {}
	return c


## Valeur pseudo-aléatoire stable dans [0, 1) pour l'instance `id` et le canal `salt` (hachage entier, sans état).
static func unit(id: int, salt: int) -> float:
	var h := (id * 73856093) ^ (salt * 19349663) ^ 0x5bd1e995
	h = (h ^ (h >> 13)) * 0x27d4eb2d
	h = h ^ (h >> 15)
	return float(h & 0xFFFFFF) / float(0x1000000)


## Valeur stable dans [-1, 1).
static func signed(id: int, salt: int) -> float:
	return unit(id, salt) * 2.0 - 1.0


## Multiplicateur de vitesse de lecture du clip `clip` pour l'instance `id` : 1 ± `loops.rate_jitter`.
## 1.0 pour la préparation, le coup et tout clip hors RATE_CLIPS (le télégraphe garde sa durée exacte).
static func rate_mult(cfg: Dictionary, id: int, clip: String) -> float:
	if cfg.is_empty() or not (clip in RATE_CLIPS):
		return 1.0
	var j := clampf(float((cfg.get("loops", {}) as Dictionary).get("rate_jitter", 0.0)), 0.0, 0.3)
	return 1.0 + signed(id, 11 + RATE_CLIPS.find(clip)) * j


## Instant (s) où une boucle `clip` de durée `length` démarre pour l'instance `id` ; 0 hors boucle ou sans réglage.
static func loop_start(cfg: Dictionary, id: int, clip: String, length: float) -> float:
	if cfg.is_empty() or not (clip in LOOP_CLIPS) or length <= 0.0:
		return 0.0
	if not bool((cfg.get("loops", {}) as Dictionary).get("phase_offset", true)):
		return 0.0
	return unit(id, 31 + LOOP_CLIPS.find(clip)) * length


## Mise en scène de la mort de l'instance `id`, frappée depuis `origin` alors qu'elle était en `at` (monde) :
## `yaw` (rad, rotation autour de Y à ajouter à la dépouille pour qu'elle fasse face au coup, plus un écart),
## `push` (direction horizontale du coup, unitaire ou nulle), `slide_m` (glissade), `tip` (bascule en arrière, rad),
## `slide_s` (durée de la glissade), `facing` (direction horizontale où regarde la dépouille, −Z local).
## `heavy` : coup critique ou lourd (glisse et bascule plus).
static func death_plan(cfg: Dictionary, id: int, at: Vector3, origin: Vector3, facing: Vector3, heavy: bool) -> Dictionary:
	var none := {"yaw": 0.0, "push": Vector3.ZERO, "slide_m": 0.0, "tip": 0.0, "slide_s": 0.0}
	var d: Dictionary = cfg.get("death", {}) if not cfg.is_empty() else {}
	if d.is_empty():
		return none
	var push := Vector3(at.x - origin.x, 0.0, at.z - origin.z)
	var face := Vector3(facing.x, 0.0, facing.z)
	var yaw := 0.0
	if push.length_squared() > 0.0001 and face.length_squared() > 0.0001:
		push = push.normalized()
		# faire face au tueur : le regard (−Z) vise −push
		yaw = wrapf(atan2(push.x, push.z) - atan2(-face.x, -face.z), -PI, PI)
	else:
		push = Vector3.ZERO
	yaw += signed(id, 41) * deg_to_rad(float(d.get("yaw_jitter_deg", 0.0)))
	var tip_min := deg_to_rad(float(d.get("tip_min_deg", 0.0)))
	var tip_max := deg_to_rad(float(d.get("tip_max_deg", 0.0)))
	var tip := lerpf(tip_min, tip_max, unit(id, 43))
	var slide := float(d.get("slide_heavy_m" if heavy else "slide_m", 0.0)) * lerpf(0.7, 1.15, unit(id, 47))
	if heavy:
		tip *= float(d.get("heavy_tip_mult", 1.0))
	if push == Vector3.ZERO:
		slide = 0.0
	return {"yaw": yaw, "push": push, "slide_m": maxf(slide, 0.0), "tip": tip,
		"slide_s": float(d.get("slide_s", 0.25))}


## Penché visé (rad) du corps du héros : `pitch` (+ = buste vers l'avant) et `roll` (+ = penche à droite),
## à partir de l'accélération horizontale `accel_local` exprimée dans le repère du corps (x = droite, z = arrière,
## comme Godot : −Z = devant) et de la vitesse `speed` (m/s). Réglages `hero_lean` : accel_k (rad par m/s²),
## run_pitch_deg (penché de course à vitesse `run_speed`), max_pitch_deg, max_roll_deg.
static func lean_target(lean: Dictionary, accel_local: Vector3, speed: float) -> Vector2:
	if lean.is_empty():
		return Vector2.ZERO
	var k := float(lean.get("accel_k", 0.0))
	var run := deg_to_rad(float(lean.get("run_pitch_deg", 0.0))) \
		* clampf(speed / maxf(float(lean.get("run_speed", 6.0)), 0.1), 0.0, 1.0)
	var max_p := deg_to_rad(float(lean.get("max_pitch_deg", 12.0)))
	var max_r := deg_to_rad(float(lean.get("max_roll_deg", 10.0)))
	var pitch := clampf(run + (-accel_local.z) * k, -max_p, max_p)
	var roll := clampf(accel_local.x * k * float(lean.get("roll_mult", 1.0)), -max_r, max_r)
	return Vector2(pitch, roll)
