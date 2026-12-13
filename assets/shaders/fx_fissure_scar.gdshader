shader_type spatial;
// Fissure du Fissureur (2026-12-13, chantier 5 de l'audit du 12) : une vraie crevasse dessinée au sol au lieu d'un
// rectangle orange. Coordonnées locales en mètres : x en travers (0 = axe de la zone), z le long (0 = bout arrière).
// Zones, du centre vers l'extérieur : lave au fond (émissive, qui coule et croûte en refroidissant), parois sombres
// éclairées par le bas (profondeur), arête de roche cassée, terre brûlée parcourue de fêlures fines qui rougeoient.
// Bord extérieur organique (alpha bruité) : aucun cadre rectangulaire. Pendant l'annonce (`reach` = 0), seules les
// la bande de danger s'assombrit et se fêle depuis le bout arrière (`tele`), bord net cassé.
// Les décalages de l'axe (`offs`) viennent de FissureFx.centerline() : les dalles de roche suivent la même ligne.
render_mode blend_mix, depth_draw_never, cull_disabled, shadows_disabled;

uniform float length_m = 4.0;
uniform float half_w = 0.8;
uniform float z_shift = 2.0;
uniform float offs[12];
uniform float reach = 0.0;
uniform float tele = 0.0;
uniform float heat = 1.0;
uniform float open_k = 0.0;
uniform float seed = 0.0;
uniform float fade = 1.0;
uniform vec3 molten : source_color = vec3(0.85, 0.25, 0.04);
uniform vec3 hot : source_color = vec3(1.0, 0.54, 0.16);
uniform vec3 deep : source_color = vec3(0.35, 0.05, 0.02);
uniform float energy = 1.0;
uniform vec3 rock : source_color = vec3(0.07, 0.055, 0.05);
uniform vec3 scorch : source_color = vec3(0.035, 0.03, 0.028);

varying vec3 lp;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
// Fêlures : bords des cellules de Voronoï (F2 - F1), fines et anguleuses comme une dalle qui éclate
float cracks(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	float f1 = 8.0, f2 = 8.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			vec2 g = vec2(float(x), float(y));
			vec2 o = hash2(i + g + seed);
			float d = length(g + o - f);
			if (d < f1) { f2 = f1; f1 = d; } else if (d < f2) { f2 = d; }
		}
	}
	return 1.0 - smoothstep(0.0, 0.07, f2 - f1);
}
// Axe de la crevasse (m, en travers) à la distance `z` le long : même courbe que les dalles (FissureFx.centerline)
float axis(float z) {
	float f = clamp(z / max(length_m, 0.01), 0.0, 1.0) * 11.0;
	int i = int(min(floor(f), 10.0));
	float k = smoothstep(0.0, 1.0, f - float(i));
	return mix(offs[i], offs[i + 1], k);
}

void vertex() {
	lp = VERTEX + vec3(0.0, 0.0, z_shift);
}

