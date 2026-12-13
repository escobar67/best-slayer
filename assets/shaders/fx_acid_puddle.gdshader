// Flaque visqueuse sous la Mère-Crachat morte (boss_shatter.gd, 2026-12-10, Juan David : « ça crée une flaque
// visqueuse par terre parce que son ventre il explose un peu »). Quad horizontal éclairé : bords irréguliers qui
// s'étalent (`spread` 0..1), surface lisse et brillante, bulles qui crèvent, lueur acide faible au cœur.
shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_disabled, shadows_disabled, specular_schlick_ggx;

uniform vec4 slime : source_color = vec4(0.16, 0.26, 0.05, 1.0);
uniform vec4 glow : source_color = vec4(0.6, 1.0, 0.24, 1.0);
uniform float glow_energy = 0.6;
uniform float spread = 1.0;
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
	vec2 p = UV * 2.0 - 1.0;
	float a = atan(p.y, p.x);
	// Bord en lobes (coulures), qui avance avec `spread`
	float lobes = noise(vec2(a * 2.0 + seed, seed)) * 0.35 + noise(vec2(a * 6.0 + seed * 2.0, 3.0)) * 0.12;
	float r = length(p) / max(spread, 0.001);
	float edge = 0.62 + lobes;
	float inside = 1.0 - smoothstep(edge - 0.06, edge, r);
	if (inside <= 0.001) {
		discard;
	}
	float depth = smoothstep(edge, 0.0, r);
	float grain = noise(p * 7.0 + seed * 5.0 + TIME * 0.05);
	// Bulles : petites taches claires qui gonflent puis crèvent
	vec2 cell = floor(p * 6.0);
	vec2 local = fract(p * 6.0) - 0.5;
	float phase = fract(TIME * (0.25 + hash(cell + seed) * 0.35) + hash(cell * 1.7));
	float bubble = (1.0 - smoothstep(0.0, 0.18 * phase, length(local))) * step(0.72, hash(cell + 3.0)) * (1.0 - phase);
	ALBEDO = mix(slime.rgb * 0.55, slime.rgb, depth) * (0.85 + 0.3 * grain) + vec3(bubble) * 0.25;
	ROUGHNESS = 0.08 + 0.12 * grain;
	SPECULAR = 0.8;
	METALLIC = 0.0;
	EMISSION = glow.rgb * glow_energy * depth * depth * (0.6 + 0.4 * grain);
	ALPHA = inside * (0.75 + 0.25 * depth);
}
