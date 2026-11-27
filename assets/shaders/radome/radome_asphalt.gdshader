// Piste du Radôme 12 : asphalte sombre et MAT (art bible : sol peu texturé pour que les cercles et télégraphes
// ressortent), fissures, flaques à peine plus lisses, et les deux anneaux peints de la planche (trait blanc usé près du
// bord, trait fin intérieur). Coordonnées du monde, centre de la piste à l'origine.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;

uniform vec3 asphalt : source_color = vec3(0.2, 0.2, 0.2);
uniform vec3 asphalt_b : source_color = vec3(0.26, 0.255, 0.25);
uniform vec3 crack : source_color = vec3(0.07, 0.07, 0.075);
uniform vec3 line_paint : source_color = vec3(0.62, 0.62, 0.58);
uniform float line_r = 27.2;
uniform float line_w = 0.28;
uniform float inner_r = 25.6;
uniform float inner_w = 0.08;
uniform float puddles = 0.5;

varying vec3 wpos;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec3 p = vec3(wpos.x, 0.0, wpos.z);
	float n = rd_fbm(p * 0.35);
	vec3 col = mix(asphalt, asphalt_b, n);
	col *= 0.92 + 0.1 * rd_noise(p * 9.0);
	float tex_r = 0.9;
	if (use_tex) {
		col = texture(tex_albedo, wpos.xz / tile).rgb * (1.15 + 0.35 * n);   // planche : asphalte gris moyen, pas noir
		tex_r = texture(tex_rough, wpos.xz / tile).r;
		NORMAL_MAP = texture(tex_normal, wpos.xz / tile).rgb;
		NORMAL_MAP_DEPTH = normal_depth;
	}
	// fissures : lignes fines là où le bruit passe par 0,5
	float c = abs(rd_fbm(p * 0.5 + vec3(4.0)) - 0.5);
	col = mix(col, crack, (1.0 - smoothstep(0.002, 0.006, c)) * 0.45 * step(0.45, rd_noise(p * 0.3)));
	// anneaux peints, usés par endroits
	float r = length(wpos.xz);
	float wear = smoothstep(0.35, 0.6, rd_fbm(p * 1.4));
	float ring = (1.0 - smoothstep(line_w * 0.5, line_w * 0.5 + 0.02, abs(r - line_r)));
	ring += (1.0 - smoothstep(inner_w * 0.5, inner_w * 0.5 + 0.02, abs(r - inner_r))) * 0.8;
	col = mix(col, line_paint, clamp(ring, 0.0, 1.0) * wear);
	// flaques : plus sombres et plus lisses, sans couleur
	float pud = smoothstep(0.68, 0.71, rd_fbm(p * 0.45 + vec3(11.0))) * puddles;
	col *= 1.0 - 0.55 * pud;
	ALBEDO = col;
	ROUGHNESS = mix(tex_r, 0.32, pud);
	SPECULAR = mix(0.3, 0.38, pud);
}
