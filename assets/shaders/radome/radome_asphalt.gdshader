// Piste du Radôme 12 : asphalte sombre et MAT (art bible : sol peu texturé pour que les cercles et télégraphes
// ressortent), fissures, flaques à peine plus lisses et en périphérie seulement (centre mat), et les deux anneaux peints de la planche (trait blanc usé près du
// bord, trait fin intérieur). Coordonnées du monde, centre de la piste à l'origine.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;
// Anti-grain (2026-11-27) : les graviers de la texture font ~1 px depuis la caméra de jeu et scintillent ; on lit
// l'albédo, la normale et la rugosité un peu plus floues (detail_bias en niveaux de mip) et on ne garde que `speckle`
// du contraste des graviers.
uniform float detail_bias = 1.0;
uniform float speckle = 0.5;

uniform vec3 asphalt : source_color = vec3(0.2, 0.2, 0.2);
uniform vec3 asphalt_b : source_color = vec3(0.26, 0.255, 0.25);
uniform vec3 crack : source_color = vec3(0.07, 0.07, 0.075);
uniform vec3 line_paint : source_color = vec3(0.62, 0.62, 0.58);
uniform float line_r = 27.2;
uniform float line_w = 0.28;
uniform float inner_r = 25.6;
uniform float inner_w = 0.08;
uniform float puddles = 0.5;
uniform float puddle_level = 0.68;   // seuil du bruit : plus bas = flaques plus grandes
uniform float puddle_rough = 0.03;   // eau : lisse comme un miroir (reflets d'écran, sinon le ciel)
// Masque radial (audit 2026-12-04, point 15 ; src/levels/arena/floor_wet_mask.gd) : flaques au plus wet_center au
// centre de la piste, pleines au-delà de wet_outer m. Défauts neutres ; réglages : arena_radome.json > puddles.
uniform float wet_center = 1.0;
uniform float wet_inner = 0.0;
uniform float wet_outer = 1.0;
uniform vec3 paver : source_color = vec3(0.5, 0.49, 0.46);   // bordure de pavés clairs (planche)
uniform float paver_r = 28.0;   // rayon intérieur de la bordure
uniform float paver_w = 0.0;    // largeur ; 0 = pas de bordure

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
		vec2 uv = wpos.xz / tile;
		vec3 fine = texture(tex_albedo, uv, detail_bias).rgb;
		vec3 broad = texture(tex_albedo, uv, detail_bias + 2.0).rgb;
		col = mix(broad, fine, speckle) * (1.15 + 0.35 * n);   // planche : asphalte gris moyen, pas noir
		tex_r = texture(tex_rough, uv, detail_bias).r;
		NORMAL_MAP = texture(tex_normal, uv, detail_bias).rgb;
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
	// bordure de pavés clairs au bord de la piste : joints en quinconce, pavés un peu décalés en teinte
	float pv = step(paver_r, r) * step(r, paver_r + paver_w);
	if (pv > 0.0) {
		float ang = atan(wpos.z, wpos.x) * (paver_r + paver_w * 0.5);
		float row = floor((r - paver_r) / 0.45);
		float u = fract((ang + row * 0.3) / 0.9);
		float v = fract((r - paver_r) / 0.45);
		float joint = 1.0 - smoothstep(0.0, 0.04, min(min(u, 1.0 - u) * 0.9, min(v, 1.0 - v) * 0.45));
		float tint = rd_noise(vec3(floor((ang + row * 0.3) / 0.9), row, 0.0) * 3.7);
		vec3 pc = paver * (0.82 + 0.3 * tint) * (0.85 + 0.25 * n);
		col = mix(pc, crack, joint * 0.8);
		tex_r = mix(0.82, 0.95, joint);
	}
	// flaques : sombres et quasi miroirs (elles reflètent le ciel en qualité haute), halo humide autour
	float fp = rd_fbm(p * 0.28 + vec3(11.0));
	float wet_here = mix(min(puddles, wet_center), puddles, smoothstep(wet_inner, max(wet_outer, wet_inner + 0.001), r));
	float pud = smoothstep(puddle_level, puddle_level + 0.04, fp) * wet_here * (1.0 - pv);
	float damp = smoothstep(puddle_level - 0.07, puddle_level, fp) * wet_here * (1.0 - pv);
	col *= (1.0 - 0.25 * damp) * (1.0 - 0.45 * pud);
	// L'eau est plate : plus de bosses de l'asphalte sous la flaque (elles éparpillaient le reflet en grain)
	if (use_tex) {
		NORMAL_MAP = mix(NORMAL_MAP, vec3(0.5, 0.5, 1.0), pud);
	}
	ALBEDO = col;
	ROUGHNESS = mix(mix(tex_r, tex_r * 0.6, damp), puddle_rough, pud);
	SPECULAR = mix(0.3, 0.36, pud);
}
