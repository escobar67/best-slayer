// Pierre de taille de la Cour des Astres Morts (chantier arène, 2026-11-14) : grand appareil de calcaire usé,
// projection triplanaire en coordonnées monde (aucune UV nécessaire : sert aux maillages générés et fusionnés),
// normale et rugosité, suie au pied, poussière sur les faces du dessus, variation à grande échelle.
// `tint` règle la valeur : pierre claire en périphérie, plus sombre au centre (estrades, socles).
shader_type spatial;
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"
#include "res://assets/shaders/decor_saturation.gdshaderinc"

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D macro_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile_m = 6.0;
uniform vec3 tint : source_color = vec3(1.0);
uniform float normal_strength = 0.7;
// Suie au pied : hauteur du sol local et hauteur sur laquelle elle s'estompe
uniform float soot_base = 0.0;
uniform float soot_height = 1.6;
uniform float soot_dark = 0.55;
// Poussière claire sur les faces tournées vers le ciel
uniform float top_dust = 0.15;
// Mousse sèche très désaturée dans les creux (0 = aucune)
uniform float moss_amount = 0.12;
uniform vec3 moss : source_color = vec3(0.19, 0.21, 0.16);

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
	vec3 w = pow(abs(wnorm), vec3(4.0));
	w /= (w.x + w.y + w.z);
	vec2 uv_x = vec2(wpos.z, -wpos.y) / tile_m;
	vec2 uv_y = wpos.xz / tile_m;
	vec2 uv_z = vec2(wpos.x, -wpos.y) / tile_m;
	vec3 col = texture(albedo_tex, uv_x).rgb * w.x + texture(albedo_tex, uv_y).rgb * w.y + texture(albedo_tex, uv_z).rgb * w.z;
	float rough = texture(rough_tex, uv_x).r * w.x + texture(rough_tex, uv_y).r * w.y + texture(rough_tex, uv_z).r * w.z;
	vec2 nx = texture(normal_tex, uv_x).xy * 2.0 - 1.0;
	vec2 ny = texture(normal_tex, uv_y).xy * 2.0 - 1.0;
	vec2 nz = texture(normal_tex, uv_z).xy * 2.0 - 1.0;
	vec3 perturb = vec3(0.0, nx.y, nx.x) * w.x + vec3(ny.x, 0.0, -ny.y) * w.y + vec3(nz.x, nz.y, 0.0) * w.z;
	vec3 n = normalize(wnorm + perturb * normal_strength);
	float m_big = texture(macro_tex, wpos.xz / 31.0 + vec2(wpos.y / 47.0, 0.0)).r;
	float m_mid = texture(macro_tex, (wpos.xy + wpos.zy) / 13.0).b;
	col *= tint * mix(0.8, 1.15, m_big);
	// mousse sèche dans les zones basses et ombragées
	float mossy = smoothstep(0.62, 0.8, m_mid) * (1.0 - smoothstep(0.0, 3.0, wpos.y - soot_base)) * moss_amount * 4.0;
	col = mix(col, moss * tint, clamp(mossy, 0.0, 0.6));
	col *= mix(soot_dark, 1.0, smoothstep(0.0, soot_height, wpos.y - soot_base));
	col = mix(col, col * 1.35 + vec3(0.02), smoothstep(0.6, 0.95, wnorm.y) * top_dust * 4.0 * m_mid);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = decor_desaturate(col);   // désaturation progressive du décor (audit du 2026-12-04, point 14)
	ROUGHNESS = rough;
	SPECULAR = 0.35;
}
