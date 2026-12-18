// Pierre des arcades de « La Fonderie » (moodboard « Arène industrielle ») : grand appareil gris-bleu,
// joints sombres, suie au pied des murs, coulures de mousse sous les corniches. Mat, sans couleur de danger.
// Double face : sert aussi aux ogives construites à la main.
// Relief (2026-12-06, rendu AAA) : blocs biseautés aux arêtes usées, légèrement désaxés, grain et taches
// (stone_relief.gdshaderinc). Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;
render_mode cull_disabled;
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"
#include "res://assets/shaders/stone_relief.gdshaderinc"

uniform vec3 block_a : source_color = vec3(0.17, 0.18, 0.20);
uniform vec3 block_b : source_color = vec3(0.21, 0.22, 0.245);
uniform vec3 joint : source_color = vec3(0.075, 0.08, 0.09);
uniform vec3 moss : source_color = vec3(0.16, 0.19, 0.12);
uniform float block_w = 1.1;
uniform float block_h = 0.55;
uniform float moss_amount = 0.35;
// Pierre scannée (CC0, 2026-12-18) posée sur chaque bloc : grain, éclats et creux réels. 0 = ancien rendu.
uniform sampler2D scan_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D scan_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D scan_rough : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float scan_amount = 0.0;
uniform float scan_tile_m = 2.5;
uniform float scan_mean = 0.4;
uniform float scan_normal_strength = 0.6;
// Maçonnerie scannée ENTIÈRE (2026-12-18, « rendu le plus réaliste possible ») : la texture porte elle-même ses blocs,
// joints, coulures et relief ; les blocs procéduraux s'effacent. 0 = blocs procéduraux (+ grain scanné ci-dessus).
uniform float scan_full = 0.0;
uniform sampler2D scan_ao : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 scan_tint : source_color = vec3(0.19, 0.2, 0.225);
uniform float scan_saturation = 0.15;
uniform float scan_contrast = 1.0;
uniform float scan_ao_strength = 1.0;

varying vec3 wpos;
varying vec3 wnorm;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.3, 289.1))) * 15731.743);
}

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
	vec2 uv;
	// Repère de la face (axes monde) et taille d'un bloc (m), pour le relief
	vec3 axis_u;
	vec3 axis_v;
	vec2 block_m;
	vec2 face_m;
	if (abs(wnorm.y) > 0.7) {
		uv = wpos.xz / vec2(block_w, block_w);           // dessus : dalles carrées
		axis_u = vec3(1.0, 0.0, 0.0);
		axis_v = vec3(0.0, 0.0, 1.0);
		block_m = vec2(block_w);
		face_m = wpos.xz;
	} else {
		bool on_x = abs(wnorm.x) > abs(wnorm.z);
		float u = on_x ? wpos.z : wpos.x;
		uv = vec2(u / block_w, wpos.y / block_h);
		axis_u = on_x ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
		axis_v = vec3(0.0, 1.0, 0.0);
		block_m = vec2(block_w, block_h);
		face_m = vec2(u, wpos.y);
	}
	uv.x += step(1.0, mod(floor(uv.y), 2.0)) * 0.5;
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	float h = hash(cell);
	vec3 col = mix(block_a, block_b, h);
	// Anticrénelage (juge extérieur du 2026-12-18 : haut des remparts « pixelisé » de loin) : le grain s'efface quand
	// une cellule de grain tient sous le pixel, et les joints s'adoucissent sur la largeur d'un pixel
	vec2 px = fwidth(uv);
	float grain_fade = 1.0 - clamp(max(px.x, px.y) * 6.0 - 0.5, 0.0, 1.0);
	col *= 1.0 - 0.07 * grain_fade + 0.07 * grain_fade * hash(floor(uv * 6.0) + cell);  // grain de la pierre
	float jx = smoothstep(0.035 - px.x, 0.035 + px.x, f.x);
	float jy = smoothstep(0.07 - px.y, 0.07 + px.y, f.y);
	float line = 1.0 - jx * jy;
	col = mix(col, joint, line);
	// coulures de mousse : bandes verticales sous les joints horizontaux, rares
	float streak = step(0.82, hash(vec2(cell.x, 7.0))) * (1.0 - f.y) * step(0.5, hash(cell + 3.1));
	col = mix(col, moss, streak * moss_amount);
	// suie au pied
	col *= mix(0.6, 1.0, smoothstep(0.0, 1.8, wpos.y));
	// Relief : biseau des arêtes, bloc désaxé, grain ; arêtes usées un peu plus claires, taches
	vec2 tilt = relief_bevel(f, block_m) + relief_warp(cell) + relief_grain(face_m);
	float worn = relief_edge(f, block_m) * (1.0 - line);
	col *= relief_stain(face_m) * (1.0 + worn * relief_edge_wear);
	float scan_r = 0.95;
	if (scan_amount > 0.001) {
		// UV en mètres de la face, décalés par bloc : deux blocs voisins ne montrent pas le même morceau de pierre
		vec2 suv = face_m / scan_tile_m + hash(cell) * vec2(3.7, 5.3);
		// dérivées prises sur les UV continues : le décalage par bloc ne crée plus de points de mip à chaque joint
		vec2 dx = dFdx(face_m / scan_tile_m);
		vec2 dy = dFdy(face_m / scan_tile_m);
		vec3 sa = textureGrad(scan_albedo, suv, dx, dy).rgb;
		float sl = dot(sa, vec3(0.299, 0.587, 0.114));
		col *= mix(1.0, clamp(sl / max(scan_mean, 0.05), 0.3, 1.9), scan_amount * (1.0 - line));
		vec2 sn = textureGrad(scan_normal, suv, dx, dy).rg * 2.0 - 1.0;
		tilt += vec2(sn.x, -sn.y) * scan_normal_strength * scan_amount;
		scan_r = mix(0.95, mix(0.8, 1.0, textureGrad(scan_rough, suv, dx, dy).r), scan_amount);
	}
	if (scan_full > 0.5) {
		// UV continus en mètres de la face : l'appareil de la texture se lit d'un bloc à l'autre, sans raccord
		vec2 fuv = face_m / scan_tile_m;
		vec3 fa = texture(scan_albedo, fuv).rgb;
		float fl = dot(fa, vec3(0.299, 0.587, 0.114));
		vec3 fc = mix(vec3(fl), fa, scan_saturation) / max(fl, 0.002);
		float rel = pow(max(fl / max(scan_mean, 0.002), 0.0), scan_contrast);
		col = scan_tint * clamp(rel, 0.15, 2.6) * fc;
		col *= mix(1.0, texture(scan_ao, fuv).r, scan_ao_strength);
		col *= mix(0.6, 1.0, smoothstep(0.0, 1.8, wpos.y));   // suie au pied
		col *= relief_stain(face_m);
		vec2 fn = texture(scan_normal, fuv).rg * 2.0 - 1.0;
		tilt = vec2(fn.x, -fn.y) * scan_normal_strength;
		scan_r = mix(0.75, 1.0, texture(scan_rough, fuv).r);
		worn = 0.0;
	}
	vec3 n = relief_normal(axis_u, axis_v, wnorm, tilt);
	n = FRONT_FACING ? n : -n;   // double face : la face arrière prend la normale opposée
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = col;
	ROUGHNESS = scan_r - worn * 0.1;
}
