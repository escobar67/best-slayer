extends RefCounted
## Règle de la mesure de couverture des héros (`mesure_couverture_heros.gd`), séparée pour être testée sans rendu.
## Trois rendus de la même image figée : `h0` sans le héros ni ses effets, `m0` héros peint d'une couleur unie sans ses
## effets, `m1` héros peint avec ses effets. Silhouette = pixels où m0 diffère de h0 ; couverte = pixels de la silhouette
## où m1 diffère de m0. On compare des rendus entre eux et jamais à une couleur fixe : l'exposition et l'étalonnage de
## l'écran changent la couleur du masque (2026-12-09 : le magenta pur devenait rose et la silhouette valait 0 px).


## Écart entre deux couleurs : somme des écarts des 3 canaux (0 à 3).
static func diff(p: Color, q: Color) -> float:
	return absf(p.r - q.r) + absf(p.g - q.g) + absf(p.b - q.b)


## {"silhouette": pixels comptés, "covered": pixels couverts, "ratio": couverts / silhouette (0 sans silhouette)}.
## `step` : un pixel compté tous les `step` en x et en y. `view` (facultatif) reçoit la silhouette en cyan et la partie
## couverte en magenta. `region` (facultatif, vide = toute l'image) : seule zone lue, le cadre du héros à l'écran ;
## ailleurs, un écart vient du rendu (anticrénelage temporel, grain), jamais du héros. `hf`/`mf` (facultatifs) : la même
## paire sans les ennemis ; un pixel ne compte que s'il est aussi héros dans cette paire. Les shaders animés au TIME des
## ennemis bougent entre deux rendus même jeu en pause (2026-12-09 : silhouette 3 fois plus grande que le héros).
## `m0b` (facultatif) : un second rendu de `m0`, sans rien changer entre les deux. Un pixel où les deux diffèrent bouge
## tout seul (shader au TIME, fondu d'un ennemi translucide devant le héros, grain) : ni silhouette ni couverture, compté
## dans `unstable`. `mf1` (facultatif) : la paire `mf` sans ennemis mais effets visibles ; un pixel n'est couvert que si
## l'effet y change aussi cette image sans ennemis, c'est-à-dire si l'effet est peint sur le héros lui-même et non sur un
## ennemi translucide qui passe devant lui (lumière, liseré, fondu de l'ennemi : ce n'est pas le héros qu'on voit couvert).
## (2026-12-10, audit AAA constats 3 et 16 : « attaque après dash » 50 à 62 % selon le passage, Label3D seul 71 à 78 %.)
static func coverage(h0: Image, m0: Image, m1: Image, tol: float, step := 1, view: Image = null,
		region := Rect2i(), hf: Image = null, mf: Image = null, m0b: Image = null, mf1: Image = null) -> Dictionary:
	var sil := 0
	var cov := 0
	var unstable := 0
	var area := Rect2i(Vector2i.ZERO, m0.get_size())
	if region.has_area():
		area = area.intersection(region)
	for y in range(area.position.y, area.end.y, step):
		for x in range(area.position.x, area.end.x, step):
			if diff(m0.get_pixel(x, y), h0.get_pixel(x, y)) <= tol:
				continue
			if hf != null and mf != null and diff(mf.get_pixel(x, y), hf.get_pixel(x, y)) <= tol:
				continue
			if m0b != null and diff(m0b.get_pixel(x, y), m0.get_pixel(x, y)) > tol:
				unstable += 1
				continue
			sil += 1
			var covered := diff(m1.get_pixel(x, y), m0.get_pixel(x, y)) > tol
			if covered and mf1 != null and mf != null:
				covered = diff(mf1.get_pixel(x, y), mf.get_pixel(x, y)) > tol
			if covered:
				cov += 1
			if view != null:
				view.set_pixel(x, y, Color(1.0, 0.1, 0.9) if covered else Color(0.1, 1.0, 1.0))
	return {"silhouette": sil, "covered": cov, "unstable": unstable,
		"ratio": float(cov) / float(sil) if sil > 0 else 0.0}
