// Langues de la flamme du Fanal (`fanal_look.gd`, juge extérieur v9 du 2026-12-18 : « un tube de néon, pas une flamme »).
// Panneau tourné vers la caméra autour de l'axe vertical : goutte large au pied, langues qui se détachent en montant,
// balayées par deux bruits qui montent ; cœur pâle chaud, bord froid, pointe grise (jamais l'orange du feu de gameplay).
// `strength` (0 à 1) suit les PV, `gutter` (0 à 1) fait vaciller et coucher la flamme. Additive, sans ombre.
// Cible : Forward+, Mobile, Compatibilité. Coût : 2 bruits fbm (3 octaves) par pixel, aucune texture.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

uniform vec3 core_color : source_color = vec3(0.95, 0.9, 0.8);
uniform vec3 edge_color : source_color = vec3(0.75, 0.8, 0.88);
uniform vec3 tip_color : source_color = vec3(0.45, 0.48, 0.55);
uniform float strength = 1.0;
uniform float gutter = 0.0;
uniform float energy = 1.6;
uniform float speed = 1.3;
// Demi-largeur de la goutte au plus large (part du panneau) et part de la hauteur où les langues se détachent
uniform float body_width = 0.3;
uniform float tongue_start = 0.35;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

// Bruit fractal à 3 octaves (0 à 1)
float fbm(vec2 p) {
	return vnoise(p) * 0.55 + vnoise(p * 2.03 + 7.1) * 0.3 + vnoise(p * 4.1 + 3.7) * 0.15;
}

void vertex() {
	// panneau vertical toujours face à la caméra (axe Y), à l'échelle du nœud
	vec3 up = vec3(0.0, 1.0, 0.0);
	vec3 side = normalize(cross(up, INV_VIEW_MATRIX[2].xyz));
	vec3 front = normalize(cross(side, up));
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(side * length(MODEL_MATRIX[0].xyz), 0.0),
		vec4(up * length(MODEL_MATRIX[1].xyz), 0.0), vec4(front * length(MODEL_MATRIX[2].xyz), 0.0), MODEL_MATRIX[3]);
}

void fragment() {
	vec2 p = vec2(UV.x - 0.5, 1.0 - UV.y);   // x centré, y = 0 au pied, 1 en haut
	float y = clamp(p.y, 0.0, 1.0);
	float t = TIME * speed;
	float n = fbm(vec2(p.x * 3.2, y * 2.4 - t * 1.7));
	float n2 = fbm(vec2(p.x * 6.5 + 3.1, y * 4.2 - t * 2.8));
	// balancement d'ensemble, plus fort quand la flamme vacille ; il croît avec la hauteur
	float sway = (vnoise(vec2(t * 0.8, 4.2)) - 0.5) * (0.12 + 0.45 * gutter) * y * y;
	float x = p.x + (n - 0.5) * 0.32 * y + sway;
	// goutte : ronde au pied, effilée en haut
	float w = body_width * pow(clamp(y * 4.0, 0.0, 1.0), 0.5) * pow(1.0 - y, 0.85) * mix(1.0, 0.7, gutter);
	w += (n2 - 0.5) * 0.08 * y;
	float d = abs(x) / max(w, 0.002);
	float body = 1.0 - smoothstep(0.45, 1.0, d);
	// langues : au-dessus de `tongue_start`, le bruit découpe la goutte en flammèches qui se détachent
	float cut = smoothstep(tongue_start, 1.0, y);
	body *= smoothstep(cut * 0.9 - 0.05, cut * 0.9 + 0.15, n * 0.7 + n2 * 0.5);
	// couleur : cœur pâle au centre bas, bord froid, pointe grise ; plus pâle et plus courte quand les PV baissent
	vec3 col = mix(edge_color, core_color, (1.0 - smoothstep(0.0, 0.8, d)) * (1.0 - y * 0.8));
	col = mix(col, tip_color, smoothstep(0.55, 1.0, y));
	float a = clamp(body * strength * (1.0 - smoothstep(0.82, 1.0, y)), 0.0, 1.0);
	ALBEDO = col * energy * a;
	ALPHA = a;
}
