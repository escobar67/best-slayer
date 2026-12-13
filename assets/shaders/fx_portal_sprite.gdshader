// Panneau additif des portails (audit AAA 2026-12-09, constat 16, 2026-12-10) : lueur diffuse autour de la fente
// (flare_01) et étoile du flash d'apparition (star_06), toujours face à la caméra. `intensity` > 1 nourrit la lueur
// (glow). Fondu près de la caméra : ne bouche jamais l'écran. Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform vec4 color : source_color = vec4(1.0);
uniform float intensity = 1.0;
uniform float spin = 0.0;
uniform vec2 near_fade = vec2(0.8, 2.0);

varying float v_near;

void vertex() {
	float sx = length(MODEL_MATRIX[0].xyz);
	float sy = length(MODEL_MATRIX[1].xyz);
	vec3 pos = MODEL_MATRIX[3].xyz;
	v_near = smoothstep(near_fade.x, near_fade.y, length(CAMERA_POSITION_WORLD - pos));
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(INV_VIEW_MATRIX[0].xyz * sx, 0.0), vec4(INV_VIEW_MATRIX[1].xyz * sy, 0.0),
		vec4(INV_VIEW_MATRIX[2].xyz * sx, 0.0), vec4(pos, 1.0));
}

void fragment() {
	vec2 uv = UV - 0.5;
	uv = mat2(vec2(cos(spin), sin(spin)), vec2(-sin(spin), cos(spin))) * uv + 0.5;
	// fondu radial : la texture source ne tombe pas tout à fait à zéro au bord (aucun carré visible)
	float s = texture(tex, uv).r * smoothstep(0.5, 0.36, length(UV - 0.5));
	ALBEDO = color.rgb * intensity;
	ALPHA = clamp(s * v_near, 0.0, 1.0);
}
