// Sol hors de la piste du Radôme 12 : toundra de haute latitude (herbe sèche, mousse, gravier, plaques de neige).
// Coordonnées du monde. Désaturé (art bible : décor à saturation faible).
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 grass : source_color = vec3(0.36, 0.33, 0.22);
uniform vec3 moss : source_color = vec3(0.26, 0.30, 0.19);
uniform vec3 gravel : source_color = vec3(0.34, 0.34, 0.33);
uniform vec3 snow : source_color = vec3(0.86, 0.88, 0.92);
uniform float snow_amount = 0.3;

varying vec3 wpos;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec3 p = vec3(wpos.x, 0.0, wpos.z);
	vec3 col = mix(grass, moss, smoothstep(0.35, 0.65, rd_fbm(p * 0.25)));
	col = mix(col, gravel, smoothstep(0.55, 0.75, rd_fbm(p * 0.4 + vec3(7.0))) * 0.7);
	col *= 0.85 + 0.25 * rd_noise(p * 6.0);
	float s = smoothstep(1.0 - snow_amount, 1.06 - snow_amount, rd_fbm(p * 0.18 + vec3(2.0)));
	col = mix(col, snow, s);
	ALBEDO = col;
	ROUGHNESS = mix(0.97, 0.6, s);
}
