// Béton des bâtiments et du muret du Radôme 12 : gris froid, joints de coffrage, coulures sombres, pied sali et
// moussu. Projection triplanaire en coordonnées du monde ; COLOR teinte chaque pièce. Mat, désaturé.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 concrete : source_color = vec3(0.43, 0.43, 0.42);
uniform vec3 dirt : source_color = vec3(0.24, 0.24, 0.22);
uniform vec3 moss : source_color = vec3(0.30, 0.33, 0.22);
uniform float joint_w = 3.0;
uniform float joint_h = 1.5;

varying vec3 wpos;
varying vec3 wnorm;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 col = concrete * COLOR.rgb;
	col *= 0.86 + 0.2 * rd_fbm(wpos * 1.3);
	if (abs(wnorm.y) < 0.6) {
		float u = abs(wnorm.x) > abs(wnorm.z) ? wpos.z : wpos.x;
		vec2 g = fract(vec2(u / joint_w, wpos.y / joint_h));
		float joint = 1.0 - step(0.012, g.x) * step(0.02, g.y);
		col *= 1.0 - 0.28 * joint;
		float streak = rd_fbm(vec3(u * 1.4, wpos.y * 0.15, 0.0));
		col = mix(col, dirt, smoothstep(0.5, 0.85, streak) * 0.6);
		col = mix(col, moss, smoothstep(1.2, 0.0, wpos.y) * 0.45 * rd_noise(wpos * 2.0));
		col *= mix(0.65, 1.0, smoothstep(0.0, 1.4, wpos.y));
	} else {
		col = mix(col, dirt, smoothstep(0.45, 0.75, rd_fbm(wpos * 0.5)) * 0.5);
	}
	ALBEDO = col;
	ROUGHNESS = 0.93;
}
