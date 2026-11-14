// Sol de l'arène (moodboard « Arène industrielle ») : grandes dalles gris-bleu à joints décalés,
// grilles métalliques rectangulaires, un peu de mousse dans les joints.
// Bible artistique §6 : sol mat, sombre, peu texturé, aucune couleur de danger (rouge, vert, orange).
shader_type spatial;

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
// Rugosité des dalles et écart d'une dalle à l'autre (dalles humides des Astres morts : 0,55 et 0,25)
uniform float base_roughness = 0.92;
uniform float roughness_spread = 0.0;
// Forme des dalles : rapport longueur / largeur (1,6 et 0,8 : dalles deux fois plus longues que larges)
uniform vec2 tile_ratio = vec2(1.6, 0.8);

varying vec3 wpos;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	// dalles 2:1 à joints décalés d'une rangée sur l'autre
	vec2 uv = wpos.xz / (tile_size * tile_ratio);
	uv.x += 0.5 * mod(floor(uv.y), 2.0);
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	float h = hash(cell);
	vec3 col = mix(stone_a, stone_b, h);
	float metal = 0.0;
	float edge_d = max(abs(wpos.x), abs(wpos.z));
	// centre de la dalle (monde) : une dalle est entièrement grille ou entièrement pierre
	vec2 cc = vec2((cell.x + 0.5 - 0.5 * mod(cell.y, 2.0)) * tile_size * tile_ratio.x, (cell.y + 0.5) * tile_size * tile_ratio.y);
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
	ALBEDO = col;
	ROUGHNESS = clamp(base_roughness - roughness_spread * hash(cell + 11.7) - metal * 0.4, 0.05, 1.0);
	METALLIC = metal;
}
