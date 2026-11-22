// Bouffée de poussière et de limaille (refonte des effets, 2026-11-22, Claude) : nuage doux face caméra, bord
// effiloché par un bruit, qui gonfle et se dissipe. Donne du poids aux coups au sol (finisher, ultime, dash).
// Mélange alpha, éclairé par la scène (la lune et les lumières d'impact le sculptent). Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, shadows_disabled, diffuse_lambert_wrap, specular_disabled;

uniform vec4 tint : source_color = vec4(0.42, 0.44, 0.5, 1.0);
// Lueur de la couleur du héros au cœur du nuage au tout début (0 = aucune)
uniform vec4 glow_color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform float glow = 0.0;
uniform float life = 0.0;
uniform float size = 1.0;
uniform float seed = 0.0;
uniform float opacity = 0.55;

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
	// Face caméra ; le nuage gonfle avec la vie
	float s = size * mix(0.45, 1.0, 1.0 - pow(1.0 - life, 2.0));
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1], INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
	VERTEX = vec3(VERTEX.xy * s, 0.0);
	NORMAL = vec3(0.0, 0.0, 1.0);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float n = noise(p * 3.0 + vec2(seed, life * 1.5)) * 0.6 + noise(p * 7.0 - vec2(life * 2.0, seed)) * 0.4;
	float puff = 1.0 - smoothstep(0.35, 1.0, r + (n - 0.5) * 0.5);
	float a = puff * opacity * (1.0 - smoothstep(0.3, 1.0, life)) * smoothstep(0.0, 0.08, life);
	float g = glow * (1.0 - smoothstep(0.0, 0.35, life)) * (1.0 - smoothstep(0.0, 0.7, r));
	ALBEDO = tint.rgb * (0.75 + 0.5 * n);
	EMISSION = glow_color.rgb * g * 1.2;
	ALPHA = clamp(a, 0.0, 1.0);
}
