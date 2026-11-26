// Rochers et montagnes du Radôme 12 : roche gris-bleu, lichen, neige sur les faces tournées vers le ciel (et au-dessus
// de snow_line pour les montagnes). Coordonnées du monde.
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 rock : source_color = vec3(0.27, 0.28, 0.3);
uniform vec3 rock_b : source_color = vec3(0.18, 0.19, 0.21);
uniform vec3 lichen : source_color = vec3(0.42, 0.40, 0.26);
uniform vec3 snow : source_color = vec3(0.88, 0.9, 0.94);
uniform float snow_line = 1e6;
uniform float snow_slope = 0.75;
uniform float scale = 1.0;

varying vec3 wpos;
varying vec3 wnorm;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 p = wpos / scale;
	vec3 col = mix(rock, rock_b, rd_fbm(p * 0.8));
	col = mix(col, lichen, smoothstep(0.6, 0.8, rd_fbm(p * 1.5 + vec3(3.0))) * 0.5);
	float up = smoothstep(snow_slope - 0.1, snow_slope + 0.1, wnorm.y);
	float high = smoothstep(snow_line - 6.0, snow_line + 6.0, wpos.y + (rd_fbm(p * 0.3) - 0.5) * 30.0);
	float s = clamp(max(up * smoothstep(0.3, 0.5, rd_fbm(p * 0.7)), high * (0.75 + 0.25 * up)), 0.0, 1.0);
	col = mix(col, snow, s);
	ALBEDO = col;
	ROUGHNESS = mix(0.9, 0.55, s);
}
