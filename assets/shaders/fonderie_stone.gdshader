// Pierre des arcades de « La Fonderie » (moodboard « Arène industrielle ») : grand appareil gris-bleu,
// joints sombres, suie au pied des murs, coulures de mousse sous les corniches. Mat, sans couleur de danger.
// Double face : sert aussi aux ogives construites à la main.
shader_type spatial;
render_mode cull_disabled;
#include "res://assets/shaders/occlusion_cutout.gdshaderinc"

uniform vec3 block_a : source_color = vec3(0.17, 0.18, 0.20);
uniform vec3 block_b : source_color = vec3(0.21, 0.22, 0.245);
uniform vec3 joint : source_color = vec3(0.075, 0.08, 0.09);
uniform vec3 moss : source_color = vec3(0.16, 0.19, 0.12);
uniform float block_w = 1.1;
uniform float block_h = 0.55;
uniform float moss_amount = 0.35;

varying vec3 wpos;
varying vec3 wnorm;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.3, 289.1))) * 15731.743);
}

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnorm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	// Occlusion caméra : percé autour du héros quand il est devant lui (occlusion_cutout.gdshaderinc)
	if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
			(INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) {
		discard;
	}
	vec2 uv;
	if (abs(wnorm.y) > 0.7) {
		uv = wpos.xz / vec2(block_w, block_w);           // dessus : dalles carrées
	} else {
		float u = abs(wnorm.x) > abs(wnorm.z) ? wpos.z : wpos.x;
		uv = vec2(u / block_w, wpos.y / block_h);
	}
	uv.x += step(1.0, mod(floor(uv.y), 2.0)) * 0.5;
	vec2 cell = floor(uv);
	vec2 f = fract(uv);
	float h = hash(cell);
	vec3 col = mix(block_a, block_b, h);
	col *= 0.93 + 0.07 * hash(floor(uv * 6.0) + cell);  // grain de la pierre
	float line = 1.0 - step(0.035, f.x) * step(0.07, f.y);
	col = mix(col, joint, line);
	// coulures de mousse : bandes verticales sous les joints horizontaux, rares
	float streak = step(0.82, hash(vec2(cell.x, 7.0))) * (1.0 - f.y) * step(0.5, hash(cell + 3.1));
	col = mix(col, moss, streak * moss_amount);
	// suie au pied
	col *= mix(0.6, 1.0, smoothstep(0.0, 1.8, wpos.y));
	ALBEDO = col;
	ROUGHNESS = 0.95;
}
