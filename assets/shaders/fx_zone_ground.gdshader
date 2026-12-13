// Sol d'une zone de danger (retour AAA du 2026-12-10 : « la flaque feu n'est pas bien ») : plaque horizontale posée sur
// le sol sous la zone, qui la peint en plusieurs couches. Visuel local (ADR-0005), réglages `feedback.json > zones`.
//   kind 0 = feu (flaque de l'Incendiaire) : sol carbonisé, veines de lave qui pulsent, bord qui brûle par plaques
//            (plus de liseré continu depuis le 2026-12-10), marques de brûlure étoilées qui débordent, lueur au-delà du bord.
//   kind 1 = foudre (explosion de l'Instable) : charge (lueur froide qui gagne le sol du bord vers le centre), puis
//            résidu bleu-noir qui s'éteint (plus d'arcs ni de fissures en étoile depuis le 2026-12-10).
//   kind 2 = acide (flaques de la Mère-Crachat, impacts de mortier) : bain vert sombre translucide, bulles qui gonflent
//            et crèvent, reflets qui coulent, ménisque vert acide vif et écume au bord.
// birth 0 → 1 : naissance (la zone s'étend avec un léger dépassement, chauffée à blanc) ; death 0 → 1 : fin (la lave
// refroidit au rouge sombre, l'acide s'évapore, puis la marque se dissout par plaques). UV : plaque de 2 × extent
// rayons de côté (le bord de la zone est à r = 1). Danger lisible : le bord est le trait le plus clair de la zone.
// Cible : Forward+ et Compatibility. Coût : 3 lectures de texture + 1 Voronoï 3×3 par pixel, sans éclairage ni lecture de profondeur.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform sampler2D ground_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D atlas_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform int kind = 0;
// Couleur de danger de la zone (déjà passée au mode daltonien) et couleur chaude (cœur)
uniform vec4 tint : source_color = vec4(1.0, 0.54, 0.12, 1.0);
uniform vec4 hot : source_color = vec4(1.0, 0.86, 0.5, 1.0);
uniform vec4 dark : source_color = vec4(0.05, 0.025, 0.015, 1.0);
uniform float radius_m = 1.5;
uniform float extent = 1.35;
uniform float birth = 1.0;
uniform float death = 0.0;
uniform float charge = 0.0;
uniform float burst = 0.0;
// 1 après l'éclat d'une zone qui explose (brûlure laissée au sol)
uniform float after = 0.0;
uniform float seed = 0.0;
// Intensité HDR des parties qui brillent (nourrit la lueur de l'arène au-delà de ~1,1)
uniform float energy = 2.4;
uniform float rim_energy = 3.2;
uniform float body_alpha = 0.82;
// Taille des cellules de lave / de bulles (m)
uniform float cell_m = 0.55;
uniform float flow_speed = 0.35;
// Brûlure de la foudre : nombre de fissures en étoile et largeur de leur trait (m)
uniform float crack_count = 9.0;
uniform float crack_width_m = 0.05;
// Acide : profondeur du bord rongé (part du rayon)
uniform float acid_bite = 0.12;
// Mode photosensible : crépitement de la foudre adouci (pas de clignotement franc)
uniform float photo = 0.0;

varying vec3 v_world;

void vertex() {
	v_world = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

vec2 hash2(vec2 p) {
	p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
	return fract(sin(p) * 43758.5453);
}

// Voronoï : x = distance au point le plus proche, y = distance au bord de cellule, z = hasard de la cellule
vec3 voronoi(vec2 p) {
	vec2 n = floor(p);
	vec2 f = fract(p);
	vec2 mg;
	vec2 mr;
	float md = 8.0;
	vec2 mid = vec2(0.0);
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = vec2(float(i), float(j));
			vec2 o = hash2(n + g);
			vec2 r = g + o - f;
			float d = dot(r, r);
			if (d < md) {
				md = d;
				mr = r;
				mg = g;
				mid = n + g;
			}
		}
	}
	float ed = 8.0;
	for (int j = -1; j <= 1; j++) {
		for (int i = -1; i <= 1; i++) {
			vec2 g = mg + vec2(float(i), float(j));
			vec2 o = hash2(n + g);
			vec2 r = g + o - f;
			if (dot(mr - r, mr - r) > 0.00001) {
				ed = min(ed, dot(0.5 * (mr + r), normalize(r - mr)));
			}
		}
	}
	return vec3(sqrt(md), ed, hash2(mid).x);
}

