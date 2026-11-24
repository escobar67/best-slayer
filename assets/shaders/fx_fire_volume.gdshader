// Feu EN VOLUME (chantier « attaques AAA », 2026-11-24, Sévère). Habille un maillage plein — langue de flamme
// (fx_meshes.gd > flame_tongue), traîne en tube (fx_trail.gd), tête de comète — au lieu d'un panneau plat : la
// flamme garde son épaisseur vue de face, de profil ou de dessus. Rendu : silhouette brillante (Fresnel), cœur jaune
// pâle près du pied, matière qui monte et se déchire vers la pointe, extinction par érosion du bout vers le pied.
// UV.x : 0 = pied / tête de traîne (chaud) → 1 = pointe / queue ; UV.y : tour de la section.
// Rampe propre à Sévère : rouge sombre → orange de feu → jaune pâle (couleur des dégâts de feu, code couleur du jeu).
// Cible : Forward+ et Compatibility ; 2 lectures de bruit, additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms couleur;
uniform vec4 deep_color : source_color = vec4(0.5, 0.05, 0.02, 1.0);
uniform vec4 body_color : source_color = vec4(1.0, 0.42, 0.08, 1.0);
uniform vec4 core_color : source_color = vec4(1.0, 0.86, 0.5, 1.0);
uniform float energy = 1.5;
uniform float core_energy = 3.2;
uniform float opacity = 1.0;
group_uniforms animation;
// 0 = naissance → 1 = éteinte. `persistent` = 1 : flamme entretenue (traînes, couronne), `life` ignoré.
uniform float life = 0.0;
uniform float persistent = 0.0;
// Part de la vie pendant laquelle la flamme jaillit du pied jusqu'à la pointe
uniform float grow = 0.18;
// Vitesse de montée de la matière (tours d'UV par seconde)
uniform float scroll = 1.4;
uniform float seed = 0.0;
// Pied fondu (0 pour une traîne dont la tête doit rester nette)
uniform float base_fade = 1.0;
// 1 : le chaud est du côté UV.x = 1 (lame en croissant : la tête brûle, la queue s'effiloche)
uniform float flip_x = 0.0;

varying float v_sil;

void vertex() {
	v_sil = COLOR.r;
}

void fragment() {
	float t = TIME * scroll + seed;
	// Domaine tordu : la matière ondule en montant (langues qui lèchent), jamais une forme lisse
	float warp = texture(noise_tex, vec2(UV.y * 0.5 + seed * 0.13 + 0.5, UV.x * 0.6 - t * 0.5)).r - 0.5;
	float x = mix(UV.x, 1.0 - UV.x, flip_x);
	float y = UV.y + warp * 0.35;
	// R = nuages ; B = filets étirés le long de l'axe X de la texture, posés ici dans le sens de la hauteur (UV.x)
	float n1 = texture(noise_tex, vec2(y + seed * 0.37, x * 1.6 - t)).r;
	float n2 = texture(noise_tex, vec2(x * 0.9 - t * 1.7, y * 2.0 - seed * 0.61)).b;
	float n = n1 * 0.55 + n2 * 0.45;
	float L = persistent > 0.5 ? 0.3 : life;
	// Jaillissement : seule la partie déjà sortie du pied existe (front irrégulier)
	float reach = persistent > 0.5 ? 2.0 : clamp(L / grow, 0.0, 1.0) * 1.2;
	float shown = 1.0 - smoothstep(reach - 0.18, reach, x + (n - 0.5) * 0.3);
	// Érosion : le seuil monte avec la vie, la pointe part la première ; bords déchiquetés en lambeaux
	float thr = mix(0.12, 1.3, pow(L, 1.3));
	float body = smoothstep(thr, thr + 0.12, n * 0.95 + (1.0 - x) * 0.62 + warp * 0.3);
	// Volume : la silhouette s'adoucit (bords fondus), le cœur face caméra est plus dense et plus chaud
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, 2.0);
	float heat = clamp(pow(1.0 - x, 1.4) * pow(facing, 1.5) * 0.85 + (n2 - 0.4) * 0.5 - L * 0.3, 0.0, 1.0);
	vec3 col = mix(deep_color.rgb, body_color.rgb, smoothstep(0.1, 0.5, heat + n2 * 0.3));
	col = mix(col, core_color.rgb, smoothstep(0.62, 0.92, heat));
	// Silhouette qui se défait en volutes : le bord rasant ne garde que les filets les plus forts
	float wisp = smoothstep(0.05, 0.55, facing + (n2 - 0.5) * 0.8);
	float a = (0.2 + 0.8 * n) * mix(0.3, 1.0, facing) * wisp + rim * 0.12 * n2;
	a *= body * shown;
	a *= mix(1.0, smoothstep(0.0, 0.08, x), base_fade);
	ALBEDO = col * mix(energy, core_energy, smoothstep(0.6, 0.92, heat));
	ALPHA = clamp(a * opacity, 0.0, 1.0);
}
