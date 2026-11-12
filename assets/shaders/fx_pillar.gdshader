// Colonne de lumière (ultimes, montée de niveau) : bords fondus, base dense, sommet qui s'efface, filets verticaux.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.4, 0.9, 1.0, 1.0);
uniform float fade = 1.0;

void fragment() {
	float rim = pow(abs(dot(normalize(NORMAL), normalize(VIEW))), 2.2);
	float base = pow(clamp(UV.y * 2.0, 0.0, 1.0), 1.6);
	float streak = 0.55 + 0.45 * sin(UV.x * 90.0 + UV.y * 9.0);
	ALBEDO = mix(color.rgb, vec3(1.0), 0.35 * base * rim);
	ALPHA = clamp(color.a * fade * rim * base * streak, 0.0, 1.0);
}
