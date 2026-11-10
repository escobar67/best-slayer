shader_type spatial;
// Image rémanente du dash : silhouette en énergie turquoise du Fantassin (bible §5), bords lumineux, fissures.
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled;

uniform vec4 energy : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform float alpha = 1.0;
uniform float crack_scale = 9.0;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// Cellules de Voronoï : bords = fissures d'énergie
float cracks(vec3 p) {
	vec2 q = p.xy * crack_scale + p.z * 3.0;
	vec2 i = floor(q); vec2 f = fract(q);
	float d1 = 8.0, d2 = 8.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
		vec2 g = vec2(float(x), float(y));
		vec2 o = vec2(hash(i + g), hash(i + g + 17.0));
		float d = length(g + o - f);
		if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
	}
	return 1.0 - smoothstep(0.0, 0.08, d2 - d1);
}

void fragment() {
	float fres = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 2.0);
	vec3 wp = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
	float c = cracks(wp);
	float a = (0.12 + fres * 0.75 + c * 0.6) * alpha;
	ALBEDO = energy.rgb * a * 1.6 + vec3(c * 0.35 * alpha);
}
