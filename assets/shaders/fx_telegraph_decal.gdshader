// Télégraphe au sol (audit visuel du 2026-12-03, axe 2 ; refonte AAA du 2026-12-08 ; GDD IA ennemie R2, Boss scriptés
// § télégraphes, Feedback et juice § Télégraphes). Refonte du 2026-12-10 (Juan David : « je ne veux plus voir ces
// cercles […] ni les éclairs au sol en forme de racine ») : plus aucun trait géométrique ; la zone se lit comme une
// matière qui s'allume sur le sol. Toutes les couches sont à la couleur sémantique de l'attaque :
//   1. un voile translucide assombri, plus dense près du bord (on lit la forme sans masquer le sol) ;
//   2. une matière d'énergie animée selon l'élément (`pattern`, choisi d'après la teinte par TelegraphDecal) :
//      0 = sol qui chauffe (plaques de braise : corps à corps rouge, feu et explosions orange),
//      1 = bulles d'acide (vert acide des tirs), 2 = nappes d'énergie tourbillonnantes (violet de la Faille, bleu de la foudre) ;
//   3. des chevrons qui avancent dans le sens d'un couloir (plus d'ondes concentriques sur les disques) ;
//   4. un bord organique : contour déformé par un bruit lent, lueur éteinte par plaques (braises), sans ligne fantôme ;
//   5. une jauge de timing : le remplissage avance de l'origine vers le bord avec un front lumineux irrégulier.
//      Plein = le coup tombe. Les dernières fractions pulsent ;
//   6. un rideau de lumière vertical sur le pourtour (maillage enfant, UV2.x = 1, UV2.y = hauteur 0 → 1), coupé en
//      langues qui montent avec la préparation : la zone se lit en volume depuis la caméra ;
//   7. `release` (0 → 1) : après le coup, la zone flambe puis se consume par plaques (TelegraphDecal.burn_out).
// `progress` = 1 : zone active (flamme du four, faisceau, flaque qui brûle) : voile plein et bord au maximum.
// Coordonnées : position LOCALE du maillage (mètres), aucune texture lue ; Forward+ et Compatibility.
// Formes : 0 = secteur de couronne (BossZones.sector_triangles, centre local en 0) ; 1 = couloir (BoxMesh, départ en
// z = +longueur/2, direction −z, comme BossZones.mark_corridor).
// Réglages : feedback.json > telegraph > decal (TelegraphDecal les passe ici).
// fog_disabled (2026-12-10) : le brouillard bleu de nuit délavait la couleur réservée du danger au loin, comme les effets.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform int shape = 0;
uniform int pattern = 0;
uniform vec4 tint : source_color = vec4(1.0, 0.15, 0.1, 1.0);
// Force d'ensemble (opacité demandée par l'appelant / opacité de référence), bornée côté script
uniform float strength = 1.0;
uniform float progress : hint_range(0.0, 1.0) = 0.0;
uniform float release : hint_range(0.0, 1.0) = 0.0;
// Graine (varie d'une marque à l'autre : deux zones voisines ne se fendent pas pareil)
uniform float seed = 0.0;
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
// Matière d'énergie (motif de l'élément) : échelle en mètres, opacité, part qui brille (cœur chaud)
uniform float pattern_m = 1.1;
uniform float pattern_alpha = 0.35;
uniform float pattern_hot = 0.6;
// Ondes de direction : écart en mètres, vitesse (écarts par seconde), opacité
uniform float flow_m = 0.9;
uniform float flow_speed = 1.2;
uniform float flow_alpha = 0.18;
// Front irrégulier : amplitude en mètres
uniform float front_jitter_m = 0.25;
// Ligne fantôme intérieure : distance au bord (m), opacité
uniform float ghost_m = 0.32;
uniform float ghost_alpha = 0.35;
// Grésillement du bord (0 = bord régulier)
uniform float edge_flicker = 0.3;
// Bord organique (2026-12-10, Juan David : « plus aucun cercle ») : amplitude (m) du bruit qui déforme le contour
// dessiné, et part du bord éteinte par plaques (0 = bord continu)
uniform float edge_wobble_m = 0.3;
uniform float edge_breakup = 0.55;
// Rideau de lumière : hauteur pleine (m), part de la hauteur au début de la préparation, opacité au pied
uniform float curtain_h = 0.9;
uniform float curtain_min = 0.3;
uniform float curtain_alpha = 0.55;
// Après le coup : éclat blanc au début de `release`
uniform float release_flash = 1.6;
// Fin de zone (audit ondes 2026-12-13, « taches de léopard ») : grain fin et braise discrète, l'impact prend le relais
uniform float burn_scale = 2.4;
uniform float burn_ember_alpha = 0.35;

varying vec3 lpos;
varying vec3 lnormal;
varying float curtain;
varying float vh;

