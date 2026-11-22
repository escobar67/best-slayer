// Sol brûlé de Sévère (refonte des effets, 2026-11-22, Claude) : tache roussie aux bords irréguliers, semée de braises
// qui rougeoient, pulsent et refroidissent. Remplace les anneaux au sol (Sceau de braise, onde de l'attaque aérienne,
// sillage du dash). Jamais un cercle net : le bord est rongé par un bruit. Panneau posé à plat.
// Mélange alpha : le roussi assombrit le sol, les braises brillent (émission). Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 scorch_color : source_color = vec4(0.05, 0.03, 0.025, 1.0);
uniform vec4 ember_color : source_color = vec4(1.0, 0.38, 0.08, 1.0);
uniform vec4 hot_color : source_color = vec4(1.0, 0.8, 0.4, 1.0);
uniform float energy = 3.0;
// 0 → 1 : la brûlure s'étend vite, les braises s'allument, puis refroidissent et le roussi s'efface
uniform float life = 0.0;
// Intensité supplémentaire momentanée (pulsation du sceau)
uniform float pulse = 0.0;
// Le sceau tient tant qu'il est actif : `hold` = 1 bloque le refroidissement
uniform float hold = 0.0;
uniform float seed = 0.0;
uniform float opacity = 0.75;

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
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float a = atan(p.y, p.x);
	float l = mix(life, min(life, 0.4), hold);
	// Bord rongé : le rayon varie avec l'angle et un bruit, jamais un cercle propre
	float edge_n = noise(vec2(a * 2.2 + seed, seed)) * 0.6 + noise(vec2(a * 6.0 - seed, 3.0)) * 0.4;
	float reach = mix(0.35, 0.95, smoothstep(0.0, 0.2, l)) * (0.75 + 0.3 * edge_n);
	float inside = 1.0 - smoothstep(reach - 0.25, reach, r);
	float n = noise(p * 5.0 + seed) * 0.6 + noise(p * 13.0 - seed) * 0.4;
	float scorch = inside * (0.6 + 0.4 * n);
	// Braises : points chauds épars, plus denses près du centre, qui scintillent
	float specks = smoothstep(0.72, 0.9, noise(p * 18.0 + vec2(seed * 3.0, TIME * 0.6)));
	float veins = smoothstep(0.82, 0.95, 1.0 - abs(noise(p * 6.0 + seed) * 2.0 - 1.0));
	float heat = (1.0 - smoothstep(0.3, 0.9, l)) + pulse;
	float glow = (specks + veins * 0.7) * inside * heat * (0.5 + 0.5 * (1.0 - r));
	float fade = 1.0 - smoothstep(0.65, 1.0, l);
	vec3 hot = mix(ember_color.rgb, hot_color.rgb, clamp(pulse + specks * heat * 0.5, 0.0, 1.0)) * energy;
	ALBEDO = mix(scorch_color.rgb, hot, clamp(glow * 1.6, 0.0, 1.0));
	ALPHA = clamp(max(scorch * opacity * fade, glow), 0.0, 1.0);
}
