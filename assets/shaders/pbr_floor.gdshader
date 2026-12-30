// Sol PBR des arènes (rendu AAA, 2026-12-07) : vraies matières photographiées (bibliothèque CC0,
// assets/textures/pbr/, licences dans assets/textures/pbr/LICENCES.md) projetées en coordonnées monde.
// Remplace les aplats procéduraux de fonderie_floor.gdshader (« sol plastique », audit du 2026-12-04, points 15 et 44).
//
// Ce que fait chaque pixel :
//   1. Pierre : couleur, normale, rugosité, occlusion et hauteur de la texture, lues deux fois (seconde lecture tournée
//      de 90° et décalée) et mêlées par un bruit à grande échelle : la répétition ne se voit plus.
//   2. Plaques de métal encastrées : cadre rouillé et grille de passerelle sur une fosse sombre sur une grille régulière, jamais au centre (bible §6 : centre dégagé).
//   3. Teinte et désaturation de la DA (décor désaturé, aucune couleur de danger), taches, suie au pied des murs.
//   4. Humidité et flaques en BORDURE seulement (masque comme floor_wet_mask.gd) : l'eau remplit d'abord les creux de la
//      pierre (carte de hauteur), lisse la normale et donne des reflets nets (sonde de reflets + SSR). Centre mat.
// Le sol ne dépend d'aucune disposition : trous, murets et plateformes de l'arène procédurale s'y posent tels quels.
// Réglages : arena_fonderie.json > floor (posés par src/levels/arena/pbr_floor.gd). Cible : Forward+ (Mobile et
// Compatibilité compilent, sans SSR). Coût : 15 lectures par pixel de pierre (+6 avec parallax_depth, +2 avec tone_variation), 25 sur les plaques encastrées de texture par pixel, sans boucle.
shader_type spatial;
#include "res://assets/shaders/decor_saturation.gdshaderinc"

group_uniforms pierre;
uniform sampler2D stone_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D stone_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D stone_rough : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D stone_ao : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D stone_height : hint_default_white, filter_linear_mipmap, repeat_enable;
// Taille (m) d'une répétition de la texture
uniform float stone_m = 4.0;
uniform float stone_normal_strength = 1.0;
// Rugosité : la carte est ramenée dans [rough_min, rough_max] (mat, jamais plastique ni miroir)
uniform float rough_min = 0.62;
uniform float rough_max = 0.95;
// Relief par décalage de parallaxe (m) : les joints s'enfoncent vraiment sous la caméra rasante. 0 = coupé.
uniform float parallax_depth = 0.0;
group_uniforms;

group_uniforms usure;
// Crasse des joints : terre et suie tassées dans les creux de la pierre (hauteur sous crevice_height). 0 = coupé.
uniform float crevice_dark = 0.0;
uniform float crevice_height = 0.5;
uniform vec3 crevice_tint : source_color = vec3(0.55, 0.5, 0.45);
// Dalles inégales : chaque zone de ~3 m tire vers une pierre plus chaude/froide, plus claire/sombre. 0 = coupé.
uniform float tone_variation = 0.0;
// Sommets polis par le passage : rugosité baissée sur les hauteurs, la lune y accroche un reflet. 0 = coupé.
uniform float wear_polish = 0.0;
group_uniforms;

group_uniforms metal;
uniform sampler2D metal_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D metal_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D metal_rough : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D metal_metal : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float metal_m = 2.0;
uniform vec3 metal_tint : source_color = vec3(0.75, 0.75, 0.78);
uniform float metal_saturation = 0.45;
// Part métallique gardée : le métal pur reflète un ciel couvert et paraît noir de loin
uniform float metal_metallic = 0.6;
// Plaques encastrées : pas de la grille (m), côté d'une plaque (m), part des cases qui en ont une, demi-côté du carré
// central sans plaque (0 = partout), largeur du joint sombre autour de la plaque (m)
uniform float inlay_cell = 4.0;
uniform float inlay_size = 2.4;
uniform float inlay_chance = 0.0;
uniform float inlay_clear_half = 12.0;
uniform float inlay_rim = 0.06;
// Grille de passerelle posée dans le cadre de plaque (fosse sombre sous les trous) : textures, taille (m), largeur du
// cadre de plaque rouillée autour de la grille (m), couleur de la fosse vue à travers les trous
uniform sampler2D grate_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D grate_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D grate_rough : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D grate_metal : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D grate_mask : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float grate_m = 1.2;
uniform float grate_frame = 0.22;
uniform vec3 pit_color : source_color = vec3(0.012, 0.012, 0.014);
group_uniforms;