float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

vec2 hash22(vec2 p) {
	float n = hash21(p);
	return vec2(n, hash21(p + n + 17.0));
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), u.x),
			mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), u.x), u.y);
}

float fbm(vec2 p) {
	float v = 0.0;
	float a = 0.5;
	for (int i = 0; i < 3; i++) {
		v += a * vnoise(p);
		p = p * 2.03 + vec2(1.7, 9.2);
		a *= 0.5;
	}
	return v / 0.875;
}

// Voronoï : x = distance au germe le plus proche (F1), y = F2 − F1 (petit = sur une arête), z = hasard de la cellule
vec3 voronoi(vec2 p, float t) {
	vec2 n = floor(p);
	vec2 f = fract(p);
	float f1 = 8.0;
	float f2 = 8.0;
	float id = 0.0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = vec2(float(i), float(j));
			vec2 o = hash22(n + g);
			o = 0.5 + 0.38 * sin(t + 6.2831853 * o);
			float d = length(g + o - f);
			if (d < f1) {
				f2 = f1;
				f1 = d;
				id = hash21(n + g + 3.1);
			} else if (d < f2) {
				f2 = d;
			}
		}
	}
	return vec3(f1, f2 - f1, id);
}

void vertex() {
	curtain = step(0.5, UV2.x);
	vh = UV2.y;
	if (curtain > 0.5) {
		float charge_h = mix(curtain_min, 1.0, clamp(progress, 0.0, 1.0)) * (1.0 - 0.6 * release);
		VERTEX.y += vh * curtain_h * charge_h;
	}
	lpos = VERTEX;
	lnormal = NORMAL;
}

