// Porte de vague (GDD Vagues & apparitions R9b, 2026-12-02) : arche lumineuse dressée au bord de l'arène, face au
// centre, et voile qui la remplit. Forme volontairement différente du faisceau vertical des événements (Autel,
// Marchand, Faille : fx_beacon) : une PORTE, pas une colonne. Additif, sans éclairage, aucune texture lue.
// veil = false : le cadre (montants et arc) ; veil = true : le voile, plus transparent, traversé de filets qui
// avancent vers l'arène. `energy` est piloté par wave_gate_marker.gd (annonce, vague en cours, fermeture).
// Affichage seulement : l'animation vient du temps du shader (aucun hasard, aucun état de partie).
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.88, 0.2, 0.12, 1.0);
uniform float energy = 1.0;
uniform float height = 4.6;
uniform bool veil = false;

varying vec3 local_pos;

void vertex() {
	local_pos = VERTEX;
}

void fragment() {
	float up = clamp(local_pos.y / height, 0.0, 1.0);   // 0 = sol, 1 = clé de l'arc
	float pulse = 0.85 + 0.15 * sin(TIME * 3.4);
	if (veil) {
		// voile : dense au pied, fondu vers le haut ; filets verticaux qui défilent
		float streak = 0.5 + 0.5 * sin(local_pos.x * 9.0 + sin(local_pos.y * 2.3 + TIME * 1.7) * 1.4);
		float flow = 0.5 + 0.5 * sin(local_pos.y * 5.0 - TIME * 4.0);
		float a = (0.3 + 0.3 * streak * flow) * pow(1.0 - up, 0.9) * pulse;
		ALBEDO = color.rgb * energy;
		ALPHA = clamp(a * color.a, 0.0, 1.0);
	} else {
		// cadre : cœur clair au pied, couleur pleine vers l'arc
		float a = mix(0.95, 0.6, up) * pulse;
		ALBEDO = mix(color.rgb, vec3(1.0, 0.85, 0.75), 0.25 * (1.0 - up)) * energy;
		ALPHA = clamp(a * color.a, 0.0, 1.0);
	}
}
