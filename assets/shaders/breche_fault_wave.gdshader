shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, blend_add, depth_draw_never;

uniform vec4 violet : source_color = vec4(0.68, 0.34, 1.0, 1.0);
uniform float progress : hint_range(0.0, 1.0) = 0.0;
uniform float fractures : hint_range(0.0, 1.0) = 1.0;

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float angle = atan(p.y, p.x);
	float edge = progress * 0.94;
	float ring_dist = (r - edge) * 61.0;
	float echo_dist = (r - edge + 0.075) * 43.0;
	float ring = exp(-ring_dist * ring_dist);
	float echo = exp(-echo_dist * echo_dist) * 0.44;
	float bend = 0.39 * sin(r * 27.0 + angle * 3.0) + 0.22 * sin(r * 65.0 - angle * 2.0);
	float spoke = 1.0 - smoothstep(0.01, 0.14, abs(sin(angle * 5.0 + bend)));
	float branch = 1.0 - smoothstep(0.01, 0.10, abs(sin(angle * 5.0 + bend + r * 1.9)));
	float cracks = max(spoke, branch * smoothstep(0.22, 0.62, r) * 0.65);
	cracks *= fractures * smoothstep(0.03, 0.14, r) * (1.0 - smoothstep(edge - 0.06, edge, r));
	float glow = (ring + echo + cracks * 0.75) * (1.0 - smoothstep(0.82, 1.0, progress));
	ALBEDO = mix(violet.rgb, vec3(0.90, 0.79, 1.0), clamp(ring * 0.55, 0.0, 1.0));
	EMISSION = violet.rgb * glow * 2.6;
	ALPHA = clamp(glow, 0.0, 1.0) * violet.a;
}
