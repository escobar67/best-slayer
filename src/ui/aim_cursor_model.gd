extends RefCounted
## Curseur de visée du HUD (GDD HUD de combat R2 « réticule discret », idée retenue par Juan David le 2026-12-02) :
## logique pure, sans nœud. Le curseur se pose là où part le prochain coup du combo (direction de la caméra, portée du
## héros) et prend une forme propre à chaque héros : arc de lame (Fantassin), crochets de remparts qui se resserrent
## au finisher (Brèche), croissant lancé loin (Sévère), chevron de coup de pied (Demain-9).
## Réglages : `assets/data/hud.json > aim_cursor`.
## Exemple : `AimCursorModel.glyph("arc", false)` → liste de traits (PackedVector2Array) en pixels à 1080p.


## Formes connues ; une forme inconnue retombe sur "arc".
const SHAPES := ["arc", "brackets", "crescent", "chevron"]


## Réglages d'un héros : bloc `heroes.<id>` fusionné sur `defaults`. Héros inconnu → `defaults` seul.
## Exemple : `hero_cfg(cfg, "severe")["shape"]` → "crescent".
static func hero_cfg(cfg: Dictionary, hero_id: String) -> Dictionary:
	var out: Dictionary = (cfg.get("defaults", {}) as Dictionary).duplicate(true)
	out.merge(cfg.get("heroes", {}).get(hero_id, {}), true)
	return out


## Distance du curseur devant le héros (m) : portée × `distance_mult`, ou point de convergence au finisher quand le
## héros en a un (`finisher_at_convergence`, remparts de Brèche). Jamais sous `min_distance`.
static func distance(hcfg: Dictionary, reach: float, convergence: float, finisher: bool) -> float:
	var d := reach * float(hcfg.get("distance_mult", 1.0))
	if finisher and bool(hcfg.get("finisher_at_convergence", false)) and convergence > 0.0:
		d = convergence
	return maxf(d, float(hcfg.get("min_distance", 1.5)))


## Point visé dans le monde : `origin` (pieds du héros) + direction à plat × distance, à `height` m du sol.
static func world_point(origin: Vector3, dir: Vector3, dist: float, height: float) -> Vector3:
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.001 else Vector3.FORWARD
	return origin + flat * dist + Vector3.UP * height


## Opacité visée : discrète au repos, plus marquée quand le prochain coup est le finisher, très atténuée quand le héros
## ne peut pas frapper tout de suite (Sévère sans croissant en main : `step` < 0).
static func target_alpha(hcfg: Dictionary, step: int, finisher: bool) -> float:
	if step < 0:
		return float(hcfg.get("alpha_blocked", 0.2))
	return float(hcfg.get("alpha_finisher", 0.9)) if finisher else float(hcfg.get("alpha", 0.55))


## Taille du curseur en pixels : base × (hauteur d'écran / 1080) × taille du HUD, × `finisher_scale` au finisher.
static func pixel_scale(hcfg: Dictionary, viewport_height: float, hud_scale: float, finisher: bool) -> float:
	var s := maxf(viewport_height, 1.0) / 1080.0 * hud_scale
	return s * (float(hcfg.get("finisher_scale", 1.2)) if finisher else 1.0)


## Lissage à l'écran (amortit le tremblé de la caméra) ; un saut de plus de `snap_px` (réapparition, coupe de caméra)
## est pris d'un coup.
static func smooth(current: Vector2, target: Vector2, k: float, delta: float, snap_px: float) -> Vector2:
	if current.distance_to(target) > snap_px:
		return target
	return current.lerp(target, 1.0 - exp(-k * delta))


