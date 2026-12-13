// Coque de garde d'un boss fermé (Astrarique, 2026-12-10) : un dôme violet de la Faille, presque transparent de face et
// net sur le pourtour (fresnel), parcouru d'un maillage d'hexagones qui défile lentement. Il dit « fermée : coups
// réduits » depuis la caméra de jeu sans cacher le boss. `flash` monte à chaque coup encaissé fermé (onde claire), puis
// retombe ; `alpha` fait apparaître ou disparaître la coque quand le boss se ferme ou s'ouvre.
// Additif, sans éclairage ni ombre : présentation seulement. Rendu : Compatibility et Forward+ ; aucune texture.
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.64, 0.36, 1.0, 1.0);
uniform float alpha = 1.0;
uniform float flash = 0.0;
uniform float energy = 1.2;
// Puissance du fresnel (plus haut = pourtour plus fin).
uniform float rim_power = 2.6;
// Opacité du maillage d'hexagones de face (0..1).
uniform float hex_strength = 0.35;
uniform float hex_scale = 9.0;
uniform float scroll = 0.08;

// Distance au bord de la cellule hexagonale la plus proche (0 au bord, ~0,5 au centre).
float hex_edge(vec2 p) {
	p *= hex_scale;
	vec2 r = vec2(1.0, 1.7320508);
	vec2 h = r * 0.5;
	vec2 a = mod(p, r) - h;
	vec2 b = mod(p - h, r) - h;
	vec2 g = dot(a, a) < dot(b, b) ? a : b;
	vec2 q = abs(g);
	return 0.5 - max(dot(q, normalize(r)), q.x);
}

void fragment() {
	float facing = clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0);
	float rim = pow(1.0 - facing, rim_power);
	float edge = 1.0 - smoothstep(0.0, 0.06, hex_edge(UV * vec2(2.0, 1.0) + vec2(TIME * scroll, 0.0)));
	float glow = rim + edge * hex_strength * (0.35 + 0.65 * rim) + flash * (0.25 + edge * 0.75);
	ALBEDO = mix(color.rgb, vec3(1.0), clamp(flash * 0.5, 0.0, 0.6)) * energy * glow * alpha;
}
