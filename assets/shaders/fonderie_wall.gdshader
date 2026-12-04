// Remparts de « La Fonderie » : pierre en appareil régulier, plus sombre en bas (suie).
shader_type spatial;
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform vec3 brick_a : source_color = vec3(0.24, 0.22, 0.24);
uniform vec3 brick_b : source_color = vec3(0.30, 0.27, 0.27);
uniform vec3 joint : source_color = vec3(0.10, 0.09, 0.10);

varying vec3 wpos;
varying vec3 wnorm;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.3, 289.1))) * 15731.743);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	// Occlusion caméra : percé autour du héros quand il est devant lui (occlusion_cutout.gdshaderinc)
	if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
			(INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) {
		discard;
	}
	float u = abs(wnorm.x) > abs(wnorm.z) ? wpos.z : wpos.x;
	vec2 uv = vec2(u / 1.2, wpos.y / 0.6);
	uv.x += step(1.0, mod(floor(uv.y), 2.0)) * 0.5;
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	vec3 col = mix(brick_a, brick_b, hash(cell));
	float line = 1.0 - step(0.05, f.x) * step(0.08, f.y);
	col = mix(col, joint, line);
	col *= mix(0.55, 1.0, smoothstep(0.0, 1.6, wpos.y));
	ALBEDO = col;
	ROUGHNESS = 0.95;
}
