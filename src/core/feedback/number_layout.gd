extends RefCounted
## Placement des chiffres de dégâts à l'écran — logique pure (chantier « voir son héros dans la mêlée », 2026-11-23 ;
## GDD Feedback & juice R2, R5). Le regroupement par cible (DamageNumberModel) ne suffit pas quand un coup touche cinq
## ennemis serrés : cinq chiffres naissent au même endroit et se recouvrent. On place donc chaque nouveau chiffre sur
## la première place libre d'une liste fixe de décalages (sur place, au-dessus, en quinconce à gauche et à droite),
## face aux rectangles occupés à cet instant (chiffres encore visibles, héros local), mesurés par l'appelant à leur
## position réelle à l'écran : la caméra peut bouger entre deux chiffres. Aucun tirage : même entrée, même placement.
##
## Exemple :
##   var off := NumberLayout.place(Vector2(800, 300), Vector2(60, 40), [Rect2(770, 280, 60, 40)], 0.0)   # -> (0, -40)

## Décalages essayés, en unités (largeur, hauteur) du chiffre : sur place, au-dessus, en quinconce, plus haut.
const SLOTS := [Vector2(0, 0), Vector2(0, -1), Vector2(-0.75, -0.5), Vector2(0.75, -0.5), Vector2(-1.1, 0),
	Vector2(1.1, 0), Vector2(-0.75, -1.5), Vector2(0.75, -1.5), Vector2(0, -2), Vector2(-1.5, -1), Vector2(1.5, -1),
	Vector2(-2.2, 0), Vector2(2.2, 0), Vector2(0, -3), Vector2(-1.5, -2.5), Vector2(1.5, -2.5), Vector2(-2.2, -2),
	Vector2(2.2, -2), Vector2(0, -4)]


## Décalage (px) à appliquer à un chiffre centré sur `anchor` (px) de taille `size` (px) pour ne recouvrir aucun des
## rectangles `occupied` (marge `gap_px` entre deux chiffres). Sans place libre : la place la moins recouverte.
## `rise_px` : montée du chiffre pendant sa vie ; tout le couloir qu'il parcourt doit être libre (sinon un chiffre posé
## sous un autre le rattrape en montant). Les rectangles occupés sont, de même, ceux du couloir qui reste à parcourir.
## `max_up_px` : les places plus hautes que cet écart au-dessus de la cible sont écartées (un chiffre trop loin ne dit
## plus à qui il appartient) ; INF = aucune limite. `max_side_px` : de même pour l'écart horizontal (audit point 35 :
## les places en quinconce comptent en largeurs de chiffre, et un critique large finissait à ~700 px de sa cible).
## La place sur la cible (0, 0) reste toujours permise : faute de place libre dans les bornes, le chiffre recouvre un
## voisin plutôt que de se décrocher.
static func place(anchor: Vector2, size: Vector2, occupied: Array[Rect2], gap_px := 4.0, rise_px := 0.0,
		max_up_px := INF, max_side_px := INF) -> Vector2:
	var best := Vector2.ZERO
	var best_cover := INF
	for s: Vector2 in SLOTS:
		var off := Vector2(s.x * size.x, s.y * size.y)
		if -off.y > max_up_px or absf(off.x) > max_side_px:
			continue
		var r := sweep(Rect2(anchor + off - size * 0.5, size), rise_px).grow(gap_px * 0.5)
		var cover := 0.0
		for o in occupied:
			cover += r.intersection(o).get_area()
		if cover <= 0.0:
			return off
		if cover < best_cover:
			best_cover = cover
			best = off
	return best


## Rectangle `r` étendu vers le haut de `rise_px` px : la zone balayée par un chiffre qui monte.
static func sweep(r: Rect2, rise_px: float) -> Rect2:
	var up := maxf(rise_px, 0.0)
	return Rect2(r.position - Vector2(0.0, up), r.size + Vector2(0.0, up))


## Rectangle (px) d'un chiffre `Label3D` à l'écran, à sa position et à son échelle du moment (largeur estimée à
## 0,6 × la hauteur par caractère, police Inter gras à chiffres de même largeur). `ppm` : pixels par mètre à sa profondeur.
static func label_rect(screen_center: Vector2, text: String, font_size: int, pixel_size: float, scale: float,
		ppm: float) -> Rect2:
	var h := float(font_size) * pixel_size * scale * ppm
	var w := h * 0.6 * float(maxi(text.length(), 1))
	return Rect2(screen_center - Vector2(w, h) * 0.5, Vector2(w, h))


## Transparence visée d'un chiffre de dégâts (`GeometryInstance3D.transparency`, 0 = opaque) : `over` s'il recouvre
## le héros à l'écran, 0 sinon. Le placement évite le héros à l'apparition, mais le héros peut ensuite dasher sous un
## chiffre ; mesuré le 2026-12-02 : un chiffre critique couvrait 62 % de Sévère (feuille de route M1, seuil 50 %).
## Exemple : over_hero_transparency(Rect2(0, 0, 40, 20), Rect2(10, 10, 30, 60), 0.8) → 0.8
static func over_hero_transparency(label: Rect2, hero: Rect2, over: float) -> float:
	if not hero.has_area() or not label.intersects(hero):
		return 0.0
	return clampf(over, 0.0, 1.0)

