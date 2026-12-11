// Cratère d'impact au sol (boss_shatter.gd, 2026-12-10, mort du Grand Recycleur : « un impact qui fait un trou par
// terre »). Quad horizontal en mélange : fond sombre et creusé au centre, bourrelet de terre claire, fissures
// rayonnantes dont la braise (`ember` × `heat`) refroidit avec le temps. Rendus Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled;

uniform vec4 ember : source_color = vec4(1.0, 0.42, 0.1, 1.0);
uniform float heat = 2.5;
uniform float seed = 0.0;
uniform vec4 pit : source_color = vec4(0.035, 0.03, 0.028, 1.0);
uniform vec4 rim : source_color = vec4(0.22, 0.2, 0.18, 1.0);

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
	float wob = noise(vec2(a * 3.0 + seed, 1.0)) * 0.18;
	float r = length(p) * (1.0 + wob);
	float grain = noise(p * 9.0 + seed * 3.0);
	// Fond : sombre au centre, s'éclaircit vers le bourrelet
	float bowl = smoothstep(0.0, 0.62, r);
	vec3 col = mix(pit.rgb, pit.rgb * 2.2, bowl) * (0.75 + 0.5 * grain);
	float lip = smoothstep(0.5, 0.66, r) * (1.0 - smoothstep(0.7, 0.95, r));
	col = mix(col, rim.rgb * (0.8 + 0.4 * grain), lip * 0.8);
	// Fissures rayonnantes, braise au fond qui refroidit
	float n = noise(vec2(a * 2.2 + seed * 5.0, r * 6.0));
	float cracks = pow(abs(sin(a * 6.0 + seed * 2.3 + n * 3.0)), 30.0) * smoothstep(0.95, 0.1, r);
	float glow = (cracks + exp(-r * r * 14.0) * 0.6) * (0.5 + 0.5 * grain);
	col += ember.rgb * glow * heat;
	ALBEDO = col;
	ALPHA = (1.0 - smoothstep(0.78, 1.0, r)) * 0.96;
}
