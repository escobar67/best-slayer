// Entaille d'épée du Fantassin (refonte des effets, 2026-11-22, Claude) : croissant d'énergie turquoise qui se TRACE
// pendant le coup (la tête suit la lame), fil d'acier blanc sur le bord tranchant, corps parcouru de filets d'énergie
// qui filent vers la tête, queue qui se déchire en lambeaux. `ghost` = 1 pour la couche de traîne (plus large, plus
// douce, en retard). UV.x : 0 = queue → 1 = tête ; UV.y : 0 = bord tranchant (extérieur) → 1 = intérieur.
// Cible : Forward+ (Compatibility accepté) ; aucune texture lue, deux bruits par pixel. Additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

group_uniforms couleur;
uniform vec4 energy_color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform vec4 edge_color : source_color = vec4(0.85, 1.0, 1.0, 1.0);
uniform float energy = 2.4;
group_uniforms animation;
// 0 → 1 sur la durée de l'effet
uniform float life = 0.0;
// Part de la vie pendant laquelle la tête parcourt l'arc (le geste de la lame)
uniform float sweep_part = 0.32;
uniform float ghost = 0.0;
uniform float seed = 0.0;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void fragment() {
	float x = UV.x;
	float y = UV.y;
	// Tête : avance de 0 à 1 pendant `sweep_part`, puis reste au bout de l'arc
	float head = clamp(life / sweep_part, 0.0, 1.0) * 1.08;
	float behind = 1.0 - smoothstep(head - 0.04, head, x);
	// Proximité de la tête : la matière la plus fraîche est la plus vive
	float fresh = smoothstep(head - 0.65, head, x);
	// Filets d'énergie qui filent le long de l'arc vers la tête
	float flow = noise(vec2(x * 7.0 - life * 9.0 + seed, y * 9.0));
	float flow_fine = noise(vec2(x * 19.0 - life * 15.0 - seed, y * 31.0));
	float streaks = smoothstep(0.35, 0.85, flow) * (0.6 + 0.4 * flow_fine);
	// Queue qui se déchire : le seuil remonte vers la tête avec la vie
	float tear_n = noise(vec2(x * 11.0 + seed * 2.0, y * 6.0));
	float tear = smoothstep(life * 1.15 - 0.42, life * 1.15 - 0.2, x + tear_n * 0.28);
	// Fil d'acier : très fin, sur le bord extérieur, blanc
	float edge = exp(-y * y * 260.0) + 0.5 * exp(-y * y * 50.0);
	// Corps : épais près du bord, s'éteint vers l'intérieur
	float body = smoothstep(0.0, 0.04, y) * pow(1.0 - y, 1.6);
	// Filets parallèles (lignes de vent) qui donnent la vitesse
	float lines = smoothstep(0.82, 1.0, sin(y * 42.0 + x * 3.0) * 0.5 + 0.5) * (1.0 - y) * 0.6;
	float mask = behind * tear * (0.25 + 0.75 * fresh);
	vec3 col;
	float a;
	if (ghost > 0.5) {
		// Traîne : voile doux et large, sans fil d'acier
		a = body * (0.35 + 0.4 * streaks) * mask * (1.0 - life);
		col = energy_color.rgb;
	} else {
		a = (edge * 1.4 * fresh + body * (0.45 + 1.1 * streaks) + lines) * mask;
		col = mix(energy_color.rgb, edge_color.rgb, clamp(edge * fresh + streaks * body * 0.35, 0.0, 1.0));
	}
	ALBEDO = col * energy;
	ALPHA = clamp(a * (1.0 - life * life), 0.0, 1.0);
}
