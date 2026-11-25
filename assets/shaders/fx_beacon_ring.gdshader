// Anneau de sol d'une balise : double cercle fin, graduations et étoiles à quatre branches (style Céleste).
// Disque posé au sol (QuadMesh couché). Additif, sans éclairage, sans texture, sans hasard.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(1.0, 0.79, 0.24, 1.0);
uniform float energy = 1.4;

float ring(float r, float at, float w) {
	return smoothstep(w, 0.0, abs(r - at));
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float ang = atan(p.y, p.x);
	float a = 0.0;
	a += ring(r, 0.92, 0.012) * 0.9;
	a += ring(r, 0.80, 0.008) * 0.55;
	a += ring(r, 0.55, 0.006) * 0.35;
	// Graduations entre les deux cercles extérieurs, 24 repères
	float tick = smoothstep(0.93, 1.0, abs(sin(ang * 12.0 + TIME * 0.15)));
	a += tick * step(0.80, r) * step(r, 0.92) * 0.6;
	// Quatre étoiles aux points cardinaux (branches fines)
	vec2 q = abs(vec2(cos(TIME * 0.12) * p.x + sin(TIME * 0.12) * p.y, -sin(TIME * 0.12) * p.x + cos(TIME * 0.12) * p.y));
	float star = smoothstep(0.035, 0.0, min(q.x, q.y)) * smoothstep(0.92, 0.55, max(q.x, q.y));
	a += star * 0.5;
	// Lueur centrale
	a += pow(clamp(1.0 - r, 0.0, 1.0), 3.0) * 0.55;
	a *= 1.0 - smoothstep(0.95, 1.0, r);
	ALBEDO = color.rgb * energy;
	ALPHA = clamp(a * color.a, 0.0, 1.0);
}
