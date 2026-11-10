// Sol de l'arène (moodboard « Arène industrielle ») : grandes dalles gris-bleu à joints décalés,
// grilles métalliques rectangulaires, un peu de mousse dans les joints.
// Bible artistique §6 : sol mat, sombre, peu texturé, aucune couleur de danger (rouge, vert, orange).
shader_type spatial;

uniform vec3 stone_a : source_color = vec3(0.17, 0.18, 0.20);
uniform vec3 stone_b : source_color = vec3(0.21, 0.22, 0.24);
uniform vec3 grout : source_color = vec3(0.10, 0.11, 0.12);
uniform vec3 grate : source_color = vec3(0.16, 0.16, 0.17);
uniform float tile_size = 2.0;

varying vec3 wpos;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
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
	if (h > 0.955) {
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
	vec3 moss = vec3(0.17, 0.21, 0.13);
	col = mix(col, mix(grout, moss, step(0.8, hash(cell * 3.1))), line);
	ALBEDO = col;
	ROUGHNESS = 0.92 - metal * 0.4;
	METALLIC = metal;
}
