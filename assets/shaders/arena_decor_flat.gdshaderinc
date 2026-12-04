// Matériau uni du décor de la Cour (bronze, cire, draperies), équivalent des anciens StandardMaterial3D sans texture,
// qui lit en plus la désaturation progressive du décor (decor_saturation.gdshaderinc). Inclus par
// arena_decor_flat.gdshader et arena_decor_cloth.gdshader (seul le render_mode diffère). Réglé par
// src/levels/arena/arena_materials.gd (`flat`).
#include "res://assets/shaders/decor_saturation.gdshaderinc"

uniform vec3 albedo : source_color = vec3(1.0);
uniform float metallic = 0.0;
uniform float roughness = 1.0;
// Lueur propre (cire des bougies) : non désaturée, comme les lumières de la scène
uniform vec3 emission : source_color = vec3(0.0);
uniform float emission_energy = 0.0;

void fragment() {
	ALBEDO = decor_desaturate(albedo);
	METALLIC = metallic;
	ROUGHNESS = roughness;
	EMISSION = emission * emission_energy;
}