group_uniforms teinte;
// Couleur finale = mix(gris, couleur, saturation) × teinte × valeur
uniform vec3 tint : source_color = vec3(1.0);
uniform float saturation = 0.35;
uniform float value = 0.55;
// Variation de ton à grande échelle (0 = aucune) et taches sombres (assombrissement maximal)
uniform float macro_variation = 0.18;
// Contraste des détails de la photo (fissures, joints) autour de leur ton moyen : au centre (lisibilité des télégraphes)
// et en bordure ; fondu entre les deux de contrast_inner à contrast_outer m (distance en carré)
uniform float center_contrast = 0.55;
uniform float edge_contrast = 0.9;
uniform float contrast_inner = 8.0;
uniform float contrast_outer = 18.0;
// Niveau de mip qui donne le ton moyen local de la pierre (texture 2048 : 8 = moyenne sur 8 × 8 texels)
const float STONE_MEAN_LOD = 8.0;
uniform float stain_dark = 0.25;
uniform float ao_strength = 1.0;
// Suie au pied des murs (carré) : demi-côté où elle est maximale, largeur du fondu, facteur (1 = aucune)
uniform float edge_half = 0.0;
uniform float edge_width = 6.0;
uniform float edge_dark = 0.75;
group_uniforms;

group_uniforms eau;
uniform sampler2D macro_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
// Humidité pleine (0..1) et masque : au plus wet_center au centre, pleine au-delà de wet_outer m. wet_square : distance
// en carré (cours carrées comme la Fonderie), sinon en cercle (même formule que floor_wet_mask.gd).
uniform float wet_amount = 0.0;
uniform float wet_center = 0.0;
uniform float wet_inner = 14.0;
uniform float wet_outer = 21.0;
uniform bool wet_square = true;
// Sol humide (assombri, moins rugueux) et flaques (eau stagnante dans les creux : quasi miroir)
uniform float damp_dark = 0.78;
uniform float damp_rough = 0.38;
uniform float puddle_level = 0.55;
// Écart du niveau de l'eau selon le bruit d'humidité (grandes flaques par endroits, creux seuls ailleurs)
uniform float puddle_spread = 0.8;
uniform float puddle_dark = 0.55;
uniform float puddle_rough = 0.04;
group_uniforms;

varying vec3 wpos;
varying vec3 wnorm;

// Hauteur de la pierre mêlée (lectures A et B) au point p du sol, pour le parallaxe.
float stone_h(vec2 p, float wb) {
	float ha = texture(stone_height, p / stone_m).r;
	float hb = texture(stone_height, vec2(p.y, -p.x) / (stone_m * 1.13) + vec2(0.37, 0.61)).r;
	return max(ha * (1.0 - wb), hb * wb) / max(1.0 - wb, wb);
}

