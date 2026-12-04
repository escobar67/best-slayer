// Sol de la Cour des Astres Morts (chantier arène, 2026-11-14) : dalles de pierre irrégulières, sombres, mates
// et légèrement humides (référence design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png).
// Textures procédurales (tools/textures/gen_arena_textures.py) projetées en coordonnées monde (une dalle de 8 m),
// répétition cassée par trois bruits à grande échelle (teinte, salissure, humidité).
// Bible artistique §6 : sol mat, sombre et peu contrasté au centre pour que télégraphes et cercles ressortent ;
// aucune couleur de danger.
shader_type spatial;
#include "res://assets/shaders/decor_saturation.gdshaderinc"

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D macro_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile_m = 14.0;
uniform vec3 tint : source_color = vec3(1.0);
uniform float normal_strength = 1.0;
// Humidité : part du sol mouillée (flaques diffuses) et rugosité des zones mouillées
uniform float wet_amount = 0.55;
uniform float wet_roughness = 0.22;
// Masque radial (audit 2026-12-04, point 15 ; src/levels/arena/floor_wet_mask.gd) : humidité au plus wet_center au
// centre, pleine au-delà de wet_outer m. Défauts neutres (pas de masque) ; réglages : arena_layout.json > floor_wet_mask.
uniform float wet_center = 1.0;
uniform float wet_inner = 0.0;
uniform float wet_outer = 1.0;
// Assombrissement du centre (lisibilité) : facteur au centre, rayon où il s'estompe
uniform float center_dark = 0.82;
uniform float center_radius = 16.0;
// Poussière claire vers le bord (pied des terrasses)
uniform vec3 dust : source_color = vec3(0.30, 0.29, 0.28);
uniform float dust_edge = 22.0;

varying vec3 wpos;
varying vec3 wnorm;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec2 uv = wpos.xz / tile_m;
	vec3 col = texture(albedo_tex, uv).rgb * tint;
	float rough = texture(rough_tex, uv).r;
	vec2 tn = texture(normal_tex, uv).xy * 2.0 - 1.0;
	// bruits à grande échelle (61 m, 23 m, 9 m) : aucune période commune avec la dalle de 8 m
	float m_big = texture(macro_tex, wpos.xz / 61.0).r;
	float m_mid = texture(macro_tex, wpos.xz / 23.0 + vec2(0.37, 0.71)).b;
	float m_wet = texture(macro_tex, wpos.xz / 37.0 + vec2(0.13, 0.29)).g;
	col *= mix(0.78, 1.18, m_big) * mix(0.92, 1.06, m_mid);
	// poussière vers le bord de la cour
	float r = length(wpos.xz);
	float edge = smoothstep(dust_edge, dust_edge + 8.0, max(abs(wpos.x), abs(wpos.z)));
	col = mix(col, dust * (0.6 + 0.4 * m_mid), edge * 0.35 * smoothstep(0.3, 0.7, m_mid));
	// humidité : flaques diffuses + fond des bassins
	float wet_here = mix(min(wet_amount, wet_center), wet_amount, smoothstep(wet_inner, max(wet_outer, wet_inner + 0.001), r));
	float wet = smoothstep(0.52, 0.72, m_wet) * wet_here;
	wet = max(wet, smoothstep(-0.05, -0.25, wpos.y) * 0.9);
	col *= mix(1.0, 0.62, wet);
	rough = mix(rough, wet_roughness, wet);
	tn *= mix(1.0, 0.45, wet);   // l'eau lisse le relief
	col *= mix(center_dark, 1.0, smoothstep(center_radius * 0.5, center_radius, r));
	vec3 n = normalize(wnorm + vec3(tn.x, 0.0, -tn.y) * normal_strength);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = decor_desaturate(col);   // désaturation progressive du décor (audit du 2026-12-04, point 14)
	ROUGHNESS = rough;
	SPECULAR = 0.45;
}
