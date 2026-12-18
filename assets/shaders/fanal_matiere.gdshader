// Matières du Fanal du Débordement (tour-lanterne, `fanal_look.gd`) : pierre gothique, fer noirci, cuivre patiné, acier,
// tablettes de runes. DA § 4 : la pierre et le métal se lisent par leurs ARÊTES — la couleur de sommet R (fil des biseaux,
// cuit par tools/blender/pvp/build_fanal.py) éclaircit l'arête ; V = occlusion cuite. La FAILLE monte sur la tour avec
// la pression de la moitié : sous `rift_height` (m, repère du monde, au-dessus de `ground_y`), des veines violettes
// s'ouvrent dans la pierre, avec un front irrégulier plus vif (`rift_front`). Textures CC0, UV en mètres.
// Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D ao_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
// Couleur réelle de la matière scannée (2026-12-18) : 0 = ancien rendu (luminance × teinte), 1 = couleur de la texture,
// désaturée par `saturation` et ramenée à la teinte moyenne `tint` (`tex_mean` = luminance moyenne de la texture).
uniform float color_mix = 0.0;
uniform float saturation = 0.3;
uniform float tex_mean = 0.42;
uniform float ao_tex_amount = 0.0;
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
uniform vec3 rift_color : source_color = vec3(0.62, 0.3, 0.95);
uniform float rift_height = -10.0;
uniform float ground_y = 0.0;
uniform float rift_mask = 0.0;
uniform float rift_energy = 1.0;
uniform float rift_front = 0.45;
uniform float rift_scale = 2.6;
// Demi-largeur des veines, en part de cellule (0,028 ≈ 1 cm ; 0,05 ≈ 10 cm de large à rift_scale 0,95)
uniform float rift_width = 0.028;
// Bord sombre des veines (halo étroit) et part des arêtes de cellule ouvertes (0 à 1 : moins = veines plus rares)
uniform vec3 rift_edge : source_color = vec3(0.23, 0.08, 0.4);
uniform float rift_keep = 0.55;
// Pression (0 à 1) : la part des veines ouvertes et leur largeur croissent avec elle (`rift_keep_hi` à 100 %)
uniform float rift_pressure = 1.0;
uniform float rift_keep_hi = 0.55;
// Gradient le long de la montée : au pied, veines larges et vives ; vers le front, fines et sourdes (part 0 à 1)
uniform float rift_top_width = 0.25;
uniform float rift_top_gain = 0.35;
// Ruine (Fanal tombé, juge v7) : au-dessus de `ruin_cut` (m au-dessus de `ground_y`), la pierre est arrachée selon une
// cassure dentelée (`ruin_jag` m d'amplitude) ; juste sous la cassure, pierre fraîche plus claire (`ruin_fresh`)
uniform float ruin_cut = 1000.0;
uniform float ruin_jag = 1.1;
uniform float ruin_jag_scale = 1.6;
uniform vec3 ruin_fresh : source_color = vec3(0.62, 0.6, 0.56);
// lanterne éteinte : suie de la flamme morte, en taches (0 = propre ; juge v10 : la tête tombée restait pâle)
uniform float soot = 0.0;
uniform vec3 soot_color : source_color = vec3(0.07, 0.072, 0.08);

varying float world_y;
varying vec2 world_xz;

void vertex() {
	vec3 wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	world_y = wp.y;
	world_xz = wp.xz;
}

vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