void fragment() {
	float z = lp.z;
	float along = z / max(length_m, 0.01);
	// Ligne brisée : l'axe lissé plus un petit zigzag anguleux (une roche casse, elle ne serpente pas)
	float jag = (noise(vec2(z * 3.3, seed)) - 0.5) * 0.09 + (noise(vec2(z * 9.0, seed * 2.0)) - 0.5) * 0.035;
	float d = abs(lp.x - axis(z) - jag);
	float ends = smoothstep(-0.05, 0.35, z) * smoothstep(length_m + 0.05, length_m - 0.35, z);
	// Front : la crevasse est ouverte jusqu'à `reach` (0-1), plus chaude juste derrière le front
	float opened = smoothstep(0.0, 0.05, reach - along) * ends;
	// Largeur irrégulière (≈ 10 à 40 cm) : renflements et pincements, pas un ruban régulier
	float w = open_k * half_w * 0.36 * (0.4 + 0.75 * noise(vec2(z * 2.3, seed + 3.0)) + 0.25 * noise(vec2(z * 6.1, seed + 9.0))) * opened;
	// Annonce : les fêlures gagnent du terrain depuis le bout arrière
	float spread = max(tele, opened > 0.0 ? 1.0 : 0.0);

	vec3 col = scorch;
	vec3 emit = vec3(0.0);
	float alpha = 0.0;
	float burnt = opened;
	float pulse = 0.75 + 0.25 * sin(TIME * 9.0 + z * 2.0);

	// Annonce : toute la bande de danger (|x| < half_w) s'assombrit, remplie du bout arrière vers l'avant, avec un
	// bord net cassé par endroits (le joueur voit où ne pas être) ; aucun tracé lumineux isolé au milieu
	float edge_n = (noise(vec2(z * 5.0, seed + 11.0)) - 0.5) * 0.05;
	float ax = abs(lp.x);
	float band = 1.0 - smoothstep(half_w - 0.03 + edge_n, half_w + 0.02 + edge_n, ax);
	float fill = smoothstep(0.0, 0.06, spread - along) * ends;
	float band_a = band * fill * (1.0 - burnt) * 0.62;
	alpha = max(alpha, band_a);
	float rim_gap = smoothstep(0.25, 0.4, noise(vec2(z * 2.7, seed + 5.0)));
	float rim = smoothstep(0.08, 0.0, abs(ax - (half_w - 0.04 + edge_n))) * fill * rim_gap * (1.0 - burnt);
	alpha = max(alpha, rim * 0.95);
	col = mix(col, rock * 0.6, rim);
	emit += molten * rim * 0.9 * pulse;

	// Terre brûlée autour de la crevasse ouverte : bord organique, contenu dans la zone qui brûle
	float scorch_r = half_w * (0.75 + 0.35 * noise(vec2(z * 1.3, seed + 7.0)) + 0.25 * noise(lp.xz * 2.4 + seed));
	float scorch_a = (1.0 - smoothstep(scorch_r * 0.55, scorch_r, d)) * ends;
	alpha = max(alpha, scorch_a * 0.78 * burnt);

	// Fêlures de la dalle : sombres dans toute la bande ; seules celles qui viennent de céder (juste derrière le
	// front de l'annonce) ou que la lave chauffe rougeoient
	float c = cracks(lp.xz * vec2(2.6, 1.9)) * band * fill;
	float fresh = smoothstep(0.2, 0.0, spread - along) * (1.0 - burnt);
	float near = 1.0 - smoothstep(scorch_r * 0.3, scorch_r * 0.9, d);
	alpha = max(alpha, c * 0.8);
	col = mix(col, rock * 0.25, c);
	emit += mix(molten, hot, 0.2) * c * (fresh * 1.2 * pulse + burnt * near * heat * 0.9);

	if (w > 0.002) {
		float lip = w + 0.09;
		// Arête de roche cassée : un liseré clair qui détache la crevasse du sol
		float edge = smoothstep(lip, lip - 0.03, d) * smoothstep(w - 0.05, w, d);
		// Parois : sombres, éclairées par la lave du bas (profondeur)
		float wall_t = clamp((d - w * 0.42) / max(w * 0.58, 0.001), 0.0, 1.0);
		float wall = step(w * 0.42, d) * step(d, w);
		float strata = noise(vec2(d * 30.0, z * 4.0 + seed));
		vec3 wall_col = rock * (0.55 + 0.6 * strata);
		vec3 wall_emit = mix(deep, molten, 1.0 - wall_t) * pow(1.0 - wall_t, 2.4) * heat * heat * 1.4;
		// Fond : lave qui coule le long de la crevasse, croûte sombre qui gagne quand elle refroidit
		float core = step(d, w * 0.42);
		vec2 fp = vec2(lp.x * 3.0, z * 2.2);
		float flow = noise(fp + vec2(seed, -TIME * 1.6)) * 0.6 + noise(fp * 2.3 + vec2(-seed, -TIME * 3.2)) * 0.4;
		// Croûte sombre sur ≈ 45 % du fond à chaud, qui gagne tout en refroidissant
		float crust = smoothstep(0.05 + 0.45 * heat, 0.18 + 0.45 * heat, noise(fp * 1.2 + seed * 3.0));
		float centre = 1.0 - d / max(w * 0.42, 0.001);
		// Dégradé : cœur jaune-orangé, puis orange, puis rouge sombre contre les parois
		vec3 lava = mix(deep, molten, smoothstep(0.0, 0.45, centre));
		lava = mix(lava, hot, smoothstep(0.45, 0.9, flow) * smoothstep(0.35, 0.9, centre));
		float front_hot = smoothstep(0.12, 0.0, reach - along) * opened;
		// La lueur tombe plus vite que la chaleur (heat²) : en refroidissant, la croûte sombre l'emporte
		vec3 core_emit = lava * (1.0 - crust) * heat * heat * (1.4 + 1.6 * front_hot);
		vec3 core_col = mix(lava * 0.25, rock * 0.5, crust);

		col = mix(col, wall_col, wall);
		emit = mix(emit, wall_emit, wall);
		col = mix(col, core_col, core);
		emit = mix(emit, core_emit, core);
		col = mix(col, rock * 2.6 + vec3(0.03), edge);
		emit = mix(emit, molten * 0.15 * heat * heat, edge);
		alpha = max(alpha, max(edge, step(d, w)));
	}

	ALBEDO = col;
	ROUGHNESS = 0.92;
	SPECULAR = 0.2;
	EMISSION = emit * energy;
	ALPHA = clamp(alpha, 0.0, 1.0) * fade;
}
