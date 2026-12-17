// Faisceau d'annonce du mini-boss du Débordement (lot 8, pvp_miniboss_arrival.gd) : colonne de lumière à la couleur
// de l'équipe qui l'envoie, filets qui montent, base dense, sommet et bords fondus. Jamais blanche : la teinte reste
// celle de l'équipe, seule sa clarté varie. Aucune marque au sol.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.91, 0.64, 0.35, 0.55);
uniform float fade = 1.0;
uniform float rise_speed = 1.6;
uniform float pulse = 0.0;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

void fragment() {
	float rim = pow(abs(dot(normalize(NORMAL), normalize(VIEW))), 1.8);
	// UV.y : 0 en haut du cylindre, 1 à la base
	float base = pow(clamp(UV.y, 0.0, 1.0), 1.4);
	float top = smoothstep(0.0, 0.25, UV.y);
	float streaks = noise(vec2(UV.x * 26.0, UV.y * 5.0 + TIME * rise_speed));
	float motes = step(0.82, noise(vec2(UV.x * 60.0, UV.y * 22.0 + TIME * rise_speed * 2.4)));
	float body = 0.35 + 0.65 * streaks + 0.5 * motes;
	float beat = 1.0 + pulse * (0.5 + 0.5 * sin(TIME * 9.0));
	// la teinte reste celle de l'équipe (jamais poussée au-delà de 1, donc jamais blanche) : seule l'opacité varie
	ALBEDO = clamp(color.rgb, vec3(0.0), vec3(0.95));
	ALPHA = clamp(color.a * fade * rim * top * (0.3 + 0.7 * base) * body * beat, 0.0, 1.0);
}