float nz(vec2 uv) {
	return texture(noise_tex, uv).r;
}

float fbm(vec2 uv) {
	return nz(uv) * 0.55 + nz(uv * 2.03 + 0.37) * 0.3 + nz(uv * 4.1 + 0.71) * 0.15;
}

vec2 rot(vec2 p, float a) {
	return vec2(p.x * cos(a) - p.y * sin(a), p.x * sin(a) + p.y * cos(a));
}

// Rampe du feu : rouge sombre → orange → jaune → blanc, selon la chaleur 0-1
vec3 fire_ramp(float h) {
	vec3 deep = tint.rgb * vec3(0.5, 0.1, 0.03);
	// Corps tiré vers le jaune chaud : sous AgX, un orange saturé très lumineux vire au saumon (vu le 2026-12-10)
	vec3 body = mix(tint.rgb, hot.rgb, 0.22);
	vec3 c = mix(deep, body, smoothstep(0.0, 0.45, h));
	c = mix(c, hot.rgb, smoothstep(0.45, 0.8, h));
	return mix(c, vec3(1.0, 0.92, 0.7), smoothstep(0.9, 1.0, h));
}

void fragment() {
	vec2 p = (UV - 0.5) * 2.0 * extent;             // en rayons de zone
	// Naissance : la zone s'étend avec un léger dépassement (easeOutBack)
	float b = clamp(birth, 0.0, 1.0);
	float bm = b - 1.0;                               // pow() d'une base négative est indéfini en GLSL
	float grow = 1.0 + 2.2 * bm * bm * bm + 1.2 * bm * bm;
	grow = max(grow, 0.02);
	vec2 q = p / grow;
	float r = length(q);
	float ang = atan(q.y, q.x);
	vec2 wm = v_world.xz;                             // mètres monde : motifs fixes au sol
	float t = TIME * flow_speed + seed * 7.0;
	float edge_n = fbm(vec2(ang * 0.32 + seed, t * 0.25)) - 0.5;
	float rr = r + edge_n * 0.14;
	float inside = 1.0 - smoothstep(0.93, 1.0, rr);
	float dissolve = smoothstep(death * 1.15 - 0.1, death * 1.15, fbm(wm * 0.45 + seed) * 0.8 + 0.2 * (1.0 - r));
	vec3 col = vec3(0.0);
	float alpha = 0.0;
	float heat_flash = (1.0 - b) * 2.0;

	if (kind == 0) {
		// --- Feu --------------------------------------------------------------------------------------------------
		vec2 su = rot(q / extent, seed * 6.28) * 0.5 + 0.5;
		vec4 g = texture(ground_tex, su);
		float scorch = g.r;                              // brûlure étoilée qui déborde du bord
		float ash = g.g;
		float charred = inside * body_alpha + smoothstep(0.08, 0.6, scorch) * 0.7 * (1.0 - smoothstep(1.0, 1.4, r));
		vec3 base = mix(dark.rgb, dark.rgb * 2.5, ash * 0.6);
		// Veines de lave : bords de cellules qui coulent, plus chauds au centre et près du bord
		vec2 flow = vec2(fbm(wm * 0.35 + vec2(t * 0.6, 0.0)), fbm(wm * 0.35 + vec2(0.0, t * 0.6) + 0.5)) - 0.5;
		vec3 v = voronoi(wm / cell_m + flow * 1.6 + seed * 13.0);
		float crack = 1.0 - smoothstep(0.0, 0.09, v.y);
		float pulse = 0.55 + 0.45 * sin(TIME * (2.2 + v.z * 2.5) + v.z * 6.28);
		float molten = smoothstep(0.35, 0.85, fbm(wm * 0.6 - vec2(0.0, t)));
		float heat = clamp(crack * (0.55 + 0.45 * pulse) + molten * 0.45 * (1.0 - v.x), 0.0, 1.0);
		heat *= inside * (0.55 + 0.45 * (1.0 - smoothstep(0.2, 0.95, r)) + 0.5 * smoothstep(0.55, 0.92, rr));
		// Bord qui brûle : liseré presque blanc à l'intérieur du bord, flou orange juste au-delà
		// 2026-12-10 (Juan David : plus aucun cercle) : le bord brûle par plaques, large et doux, jamais un liseré continu
		float rim = exp(-pow((rr - 0.88) / 0.12, 2.0)) * 0.55
				* smoothstep(0.35, 0.7, nz(q * 1.4 + vec2(seed * 4.0, TIME * 0.35)));
		float flick = 0.75 + 0.25 * nz(vec2(ang * 0.8 + TIME * 0.9, TIME * 0.4 + seed));
		float outer = exp(-max(rr - 0.95, 0.0) * 7.0) * (1.0 - inside) * smoothstep(1.6, 0.95, rr);
		// Fin : la lave refroidit (rouge sombre) puis s'éteint
		float cool = 1.0 - smoothstep(0.0, 0.75, death);
		heat *= mix(0.35, 1.0, cool);
		vec3 lava = fire_ramp(heat * (0.85 + 0.15 * cool)) * heat * energy * (0.4 + 0.6 * cool);
		vec3 rim_c = fire_ramp(0.75 + 0.25 * flick) * rim * rim_energy * flick * cool;
		col = base * (1.0 - heat) + lava + rim_c + tint.rgb * outer * 0.9 * cool;
		col += vec3(1.0, 0.9, 0.7) * heat_flash * inside;
		alpha = max(charred * (1.0 - smoothstep(0.6, 1.0, death)), max(heat, rim * cool));
		alpha = max(alpha, outer * 0.5 * cool);
	} else if (kind == 1) {
		// --- Foudre -----------------------------------------------------------------------------------------------
		float k = floor(TIME * mix(14.0, 4.0, photo));
		float flick = mix(step(0.35, fract(sin(k * 12.9898 + seed) * 43758.5)), 0.75, photo);
		vec2 su = rot(q / extent, seed * 6.28) * 0.5 + 0.5;
		vec4 g = texture(ground_tex, su);
		// Arcs : une toile de l'atlas (G), tournée à chaque éclat
		vec2 au = rot(q * 0.55, k * 1.7 + seed) * 0.5 + 0.5;
		vec2 cellv = vec2(mod(k, 2.0), mod(floor(k * 0.5), 2.0));
		float arcs = texture(atlas_tex, (clamp(au, 0.02, 0.98) + cellv) * 0.5).g;
		// Charge (avertissement) : anneau de runes qui s'allume, arcs qui rampent du bord vers le centre
		float front = 1.0 - charge;
		float crawl = smoothstep(front - 0.05, front + 0.25, r) * inside;
		float runes = exp(-pow((rr - 0.88) / 0.03, 2.0)) * (0.5 + 0.5 * step(0.5, fract(ang * 6.0 / 3.14159 + TIME * 0.6)));
		// 2026-12-10 (Juan David : plus de cercles ni d'éclairs « en racine » au sol) : ni anneau de runes ni toile
		// d'arcs peinte ; la charge est une lueur froide qui gagne le sol du bord vers le centre et crépite
		runes = 0.0;
		float glowfield = smoothstep(0.35, 0.8, nz(q * 2.2 + vec2(TIME * 0.7, seed)));
		float charge_glow = crawl * (0.35 + 0.65 * glowfield) * mix(0.75, 1.0, flick) * charge * (1.0 - after);
		// Après l'éclat (2e passe du 2026-12-10 : « des nuages bleus au sol ») : résidu sombre net, fissures fines en étoile
		// depuis le centre qui crépitent (impulsions qui courent vers le bout), et de RARES arcs.
		float residue = smoothstep(0.08, 0.5, g.r) * (1.0 - smoothstep(0.8, 1.15, r));
		float an = ang + (nz(vec2(r * 1.3 + seed, seed * 3.7)) - 0.5) * 0.5;   // fissures qui zigzaguent
		float sect = an * crack_count / 6.28318;
		float idx = floor(sect + 0.5);
		float len = 0.45 + 0.5 * fract(sin(idx * 91.7 + seed * 13.0) * 43758.5);
		float dist_m = abs(sect - idx) * 6.28318 / crack_count * r * radius_m;   // distance au trait (m)
		float width_m = crack_width_m * (1.0 - smoothstep(0.0, len, r) * 0.7);
		float crack = (1.0 - smoothstep(width_m * 0.3, width_m, dist_m)) * (1.0 - smoothstep(len * 0.85, len, r))
				* smoothstep(0.03, 0.08, r);
		// Branches plus courtes, décalées d'un demi-secteur, qui partent du milieu des fissures
		float sect2 = an * crack_count * 2.0 / 6.28318 + 0.5;
		float idx2 = floor(sect2 + 0.5);
		float len2 = 0.25 + 0.45 * fract(sin(idx2 * 47.3 + seed * 7.0) * 43758.5);
		float dist2 = abs(sect2 - idx2) * 6.28318 / (crack_count * 2.0) * r * radius_m;
		float branch = (1.0 - smoothstep(width_m * 0.2, width_m * 0.7, dist2))
				* smoothstep(0.3, 0.4, r) * (1.0 - smoothstep(len2 * 0.85 + 0.2, len2 + 0.2, r));
		// Plus de fissures en étoile ni de branches (2026-12-10) : seul le résidu sombre reste, avec une braise froide
		float cracks = 0.0 * max(crack, branch);
		float pulse = smoothstep(0.6, 1.0, fract(r * 3.0 - TIME * mix(5.0, 1.5, photo) + fract(idx * 0.37)));
		float crackle = cracks * (0.45 + 0.55 * mix(pulse, 0.6, photo));
		float rare = step(0.82, fract(sin(k * 7.31 + seed * 3.0) * 43758.5));          // un éclat sur six environ
		float live = (1.0 - smoothstep(0.0, 0.85, death));
		// Teinte franche : un bleu trop poussé vire au blanc sous AgX (vu le 2026-12-10)
		vec3 cold = tint.rgb;
		col = dark.rgb * residue * after;
		col += cold * charge_glow * energy;
		col += mix(cold, hot.rgb, smoothstep(0.5, 1.0, crackle)) * (crackle * 1.6 + 0.0 * arcs * residue * rare)
				* live * after * energy;
		col += mix(cold, vec3(1.0), 0.3) * burst * burst * 1.4 * (1.0 - smoothstep(0.0, 1.0, r));
		float ring = 0.0;   // plus d'anneau au bord (2026-12-10)
		col += cold * ring * rim_energy * (0.4 * charge * (1.0 - after) + 0.8 * burst);
		alpha = max(residue * 0.88 * after * (1.0 - smoothstep(0.5, 1.0, death)),
			clamp(charge_glow + crackle * live * after + ring * (charge + burst) * 0.6
				+ burst * (1.0 - r), 0.0, 1.0));
	} else {
		// --- Acide (2e passe du 2026-12-10 : liquide corrosif vivant) ---------------------------------------------
		vec2 flow = vec2(fbm(wm * 0.4 + vec2(t * 0.5, 0.0)), fbm(wm * 0.4 + vec2(0.0, t * 0.4) + 0.3)) - 0.5;
		// Bord rongé : contour très irrégulier, qui avance et recule lentement
		float bite = fbm(vec2(ang * 0.9 + seed * 2.0, t * 0.3)) - 0.5;
		float ra = r + bite * acid_bite + (fbm(wm * 1.4) - 0.5) * acid_bite * 0.6;
		float in_a = 1.0 - smoothstep(0.9, 0.97, ra);
		vec3 v = voronoi(wm / (cell_m * 0.7) + flow * 0.8 + seed * 3.0);
		// Bulles : chaque cellule gonfle puis crève (éclair bref au moment où elle crève)
		float ph = fract(TIME * (0.4 + v.z * 0.6) + v.z * 3.1);
		float bub_r = 0.12 + 0.36 * ph;
		// Bulle en relief, sans contour tracé (audit des ondes 2026-12-13, P1-17 : plus de petits cercles au sol) :
		// dôme plein, reflet net au sommet
		float dome = sqrt(max(1.0 - (v.x / bub_r) * (v.x / bub_r), 0.0));
		float ring_b = pow(dome, 4.0) * 0.6;                                             // reflet au sommet
		float cap = dome * 0.35;                                                         // dôme de la bulle
		float popping = smoothstep(0.82, 0.9, ph) * (1.0 - smoothstep(0.9, 1.0, ph));
		float bubble = (ring_b + cap) * (1.0 - smoothstep(0.85, 0.92, ph)) * step(0.3, v.z) + popping * ring_b * 3.0;
		// Surface visqueuse : veines lumineuses qui coulent et scintillements qui glissent
		float caustic = pow(1.0 - smoothstep(0.0, 0.1, v.y), 2.0);
		float sheen = smoothstep(0.5, 0.8, fbm(wm * 0.7 + flow + vec2(t, -t) * 0.4));
		float glint = pow(nz(wm * 2.6 + vec2(t * 0.9, -t * 0.6)) * nz(wm * 3.3 - vec2(t * 0.5, t * 0.8)) * 1.8, 6.0);
		// Ménisque vif et écume sur le bord rongé ; anneau sombre de sol attaqué juste au-delà
		// Ménisque cassé par plaques (2026-12-10 : plus de liseré continu qui dessine un cercle)
		float men = exp(-pow((ra - 0.9) / 0.08, 2.0)) * 0.6
				* smoothstep(0.3, 0.7, nz(q * 1.6 + vec2(seed * 2.0, TIME * 0.3)));
		float foam = smoothstep(0.5, 0.7, nz(wm * 1.6 + vec2(t * 0.4))) * exp(-pow((ra - 0.95) / 0.07, 2.0));
		float etched = exp(-pow((ra - 1.05) / 0.08, 2.0)) * (0.5 + 0.5 * nz(wm * 2.2));
		vec3 body = mix(dark.rgb, tint.rgb * 0.3, 0.45 + 0.55 * fbm(wm * 0.3 + t * 0.2));
		vec3 glow = (tint.rgb * (caustic * 0.9 + sheen * 0.7) + mix(tint.rgb, hot.rgb, 0.6) * (bubble * 1.4 + glint * 2.0))
				* energy * in_a;
		vec3 rimc = mix(tint.rgb, hot.rgb, 0.45) * (men * rim_energy + foam * 1.6);
		float evap = 1.0 - smoothstep(0.0, 0.8, death);
		col = body * in_a + glow * evap + rimc * evap + vec3(0.8, 1.0, 0.7) * heat_flash * in_a * 0.5;
		col = mix(col, dark.rgb * 0.5, etched * (1.0 - in_a));
		alpha = max(max(in_a * body_alpha, max(men, foam)), etched * 0.55) * (0.35 + 0.65 * evap);
	}
	ALBEDO = col;
	ALPHA = clamp(alpha * dissolve, 0.0, 1.0);
}
