// Cicatrice de Faille au sol (boss_shatter.gd, 2026-12-10) : lueur violette qui reste sous chaque débris de
// l'Astrarique, fissures rayonnantes, pulsation lente. Quad horizontal additif, non éclairé (rendus Forward+ et
// Compatibilité). `fade` = apparition 0..1, `seed` = variation par marque.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec4 tint : source_color = vec4(0.64, 0.36, 1.0, 1.0);
uniform float energy = 1.2;
uniform float pulse_hz = 0.35;
uniform float pulse_amp = 0.25;
uniform float cracks = 0.8;
uniform float seed = 0.0;
uniform float fade = 1.0;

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
	float core = exp(-r * r * 7.0);
	float wob = noise(vec2(a * 2.5 + seed * 7.0, r * 5.0));
	float rays = pow(abs(sin(a * 4.0 + seed * 3.1 + wob * 2.4)), 22.0) * smoothstep(1.0, 0.15, r);
	float grain = noise(p * 6.0 + seed * 11.0);
	float m = core * (0.7 + 0.6 * grain) + rays * cracks * (0.4 + 0.6 * grain);
	m *= smoothstep(1.0, 0.75, r);
	float pulse = 1.0 + pulse_amp * sin(TIME * 6.2831 * pulse_hz + seed * 5.0);
	ALBEDO = tint.rgb * m * energy * pulse * fade;
}
