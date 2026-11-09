// Contour « peint » (coque inversée) : passe suivante d'un matériau de personnage. Bible artistique §1, §3.
shader_type spatial;
render_mode unshaded, cull_front, depth_draw_opaque, shadows_disabled;

uniform vec4 color : source_color = vec4(0.04, 0.03, 0.05, 1.0);
uniform float width = 0.015;

void vertex() {
	VERTEX += NORMAL * width;
}

void fragment() {
	ALBEDO = color.rgb;
}
