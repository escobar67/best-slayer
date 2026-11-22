// Déchirure de Faille de Brèche (refonte des effets, 2026-11-22, Claude) : l'espace se fend à la verticale. Fente
// brisée au cœur presque noir (le vide de la Faille), bords violets incandescents, éclats qui crépitent. La fente
// s'ouvre d'un coup, tient, puis se referme. Panneau debout tourné vers la caméra autour de l'axe vertical.
// Mélange alpha (le cœur sombre assombrit vraiment l'image) ; les bords ont une forte valeur pour le halo.
// Cible : Forward+ et Compatibility, aucune texture lue.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 void_color : source_color = vec4(0.04, 0.0, 0.08, 1.0);
uniform vec4 edge_color : source_color = vec4(0.7, 0.39, 1.0, 1.0);
uniform vec4 hot_color : source_color = vec4(0.95, 0.85, 1.0, 1.0);
uniform float energy = 3.0;
uniform float life = 0.0;
uniform float seed = 0.0;
uniform float height = 2.2;
uniform float width = 0.9;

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
	vec3 cam_right = normalize(vec3(INV_VIEW_MATRIX[0].x, 0.0, INV_VIEW_MATRIX[0].z));
	vec3 world = MODEL_MATRIX[3].xyz + cam_right * VERTEX.x * width + vec3(0.0, 1.0, 0.0) * (VERTEX.y * 0.5 + 0.5) * height;
	MODELVIEW_MATRIX = VIEW_MATRIX;
	VERTEX = world;
}

void fragment() {
	float y = 1.0 - UV.y;
	float x = UV.x * 2.0 - 1.0;
	// Ouverture : s'ouvre vite, tient, se referme
	float open = smoothstep(0.0, 0.15, life) * (1.0 - smoothstep(0.6, 1.0, life));
	// Ligne de la fente : légère ondulation (une déchirure, pas un éclair)
	float zig = (noise(vec2(y * 3.0 + seed, 1.0)) - 0.5) * 0.22 + (noise(vec2(y * 12.0 - seed, 4.0)) - 0.5) * 0.04;
	float taper = sin(clamp(y, 0.0, 1.0) * 3.14159);
	float half_w = 0.3 * pow(taper, 0.8) * open;
	float d = abs(x - zig);
	float inside = 1.0 - smoothstep(half_w * 0.6, half_w, d);
	float rim = exp(-pow(max(d - half_w * 0.75, 0.0) * 26.0, 2.0)) * taper * open;
	// Éclats qui crépitent le long des bords
	float sparks = smoothstep(0.86, 0.98, noise(vec2(y * 30.0 + TIME * 6.0, x * 8.0 + seed))) * rim;
	float halo = exp(-pow(d * 4.0, 2.0)) * 0.35 * taper * open;
	vec3 edge = mix(edge_color.rgb, hot_color.rgb, clamp(rim * 0.6 + sparks, 0.0, 1.0)) * energy;
	vec3 col = mix(edge, void_color.rgb, inside);
	ALBEDO = col;
	ALPHA = clamp(max(inside * 0.95, max(rim, halo + sparks)), 0.0, 1.0);
}
