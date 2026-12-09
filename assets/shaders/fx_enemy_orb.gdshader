// Orbe des tirs ennemis (audit AAA 2026-12-09, constat 12 ; src/gameplay/enemies/projectile.gd). Avant : sphère
// unie vert pâle sans ombrage, lue comme un disque de débogage. Ici : sphère d'énergie au cœur chauffé à blanc,
// corps vert acide (code des tirs, bible § 4) qui s'éteint vers le bord, liseré net, et fondu quand l'orbe passe tout
// près de la caméra (plus de grand disque plein écran). Additif, sans éclairage ; Forward+ et Compatibility.
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec4 body_color : source_color = vec4(0.32, 1.0, 0.18, 1.0);
uniform vec4 core_color : source_color = vec4(0.92, 1.0, 0.85, 1.0);
// Énergie HDR (au-delà de ~1,1 la couleur nourrit la lueur de l'arène)
uniform float energy = 2.2;
uniform float core_energy = 3.5;
// Taille du cœur (0 = point, 1 = toute la sphère) et finesse du liseré
uniform float core_size = 0.45;
uniform float rim_power = 3.0;
uniform float rim_strength = 0.8;
// Fondu près de la caméra : invisible sous near_fade.x m, plein au-delà de near_fade.y m
uniform vec2 near_fade = vec2(0.8, 1.8);
// Battement lent du cœur (Hz) : l'orbe vit, sans tirage aléatoire
uniform float pulse_hz = 3.0;

void fragment() {
	float facing = clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0);
	float rim = pow(1.0 - facing, rim_power);
	float pulse = 0.9 + 0.1 * sin(TIME * TAU * pulse_hz);
	float core = smoothstep(1.0 - core_size, 1.0, facing) * pulse;
	float body = facing * facing;
	vec3 col = body_color.rgb * energy * (0.6 * body + rim_strength * rim) + core_color.rgb * core_energy * core;
	float dist = length(VERTEX);
	col *= smoothstep(near_fade.x, near_fade.y, dist);
	ALBEDO = col;
}
