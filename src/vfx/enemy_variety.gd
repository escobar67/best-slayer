extends RefCounted
## Variété propre à chaque ennemi (audit AAA du 2026-12-09, constat 10 « clones synchronisés » ; demande de Juan David
## du 2026-12-11 : « couleurs différentes, actions différentes, frappent différemment, meurent différemment »).
## Suite du fil « Casser la monotonie » (crowd_variety.gd : phase et allure des boucles, dépouille qui fait face au
## coup), sans le dupliquer. Logique pure, présentation locale (ADR-0005) : rien ici ne touche la position simulée,
## les collisions, les dégâts, le télégraphe (durées) ni le réseau.
##
## Quatre réglages (`feedback.json > crowd_variety`, absents = ancien comportement) :
## - `looks` : 2 ou 3 variantes de matière par type (teinte désaturée multipliée à la texture, rugosité) et de
##   carrure (échelle du modèle seul), plus un léger écart de taille propre à chaque ennemi ;
## - `flinch` : réaction au coup dans le sens où il arrive (de face : le buste part en arrière ; de côté : il
##   bascule de côté), plus forte et plus lente sur un coup lourd (l'ennemi chancelle et recule d'un pas),
##   très réduite pendant la préparation et le coup pour garder le télégraphe lisible ;
## - `strike` : chaque ennemi a sa manière de frapper (droitier ou gaucher : le buste s'enroule d'un côté pendant
##   la préparation et se déroule de l'autre au coup ; armement plus ou moins profond) ;
## - `death_styles` : façon de mourir tirée par ennemi, selon le coup (coup lourd : projeté ; sinon effondré en
##   arrière, tombé en avant, ou agonie de machine qui tressaute avant de lâcher).
##
## Comme crowd_variety.gd, aucun tirage dans le hasard de partie (`Rng`) : tout vient d'un hachage de l'instance.
##
##   EnemyVariety.look(cfg, id, "tank")             # -> {"name": "rouille", "tint": Color, "scale": Vector3, ...}
##   EnemyVariety.death_style(cfg, id, true)        # -> "projete"

const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")

## Façons de mourir connues (enemy_animator.gd > _stage_death).
const DEATH_STYLES: Array[String] = ["chute", "avant", "projete", "agonie"]


## Variante d'aspect de l'instance `id` du type `type` : `name`, `tint` (multiplie la couleur des matériaux du
## modèle ; peut dépasser 1 avec `bright`), `roughness_add`, `scale` (échelle du modèle : carrure de la variante × taille propre). Neutre si le
## type n'a pas de variantes.
static func look(cfg: Dictionary, id: int, type: String) -> Dictionary:
	var neutral := {"name": "", "tint": Color.WHITE, "roughness_add": 0.0, "scale": Vector3.ONE}
	var looks: Dictionary = cfg.get("looks", {}) if not cfg.is_empty() else {}
	if looks.is_empty() or not bool(looks.get("enabled", true)):
		return neutral
	var list: Array = (looks.get("types", {}) as Dictionary).get(type, [])
	if list.is_empty():
		return neutral
	var v: Dictionary = list[mini(int(CrowdVariety.unit(id, 61) * list.size()), list.size() - 1)]
	var build: Array = v.get("build", [1.0, 1.0])
	var size_j := clampf(float(looks.get("size_jitter", 0.0)), 0.0, 0.12)
	var size := 1.0 + CrowdVariety.signed(id, 67) * size_j
	var wide := float(build[0]) if build.size() > 0 else 1.0
	var tall := float(build[1]) if build.size() > 1 else 1.0
	# `bright` > 1 éclaircit une texture sombre (la teinte seule ne peut que l'assombrir)
	var tint := Color(str(v.get("tint", "#FFFFFF")))
	var bright := clampf(float(v.get("bright", 1.0)), 0.5, 1.8)
	tint = Color(tint.r * bright, tint.g * bright, tint.b * bright, 1.0)
	return {"name": str(v.get("id", "")), "tint": tint,
		"roughness_add": float(v.get("roughness_add", 0.0)),
		"scale": Vector3(wide, tall, wide) * size}


## Coup reçu : élan angulaire (rad/s) à donner au corps visuel et recul (m), d'après la direction du coup
## `push_local` (du frappeur vers l'ennemi, dans le repère du modèle : −Z = devant, +X = droite), un coup lourd
## `heavy`, et `telegraph` vrai pendant la préparation ou le coup (réaction très atténuée).
## Renvoie `spin` (Vector2 : x = tangage, + = buste vers l'arrière ; y = roulis, + = bascule vers la gauche),
## `step` (Vector3 local, recul visuel) et `soft` (vrai : ressort plus lent, l'ennemi chancelle).
static func flinch_kick(cfg: Dictionary, push_local: Vector3, heavy: bool, telegraph: bool) -> Dictionary:
	var f: Dictionary = cfg.get("flinch", {}) if not cfg.is_empty() else {}
	var none := {"spin": Vector2.ZERO, "step": Vector3.ZERO, "soft": false}
	if f.is_empty() or not bool(f.get("enabled", true)):
		return none
	var p := Vector3(push_local.x, 0.0, push_local.z)
	if p.length_squared() < 0.0001:
		p = Vector3(0.0, 0.0, 1.0)   # coup sans origine connue : de face
	p = p.normalized()
	var kick := float(f.get("heavy_kick" if heavy else "kick", 0.0))
	if telegraph:
		kick *= float(f.get("telegraph_mult", 0.25))
	# rotation.x > 0 : le haut du corps part vers +Z (l'arrière) ; rotation.z > 0 : il part vers −X (la gauche)
	var spin := Vector2(p.z, -p.x) * kick
	var step := Vector3.ZERO
	if heavy and not telegraph:
		step = p * float(f.get("heavy_step_m", 0.0))
	return {"spin": spin, "step": step, "soft": heavy and not telegraph}


