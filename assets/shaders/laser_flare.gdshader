// Éclat lumineux face caméra (bouche du canon et impact du laser du Crapaud, 2026-12-10) : boule blanche, couronne
// acide et rayons fins qui tournent. `intensity` 0..1 pilote taille apparente et éclat ; `rays` = nombre de rayons.
// Additif, sans éclairage. Rendu : Forward+ et Compatibility ; aucune texture.
shader_type spatial;
// Sans test de profondeur : posé au sol ou dans la gueule, le quad serait sinon coupé net par le sol ou le corps.
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, depth_test_disabled, shadows_disabled;

uniform vec4 color : source_color = vec4(0.5, 1.0, 0.2, 1.0);
uniform vec4 core_color : source_color = vec4(1.0, 1.0, 0.9, 1.0);
uniform float intensity = 1.0;
uniform float energy = 3.0;
uniform float rays = 6.0;
uniform float spin = 1.5;

void vertex() {
	// Toujours face à la caméra, à la taille du quad (échelle du nœud gardée)
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1], INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
	MODELVIEW_MATRIX = MODELVIEW_MATRIX * mat4(vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
			vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0), vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
}

void fragment() {
	vec2 p = (UV - 0.5) * 2.0;
	float r = length(p);
	float a = atan(p.y, p.x) + TIME * spin;
	float k = clamp(intensity, 0.0, 1.5);
	float core = exp(-r * r * 26.0 / max(k, 0.05));
	float glow = exp(-r * r * 5.0) * (1.0 - smoothstep(0.7, 1.0, r));
	float star = pow(abs(cos(a * rays * 0.5)), 24.0) * (1.0 - smoothstep(0.1, 1.0, r)) * k;
	vec3 col = core_color.rgb * core * 2.0 + color.rgb * (glow * 0.9 + star * 0.7);
	ALBEDO = col * energy * k;
}
