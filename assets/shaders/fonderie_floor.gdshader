// Sol de « La Fonderie » : dalles sombres et mates, quelques grilles métalliques, joints.
// Bible artistique §6 : sol mat, sombre, peu texturé, aucune couleur de danger (rouge, vert, orange).
shader_type spatial;

uniform vec3 stone_a : source_color = vec3(0.12, 0.125, 0.14);
uniform vec3 stone_b : source_color = vec3(0.15, 0.145, 0.155);
uniform vec3 grout : source_color = vec3(0.07, 0.065, 0.07);
uniform vec3 grate : source_color = vec3(0.10, 0.105, 0.115);
uniform float tile_size = 2.0;

varying vec3 wpos;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec2 uv = wpos.xz / tile_size;
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	float h = hash(cell);
	vec3 col = mix(stone_a, stone_b, h);
	float metal = 0.0;
	if (h > 0.93) {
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
	col = mix(col, grout, line);
	ALBEDO = col;
	ROUGHNESS = 0.92 - metal * 0.4;
	METALLIC = metal;
}
