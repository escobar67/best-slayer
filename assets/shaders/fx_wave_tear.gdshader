// Déchirure de vague (avis extérieur du 2026-12-05, retenu par Juan David) : à la place des arches permanentes, une
// fente verticale aux bords irréguliers s'ouvre dans l'air au point de porte, cramoisie (rouge des apparitions,
// gates.color ; violet en vague de Faille). Cœur sombre (d'où sortent les ennemis), lisière vive, halo doux autour.
// Forme volontairement différente du faisceau vertical des événements (fx_beacon) et des télégraphes au sol.
// `open` (0 → 1) et `energy` sont pilotés par wave_gate_marker.gd : ouverture en look.open_time s à l'annonce,
// pulsation pendant la pause, fermeture quand la file d'apparition est vide.
// Affichage seulement : l'animation vient du temps du shader (aucun hasard, aucun état de partie).
// Rendu : Forward+ et Compatibilité (aucune texture lue).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.784, 0.118, 0.18, 1.0);
uniform vec4 core_color : source_color = vec4(0.03, 0.01, 0.02, 1.0);
uniform float energy = 1.0;
uniform float open = 1.0;
uniform float width = 2.5;    // largeur de référence de la fente (m) ; le quad est 1,6 fois plus large (halo)
uniform float height = 4.0;   // hauteur de la fente (m)
uniform float max_open = 0.34; // demi-largeur de la fente à pleine ouverture, en part de width

varying vec3 local_pos;

void vertex() {
	local_pos = VERTEX;
}

// Bord irrégulier, déterministe : somme de sinus sur la hauteur (dents de la déchirure)
float jag(float y, float t) {
	return 0.55 * sin(y * 7.3 + 1.7) + 0.3 * sin(y * 17.9 + t * 0.6) + 0.15 * sin(y * 41.0 - t * 1.3);
}

void fragment() {
	float y = clamp(local_pos.y / height + 0.5, 0.0, 1.0);   // 0 = pied, 1 = sommet (QuadMesh centré)
	float shown = clamp(energy, 0.0, 1.0);
	float pulse = 0.85 + 0.15 * sin(TIME * 3.4);
	// profil : fente en fuseau, plus large au milieu, pointue aux deux bouts ; l'axe ondule un peu
	float spindle = pow(sin(3.14159 * y), 0.65);
	float axis = 0.06 * width * sin(y * 5.1 + 0.8) + 0.02 * width * sin(y * 13.0 + TIME * 0.7);
	float hw = max_open * width * 0.5 * spindle * clamp(open, 0.0, 1.0);
	float left = hw * (1.0 + 0.28 * jag(y * 4.0, TIME));
	float right = hw * (1.0 + 0.28 * jag(y * 4.0 + 9.0, TIME));
	float dx = local_pos.x - axis;
	float edge = mix(right, left, step(dx, 0.0));   // côté gauche ou droit, sans branchement
	float d = abs(dx) / max(edge, 0.001);   // 0 au centre, 1 sur la lisière
	// cœur sombre, lisière vive, halo qui s'éteint à 3 fois la demi-largeur (lisible de loin)
	float core = 1.0 - smoothstep(0.55, 0.8, d);
	float rim = smoothstep(0.45, 0.85, d) * (1.0 - smoothstep(0.95, 1.2, d));
	float halo = (1.0 - smoothstep(1.0, 3.0, d)) * 0.55;
	// filets qui remontent dans la fente (quelque chose arrive)
	float flow = 0.5 + 0.5 * sin(y * 22.0 - TIME * 5.0 + dx * 9.0);
	vec3 rim_col = mix(color.rgb, vec3(1.0, 0.35, 0.4), 0.18) * (0.9 + 0.2 * pulse);
	vec3 col = mix(core_color.rgb + color.rgb * 0.12 * flow, rim_col, clamp(rim + halo * (1.0 - core), 0.0, 1.0));
	float a = max(core * 0.96, max(rim, halo * pulse));
	a *= smoothstep(0.0, 0.05, y) * smoothstep(1.0, 0.95, y);
	ALBEDO = col;
	ALPHA = clamp(a * shown * color.a * step(0.001, hw), 0.0, 1.0);
}
