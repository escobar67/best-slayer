// Relief de la pierre taillée (rendu AAA, 2026-12-06, Claude) : bords biseautés des dalles et des blocs, dalles
// légèrement gondolées, grain fin et taches à grande échelle, pour les shaders procéduraux de La Fonderie
// (fonderie_floor, fonderie_stone, fonderie_wall). Avant : aplats de couleur sans normale, la lumière glissait sur un
// sol et des murs parfaitement plats (référence : moodboard/arene-industrielle.png, dalles aux arêtes usées).
// Cible : Forward+, Mobile et Compatibilité. Coût : 3 lectures de la texture de bruit (`relief_noise`) par pixel, sans
// boucle ni branche ; sans texture liée, le bruit est nul (noir) : ni grain ni taches, seul le biseau reste.
//
// Défauts neutres (aucun relief) : chaque arène règle le sien (arena_fonderie.json > relief).
// Usage (repère local de la face : axe u, axe v, normale n, tous en coordonnées monde) :
//   vec2 tilt = relief_bevel(f, cell_size_m) + relief_warp(cell) + relief_grain(world_uv);
//   vec3 n_world = relief_normal(axis_u, axis_v, face_n, tilt);
//   NORMAL = normalize((VIEW_MATRIX * vec4(n_world, 0.0)).xyz);

group_uniforms relief;
// Bruit de valeur à grande échelle (assets/textures/arena/macro.png : R, G, B = trois bruits indépendants)
uniform sampler2D relief_noise : hint_default_black, filter_linear_mipmap, repeat_enable;
// Largeur du biseau des arêtes (m) et force de la pente (0 = arêtes vives)
uniform float relief_bevel_m = 0.06;
uniform float relief_bevel_strength = 0.0;
// Gondolage de chaque dalle ou bloc (inclinaison aléatoire, 0 = parfaitement plan)
uniform float relief_warp_strength = 0.0;
// Grain fin de la pierre : période du bruit (m) et force de la normale
uniform float relief_grain_m = 0.9;
uniform float relief_grain_strength = 0.35;
// Taches (salissure, usure) : période (m), assombrissement maximal, et éclaircissement des arêtes usées
uniform float relief_stain_m = 7.0;
uniform float relief_stain_dark = 0.28;
uniform float relief_edge_wear = 0.0;
group_uniforms;

float relief_hash(vec2 p) {
	return fract(sin(dot(p, vec2(269.5, 183.3))) * 43758.5453);
}

// Pente du biseau (repère de la face) : `f` position dans la dalle (0..1), `size_m` taille de la dalle (m).
// Vers un bord, la surface descend : la normale penche vers l'extérieur de la dalle.
vec2 relief_bevel(vec2 f, vec2 size_m) {
	vec2 d0 = f * size_m;                // distance (m) au bord bas / gauche
	vec2 d1 = (1.0 - f) * size_m;        // distance (m) au bord haut / droit
	float b = max(relief_bevel_m, 0.001);
	vec2 s0 = 1.0 - smoothstep(vec2(0.0), vec2(b), d0);
	vec2 s1 = 1.0 - smoothstep(vec2(0.0), vec2(b), d1);
	return (s1 - s0) * relief_bevel_strength;
}

// Éclat des arêtes usées (0..1) : 1 tout au bord du biseau, 0 sur le plat de la dalle.
float relief_edge(vec2 f, vec2 size_m) {
	vec2 d = min(f, 1.0 - f) * size_m;
	return 1.0 - smoothstep(0.0, max(relief_bevel_m, 0.001) * 1.4, min(d.x, d.y));
}

// Inclinaison propre à une dalle (identifiant `cell`) : les dalles ne sont pas toutes posées au même plan.
vec2 relief_warp(vec2 cell) {
	return (vec2(relief_hash(cell), relief_hash(cell + 17.3)) - 0.5) * 2.0 * relief_warp_strength;
}

// Grain fin : gradient du bruit (différences finies, 3 lectures) à la position `p` (m, dans le plan de la face).
vec2 relief_grain(vec2 p) {
	vec2 q = p / max(relief_grain_m, 0.01);
	float e = 0.02;
	float h0 = texture(relief_noise, q).g;
	float hx = texture(relief_noise, q + vec2(e, 0.0)).g;
	float hy = texture(relief_noise, q + vec2(0.0, e)).g;
	return -vec2(hx - h0, hy - h0) / e * 0.02 * relief_grain_strength;
}

// Facteur de couleur des taches à la position `p` (m) : 1 = propre, 1 - relief_stain_dark = le plus sale.
float relief_stain(vec2 p) {
	float s = texture(relief_noise, p / max(relief_stain_m, 0.01) + vec2(0.31, 0.77)).r;
	return mix(1.0, 1.0 - relief_stain_dark, smoothstep(0.45, 0.8, s));
}

// Normale monde : face `n` d'axes `u`, `v`, penchée de `tilt` (repère de la face).
vec3 relief_normal(vec3 u, vec3 v, vec3 n, vec2 tilt) {
	return normalize(n + u * tilt.x + v * tilt.y);
}
