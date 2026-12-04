// Grille de sol affleurante de La Fonderie (moodboard « Arène industrielle ») : cadre de fer, barreaux
// serrés, fond noir. Posée à plat au ras des dalles, sans collision. Sol mat : aucune couleur de danger.
shader_type spatial;
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform vec3 iron : source_color = vec3(0.17, 0.165, 0.16);
uniform vec3 rust : source_color = vec3(0.26, 0.15, 0.10);
uniform vec3 pit : source_color = vec3(0.015, 0.015, 0.02);
uniform float bars = 16.0;      // nombre de barreaux sur la longueur
uniform float frame = 0.06;     // largeur du cadre (UV)

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void fragment() {
	// Occlusion caméra : percé autour du héros quand il est devant lui (occlusion_cutout.gdshaderinc)
	if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
			(INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) {
		discard;
	}
	vec2 uv = UV;
	float border = 1.0 - step(frame, uv.x) * step(frame, uv.y) * step(uv.x, 1.0 - frame) * step(uv.y, 1.0 - frame);
	float bar = step(0.55, fract(uv.x * bars));
	vec3 metal = mix(iron, rust, 0.35 * hash(floor(uv * vec2(bars, 3.0))));
	vec3 col = mix(pit, metal, max(bar, border));
	ALBEDO = col;
	ROUGHNESS = 0.8;
	METALLIC = 0.35 * max(bar, border);
}
