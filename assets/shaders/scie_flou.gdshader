// Flou de vitesse des scies d'épaule du Grand Recycleur (2026-12-12, « accélère encore la rotation des rouages »).
// À l'écran, une scie à 30-40 dents qui tourne vite paraît lente (effet stroboscopique : d'une image à l'autre, chaque
// dent prend presque la place de sa voisine). Un disque posé de chaque côté de la lame dessine le flou de mouvement :
// traînées en arcs de cercle qui filent dans le sens de rotation, couronne de dents brouillée, reflets dorés qui
// tournent. Son opacité monte avec la vitesse (`amount`, piloté par rouages_vivants.gd).
// Cible : Forward+ et Compatibility. Mélange alpha, non éclairé (le métal flou reprend la teinte sombre du modèle).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

// 0 = invisible (scie à l'arrêt), 1 = flou complet
uniform float amount : hint_range(0.0, 1.0) = 0.0;
// Angle de la lame (rad), écrit à chaque image : les traînées suivent la vraie rotation
uniform float angle = 0.0;
// Sens de rotation (+1 / -1)
uniform float dir = 1.0;
uniform vec4 metal : source_color = vec4(0.13, 0.11, 0.09, 1.0);
uniform vec4 shine : source_color = vec4(1.0, 0.72, 0.32, 1.0);
// Rayon intérieur de la couronne de dents (part du rayon) et éclat du bord chauffé
uniform float teeth_from = 0.82;
uniform float hot_rim = 1.4;

float hash(float n) {
	return fract(sin(n * 127.1) * 43758.5453);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	if (r > 1.0) {
		discard;
	}
	float a = atan(p.y, p.x) * dir - angle;
	// Anneaux de rayon : chacun a sa traînée (début, longueur, éclat) pour un flou irrégulier et crédible
	float ring = floor(r * 18.0);
	float h = hash(ring + 3.0);
	float arc = fract(a / 6.2831853 * (1.0 + floor(h * 3.0)) + h);
	// Traînée = tête vive qui s'efface derrière elle (sens de rotation)
	float streak = pow(1.0 - arc, 3.0) * (0.35 + 0.65 * hash(ring + 11.0));
	// Couronne de dents brouillée : bande plus opaque, plus claire, qui scintille
	float teeth = smoothstep(teeth_from - 0.04, teeth_from, r) * (1.0 - smoothstep(0.97, 1.0, r));
	// Moyeu net (pas de flou au centre, il tourne peu)
	float hub = 1.0 - smoothstep(0.12, 0.3, r);
	vec3 col = metal.rgb * (0.8 + 0.4 * teeth);
	col += shine.rgb * streak * (0.35 + 0.65 * r) * 0.9;
	col += shine.rgb * teeth * hot_rim * (0.25 + 0.75 * pow(1.0 - fract(a / 6.2831853 * 2.0), 6.0));
	ALBEDO = col;
	float edge = 1.0 - smoothstep(0.96, 1.0, r);
	ALPHA = clamp(amount * edge * (1.0 - hub) * (0.55 + 0.35 * teeth + 0.25 * streak), 0.0, 1.0);
}
