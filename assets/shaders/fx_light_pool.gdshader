// Flaque de lumière au sol (2026-12-10, retour de Juan David : « je ne veux plus voir ces cercles, nulle part ») :
// remplace les anneaux plats des stations, des balises et des plateaux de héros. Lueur douce qui tombe sur le sol
// comme sous une source réelle : cœur clair, décroissance sans aucun bord, contour cassé par un bruit lent qui dérive
// (on lit une lumière, jamais une forme géométrique). Disque posé au sol (QuadMesh couché, UV 0 → 1).
// Additif, sans éclairage, sans texture, sans hasard (l'animation vient du temps du shader).
// Mêmes uniformes `color` et `energy` que l'ancien fx_beacon_ring : les appelants n'ont qu'à changer de shader.
// Cible : Forward+ et Compatibilité. Coût : 3 bruits de valeur par pixel.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec4 color : source_color = vec4(1.0, 0.79, 0.24, 1.0);
uniform float energy = 1.4;
// Raideur de la décroissance (plus grand = flaque plus resserrée au centre)
uniform float falloff = 3.2;
// Part du rayon cassée par le bruit (0 = disque parfaitement rond)
uniform float breakup = 0.35;
// Vitesse de dérive du bruit (lumière qui respire, pas qui tourne)
uniform float drift = 0.12;

float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), u.x),
			mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), u.x), u.y);
}

void fragment() {
	vec2 p = (UV - 0.5) * 2.0;
	float r = length(p);
	// Contour cassé : le rayon effectif varie avec un bruit lent (deux octaves), jamais un cercle net
	float n = vnoise(p * 2.2 + vec2(TIME * drift, -TIME * drift * 0.7)) * 0.65
			+ vnoise(p * 5.1 - vec2(TIME * drift * 1.3, 0.0)) * 0.35;
	float rr = r * (1.0 + (n - 0.5) * breakup);
	float pool = exp(-rr * rr * falloff);
	// S'éteint avant le bord du quad : aucune arête visible
	pool *= 1.0 - smoothstep(0.7, 1.0, r);
	// Souffle très lent (lumière vivante)
	float breath = 0.9 + 0.1 * sin(TIME * 1.3);
	vec3 col = color.rgb * pool * energy * breath * 0.55;
	// Cœur un peu blanchi (source chaude), sans délaver la couleur réservée
	col += vec3(1.0) * pow(pool, 4.0) * energy * 0.08;
	ALBEDO = col;
	ALPHA = clamp(pool, 0.0, 1.0) * color.a;
}