void fragment() {
	// Couloir (boîte plate) : seule la face du dessus dessine, sinon le dessous double le voile
	if (curtain < 0.5 && shape == 1 && lnormal.y < 0.5) {
		discard;
	}
	vec2 p = lpos.xz;
	float prog = clamp(progress, 0.0, 1.0);
	float rel = clamp(release, 0.0, 1.0);
	float live = step(0.999, prog);
	float charge = mix(0.55, 1.0, prog);
	float urgency = clamp((prog - pulse_from) / max(1.0 - pulse_from, 0.001), 0.0, 1.0) * (1.0 - live);
	float pulse = urgency * (0.5 + 0.5 * sin(TIME * 6.2831853 * pulse_hz));
	// Après le coup : éclat bref puis extinction
	float flash = release_flash * exp(-rel * 9.0) * step(0.0001, rel);
	vec3 white = vec3(1.0);

	if (curtain > 0.5) {
		// Rideau de lumière : dense au pied, s'efface vers le haut ; stries qui montent (chaleur, énergie)
		float fade = pow(1.0 - clamp(vh, 0.0, 1.0), 2.2);
		float run = dot(p, vec2(1.7, -1.3));
		float streak = vnoise(vec2(run * 2.6 + seed, vh * 2.5 - TIME * 1.8));
		// Voile strié qui s'efface vers le haut, coupé en langues de lumière (plus de liseré continu au pied : il
		// dessinait un cercle au sol, 2026-12-10)
		float foot = 0.0;
		float tongues = smoothstep(0.3, 0.7, vnoise(vec2(run * 0.9 + seed * 2.0, TIME * 0.7)));
		float a = curtain_alpha * fade * (0.2 + 0.8 * streak) * tongues * mix(0.35, 1.0, prog);
		a += pulse_alpha * pulse * fade + live_alpha * live * fade;
		a *= (1.0 + flash) * (1.0 - smoothstep(0.35, 1.0, rel));
		float hot = clamp(foot + fade * 0.4 * prog + flash, 0.0, 1.0);
		vec3 col = mix(tint.rgb, white, whiten * hot * 0.6);
		ALBEDO = col * (1.0 + (hdr_boost - 1.0) * hot);
		ALPHA = clamp(a * strength, 0.0, max_alpha);
	} else {
		float t_axis;
		float edge_d;
		float size_m;
		// Coordonnée des ondes de direction (augmente dans le sens où elles doivent avancer)
		float flow_coord;
		// Coordonnée le long du bord (grésillement, tirets)
		float along_edge;
		if (shape == 0) {
			float d = length(p);
			float span = max(r_out - r_in, 0.001);
			t_axis = clamp((d - r_in) / span, 0.0, 1.0);
			edge_d = r_out - d;
			if (r_in > 0.01) {
				edge_d = min(edge_d, d - r_in);
			}
			float ang = atan(p.y, p.x);
			if (arc < 6.28) {
				float la = mod(ang - a0, 6.2831853);
				float da = min(la, max(arc - la, 0.0));
				edge_d = min(edge_d, d * sin(min(da, 1.5707963)));
			}
			size_m = span;
			// Disque plein : les ondes convergent vers le centre (là où le coup tombe) ; couronne ou cône : elles
			// partent du boss vers l'extérieur
			flow_coord = (r_in < 0.01 && arc > 6.28) ? -d : d;
			along_edge = ang * max(d, 0.5);
		} else {
			float along = length_m * 0.5 - p.y;
			t_axis = clamp(along / max(length_m, 0.001), 0.0, 1.0);
			edge_d = min(half_w - abs(p.x), min(along, length_m - along));
			size_m = length_m;
			// Chevrons tournés dans le sens du coup
			flow_coord = along - abs(p.x) * 0.9;
			along_edge = p.x + p.y;
		}
		// Contour organique : le bord dessiné ondule (bruit lent), jamais un cercle ou un trait géométrique net
		float wob = fbm(p * 0.55 + vec2(seed * 1.9, TIME * 0.08)) - 0.5;
		edge_d += wob * edge_wobble_m * 2.0;
		float aa = smoothstep(0.0, max(fwidth(edge_d) * 3.0, 0.06), edge_d);

		// Voile : plus dense près du bord (la forme se lit, le centre reste transparent)
		float rim_veil = 1.0 - smoothstep(0.0, glow_m * 2.5, edge_d);
		// Jauge : partie déjà « remplie », front irrégulier et lumineux qui avance
		float warp = (fbm(p * 1.4 + vec2(seed, TIME * 0.6)) - 0.5) * front_jitter_m / max(size_m, 0.1);
		float tw = t_axis + warp * (1.0 - live);
		float soft = 0.12 / max(size_m, 0.1);
		float filled = 1.0 - smoothstep(prog - soft, prog + soft * 0.25, tw);
		filled *= step(0.001, prog);
		// Le remplissage est plus dense juste derrière le front qu'à l'origine : on voit la vague avancer
		float behind = mix(fill_tail, 1.0, clamp(tw / max(prog, 0.001), 0.0, 1.0));
		filled *= mix(behind, 1.0, live);
		float front = exp(-pow((tw - prog) * size_m / front_m, 2.0)) * step(0.001, prog) * (1.0 - live);
		// Front cassé par plaques (2026-12-10) : une vague de chaleur qui avance, jamais un anneau blanc continu
		front *= smoothstep(0.3, 0.7, vnoise(p * 1.3 + vec2(seed * 2.3, -TIME * 0.9)));
		// Disques et secteurs (2026-12-10, Juan David : plus aucun cercle) : un front radial dessine forcément un anneau.
		// La jauge y devient une montée par plaques de toute la zone ; seuls les couloirs gardent la vague qui avance.
		float radial = float(shape != 1);
		float patches = smoothstep(0.25, 0.75, fbm(p * 0.9 + vec2(seed * 1.7, TIME * 0.35)));
		float rise = clamp(prog * 1.15 - (1.0 - patches) * 0.35, 0.0, 1.0) * step(0.001, prog);
		filled = mix(filled, mix(rise, 1.0, live), radial);
		front *= 1.0 - radial;

		// Matière de l'élément
		vec2 q = p / max(pattern_m, 0.1) + vec2(seed * 3.7, seed * 1.3);
		float tex = 0.0;
		float tex_hot = 0.0;
		if (pattern == 0) {
			// Sol qui chauffe (2026-12-10 : plus de fissures en réseau « racines ») : plaques de braise qui
			// rougeoient et dérivent derrière le front, cœur plus chaud par endroits
			vec2 wq = q * 0.8 + vec2(fbm(q * 0.6 + TIME * 0.15), fbm(q * 0.6 + 5.2 - TIME * 0.12)) * 1.2;
			float heat = smoothstep(0.45, 0.85, fbm(wq));
			tex = heat * filled;
			tex_hot = heat * heat * filled * (0.7 + 0.3 * vnoise(q * 2.0 + TIME * 1.5));
		} else if (pattern == 1) {
			// Bulles d'acide en relief (audit des ondes 2026-12-13, P1-17 : plus de petits cercles tracés) : un dôme plein
			// qui gonfle puis crève, éclairé d'un côté, chacun à son rythme
			vec3 v = voronoi(q * 1.3, TIME * 0.7);
			float life = fract(TIME * 0.6 + v.z * 7.0);
			float rad = max(life * 0.42, 0.02);
			float dome = sqrt(max(1.0 - (v.x / rad) * (v.x / rad), 0.0));
			float bub = dome * dome * (1.0 - life);
			float pool = smoothstep(0.55, 0.15, v.x) * 0.35;
			tex = (bub + pool) * mix(0.35, 1.0, filled);
			tex_hot = bub * 0.6;
		} else {
			// Énergie de la Faille ou de la foudre (2026-12-10 : plus de cercles gradués) : nappes d'énergie tourbillonnantes
			// en déformation de domaine, qui se densifient derrière le front
			vec2 wq = q * 0.7;
			wq += vec2(fbm(wq + vec2(TIME * 0.3, 0.0)), fbm(wq + vec2(3.1, -TIME * 0.25))) * 1.6;
			float swirl = fbm(wq * 1.3 + seed);
			float sheet = smoothstep(0.5, 0.8, swirl);
			tex = sheet * mix(0.4, 1.0, filled);
			tex_hot = sheet * sheet * filled;
		}

		// Ondes de direction : traits fins qui avancent, plus marqués avec la préparation (rien en zone active)
		float fs = fract(flow_coord / max(flow_m, 0.1) - TIME * flow_speed);
		float flow = smoothstep(0.0, 0.08, fs) * (1.0 - smoothstep(0.08, 0.3, fs));
		flow *= (1.0 - live) * smoothstep(0.0, 0.25, prog) * (1.0 - filled * 0.6);
		// Secteurs et disques : plus d'ondes concentriques (elles dessinaient des cercles) ; chevrons des couloirs gardés
		flow *= float(shape == 1);

		// Bord : cœur fin qui grésille + halo ; ligne fantôme intérieure
		float crackle = 1.0 - edge_flicker + edge_flicker * vnoise(vec2(along_edge * 4.0 + seed, TIME * 7.0));
		// Bord éteint par plaques qui dérivent : des braises le long du contour, pas une ligne continue
		crackle *= mix(1.0, smoothstep(0.35, 0.65, vnoise(p * 0.8 + vec2(seed * 3.0, TIME * 0.5))), edge_breakup);
		float edge_core = (1.0 - smoothstep(edge_m * 0.5, edge_m, edge_d)) * crackle;
		float edge_glow = exp(-max(edge_d, 0.0) / glow_m) * mix(1.0, crackle, 0.6);
		float ghost = 1.0 - smoothstep(0.0, edge_m * 0.45, abs(edge_d - ghost_m));
		ghost *= step(0.4, fract(along_edge * 0.9 - TIME * 0.4)) * mix(0.4, 1.0, prog);
		// Plus de ligne fantôme intérieure (un second cercle) depuis le 2026-12-10
		ghost = 0.0;
		// Hachures lentes (matière d'énergie, très discrètes)
		float s = fract((p.x + p.y) / hatch_m - TIME * hatch_speed);
		float hatch = smoothstep(0.0, 0.08, s) * smoothstep(0.5, 0.42, s);

		float a = veil_alpha + rim_veil_alpha * rim_veil + filled_alpha * filled + live_alpha * live
				+ front_alpha * front + (edge_alpha * edge_core + glow_alpha * edge_glow) * charge
				+ hatch_alpha * hatch + pulse_alpha * pulse + pattern_alpha * tex + flow_alpha * flow
				+ ghost_alpha * ghost;
		// Deux sortes de chaleur : le bord et le front blanchissent (cœur chauffé à blanc) ; le motif, les ondes, la ligne
		// fantôme et la pulsation finale brillent dans la couleur de l'élément, sans délaver l'intérieur
		// Seul le bord (déjà cassé par plaques) blanchit ; le front brille dans la couleur de l'élément
		float hot_white = clamp(edge_core * charge * (1.0 + pulse), 0.0, 1.0);
		float hot_col = clamp(pattern_hot * tex_hot + flow * 0.4 + ghost * 0.5 + pulse * edge_glow + front, 0.0, 1.0);
		// Après le coup : la zone flambe puis se consume par plaques, bord de braise sur la ligne qui recule
		if (rel > 0.0) {
			// Grain fin : la zone s'effrite en poussière de braise au lieu de laisser de grandes taches rondes
			float n = fbm(p * burn_scale + seed);
			float burn = smoothstep(rel - 0.12, rel + 0.02, n);
			float ember = (1.0 - smoothstep(0.0, 0.05, abs(n - rel))) * step(0.02, rel) * (1.0 - rel);
			a = (a + flash * 0.5) * burn + ember * burn_ember_alpha;
			hot_white = clamp(hot_white + flash, 0.0, 1.0);
			hot_col = clamp(hot_col + ember, 0.0, 1.0);
		}
		ALPHA = clamp(a * strength, 0.0, max_alpha) * aa;
		// Intérieur plus sombre que la teinte : sur un sol clair (jour), le voile colore au lieu de blanchir
		float hot = clamp(hot_white + hot_col, 0.0, 1.0);
		vec3 col = mix(tint.rgb * mix(body_shade, 1.0, hot), white, whiten * hot_white);
		ALBEDO = col * (1.0 + (hdr_boost - 1.0) * clamp(hot_white + hot_col * 0.7, 0.0, 1.0));
	}
}
