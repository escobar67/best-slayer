// Barre de vie 3D toujours tournée vers la caméra, dessinée en une seule surface.
shader_type spatial;
render_mode unshaded, depth_test_disabled, cull_disabled, shadows_disabled;

instance uniform float fill = 1.0;
instance uniform float trail = 1.0;
// Opacité de la barre : baissée quand elle passe sur le héros local à l'écran (src/vfx/hero_readability.gd)
instance uniform float fade = 1.0;
uniform vec4 fill_color : source_color = vec4(0.9, 0.18, 0.15, 1.0);
uniform vec4 trail_color : source_color = vec4(1.0, 0.95, 0.85, 1.0);
uniform vec4 empty_color : source_color = vec4(0.12, 0.1, 0.12, 0.9);
uniform vec4 border_color : source_color = vec4(0.02, 0.02, 0.03, 0.9);

void vertex() {
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
		INV_VIEW_MATRIX[0] * length(MODEL_MATRIX[0].xyz),
		INV_VIEW_MATRIX[1] * length(MODEL_MATRIX[1].xyz),
		INV_VIEW_MATRIX[2],
		MODEL_MATRIX[3]);
	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);
}

void fragment() {
	vec4 col = border_color;
	float bx = 0.02;
	float by = 0.2;
	if (UV.x > bx && UV.x < 1.0 - bx && UV.y > by && UV.y < 1.0 - by) {
		float u = (UV.x - bx) / (1.0 - 2.0 * bx);
		if (u < fill) {
			col = fill_color;
		} else if (u < trail) {
			col = trail_color;
		} else {
			col = empty_color;
		}
	}
	ALBEDO = col.rgb;
	ALPHA = col.a * fade;
}
