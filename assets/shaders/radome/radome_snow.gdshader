// Plaques de neige du Radôme 12 (rendu « AAA », 2026-11-27) : neige tassée et salie, bord déchiqueté (découpe par un
// bruit selon la distance au centre de la plaque), herbe qui perce. Les plaques sont des disques (build_nature.py).
shader_type spatial;
render_mode cull_disabled;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 snow : source_color = vec3(0.8, 0.83, 0.88);
uniform vec3 dirty : source_color = vec3(0.55, 0.55, 0.53);

varying vec3 wpos;
varying float rad;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	rad = length(VERTEX.xz) / 2.0;
}

void fragment() {
	float n = rd_fbm(wpos * 1.6);
	float holes = rd_fbm(wpos * 5.0 + vec3(3.0));
	if (rad + (n - 0.5) * 0.9 > 0.55 || holes > 0.7) {
		discard;
	}
	vec3 col = mix(snow, dirty, smoothstep(0.45, 0.75, rd_fbm(wpos * 3.0 + vec3(9.0))) * 0.6);
	col *= 0.9 + 0.12 * rd_noise(wpos * 30.0);   // grain
	ALBEDO = col;
	ROUGHNESS = 0.7;
	SPECULAR = 0.35;
}
