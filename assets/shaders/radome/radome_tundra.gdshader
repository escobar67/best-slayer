// Sol hors de la piste du Radôme 12 : toundra de haute latitude (herbe sèche, mousse, gravier, plaques de neige).
// Coordonnées du monde. Désaturé (art bible : décor à saturation faible).
shader_type spatial;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform bool use_tex = false;
uniform sampler2D tex_albedo : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D tex_rough : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float tile = 4.0;
uniform float normal_depth = 1.0;

uniform vec3 grass : source_color = vec3(0.34, 0.32, 0.25);
uniform vec3 moss : source_color = vec3(0.27, 0.29, 0.22);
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
	float tex_r = 0.97;
	if (use_tex) {
		// casse la répétition : deux échelles tournées l'une par rapport à l'autre, fondues par un bruit large
		vec2 uv1 = wpos.xz / tile;
		vec2 uv2 = mat2(vec2(0.8, -0.6), vec2(0.6, 0.8)) * wpos.xz / (tile * 2.7) + vec2(0.37, 0.11);
		float bl = smoothstep(0.35, 0.65, rd_fbm(p * 0.05 + vec3(4.0)));
		vec3 t = mix(texture(tex_albedo, uv1).rgb, texture(tex_albedo, uv2).rgb, bl);
		// les taches de neige de la texture se répètent : on ne garde que la neige large du shader
		float tl = dot(t, vec3(0.333));
		t = mix(t, t * vec3(0.55, 0.52, 0.42) / max(tl, 0.05) * 0.42, smoothstep(0.55, 0.75, tl));
		col = mix(t, t * col / vec3(0.35, 0.33, 0.24), 0.35);
		col = mix(vec3(dot(col, vec3(0.333))), col, 0.62);   // planche : toundra peu saturée (mesure du 2026-11-27)
		tex_r = mix(texture(tex_rough, uv1).r, texture(tex_rough, uv2).r, bl);
		NORMAL_MAP = mix(texture(tex_normal, uv1).rgb, texture(tex_normal, uv2).rgb, bl);
		// au loin, la texture laisse place à la couleur large du shader (plus de motif répété à l'horizon)
		float far = smoothstep(35.0, 90.0, length(VERTEX));
		col = mix(col, mix(grass, moss, smoothstep(0.35, 0.65, rd_fbm(p * 0.25))) * (0.85 + 0.25 * rd_noise(p * 0.6)), far);
		NORMAL_MAP = mix(NORMAL_MAP, vec3(0.5, 0.5, 1.0), far);
		NORMAL_MAP_DEPTH = normal_depth;
	}
	float s = smoothstep(1.0 - snow_amount, 1.06 - snow_amount, rd_fbm(p * 0.18 + vec3(2.0)));
	col = mix(col, snow, s);
	ALBEDO = col;
	ROUGHNESS = mix(tex_r, 0.6, s);
}
