// Métaux et pierre de la Foreuse du Débordement (carottier, `foreuse_look.gd`) : fonte noircie, cuivre patiné, acier,
// dalles. DA § 4 : le métal se lit par ses ARÊTES — la couleur de sommet R (fil des biseaux, cuit par
// tools/blender/pvp/build_foreuse.py) éclaircit et polit l'arête ; V = occlusion cuite (creux sombres) ; la patine
// (vert-de-gris désaturé) se loge dans les creux et les taches de la texture ; `heat` fait rougeoyer des fissures
// (usure de la coque). Textures CC0 de assets/textures/pbr, UV en mètres. Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 tint : source_color = vec3(0.18, 0.17, 0.165);
uniform float tex_contrast = 1.0;
uniform float uv_scale = 0.5;
uniform float normal_depth = 1.0;
uniform float roughness_lo = 0.7;
uniform float roughness_hi = 0.85;
uniform float metallic = 0.6;
uniform vec3 edge_color : source_color = vec3(0.45, 0.46, 0.48);
uniform float edge_amount = 0.8;
uniform float edge_roughness = 0.45;
uniform float ao_amount = 1.0;
uniform vec3 patina_color : source_color = vec3(0.2, 0.3, 0.26);
uniform float patina_amount = 0.0;
uniform vec3 heat_color : source_color = vec3(1.0, 0.42, 0.1);
uniform float heat = 0.0;
uniform float heat_scale = 2.6;
uniform float heat_energy = 2.2;
uniform vec3 rim_color : source_color = vec3(0.85, 0.89, 0.94);
uniform float rim_amount = 0.0;
uniform float edge_glow = 0.0;
uniform vec3 glow_color : source_color = vec3(0.91, 0.64, 0.35);
uniform float glow = 0.0;

vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

// Distance au bord de cellule de Voronoï le plus proche (0 sur la fissure).
float crack(vec2 p) {
	vec2 n = floor(p);
	vec2 f = fract(p);
	vec2 mg = vec2(0.0);
	vec2 mr = vec2(0.0);
	float md = 8.0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = vec2(float(i), float(j));
			vec2 r = g + hash2(n + g) - f;
			float d = dot(r, r);
			if (d < md) {
				md = d;
				mr = r;
				mg = g;
			}
		}
	}
	md = 8.0;
	for (int j = -2; j <= 2; j++) {
		for (int i = -2; i <= 2; i++) {
			vec2 g = mg + vec2(float(i), float(j));
			vec2 r = g + hash2(n + g) - f;
			if (dot(mr - r, mr - r) > 0.00001) {
				md = min(md, dot(0.5 * (mr + r), normalize(r - mr)));
			}
		}
	}
	return md;
}

void fragment() {
	vec2 uv = UV * uv_scale;
	vec3 t = texture(albedo_tex, uv).rgb;
	float lum = dot(t, vec3(0.299, 0.587, 0.114));
	float rt = texture(rough_tex, uv).r;
	float ao = mix(1.0, COLOR.g, ao_amount);
	vec3 col = tint * clamp(1.0 + (lum - 0.42) * 2.2 * tex_contrast, 0.35, 1.9);
	// Patine : taches de la texture (zones chaudes) et creux
	float spots = smoothstep(0.04, 0.28, t.r - t.b);
	float pat = clamp((spots * 0.75 + (1.0 - ao) * 0.5) * patina_amount, 0.0, 1.0);
	col = mix(col, patina_color * (0.7 + 0.6 * lum), pat);
	col *= mix(1.0, 0.45 + 0.55 * ao, ao_amount);
	// Arête usée : métal nu, plus poli, cassé par le grain
	float e = clamp(COLOR.r * edge_amount * (0.55 + 0.9 * rt), 0.0, 1.0) * (1.0 - pat * 0.5);
	ALBEDO = mix(col, edge_color, e);
	ROUGHNESS = mix(mix(roughness_lo, roughness_hi, rt), edge_roughness, e);
	ROUGHNESS = mix(ROUGHNESS, 0.95, pat);
	METALLIC = mix(metallic * (1.0 - pat * 0.8), 1.0, e * 0.9);
	NORMAL_MAP = texture(normal_tex, uv).rgb;
	NORMAL_MAP_DEPTH = normal_depth;
	AO = ao;
	AO_LIGHT_AFFECT = 0.35;
	vec3 em = vec3(0.0);
	if (heat > 0.001) {
		float c = crack(UV * heat_scale);
		float line = 1.0 - smoothstep(0.0, 0.03, c);
		// foyers épars : la chaleur gagne de proche en proche, jamais toute la pièce
		float patch = hash2(floor(UV * heat_scale * 0.5) + 3.0).x * 0.7 + rt * 0.3;
		float zone = smoothstep(1.0 - heat * 1.3, 1.15 - heat * 1.3, patch);
		float breath = 0.75 + 0.25 * sin(TIME * 2.3 + UV.x * 1.7);
		em = heat_color * heat_energy * line * zone * breath * heat;
	}
	if (rim_amount > 0.0) {
		float fr = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 4.0);
		em += rim_color * rim_amount * fr;
	}
	// Arêtes : liseré lunaire froid posé sur le fil des biseaux (DA § 4), pour détacher le fer noir du fond
	em += rim_color * edge_glow * COLOR.r * (0.4 + 0.6 * rt);
	// Cerclage-jauge allumé : cuivre chauffé à l'ambre, modulé par le grain (jamais un aplat)
	em += glow_color * glow * clamp(0.15 + 1.6 * (lum - 0.35), 0.1, 1.2) * (0.55 + 0.45 * rt) * (0.7 + 0.3 * sin(TIME * 3.1 + UV.x * 9.0));
	EMISSION = em;
}
