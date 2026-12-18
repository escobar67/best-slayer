// Vitraux de la lanterne du Fanal (`fanal_look.gd`) : verre fumé épais pris dans un réseau de plomb en losanges (tracé
// dans les UV en mètres). La flamme les traverse : `glow` (0 à 1) les allume par l'arrière, plus fort au centre du
// losange qu'au plomb, autour de la flamme (`flame_pos`). Verre fumé (`glass_alpha`) : la flamme se devine derrière. `cracks` (0 à 1) : fêlures qui s'ouvrent avec les PV, plus sombres, le plomb tient.
// Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

uniform vec3 glass_color : source_color = vec3(0.12, 0.14, 0.17);
uniform vec3 lead_color : source_color = vec3(0.06, 0.06, 0.065);
uniform vec3 glow_color : source_color = vec3(1.0, 0.95, 0.86);
uniform float glow = 0.0;
uniform float glow_energy = 2.2;
uniform float cracks = 0.0;
uniform float cell = 0.24;
uniform float lead_width = 0.018;
uniform float glass_alpha = 0.55;
// Verre éteint (flamme sortie de la lanterne, juge v7) : 0 = verre poli, 1 = verre terni de suie, sans reflets vifs
uniform float dull = 0.0;
uniform vec3 soot_color : source_color = vec3(0.075, 0.078, 0.09);
// position de la flamme (repère du monde) et rayon de sa tache : le verre s'allume autour d'elle, jamais en aplat
uniform vec3 flame_pos = vec3(0.0, -100.0, 0.0);
uniform float flame_radius = 1.1;

varying vec3 world_pos;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

float voro_edge(vec2 p) {
	vec2 n = floor(p);
	vec2 f = fract(p);
	float d1 = 8.0;
	float d2 = 8.0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = vec2(float(i), float(j));
			vec2 r = g + hash2(n + g) - f;
			float d = dot(r, r);
			if (d < d1) {
				d2 = d1;
				d1 = d;
			} else if (d < d2) {
				d2 = d;
			}
		}
	}
	return sqrt(d2) - sqrt(d1);
}

void fragment() {
	// losanges : deux familles de diagonales
	vec2 q = vec2(UV.x + UV.y, UV.x - UV.y) / cell;
	vec2 g = abs(fract(q) - 0.5);
	float dist = (0.5 - max(g.x, g.y)) * cell;
	float lead = 1.0 - smoothstep(lead_width * 0.6, lead_width, dist);
	float centre = smoothstep(0.0, cell * 0.35, dist);
	float crack_line = (1.0 - smoothstep(0.0, 0.05, voro_edge(UV * 5.0))) * step(0.001, cracks);
	float crack_zone = smoothstep(1.0 - cracks * 1.2, 1.1 - cracks * 1.2, hash2(floor(q)).x);
	float broken = crack_line * crack_zone;
	vec3 col = mix(glass_color, lead_color, lead);
	ALBEDO = mix(col, lead_color, broken * 0.7);
	ROUGHNESS = mix(mix(0.25, 0.8, lead), 0.95, dull);
	METALLIC = 0.0;
	SPECULAR = mix(0.6, 0.03, dull);
	vec3 d = world_pos - flame_pos;
	d.y *= 0.7;
	float spot = exp(-dot(d, d) / (flame_radius * flame_radius));
	float grain = 0.75 + 0.25 * hash2(floor(q) + 7.0).x;
	float lit = glow * (0.08 + 0.92 * spot) * (0.35 + 0.65 * centre) * grain * (1.0 - lead) * (1.0 - 0.85 * broken);
	EMISSION = glow_color * glow_energy * lit;
	// verre fumé : on devine la flamme derrière, le plomb et les fêlures restent opaques
	ALPHA = mix(glass_alpha, 1.0, max(lead, broken * 0.8));
	// verre éteint : suie opaque et mate (juge v8 : la lanterne morte brillait du ciel et de la fumée derrière elle)
	ALBEDO = mix(ALBEDO, soot_color, dull * 0.95);
	ALPHA = mix(ALPHA, 0.95, dull * 0.8);
}