## Traits du glyphe, en pixels à 1080p, centrés sur le point visé, « avant » vers le haut (−Y). Un trait fermé
## (premier point = dernier) est une forme pleine (voir `is_filled`), les autres sont des lignes.
## Au finisher, chaque forme gagne un second trait ou se resserre : on lit qu'un gros coup arrive.
## Relecture DA du 2026-12-02 : un arc fin et un croissant en « sourire » se perdaient sur le décor et sur les ennemis ;
## formes pleines, asymétriques, jamais symétriques tournées vers le haut.
static func glyph(shape: String, finisher: bool) -> Array[PackedVector2Array]:
	var out: Array[PackedVector2Array] = []
	match shape if shape in SHAPES else "arc":
		"arc":
			# Lame du Fantassin : entaille en diagonale, effilée aux bouts ; finisher = double entaille parallèle
			out.append(_sliver(Vector2(-15.0, 9.0), Vector2(-5.0, -9.0), Vector2(15.0, -11.0), 5.0, Vector2.ZERO, 1.0))
			if finisher:
				out.append(_sliver(Vector2(-15.0, 9.0), Vector2(-5.0, -9.0), Vector2(15.0, -11.0), 5.0, Vector2(5.0, 7.0), 0.85))
		"brackets":
			# Remparts de Brèche : deux crochets ; au finisher ils se rapprochent (les remparts convergent)
			# (relecture DA : crochets plus hauts et plus proches, le signe le plus maigre des quatre)
			var gap := 6.0 if finisher else 10.5
			out.append(PackedVector2Array([Vector2(-gap + 5.0, -10.0), Vector2(-gap, -10.0), Vector2(-gap, 10.0), Vector2(-gap + 5.0, 10.0)]))
			out.append(PackedVector2Array([Vector2(gap - 5.0, -10.0), Vector2(gap, -10.0), Vector2(gap, 10.0), Vector2(gap - 5.0, 10.0)]))
			if finisher:
				out.append(PackedVector2Array([Vector2(-2.5, 0.0), Vector2(2.5, 0.0)]))
		"crescent":
			# Croissant de Sévère : vrai croissant de lune plein, cornes vers l'avant-droite ; finisher = second
			# croissant derrière (la volée part)
			out.append(_crescent(Vector2.ZERO, 1.0))
			if finisher:
				out.append(_crescent(Vector2(-8.0, 9.0), 0.65))
		"chevron":
			# Coup de pied de Demain-9 : chevron vif ; finisher = chevron doublé
			out.append(PackedVector2Array([Vector2(-9.0, 5.0), Vector2(0.0, -5.0), Vector2(9.0, 5.0)]))
			if finisher:
				out.append(PackedVector2Array([Vector2(-9.0, 13.0), Vector2(0.0, 3.0), Vector2(9.0, 13.0)]))
	return out


## Vrai si le trait est une forme pleine (contour fermé d'au moins trois points).
static func is_filled(stroke: PackedVector2Array) -> bool:
	return stroke.size() > 3 and stroke[0].is_equal_approx(stroke[stroke.size() - 1])


## Entaille effilée : courbe de Bézier p0 → c → p1, épaisse de `width` au milieu, nulle aux bouts ; contour fermé.
static func _sliver(p0: Vector2, c: Vector2, p1: Vector2, width: float, offset: Vector2, k: float) -> PackedVector2Array:
	var top := PackedVector2Array()
	var bottom := PackedVector2Array()
	var n := 12
	for i in n + 1:
		var t := float(i) / float(n)
		var a := p0.lerp(c, t)
		var b := c.lerp(p1, t)
		var q := a.lerp(b, t)
		var normal := (b - a).normalized().orthogonal()
		var h := width * 2.0 * t * (1.0 - t)
		top.append(offset + (q + normal * h) * k)
		bottom.append(offset + (q - normal * h) * k)
	bottom.reverse()
	var pts := top + bottom
	pts.append(top[0])
	return pts


## Croissant de lune plein : disque de rayon 11 moins un disque de rayon 9,5 décalé de 6 px vers les cornes
## (−60°, avant-droite). Contour fermé : arc extérieur par l'arrière, puis arc intérieur.
static func _crescent(offset: Vector2, k: float) -> PackedVector2Array:
	var big_r := 11.0
	var small_r := 9.5
	var dist := 6.0
	var a := deg_to_rad(-60.0)
	var u := Vector2(cos(a), sin(a))
	var x := (dist * dist + big_r * big_r - small_r * small_r) / (2.0 * dist)
	var phi := atan2(sqrt(maxf(big_r * big_r - x * x, 0.0)), x)
	var n := 14
	var pts := PackedVector2Array()
	for i in n + 1:
		var t := a + phi + (TAU - 2.0 * phi) * float(i) / float(n)
		pts.append(Vector2(cos(t), sin(t)) * big_r)
	var center := u * dist
	var t0 := (pts[n] - center).angle()
	var t1 := (pts[0] - center).angle()
	# L'arc intérieur passe par l'arrière du croissant (direction a + PI)
	while t1 > t0:
		t1 -= TAU
	if cos((t0 + t1) * 0.5 - (a + PI)) < 0.0:
		t1 += TAU
	for i in range(1, n):
		var t := lerpf(t0, t1, float(i) / float(n))
		pts.append(center + Vector2(cos(t), sin(t)) * small_r)
	pts.append(pts[0])
	for i in pts.size():
		pts[i] = offset + pts[i] * k
	return pts
