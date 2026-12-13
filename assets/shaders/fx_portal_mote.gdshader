// Particules des portails (audit AAA 2026-12-09, constat 16, 2026-12-10) : traits aspirés vers la fente, braises qui
// s'en échappent, gerbe d'une apparition. Additif. `align` = 1 : panneau étiré le long de la vitesse (le processus de
// particules aligne Y sur la vitesse, particle_flag_align_y) ; 0 : face caméra. Couleur et fondu : COLOR (rampe de
// l'émetteur). Fondu près de la caméra. Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform float energy = 3.0;
uniform float align = 1.0;
uniform float stretch = 1.0;
uniform vec2 near_fade = vec2(0.6, 1.6);

varying float v_near;

void vertex() {
	vec3 pos = MODEL_MATRIX[3].xyz;
	float sx = length(MODEL_MATRIX[0].xyz);
	vec3 to_cam = CAMERA_POSITION_WORLD - pos;
	v_near = smoothstep(near_fade.x, near_fade.y, length(to_cam));
	to_cam = normalize(to_cam);
	mat4 m;
	if (align > 0.5) {
		vec3 y = normalize(MODEL_MATRIX[1].xyz);
		vec3 x = normalize(cross(y, to_cam));
		vec3 z = cross(x, y);
		m = mat4(vec4(x * sx, 0.0), vec4(y * sx * stretch, 0.0), vec4(z * sx, 0.0), vec4(pos, 1.0));
	} else {
		m = mat4(vec4(INV_VIEW_MATRIX[0].xyz * sx, 0.0), vec4(INV_VIEW_MATRIX[1].xyz * sx, 0.0),
			vec4(INV_VIEW_MATRIX[2].xyz * sx, 0.0), vec4(pos, 1.0));
	}
	MODELVIEW_MATRIX = VIEW_MATRIX * m;
}

void fragment() {
	float s = texture(tex, UV).r;
	ALBEDO = COLOR.rgb * energy;
	ALPHA = clamp(s * COLOR.a * v_near, 0.0, 1.0);
}
