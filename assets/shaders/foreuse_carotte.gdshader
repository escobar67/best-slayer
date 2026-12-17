// Carotte de la Foreuse du Débordement : roche sombre en strates, tirée du puits qui touche la Faille. La hauteur de
// la colonne dit la pression ; entre les strates, les joints laissent passer la lumière de la Faille (`faille_energy`,
// discrète à pression basse, forte près du débordement) : couleur de sommet B = proximité d'un joint, R = ton de la
// couche, V = occlusion. Veines fines (Voronoï) près des joints : jamais un aplat. Cible : Forward+, Mobile, Compat.
shader_type spatial;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 rock_dark : source_color = vec3(0.05, 0.055, 0.07);
uniform vec3 rock_light : source_color = vec3(0.2, 0.2, 0.23);
uniform float uv_scale = 0.45;
uniform float normal_depth = 2.4;
uniform vec3 faille_color : source_color = vec3(0.61, 0.3, 1.0);
uniform float faille_energy = 0.4;
uniform vec3 rim_color : source_color = vec3(0.85, 0.89, 0.94);
uniform float rim_amount = 0.0;
uniform float vein_scale = 1.3;
uniform float vein_reach = 0.8;
uniform float faille_full = 2.4;
uniform float seam_glow = 0.2;
// gris moyen (linéaire) de l'albédo, mesuré par foreuse_look.gd : les strates s'écartent de part et d'autre de ce
// gris (centrée sur 0,45, la dalle de cour à ≈ 0,2 laissait le ton à 0 : carotte noire, illisible à mi-hauteur)
uniform float tex_mid = 0.45;
uniform float tone_base = 0.0;

vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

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
	vec3 t = texture(albedo_tex, uv * vec2(1.0, 2.2)).rgb;
	float lum = dot(t, vec3(0.299, 0.587, 0.114));
	float tone = clamp(tone_base + COLOR.r * 0.6 + (lum - tex_mid) * 2.2, 0.0, 1.0);
	float ao = COLOR.g;
	ALBEDO = mix(rock_dark, rock_light, tone) * (0.4 + 0.6 * ao);
	ROUGHNESS = 0.97 - 0.07 * tone;
	METALLIC = 0.0;
	NORMAL_MAP = texture(normal_tex, uv * vec2(1.0, 2.2)).rgb;
	NORMAL_MAP_DEPTH = normal_depth;
	AO = ao;
	AO_LIGHT_AFFECT = 0.4;
	// Lumière de la Faille : cœur du joint + veines qui remontent dans la roche à mesure que la pression monte
	float seam = COLOR.b;
	float k = clamp(faille_energy / max(faille_full, 0.01), 0.0, 1.0);
	// Fissures fines (Voronoï déformé) : elles ne s'allument que le long des joints ouverts et des chemins de fissure
	// cuits dans B, de plus en plus loin à mesure que la pression monte. Aucun anneau, aucun aplat.
	vec2 warp = vec2(sin(UV.y * 3.7 + UV.x * 1.3), cos(UV.x * 2.9 - UV.y * 2.1)) * 0.18;
	float c = crack((UV + warp) * vec2(vein_scale, vein_scale * 1.5));
	float fine = crack((UV - warp) * vec2(vein_scale * 2.7, vein_scale * 3.4));
	float reach = smoothstep(1.0 - vein_reach * (0.2 + 0.8 * k), 1.0 - vein_reach * (0.2 + 0.8 * k) + 0.25, seam);
	float veins = (1.0 - smoothstep(0.0, 0.03 + 0.012 * k, c)) * reach + (1.0 - smoothstep(0.0, 0.03, fine)) * reach * reach * 0.5;
	float core = pow(seam, 4.0) * (0.3 + 0.7 * lum);
	float breath = 0.8 + 0.2 * sin(TIME * 1.7 + UV.x * 2.1 + UV.y * 3.0);
	EMISSION = faille_color * faille_energy * breath * (core * seam_glow + veins * 0.7);
	// liseré froid : la silhouette de la colonne se détache du fond sombre (la hauteur doit se lire de loin)
	float up = clamp((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).y, 0.0, 1.0);   // pas de liseré sur la calotte (elle blanchissait)
	EMISSION += rim_color * rim_amount * (1.0 - up) * pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
}