// Bruit de valeur lissé (0 à 1) : tord les cellules et fait varier largeur et éclat des veines.
float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash2(i).x, hash2(i + vec2(1.0, 0.0)).x, u.x), mix(hash2(i + vec2(0.0, 1.0)).x, hash2(i + vec2(1.0)).x, u.x), u.y);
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
	// Cassure : bruit lent (grands crocs) + bruit par cellule (éclats), jamais une coupe droite
	float jag = (vnoise(world_xz * ruin_jag_scale) - 0.5) * ruin_jag + (hash2(floor(world_xz * 3.0) + 5.0).x - 0.5) * 0.3;
	float above = world_y - ground_y - (ruin_cut + jag);
	if (above > 0.0) {
		discard;
	}
	vec2 uv = UV * uv_scale;
	vec3 t = texture(albedo_tex, uv).rgb;
	float lum = dot(t, vec3(0.299, 0.587, 0.114));
	float rt = texture(rough_tex, uv).r;
	float ao = mix(1.0, COLOR.g, ao_amount);
	vec3 col = tint * clamp(1.0 + (lum - 0.42) * 2.2 * tex_contrast, 0.35, 1.9);
	vec3 scan = mix(vec3(lum), t, saturation) / max(tex_mean, 0.05);
	scan = mix(vec3(1.0), scan, tex_contrast);
	col = mix(col, tint * clamp(scan, vec3(0.2), vec3(2.2)), color_mix);
	ao *= mix(1.0, texture(ao_tex, uv).r, ao_tex_amount);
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
	// Faille : veines dans la pierre sous la hauteur atteinte, front irrégulier plus vif, jamais un aplat
	if (rift_mask > 0.001 && rift_energy > 0.001) {
		float y = world_y - ground_y;
		float wob = (hash2(floor(UV * 1.3) + 11.0).x - 0.5) * rift_front;
		float under = rift_height + wob - y;
		float zone = smoothstep(-0.05, 0.25, under);
		vec2 cuv = UV * rift_scale + vec2(0.0, 0.37);
		// cellules tordues par un bruit lent : des fissures qui serpentent, pas un carrelage (juge v2 du 2026-12-18)
		cuv += (vec2(vnoise(cuv * 0.7 + 3.1), vnoise(cuv * 0.7 + 17.3)) - 0.5) * 0.9;
		float c = crack(cuv);
		// une arête sur deux environ : des veines qui courent, pas un pavage
		float keep = step(1.0 - mix(rift_keep, rift_keep_hi, rift_pressure), hash2(floor(cuv * 1.7) + 23.0).x);
		// part de la montée : 0 au pied, 1 au front
		float hf = clamp(y / max(rift_height, 0.5), 0.0, 1.0);
		// largeur et éclat qui varient le long de la veine (de rift_width à un cinquième), plus fines en montant
		float taper = vnoise(cuv * 2.3 + 7.0);
		float w = rift_width * mix(0.2, 1.0, taper) * mix(1.0, rift_top_width, hf) * mix(0.6, 1.0, rift_pressure);
		float vein = (1.0 - smoothstep(w * 0.45, w, c)) * keep * mix(0.45, 1.2, taper);
		float halo = (1.0 - smoothstep(w, w * 2.2, c)) * keep;
		float fine = (1.0 - smoothstep(0.0, 0.01, crack(UV * rift_scale * 2.7 + 5.0))) * step(0.7, hash2(floor(UV * rift_scale * 2.0)).y);
		float front = smoothstep(0.0, 0.18, under) * (1.0 - smoothstep(0.18, 1.0, under));
		float breath = 0.8 + 0.2 * sin(TIME * 1.9 + y * 2.0);
		float gain = rift_energy * rift_mask * zone * mix(1.0, rift_top_gain, hf) * breath;
		em += (rift_color * (vein * (0.7 + 1.2 * front) + fine * 0.3 * front) + rift_edge * halo * 0.6) * gain;
		// la pierre reste visible : seul le lit de la veine s'assombrit (fissure ouverte), jamais toute la zone
		ALBEDO = mix(ALBEDO, ALBEDO * 0.35, clamp(vein + halo * 0.5, 0.0, 1.0) * zone * rift_mask);
	}
	// arête de cassure : pierre fraîche, mate, sur les 25 derniers centimètres
	float fresh = smoothstep(-0.25, 0.0, above) * step(ruin_cut, 500.0);
	ALBEDO = mix(ALBEDO, ruin_fresh, fresh * 0.6);
	ROUGHNESS = mix(ROUGHNESS, 0.95, fresh);
	float smudge = soot * (0.55 + 0.45 * vnoise(UV * 1.7 + 11.0));
	ALBEDO = mix(ALBEDO, soot_color, smudge);
	ROUGHNESS = mix(ROUGHNESS, 1.0, smudge);
	EMISSION = em;
}