// Tirage d'une case, en entiers : même résultat sur toutes les cartes graphiques et dans `floor_inlay.gd`, qui dit
// au bruit de pas s'il marche sur la plaque (un `sin` ne tombait pas pareil partout).
float cell_hash(vec2 c) {
	uint h = uint(int(c.x) + 4096) * 374761393u + uint(int(c.y) + 4096) * 668265263u;
	h = (h ^ (h >> 13u)) * 1274126177u;
	h ^= h >> 16u;
	return float(h & 0xFFFFu) / 65535.0;
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec2 p = wpos.xz;
	// --- bruits à grande échelle (aucune période commune avec la texture)
	float m_big = texture(macro_tex, p / 47.0).r;
	float m_mix = texture(macro_tex, p / 13.0 + vec2(0.41, 0.17)).b;
	float m_wet = texture(macro_tex, p / 9.0 + vec2(0.13, 0.29)).g;

	// --- 0. parallaxe : on remonte le rayon de vue sous la surface (3 pas déroulés, sans boucle)
	if (parallax_depth > 0.0) {
		float wb0 = smoothstep(0.35, 0.65, m_mix);
		vec3 vw = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
		vec2 dir = vw.xz / max(vw.y, 0.35) * parallax_depth * wnorm.y;
		float h0 = stone_h(p, wb0);
		vec2 p1 = p - dir * (1.0 - h0);
		float h1 = stone_h(p1, wb0);
		vec2 p2 = p - dir * (1.0 - 0.5 * (h0 + h1));
		float h2 = stone_h(p2, wb0);
		p = p - dir * (1.0 - 0.5 * (h1 + h2));
	}

	// --- 1. pierre : lecture A (droite) et B (tournée de 90°, décalée), mêlées par la hauteur
	vec2 ua = p / stone_m;
	vec2 ub = vec2(p.y, -p.x) / (stone_m * 1.13) + vec2(0.37, 0.61);
	float ha = texture(stone_height, ua).r;
	float hb = texture(stone_height, ub).r;
	float wb = smoothstep(0.35, 0.65, m_mix);
	// mélange par hauteur : la pierre la plus haute l'emporte (pas de fondu fantôme entre deux photos)
	float sa = ha * (1.0 - wb);
	float sb = hb * wb;
	float k = smoothstep(-0.08, 0.08, sb - sa);
	vec3 col = mix(texture(stone_albedo, ua).rgb, texture(stone_albedo, ub).rgb, k);
	vec3 col_mean = mix(textureLod(stone_albedo, ua, STONE_MEAN_LOD).rgb, textureLod(stone_albedo, ub, STONE_MEAN_LOD).rgb, k);
	float edge_d = max(abs(p.x), abs(p.y));
	col = mix(col_mean, col, mix(center_contrast, edge_contrast, smoothstep(contrast_inner, contrast_outer, edge_d)));
	float rough = mix(texture(stone_rough, ua).r, texture(stone_rough, ub).r, k);
	float ao = mix(texture(stone_ao, ua).r, texture(stone_ao, ub).r, k);
	float height = mix(ha, hb, k);
	vec2 na = texture(stone_normal, ua).xy * 2.0 - 1.0;
	vec2 nb = texture(stone_normal, ub).xy * 2.0 - 1.0;
	// repère monde : A, u → +x, haut de l'image → −z ; B, u → +z, haut de l'image → +x
	vec3 tilt = mix(vec3(na.x, 0.0, -na.y), vec3(nb.y, 0.0, nb.x), k) * stone_normal_strength;
	rough = mix(rough_min, rough_max, rough);
	float metallic = 0.0;

	// --- 2. plaques de métal encastrées (jamais dans le carré central)
	vec2 cell = floor(p / inlay_cell);
	vec2 cc = (cell + 0.5) * inlay_cell;
	vec2 d = abs(p - cc);
	float half_in = inlay_size * 0.5;
	bool has_inlay = inlay_chance > 0.0 && cell_hash(cell) < inlay_chance && max(abs(cc.x), abs(cc.y)) > inlay_clear_half;
	if (has_inlay && max(d.x, d.y) < half_in + inlay_rim) {
		if (max(d.x, d.y) < half_in) {
			// cadre de plaque rouillée, puis grille de passerelle au-dessus d'une fosse sombre
			vec2 um = p / metal_m;
			vec3 mc = texture(metal_albedo, um).rgb;
			vec2 nm = texture(metal_normal, um).xy * 2.0 - 1.0;
			float mr = texture(metal_rough, um).r;
			float mm = texture(metal_metal, um).r;
			float in_grate = step(max(d.x, d.y), half_in - grate_frame);
			vec2 ug = p / grate_m;
			float hole = in_grate * (1.0 - step(0.5, texture(grate_mask, ug).r));
			vec3 gc = texture(grate_albedo, ug).rgb;
			vec2 ng = texture(grate_normal, ug).xy * 2.0 - 1.0;
			mc = mix(mc, gc, in_grate);
			nm = mix(nm, ng, in_grate);
			mr = mix(mr, texture(grate_rough, ug).r, in_grate);
			mm = mix(mm, texture(grate_metal, ug).r, in_grate);
			mc = mix(vec3(dot(mc, DECOR_LUMA)), mc, metal_saturation) * metal_tint;
			col = mix(mc, pit_color, hole);
			tilt = vec3(nm.x, 0.0, -nm.y) * (1.0 - hole);
			rough = mix(mr, 1.0, hole);
			metallic = mm * metal_metallic * (1.0 - hole);
			height = mix(0.15, 1.0, hole);   // plaque en contrebas : l'eau s'y pose ; pas d'eau dans la fosse
			ao *= mix(0.85, 0.2, hole);
		} else {
			// joint sombre entre la pierre et la plaque
			col *= 0.25;
			ao *= 0.5;
			height = 0.0;
		}
	}

	// --- 3. teinte de la DA, variation, taches, suie
	if (!(has_inlay && max(d.x, d.y) < half_in)) {
		col = mix(vec3(dot(col, DECOR_LUMA)), col, saturation) * tint * value;
	}
	col *= 1.0 + (m_big - 0.5) * 2.0 * macro_variation;
	col *= mix(1.0, 1.0 - stain_dark, smoothstep(0.55, 0.85, m_mix) * (1.0 - height));
	float stone_here = (has_inlay && max(d.x, d.y) < half_in + inlay_rim) ? 0.0 : 1.0;
	// dalles inégales : deux octaves de bruit à ~3 m et ~1,3 m, chaud/froid et clair/sombre
	if (tone_variation > 0.0) {
		float t1 = texture(macro_tex, p / 3.1 + vec2(0.71, 0.05)).r - 0.5;
		float t2 = texture(macro_tex, p / 1.3 + vec2(0.23, 0.83)).b - 0.5;
		float tv = (t1 * 1.4 + t2 * 0.6) * tone_variation;
		vec3 hue = mix(vec3(0.97, 1.0, 1.04), vec3(1.05, 1.0, 0.93), clamp(0.5 + t1 * 3.0, 0.0, 1.0));
		col *= mix(vec3(1.0), (1.0 + tv) * mix(vec3(1.0), hue, min(tone_variation * 4.0, 1.0)), stone_here);
	}
	// crasse des joints : plus sombre, plus brune, plus mate, plus occluse
	// (pas sur les plaques de métal encastrées : leur hauteur est conventionnelle, posée pour l'eau)
	float crev = crevice_dark * smoothstep(crevice_height, crevice_height * 0.45, height) * stone_here;
	col = mix(col, col * crevice_tint * 0.55, crev);
	rough = mix(rough, 1.0, crev);
	ao *= 1.0 - crev * 0.5;
	// sommets polis (plus lisses et un peu plus clairs) là où l'on marche le plus (bruit à grande échelle)
	float polish = wear_polish * smoothstep(0.62, 0.85, height) * smoothstep(0.3, 0.7, m_big) * stone_here;
	rough = mix(rough, rough * 0.55, polish);
	col *= 1.0 + polish * 0.12;
	if (edge_half > 0.0) {
		col *= mix(1.0, edge_dark, smoothstep(edge_half - edge_width, edge_half, edge_d));
	}

	// --- 4. eau en bordure seulement
	float r = wet_square ? edge_d : length(p);
	float wet_here = mix(min(wet_amount, wet_center), wet_amount, smoothstep(wet_inner, max(wet_outer, wet_inner + 0.001), r));
	float damp = wet_here * smoothstep(0.2, 0.5, m_wet);
	// niveau de l'eau : plus haut là où le bruit d'humidité est fort ; elle remplit d'abord les creux (hauteur basse)
	float level = wet_here * (puddle_level + (m_wet - 0.5) * puddle_spread);
	float puddle = smoothstep(-0.02, 0.04, level - height);
	col *= mix(1.0, damp_dark, damp);
	rough = mix(rough, min(rough, damp_rough), damp);
	col *= mix(1.0, puddle_dark, puddle);
	rough = mix(rough, puddle_rough, puddle);
	metallic *= 1.0 - puddle;
	tilt *= 1.0 - puddle * 0.95;   // l'eau est plane

	vec3 n = normalize(wnorm + tilt);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = decor_desaturate(col);   // désaturation progressive du décor (audit du 2026-12-04, point 14)
	ROUGHNESS = rough;
	METALLIC = metallic;
	SPECULAR = 0.5;
	AO = mix(1.0, ao, ao_strength);
	AO_LIGHT_AFFECT = 0.25 * ao_strength;
}
