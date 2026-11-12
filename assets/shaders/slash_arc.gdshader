// Trace d'un coup d'épée : fil brillant sur le bord d'attaque, corps strié d'énergie, queue qui se dissout.
// UV.x = 0 (queue) → 1 (bord d'attaque) ; UV.y = 0 (bord extérieur) → 1 (intérieur). Additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.22, 0.72, 1.0, 1.0);
uniform float life = 0.0;
uniform float seed = 0.0;
uniform float energy = 1.8;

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
	float t = UV.x;
	float v = UV.y;
	float edge = smoothstep(0.0, 0.05, v) * (1.0 - smoothstep(0.05, 0.2, v));
	float body = smoothstep(0.0, 0.08, v) * pow(1.0 - v, 1.7);
	float streaks = noise(vec2(t * 4.0 + seed, v * 22.0)) * (0.55 + 0.45 * noise(vec2(t * 13.0 - seed, v * 55.0)));
	float head = pow(t, 1.25);
	// La queue se dissout en premier, par lambeaux
	float dissolve = smoothstep(life * 1.3 - 0.3, life * 1.3, t * 0.8 + streaks * 0.35);
	float front = 1.0 - smoothstep(0.93, 1.0, t);
	float a = (edge * 2.0 + body * (0.45 + 1.3 * streaks)) * head * dissolve * (0.3 + 0.7 * front);
	ALBEDO = mix(color.rgb, vec3(1.0), clamp(edge * 1.1 + body * streaks * 0.5 * head, 0.0, 1.0)) * energy;
	ALPHA = clamp(a * color.a * (1.0 - life * life), 0.0, 1.0);
}
