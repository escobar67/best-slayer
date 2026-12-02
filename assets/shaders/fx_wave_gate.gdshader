// Porte de vague (GDD Vagues & apparitions R9b, 2026-12-02) : arche lumineuse dressée au bord de l'arène, face au
// centre, et voile qui la remplit. Forme volontairement différente du faisceau vertical des événements (Autel,
// Marchand, Faille : fx_beacon) : une PORTE, pas une colonne. Mélange normal (et non additif) : en plein jour (Radôme)
// l'additif virait au rose pâle sur le ciel clair (capture du 2026-12-02) ; le rouge doit rester rouge. Sans
// éclairage, aucune texture lue. Rendu : Forward+ et Compatibilité.
// part = 0 : l'arête rouge de l'arche (l'encadrement de pierre est un matériau standard à part) ; 1 : le voile, traversé
// de filets qui descendent ; 2 : la lueur au sol devant la porte, dégradé doux SANS bord net (un télégraphe a un bord).
// `energy` est piloté par wave_gate_marker.gd (annonce, vague en cours, fermeture).
// Affichage seulement : l'animation vient du temps du shader (aucun hasard, aucun état de partie).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.88, 0.2, 0.12, 1.0);
uniform float energy = 1.0;
uniform float height = 4.6;
uniform int part = 0;
uniform float reach = 4.0;   // profondeur de la lueur au sol (m)

varying vec3 local_pos;

void vertex() {
	local_pos = VERTEX;
}

void fragment() {
	float up = clamp(local_pos.y / height, 0.0, 1.0);   // 0 = sol, 1 = clé de l'arc
	float pulse = 0.85 + 0.15 * sin(TIME * 3.4);
	float shown = clamp(energy, 0.0, 1.0);              // annonce 1, vague en cours ~0,55, fermée 0
	if (part == 1) {
		// voile : rideau rouge dense au pied, fondu vers le haut ; filets verticaux qui descendent
		float streak = 0.5 + 0.5 * sin(local_pos.x * 7.0 + sin(local_pos.y * 2.3 - TIME * 1.7) * 1.4);
		float flow = 0.5 + 0.5 * sin(local_pos.y * 4.0 + TIME * 3.0);
		float a = (0.32 + 0.3 * streak * flow) * mix(1.0, 0.25, up) * pulse;
		ALBEDO = color.rgb * 0.75;
		ALPHA = clamp(a * color.a * shown, 0.0, 0.6);
	} else if (part == 2) {
		// lueur au sol : local_pos.xz du plan (z de -reach/2 à +reach/2, +z côté porte), dégradé radial doux
		float along = clamp(0.5 + local_pos.z / reach, 0.0, 1.0);    // 1 = au pied de la porte
		float side = clamp(abs(local_pos.x) / (reach * 0.8), 0.0, 1.0);
		float a = pow(along, 1.2) * (1.0 - side * side) * 0.4 * pulse;   // 0,4 au pied, 0 à `reach` m
		ALBEDO = color.rgb;
		ALPHA = clamp(a * color.a * shown, 0.0, 1.0);
	} else {
		// arête : rouge plein, à peine plus clair au pied en restant rouge (éclaircir vers le blanc chaud le faisait
		// virer à l'orange, couleur du feu dans l'art bible) ; pulsation par la luminosité, sans dépasser la couleur
		ALBEDO = mix(color.rgb, vec3(1.0, 0.25, 0.25), 0.15 * (1.0 - up)) * (0.88 + 0.12 * pulse * shown);
		ALPHA = clamp(color.a * shown, 0.0, 1.0);
	}
}
