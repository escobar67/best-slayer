// Langue de flamme de Sévère (refonte des effets, 2026-11-22, Claude) : flamme verticale peinte, cœur jaune presque
// blanc, corps orange, bords rouge sombre, qui lèche vers le haut et se déchire au sommet. Panneau tourné vers la
// caméra autour de l'axe vertical (la flamme reste debout quel que soit l'angle). Additif, sans éclairage.
// `life` 0 → 1 : la flamme jaillit, culmine, puis se rétracte en braise. Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 core_color : source_color = vec4(1.0, 0.86, 0.45, 1.0);
uniform vec4 body_color : source_color = vec4(1.0, 0.42, 0.1, 1.0);
uniform vec4 edge_color : source_color = vec4(0.55, 0.08, 0.02, 1.0);
uniform float energy = 2.2;
uniform float life = 0.0;
uniform float seed = 0.0;
// Hauteur et largeur en mètres
uniform float height = 1.6;
uniform float width = 0.7;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void vertex() {
	// Panneau debout tourné vers la caméra autour de Y ; base au pied du nœud
	vec3 cam_right = normalize(vec3(INV_VIEW_MATRIX[0].x, 0.0, INV_VIEW_MATRIX[0].z));
	float grow = smoothstep(0.0, 0.18, life) * (1.0 - smoothstep(0.55, 1.0, life) * 0.6);
	vec3 world = MODEL_MATRIX[3].xyz + cam_right * VERTEX.x * width + vec3(0.0, 1.0, 0.0) * (VERTEX.y * 0.5 + 0.5) * height * grow;
	MODELVIEW_MATRIX = VIEW_MATRIX;
	VERTEX = world;
}

void fragment() {
	vec2 uv = UV;
	float y = 1.0 - uv.y;          // 0 = base, 1 = sommet
	float x = uv.x * 2.0 - 1.0;
	// Le corps ondule et monte
	float t = TIME * 3.0 + seed;
	float wobble = (noise(vec2(y * 2.5 - t, seed)) - 0.5) * 0.7 * y;
	float n = noise(vec2(x * 3.0 + seed, y * 4.0 - t * 1.4)) * 0.65 + noise(vec2(x * 7.0 - seed, y * 9.0 - t * 2.2)) * 0.35;
	// Plusieurs langues dans le même panneau : une centrale et deux latérales plus courtes, toutes déchirées
	float w = mix(0.95, 0.04, pow(y, 0.7));
	float main_t = 1.0 - smoothstep(w * 0.35, w, abs(x - wobble) + (n - 0.5) * 0.9 * y);
	float side_y = y * 1.45;
	float ws = mix(0.5, 0.02, pow(clamp(side_y, 0.0, 1.0), 0.7));
	float left_t = (1.0 - smoothstep(ws * 0.3, ws, abs(x + 0.42 - wobble * 0.6) + (n - 0.5) * 0.7 * y)) * step(side_y, 1.0);
	float right_t = (1.0 - smoothstep(ws * 0.3, ws, abs(x - 0.45 - wobble * 0.8) + (0.5 - n) * 0.7 * y)) * step(side_y, 1.0);
	float shape = max(main_t, max(left_t, right_t) * 0.85);
	// Trous de fumée dans la flamme (pas un aplat)
	shape *= smoothstep(0.15, 0.45, noise(vec2(x * 5.0 + seed, y * 6.0 - t * 2.5)) + 0.35 * (1.0 - y));
	shape *= smoothstep(0.0, 0.08, y) * (1.0 - smoothstep(0.7 + 0.25 * n, 1.0, y));
	// Fin de vie : la flamme se creuse par le bas et ne laisse que des lambeaux
	float burn = smoothstep(life * 1.1 - 0.25, life * 1.1, n * 0.6 + (1.0 - y) * 0.4 + 0.2);
	float core = smoothstep(0.45, 0.85, shape * (1.0 - y * 0.7));
	vec3 col = mix(edge_color.rgb, body_color.rgb, smoothstep(0.1, 0.5, shape));
	col = mix(col, core_color.rgb, core);
	ALBEDO = col * energy;
	// Corps translucide, cœur opaque : la flamme a de la profondeur au lieu d'un aplat jaune
	ALPHA = clamp(shape * burn * (0.35 + 0.65 * core) * (0.75 + 0.25 * n), 0.0, 1.0);
}
