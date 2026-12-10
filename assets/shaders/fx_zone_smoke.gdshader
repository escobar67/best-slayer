// Fumée des zones au sol (retour AAA du 2026-12-10) : volutes sombres de l'atlas (canal B, fumées CC0 Kenney), face
// caméra, tournées au hasard, qui montent, s'ouvrent et se déchirent. Le bas de la volute garde la lueur de la zone
// (feu orange, vapeur verte de l'acide) au début de sa vie : la fumée est éclairée par dessous. Mélange alpha.
// Âge : INSTANCE_CUSTOM.y ; hasard : INSTANCE_CUSTOM.z. Cible : Forward+ et Compatibility ; 2 lectures de texture.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D atlas_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
// Couleur de la fumée et part de lueur gardée par dessous (la teinte vient de COLOR)
uniform vec4 smoke : source_color = vec4(0.07, 0.06, 0.06, 1.0);
uniform float underglow = 1.4;
uniform float max_alpha = 0.55;
uniform vec2 near_fade = vec2(0.8, 2.0);

varying float v_age;
varying float v_rnd;
varying float v_near;

void vertex() {
	v_age = INSTANCE_CUSTOM.y;
	v_rnd = INSTANCE_CUSTOM.z;
	vec3 pos = MODEL_MATRIX[3].xyz;
	float sx = length(MODEL_MATRIX[0].xyz);
	v_near = smoothstep(near_fade.x, near_fade.y, length(CAMERA_POSITION_WORLD - pos));
	float a = INSTANCE_CUSTOM.x;
	vec3 cx = INV_VIEW_MATRIX[0].xyz;
	vec3 cy = INV_VIEW_MATRIX[1].xyz;
	vec3 x = cx * cos(a) + cy * sin(a);
	vec3 y = -cx * sin(a) + cy * cos(a);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(x * sx, 0.0), vec4(y * sx, 0.0), vec4(INV_VIEW_MATRIX[2].xyz * sx, 0.0),
			vec4(pos, 1.0));
}

void fragment() {
	float age = clamp(v_age, 0.0, 0.999);
	float idx = floor(v_rnd * 3.999);
	vec2 c = vec2(mod(idx, 2.0), floor(idx / 2.0));
	vec2 n = vec2(texture(noise_tex, UV * 0.7 + vec2(v_rnd, TIME * 0.05)).r - 0.5, 0.0) * 0.06;
	float m = texture(atlas_tex, (clamp(UV + n, 0.01, 0.99) + c) * 0.5).b;
	// Se déchire en vieillissant : les parties claires tiennent le plus longtemps
	float tear = texture(noise_tex, UV * 1.3 + v_rnd * 7.0).r;
	float th = smoothstep(0.35, 1.0, age) * 0.8;
	float dens = m * smoothstep(th, th + 0.25, m * 0.6 + tear * 0.4);
	float glow = (1.0 - smoothstep(0.0, 0.55, age)) * smoothstep(0.3, 1.0, UV.y) * underglow;
	ALBEDO = smoke.rgb + COLOR.rgb * glow * m;
	ALPHA = clamp(dens * max_alpha * COLOR.a * v_near * smoothstep(0.0, 0.15, age), 0.0, 1.0);
}