## Un pas du ressort amorti qui ramène l'angle `x` (rad, Vector2) au repos : renvoie [angle, vitesse] après `delta`.
## `soft` : ressort du coup lourd (plus lent, l'ennemi chancelle plus longtemps). Angle borné à `max_deg`.
static func flinch_step(cfg: Dictionary, x: Vector2, v: Vector2, delta: float, soft: bool) -> Array:
	var f: Dictionary = cfg.get("flinch", {}) if not cfg.is_empty() else {}
	var k := float(f.get("heavy_stiffness" if soft else "stiffness", 160.0))
	var zeta := float(f.get("damping", 0.45))
	var c := 2.0 * sqrt(maxf(k, 0.0)) * zeta
	# Euler semi-implicite en sous-pas : stable même à 30 i/s
	var steps := maxi(1, ceili(delta / (1.0 / 120.0)))
	var h := delta / float(steps)
	for i in steps:
		v += (-k * x - c * v) * h
		x += v * h
	var lim := deg_to_rad(float(f.get("max_deg", 40.0)))
	x = Vector2(clampf(x.x, -lim, lim), clampf(x.y, -lim, lim))
	return [x, v]


## Manière de frapper de l'instance `id` : `side` (+1 droitier, −1 gaucher), `twist` (rad : enroulement du buste en
## fin de préparation, déroulé de l'autre côté au coup) et `depth` (multiplie l'armement : penché et accroupi).
static func strike_style(cfg: Dictionary, id: int) -> Dictionary:
	var s: Dictionary = cfg.get("strike", {}) if not cfg.is_empty() else {}
	if s.is_empty() or not bool(s.get("enabled", true)):
		return {"side": 1.0, "twist": 0.0, "depth": 1.0}
	var tw: Array = s.get("twist_deg", [0.0, 0.0])
	var dp: Array = s.get("depth", [1.0, 1.0])
	return {"side": 1.0 if CrowdVariety.unit(id, 71) < 0.5 else -1.0,
		"twist": deg_to_rad(lerpf(float(tw[0]), float(tw[1]), CrowdVariety.unit(id, 73))),
		"depth": lerpf(float(dp[0]), float(dp[1]), CrowdVariety.unit(id, 79))}


## Lacet (rad) du buste pour la manière de frapper `style`, dans la phase `phase` (enemy_phases.gd) avancée de `t`
## (0 → 1) : enroulement progressif pendant la préparation, déroulé au-delà du centre au coup, retour au repos.
## `phase_windup`, `phase_active`, `phase_recover` : valeurs des phases (pour rester une fonction pure).
static func strike_yaw(style: Dictionary, cfg: Dictionary, phase: int, t: float,
		phase_windup: int, phase_active: int, phase_recover: int) -> float:
	var tw := float(style.get("twist", 0.0)) * float(style.get("side", 1.0))
	if tw == 0.0:
		return 0.0
	var s: Dictionary = cfg.get("strike", {})
	var follow := float(s.get("follow_through", 0.6))
	t = clampf(t, 0.0, 1.0)
	if phase == phase_windup:
		return tw * t * t
	if phase == phase_active:
		return -tw * follow
	if phase == phase_recover:
		return -tw * follow * (1.0 - t)
	return 0.0


## Façon de mourir de l'instance `id` (une de DEATH_STYLES), tirée dans `death_styles > heavy` (coup lourd) ou
## `death_styles > normal` (poids relatifs). "chute" si rien n'est réglé (ancien comportement).
static func death_style(cfg: Dictionary, id: int, heavy: bool) -> String:
	var d: Dictionary = cfg.get("death_styles", {}) if not cfg.is_empty() else {}
	if d.is_empty() or not bool(d.get("enabled", true)):
		return "chute"
	var weights: Dictionary = d.get("heavy" if heavy else "normal", {})
	var total := 0.0
	for k: String in weights:
		if k in DEATH_STYLES:
			total += maxf(float(weights[k]), 0.0)
	if total <= 0.0:
		return "chute"
	var r := CrowdVariety.unit(id, 83) * total
	for k: String in DEATH_STYLES:   # ordre fixe : le tirage ne dépend pas de l'ordre des clés du JSON
		if not weights.has(k):
			continue
		r -= maxf(float(weights[k]), 0.0)
		if r < 0.0:
			return k
	return "chute"


## Réglages de la façon de mourir `style` (`death_styles > styles > <style>`), vides si absents.
static func death_params(cfg: Dictionary, style: String) -> Dictionary:
	var d: Dictionary = cfg.get("death_styles", {}) if not cfg.is_empty() else {}
	return (d.get("styles", {}) as Dictionary).get(style, {})
