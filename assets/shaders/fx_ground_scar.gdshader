shader_type spatial;
// Trace de combat dans la dalle (2026-12-30, idée 4 des réels) : une entaille SOMBRE et mate, creusée d'un seul trait
// dans le sens du coup. Aucune lumière, aucune ramification (règles « ni cercle, ni éclair en racine au sol »).
// UV.x en travers, UV.y le long (0 = départ) ; `size_m` = largeur et longueur du quad en mètres.
render_mode blend_mix, depth_draw_never, cull_disabled, shadows_disabled;

uniform vec2 size_m = vec2(0.6, 2.4);
uniform float cut_w = 0.09;          // demi-largeur la plus grande de l'entaille (m)
uniform float reach : hint_range(0.0, 1.0) = 1.0;   // l'entaille s'ouvre du départ vers le bout
uniform float fade : hint_range(0.0, 1.0) = 1.0;
uniform float seed = 0.0;
uniform float char_k : hint_range(0.0, 1.0) = 0.25;   // terre noircie autour (0 = pierre seule)
uniform vec3 deep : source_color = vec3(0.035, 0.035, 0.04);
uniform vec3 stone : source_color = vec3(0.50, 0.49, 0.47);

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}

void fragment() {
	float x = (UV.x - 0.5) * size_m.x;
	float z = UV.y * size_m.y;
	float t = UV.y;
	// Profil d'un coup de lame : entrée franche, ventre au premier tiers, sortie très fine
	float body = smoothstep(0.0, 0.1, t) * pow(max(1.0 - t, 0.0), 0.75) * 1.35;
	body *= smoothstep(reach + 0.02, reach - 0.06, t);
	// Bord cassé par éclats de pierre, pas ondulé
	float chip = noise(vec2(z * 7.0, seed)) * 4.0;
	chip = (floor(chip) + smoothstep(0.35, 0.65, fract(chip))) / 4.0;
	float w = cut_w * body * (0.62 + 0.55 * chip);
	float wander = (noise(vec2(z * 1.7, seed + 4.0)) - 0.5) * 0.05 * smoothstep(0.0, 0.3, t);
	float side = x - wander;
	float d = abs(side);
	float inside = smoothstep(w * 1.12, w * 0.55, d) * step(0.002, w);
	// Lèvre écaillée : la pierre fraîchement cassée est plus claire que la dalle, surtout d'un côté. C'est elle qui rend
	// l'entaille lisible sur un sol déjà presque noir
	float lip_w = 0.075 * body * (0.4 + noise(vec2(z * 11.0, seed + 9.0)));
	float lip = smoothstep(w + lip_w, w, d) * (1.0 - inside) * step(0.002, w);
	// Éclats arrachés tout près de l'entaille
	float fleck = smoothstep(0.72, 0.8, noise(vec2(x * 34.0, z * 27.0) + seed * 3.0)) * smoothstep(w + 0.18, w + 0.02, d) * body;
	// Poussière sombre qui adoucit le contact avec la dalle
	float soot = smoothstep(cut_w * 2.6 * max(body, 0.001), 0.0, d) * body * char_k * (0.55 + 0.45 * noise(vec2(x, z) * 6.0 + seed));

	vec3 col = deep;
	float a = soot * 0.8;
	float worn = 0.55 + 0.45 * noise(vec2(x * 40.0, z * 34.0) + seed);
	col = mix(col, stone * worn * (0.6 + 0.4 * step(0.0, side)), max(lip, fleck));
	a = max(a, lip * 0.75);
	a = max(a, fleck * 0.5);
	float depth = clamp(1.0 - d / max(w, 0.001), 0.0, 1.0);
	// Creux : fond noir, une paroi qui prend le jour, l'autre dans l'ombre ; sans elles, l'entaille lit comme un trou découpé
	float strata = 0.6 + 0.4 * noise(vec2(z * 26.0, side * 60.0) + seed * 2.0);
	float wall = pow(1.0 - depth, 1.4) * mix(0.62, 0.16, step(0.0, side)) * strata;
	col = mix(col, mix(deep * mix(1.5, 0.5, depth), stone, wall), inside);
	a = max(a, inside * 0.9);
	ALBEDO = col;
	// Parois : la normale penche vers le fond, la lumière rasante dessine le creux
	NORMAL = normalize(NORMAL + TANGENT * -sign(side) * inside * (1.0 - depth) * 0.9);
	ROUGHNESS = 0.95;
	SPECULAR = 0.12;
	ALPHA = clamp(a, 0.0, 1.0) * fade;
}
