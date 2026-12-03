// Bandes de signalisation jaune et noire (cadres de porte, poteaux du portail) : usées, désaturées. UV.x le long.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform vec3 yellow : source_color = vec3(0.68, 0.55, 0.16);
uniform vec3 black : source_color = vec3(0.07, 0.07, 0.07);
uniform float stripes = 6.0;

varying vec3 wpos;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	// Occlusion caméra : percé autour du héros quand il est devant lui (occlusion_cutout.gdshaderinc)
	if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
			(INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) {
		discard;
	}
	float s = step(0.5, fract((wpos.x + wpos.y + wpos.z) * stripes * 0.25));
	vec3 col = mix(black, yellow, s);
	col = mix(col, vec3(0.3, 0.29, 0.27), smoothstep(0.55, 0.8, rd_fbm(wpos * 3.0)) * 0.6);
	ALBEDO = col;
	ROUGHNESS = 0.8;
}
