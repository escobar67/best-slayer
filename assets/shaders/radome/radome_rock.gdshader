// Rochers et montagnes du Radôme 12 : roche gris-bleu, lichen, neige sur les faces tournées vers le ciel (et au-dessus
// de snow_line pour les montagnes). Coordonnées du monde.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;

uniform vec3 rock : source_color = vec3(0.27, 0.28, 0.3);
uniform vec3 rock_b : source_color = vec3(0.18, 0.19, 0.21);
uniform vec3 lichen : source_color = vec3(0.42, 0.40, 0.26);
uniform vec3 snow : source_color = vec3(0.88, 0.9, 0.94);
uniform float snow_line = 1e6;
uniform float snow_slope = 0.75;
uniform float scale = 1.0;
uniform float moss_amount = 0.0;   // mousse sur les faces tournées vers le ciel (rochers du premier plan)
uniform float frost_amount = 0.0;  // givre en poudre dans les creux et sur les arêtes hautes
uniform vec3 moss : source_color = vec3(0.34, 0.36, 0.26);
uniform vec3 moss_dry : source_color = vec3(0.48, 0.45, 0.34);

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
	vec3 p = wpos / scale;
	vec3 col = mix(rock, rock_b, rd_fbm(p * 0.8));
	float tex_r = 0.9;
	if (use_tex) {
		col = rd_tri(tex_albedo, wpos, wnorm, tile).rgb * (0.85 + 0.3 * rd_fbm(p * 0.8));
		tex_r = rd_tri(tex_rough, wpos, wnorm, tile).r;
		vec3 aw = abs(wnorm);
		vec2 nuv = aw.y > max(aw.x, aw.z) ? wpos.xz : (aw.x > aw.z ? wpos.zy : wpos.xy);
		NORMAL_MAP = texture(tex_normal, nuv / tile).rgb;
		NORMAL_MAP_DEPTH = normal_depth;
	}
	col = mix(col, lichen, smoothstep(0.6, 0.8, rd_fbm(p * 1.5 + vec3(3.0))) * 0.5);
	if (moss_amount > 0.0) {
		float upf = smoothstep(0.2, 0.75, wnorm.y);
		float mn = rd_fbm(wpos * 2.2 + vec3(7.0));
		float m = upf * smoothstep(0.42, 0.58, mn + upf * 0.25) * moss_amount;
		vec3 mc = mix(moss, moss_dry, smoothstep(0.4, 0.7, rd_fbm(wpos * 6.0)));
		col = mix(col, mc * (0.8 + 0.4 * rd_noise(wpos * 25.0)), m);
		float fr = smoothstep(0.62, 0.75, rd_fbm(wpos * 4.5 + vec3(2.0))) * frost_amount * (0.4 + 0.6 * upf);
		col = mix(col, vec3(0.8, 0.83, 0.88), fr);
	}
	float up = smoothstep(snow_slope - 0.1, snow_slope + 0.1, wnorm.y);
	float high = smoothstep(snow_line - 6.0, snow_line + 6.0, wpos.y + (rd_fbm(p * 0.3) - 0.5) * 30.0);
	float s = clamp(max(up * smoothstep(0.3, 0.5, rd_fbm(p * 0.7)), high * (0.75 + 0.25 * up)), 0.0, 1.0);
	col = mix(col, snow, s);
	ALBEDO = col;
	ROUGHNESS = mix(tex_r, 0.55, s);
}
