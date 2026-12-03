// Télégraphe au sol (audit visuel du 2026-12-03, axe 2 ; GDD IA ennemie R2, Boss scriptés § télégraphes) : remplace
// l'aplat de couleur pure qui « trouait l'image ». Trois couches, toutes à la couleur sémantique de l'attaque :
//   1. un voile translucide, plus dense près du bord (on lit la forme sans masquer le sol) ;
//   2. un bord lumineux fin (cœur blanchi + halo) qui s'intensifie avec la préparation ;
//   3. une jauge de timing : le remplissage avance de l'origine vers le bord (disque : du centre vers l'extérieur ;
//      couronne : de l'intérieur vers l'extérieur ; couloir : du départ vers le bout), avec un front lumineux. Plein =
//      le coup tombe. Les dernières fractions pulsent.
// `progress` = 1 : zone active (flamme du four, faisceau, flaque qui brûle) : voile plein et bord au maximum.
// Coordonnées : position LOCALE du maillage (mètres), aucune texture lue ; Forward+ et Compatibility.
// Formes : 0 = secteur de couronne (BossZones.sector_triangles, centre local en 0) ; 1 = couloir (BoxMesh, départ en
// z = +longueur/2, direction −z, comme BossZones.mark_corridor).
// Réglages : feedback.json > telegraph > decal (TelegraphDecal les passe ici).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform int shape = 0;
uniform vec4 tint : source_color = vec4(1.0, 0.15, 0.1, 1.0);
// Force d'ensemble (opacité demandée par l'appelant / opacité de référence), bornée côté script
uniform float strength = 1.0;
uniform float progress : hint_range(0.0, 1.0) = 0.0;
// Secteur
uniform float r_in = 0.0;
uniform float r_out = 3.0;
uniform float a0 = 0.0;
uniform float arc = 6.2831853;
// Couloir
uniform float half_w = 0.7;
uniform float length_m = 10.0;
// Apparence
uniform float veil_alpha = 0.12;
uniform float rim_veil_alpha = 0.16;
uniform float filled_alpha = 0.2;
// Densité du remplissage à l'origine, relative à celle du front (1 = aplat)
uniform float fill_tail = 0.35;
uniform float live_alpha = 0.22;
uniform float edge_m = 0.09;
uniform float glow_m = 0.45;
uniform float edge_alpha = 0.85;
uniform float glow_alpha = 0.32;
uniform float front_m = 0.28;
uniform float front_alpha = 0.55;
uniform float hdr_boost = 1.8;
uniform float whiten = 0.5;
// Teinte du voile et du remplissage (fraction de la couleur) ; le bord et le front gardent la couleur pleine
uniform float body_shade = 0.7;
uniform float hatch_m = 0.8;
uniform float hatch_alpha = 0.05;
uniform float hatch_speed = 0.5;
uniform float pulse_from = 0.72;
uniform float pulse_hz = 6.0;
uniform float pulse_alpha = 0.14;
uniform float max_alpha = 0.92;

varying vec3 lpos;
varying vec3 lnormal;

void vertex() {
	lpos = VERTEX;
	lnormal = NORMAL;
}

void fragment() {
	// Couloir (boîte plate) : seule la face du dessus dessine, sinon le dessous double le voile
	if (shape == 1 && lnormal.y < 0.5) {
		discard;
	}
	vec2 p = lpos.xz;
	float t_axis;
	float edge_d;
	float size_m;
	if (shape == 0) {
		float d = length(p);
		float span = max(r_out - r_in, 0.001);
		t_axis = clamp((d - r_in) / span, 0.0, 1.0);
		edge_d = r_out - d;
		if (r_in > 0.01) {
			edge_d = min(edge_d, d - r_in);
		}
		if (arc < 6.28) {
			float ang = mod(atan(p.y, p.x) - a0, 6.2831853);
			float da = min(ang, max(arc - ang, 0.0));
			edge_d = min(edge_d, d * sin(min(da, 1.5707963)));
		}
		size_m = span;
	} else {
		float along = length_m * 0.5 - p.y;
		t_axis = clamp(along / max(length_m, 0.001), 0.0, 1.0);
		edge_d = min(half_w - abs(p.x), min(along, length_m - along));
		size_m = length_m;
	}
	// Bord net mais sans escalier, quelle que soit la distance de la caméra
	float aa = smoothstep(0.0, max(fwidth(edge_d) * 1.5, 0.002), edge_d);

	float prog = clamp(progress, 0.0, 1.0);
	float live = step(0.999, prog);
	float charge = mix(0.55, 1.0, prog);
	// Voile : plus dense près du bord (la forme se lit, le centre reste transparent)
	float rim_veil = 1.0 - smoothstep(0.0, glow_m * 2.5, edge_d);
	// Jauge : partie déjà « remplie » et front lumineux qui avance
	float soft = 0.12 / max(size_m, 0.1);
	float filled = 1.0 - smoothstep(prog - soft, prog + soft * 0.25, t_axis);
	filled *= step(0.001, prog);
	// Le remplissage est plus dense juste derrière le front qu'à l'origine : on voit la vague avancer
	float behind = mix(fill_tail, 1.0, clamp(t_axis / max(prog, 0.001), 0.0, 1.0));
	filled *= mix(behind, 1.0, live);
	float front = exp(-pow((t_axis - prog) * size_m / front_m, 2.0)) * step(0.001, prog) * (1.0 - live);
	// Bord : cœur fin + halo
	float edge_core = 1.0 - smoothstep(edge_m * 0.5, edge_m, edge_d);
	float edge_glow = exp(-edge_d / glow_m);
	// Hachures lentes (matière d'énergie, très discrètes)
	float s = fract((p.x + p.y) / hatch_m - TIME * hatch_speed);
	float hatch = smoothstep(0.0, 0.08, s) * smoothstep(0.5, 0.42, s);
	// Dernier instant : pulsation
	float urgency = clamp((prog - pulse_from) / max(1.0 - pulse_from, 0.001), 0.0, 1.0) * (1.0 - live);
	float pulse = urgency * (0.5 + 0.5 * sin(TIME * 6.2831853 * pulse_hz));

	float a = veil_alpha + rim_veil_alpha * rim_veil + filled_alpha * filled + live_alpha * live
			+ front_alpha * front + (edge_alpha * edge_core + glow_alpha * edge_glow) * charge
			+ hatch_alpha * hatch + pulse_alpha * pulse;
	ALPHA = clamp(a * strength, 0.0, max_alpha) * aa;

	float hot = clamp(edge_core * charge + front + pulse * 0.5, 0.0, 1.0);
	// Intérieur un peu plus sombre que la teinte : sur un sol clair (jour), le voile colore au lieu de blanchir
	vec3 col = mix(tint.rgb * mix(body_shade, 1.0, hot), vec3(1.0), whiten * hot);
	ALBEDO = col * (1.0 + (hdr_boost - 1.0) * hot);
}
