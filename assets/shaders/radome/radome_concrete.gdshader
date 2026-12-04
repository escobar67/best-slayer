// Béton des bâtiments et du muret du Radôme 12 : gris froid, joints de coffrage, coulures sombres, pied sali et
// moussu. Projection triplanaire en coordonnées du monde ; COLOR teinte chaque pièce. Mat, désaturé.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;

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
	// Occlusion caméra : percé autour du héros quand il est devant lui (occlusion_cutout.gdshaderinc)
	if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
			(INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) {
		discard;
	}
	vec3 col = concrete * COLOR.rgb;
	col *= 0.86 + 0.2 * rd_fbm(wpos * 1.3);
	float tex_r = 0.93;
	if (use_tex) {
		col = rd_tri(tex_albedo, wpos, wnorm, tile).rgb * COLOR.rgb * (1.15 + 0.25 * rd_fbm(wpos * 0.4));
		tex_r = rd_tri(tex_rough, wpos, wnorm, tile).r;
		vec3 aw = abs(wnorm);
		vec2 nuv = aw.y > max(aw.x, aw.z) ? wpos.xz : (aw.x > aw.z ? wpos.zy : wpos.xy);
		// normale de détail (grain fin) mêlée à la normale de base : matière plus riche de près
		vec3 n1 = texture(tex_normal, nuv / tile).rgb * 2.0 - 1.0;
		vec3 n2 = texture(tex_normal, nuv / (tile * 0.21) + vec2(0.37)).rgb * 2.0 - 1.0;
		NORMAL_MAP = normalize(vec3(n1.xy + n2.xy * 0.6, n1.z)) * 0.5 + 0.5;
		NORMAL_MAP_DEPTH = normal_depth;
	}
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
	ROUGHNESS = tex_r;
}
