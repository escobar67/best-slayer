// Cible au sol du laser du Crapaud (2026-12-10, demande de Juan David : « une cible se pose sur notre personnage »).
// Anneau à quatre crans qui tourne et se resserre pendant la visée ; figée (`locked` = 1), elle se fixe, s'éclaire et
// bat vite ; `fire` = 1 au tir (éclat). Dessinée sur un quad posé au sol (UV 0..1), rayon extérieur = bord du quad.
// Additif, sans éclairage. Rendu : Forward+ et Compatibility ; aucune texture.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.55, 1.0, 0.2, 1.0);
uniform vec4 lock_color : source_color = vec4(0.85, 1.0, 0.55, 1.0);
uniform float locked = 0.0;
uniform float fire = 0.0;
uniform float alpha = 1.0;
uniform float energy = 2.2;
uniform float spin = 1.6;

float ring(float r, float at, float w) { return 1.0 - smoothstep(0.0, w, abs(r - at)); }

void fragment() {
	vec2 p = (UV - 0.5) * 2.0;
	float r = length(p);
	float a = atan(p.y, p.x) + TIME * spin * (1.0 - locked);
	// Anneau extérieur coupé en quatre arcs, crans pointés vers le centre, point central
	float arcs = step(0.18, abs(sin(a * 2.0)));
	float outer = ring(r, 0.86, 0.05) * mix(arcs, 1.0, locked * 0.6);
	float inner = ring(r, 0.42, 0.035) * (0.5 + 0.5 * locked);
	float ticks = (1.0 - smoothstep(0.0, 0.05, abs(sin(a * 2.0 + 0.7854)) * r)) * step(0.5, r) * step(r, 0.8);
	float dot_c = 1.0 - smoothstep(0.05, 0.11, r);
	float fill = (1.0 - smoothstep(0.0, 0.9, r)) * (0.12 + 0.18 * locked);
	float beat = mix(1.0, 0.65 + 0.35 * sin(TIME * 28.0), locked);
	vec3 col = mix(color.rgb, lock_color.rgb, locked);
	float shape = outer + inner * 0.8 + ticks * 0.9 + dot_c + fill;
	ALBEDO = col * shape * energy * beat * alpha * (1.0 + fire * 3.0) * (1.0 - smoothstep(0.98, 1.0, r));
}
