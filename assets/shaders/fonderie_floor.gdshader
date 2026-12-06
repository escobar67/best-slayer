// Sol de l'arène (moodboard « Arène industrielle ») : grandes dalles gris-bleu à joints décalés,
// grilles métalliques rectangulaires, un peu de mousse dans les joints.
// Bible artistique §6 : sol mat, sombre, peu texturé, aucune couleur de danger (rouge, vert, orange).
// Relief (2026-12-06, rendu AAA) : arêtes biseautées et usées, dalles gondolées, grain et taches
// (stone_relief.gdshaderinc). Sans texture `relief_noise`, seul le biseau s'ajoute.
// Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;
#include "res://assets/shaders/stone_relief.gdshaderinc"

uniform vec3 stone_a : source_color = vec3(0.17, 0.18, 0.20);
uniform vec3 stone_b : source_color = vec3(0.21, 0.22, 0.24);
uniform vec3 grout : source_color = vec3(0.10, 0.11, 0.12);
uniform vec3 grate : source_color = vec3(0.16, 0.16, 0.17);
uniform float tile_size = 2.0;
uniform vec3 moss : source_color = vec3(0.17, 0.21, 0.13);
// Part des dalles remplacées par une grille (0,045 = réglage historique de l'arène)
uniform float grate_chance = 0.045;
// Pas de grille aléatoire dans le carré central de ce demi-côté (0 = partout) : centre propre, détails au bord
uniform float grate_clear_half = 0.0;
// Assombrissement des dalles près des murs (0 = désactivé) : demi-côté où il est maximal, largeur du fondu
uniform float edge_half = 0.0;
uniform float edge_width = 6.0;
uniform float edge_dark = 0.7;

varying vec3 wpos;
varying vec3 wnorm;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	// dalles 2:1 à joints décalés d'une rangée sur l'autre
	vec2 uv = wpos.xz / vec2(tile_size * 1.6, tile_size * 0.8);
	uv.x += 0.5 * mod(floor(uv.y), 2.0);
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	float h = hash(cell);
	vec3 col = mix(stone_a, stone_b, h);
	float metal = 0.0;
	float edge_d = max(abs(wpos.x), abs(wpos.z));
	// centre de la dalle (monde) : une dalle est entièrement grille ou entièrement pierre
	vec2 cc = vec2((cell.x + 0.5 - 0.5 * mod(cell.y, 2.0)) * tile_size * 1.6, (cell.y + 0.5) * tile_size * 0.8);
	float cell_d = max(abs(cc.x), abs(cc.y));
	if (h > 1.0 - grate_chance && cell_d > grate_clear_half) {
		// grille : barreaux
		float bar = step(0.72, fract(f.x * 6.0));
		col = mix(grate, vec3(0.03), bar);
		metal = 0.5;
	} else {
		// usure de la pierre
		col *= 0.92 + 0.08 * hash(floor(uv * 7.0) + cell);
	}
	float j = 0.012;
	float line = 1.0 - step(j, f.x) * step(j, f.y) * step(f.x, 1.0 - j) * step(f.y, 1.0 - j);
	col = mix(col, mix(grout, moss, step(0.8, hash(cell * 3.1))), line);
	if (edge_half > 0.0) {
		col *= mix(1.0, edge_dark, smoothstep(edge_half - edge_width, edge_half, edge_d));
	}
	// Relief : biseau des arêtes (dalle de tile_size × 1,6 sur tile_size × 0,8 m), gondolage, grain
	vec2 slab_m = vec2(tile_size * 1.6, tile_size * 0.8);
	vec2 tilt = relief_bevel(f, slab_m) + relief_warp(cell) + relief_grain(wpos.xz);
	float worn = relief_edge(f, slab_m) * (1.0 - line);
	col *= relief_stain(wpos.xz) * (1.0 + worn * relief_edge_wear);
	vec3 n = relief_normal(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), wnorm, tilt);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = col;
	// Arêtes usées un peu plus lisses (polies par le passage), plat mat
	ROUGHNESS = 0.92 - metal * 0.4 - worn * 0.12;
	METALLIC = metal;
}
