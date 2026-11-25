// Faisceau de balise (Autel, Marchand, Faille) — refonte AAA 2026-11-25 : cœur incandescent, halo large, filets
// qui montent, pied lumineux et sommet qui se fond dans la nuit. Additif, sans éclairage, aucune texture lue.
// Affichage seulement ; l'animation vient du temps du shader (aucun hasard, aucun état de partie).
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(1.0, 0.79, 0.24, 1.0);
uniform float energy = 1.5;
uniform float streak_speed = 0.55;

void fragment() {
	float h = clamp(UV.y, 0.0, 1.0);          // 0 = haut du cylindre, 1 = bas (convention CylinderMesh)
	float up = 1.0 - h;                         // 0 = pied, 1 = sommet
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float core = pow(facing, 1.2);               // cœur au centre de la silhouette, bords fondus
	float halo = pow(facing, 3.0);
	float foot = pow(1.0 - up, 3.0);             // pied dense
	float top = pow(1.0 - up, 1.35);              // sommet qui s'efface
	float streak = 0.5 + 0.5 * sin(UV.x * 62.8318 * 3.0 + up * 14.0 - TIME * streak_speed * 6.0);
	streak = mix(0.55, 1.0, pow(streak, 2.0));
	float pulse = 0.9 + 0.1 * sin(TIME * 2.2);
	float a = (core * 0.55 + halo * 0.45) * top * streak * pulse + foot * core * 0.9;
	vec3 hot = mix(color.rgb, vec3(1.0), 0.55 * core * foot);
	ALBEDO = hot * energy;
	ALPHA = clamp(a * color.a, 0.0, 1.0);
}
