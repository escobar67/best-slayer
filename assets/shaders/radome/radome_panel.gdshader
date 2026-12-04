// Panneaux du dôme géodésique du Radôme 12 (planche design/art/PNG/arene_radome_12_jour.png) : blanc cassé usé,
// coulures de crasse vers le bas, rouille aux rivets des bords, mousse ocre au pied. UV = coordonnées barycentriques
// du triangle (bords assombris) ; COLOR.r = variation propre au panneau. Mat, aucune couleur de danger.
shader_type spatial;
render_mode cull_disabled;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;

uniform vec3 paint : source_color = vec3(0.76, 0.74, 0.68);
uniform vec3 paint_b : source_color = vec3(0.66, 0.63, 0.56);
uniform vec3 grime : source_color = vec3(0.33, 0.31, 0.27);
uniform vec3 rust : source_color = vec3(0.42, 0.27, 0.16);
uniform vec3 moss : source_color = vec3(0.45, 0.42, 0.24);
uniform float base_y = 0.0;
uniform float top_y = 30.0;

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
	vec3 bary = vec3(UV, 1.0 - UV.x - UV.y);
	float edge = min(bary.x, min(bary.y, bary.z));
	vec3 col = mix(paint, paint_b, COLOR.r);
	float tex_r = 0.82;
	if (use_tex) {
		vec3 n = normalize(cross(dFdx(wpos), dFdy(wpos)));
		col = rd_tri(tex_albedo, wpos + vec3(COLOR.r * 37.0), n, tile).rgb * mix(1.0, 0.82, COLOR.r);
		tex_r = rd_tri(tex_rough, wpos, n, tile).r;
		vec3 an = abs(n);
		vec2 nuv = an.y > max(an.x, an.z) ? wpos.xz : (an.x > an.z ? wpos.zy : wpos.xy);
		NORMAL_MAP = texture(tex_normal, nuv / tile).rgb;
		NORMAL_MAP_DEPTH = 0.8;
	}
	// coulures : bruit étiré à la verticale
	float streak = rd_fbm(vec3(wpos.x * 0.9, wpos.y * 0.12, wpos.z * 0.9));
	col = mix(col, grime, smoothstep(0.4, 0.78, streak) * 0.7);
	col = mix(col, grime, smoothstep(0.55, 0.0, (UV.x + UV.y) * 0.5 + 0.15 * rd_noise(wpos * 3.0)) * 0.25);   // crasse dans un coin du panneau
	// taches et usure fine
	col *= 0.9 + 0.12 * rd_fbm(wpos * 2.3);
	// rouille au bord des panneaux (rivets, joints), plus forte vers le bas
	float h = clamp((wpos.y - base_y) / max(top_y - base_y, 0.01), 0.0, 1.0);
	float seam = 1.0 - smoothstep(0.0, 0.06, edge);
	col = mix(col, rust, seam * (0.45 + 0.4 * (1.0 - h)) * step(0.3, rd_noise(wpos * 1.7)));
	// coulures de rouille qui partent des boulons du haut de chaque panneau (le long de la pente)
	float drip = smoothstep(0.82, 0.95, rd_noise(vec3(wpos.x * 6.0, wpos.y * 0.6, wpos.z * 6.0))) * (1.0 - smoothstep(0.0, 0.35, edge));
	col = mix(col, rust * 0.9, drip * 0.6);
	// coulures de rouille sous les rivets
	col = mix(col, rust, smoothstep(0.72, 0.9, rd_fbm(vec3(wpos.x * 3.0, wpos.y * 0.25, wpos.z * 3.0))) * 0.5);
	// taches de lichen jaune-vert en plaques sur tout le dôme (planche), plus denses vers le bas
	float lich = smoothstep(0.62, 0.72, rd_fbm(wpos * 0.35 + vec3(13.0))) * (0.55 + 0.45 * (1.0 - h));
	col = mix(col, vec3(0.55, 0.52, 0.3), lich * 0.55);
	// mousse et lichen ocre au pied du dôme
	col = mix(col, moss, smoothstep(0.35, 0.0, h) * smoothstep(0.4, 0.75, rd_fbm(wpos * 0.6)) * 0.6);
	col *= mix(0.55, 1.0, smoothstep(0.0, 0.025, edge));   // joint sombre entre deux panneaux
	ALBEDO = col;
	ROUGHNESS = tex_r;
}
