// Métal en fusion du haut-fourneau de La Fonderie (fil « graphismes de tout le jeu », 2026-12-14). Remplace l'aplat
// émissif de la gueule et de la coulée (audit du 2026-12-12 : « la forge est un rectangle émissif plat ») :
//  - mode 0, gueule : fond de four qui respire, langues de chaleur qui montent, cœur blanc-jaune en bas, bords
//    assombris (profondeur) ; faux relief par décalage de parallaxe ;
//  - mode 1, coulée : métal qui avance le long de la rigole, croûte sombre qui se fend et dérive, liseré chaud.
// Habille une BoxMesh : coordonnées locales (VERTEX) ramenées à 0-1 par `size` ; la gueule regarde −Z (vers la cour).
// Orange = feu (code couleur du jeu) ; posé derrière le muret, hors de l'aire de jeu (centre sombre préservé).
// Cible : Forward+ et Compatibility ; 3 lectures de bruit, sans éclairage pour la partie chaude.
shader_type spatial;
render_mode cull_back, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform int mode = 0;
uniform vec3 size = vec3(1.0);
group_uniforms couleur;
uniform vec4 deep_color : source_color = vec4(0.22, 0.07, 0.02, 1.0);
uniform vec4 body_color : source_color = vec4(1.0, 0.48, 0.16, 1.0);
uniform vec4 core_color : source_color = vec4(1.0, 0.9, 0.62, 1.0);
uniform vec4 crust_color : source_color = vec4(0.05, 0.035, 0.03, 1.0);
uniform float energy = 5.0;
group_uniforms animation;
// Vitesse de montée (gueule) ou d'écoulement (coulée), en tours de bruit par seconde
uniform float scroll = 0.35;
// Battement lent du four (part de l'énergie), 0 = constant
uniform float breathe = 0.18;
// Part de la coulée couverte de croûte (0 = tout liquide)
uniform float crust = 0.55;
uniform float seed = 0.0;

varying vec3 v_local;

void vertex() {
	v_local = VERTEX / size + 0.5;   // 0-1 sur chaque axe de la boîte
}

// R = bruit fractal doux, G = arêtes de cellules (fissures), B = second bruit doux (fx_noise.png)
vec3 nz(vec2 p) {
	return texture(noise_tex, p).rgb;
}

// Rampe de chaleur sans rouge (rouge = danger de mêlée) : braise brune → orange de feu → jaune pâle
vec3 heat_ramp(float h) {
	vec3 c = mix(deep_color.rgb, body_color.rgb, smoothstep(0.0, 0.6, h));
	return mix(c, core_color.rgb, smoothstep(0.6, 1.0, h));
}

void fragment() {
	float t = TIME * scroll + seed;
	float pulse = 1.0 + breathe * (sin(TIME * 1.3 + seed * 7.0) * 0.6 + sin(TIME * 3.1 + seed) * 0.4);
	if (mode == 0) {
		// gueule : uv = (x, y) de la face avant ; faux relief, le fond « recule » avec le regard
		vec2 uv = v_local.xy;
		vec3 vdir = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
		uv += vdir.xy * 0.05;
		// deux couches de chaleur qui montent à des vitesses différentes (langues de flamme du fond du four)
		float a = nz(vec2(uv.x * 0.9, uv.y * 0.5 - t)).r;
		float b = nz(vec2(uv.x * 1.9 + 0.31, uv.y * 1.1 - t * 1.6)).b;
		float rise = a * 0.6 + b * 0.4;
		float bath = 1.0 - smoothstep(0.05, 0.4, uv.y);                 // bain de métal liquide au fond : le plus chaud
		float tongues = smoothstep(0.3, 0.6, rise + bath * 0.3 - uv.y * 0.18);
		// fissures lumineuses dans la masse (arêtes de cellules) : du grain, pas un aplat
		float veins = nz(vec2(uv.x * 0.7 + 0.12, uv.y * 0.45 - t * 0.5)).g;
		float hot = clamp(0.18 + bath * 0.5 + tongues * 0.5 + smoothstep(0.55, 0.9, veins) * 0.25, 0.0, 1.0);
		// bords et voûte de la gueule dans l'ombre : profondeur
		float frame = smoothstep(0.0, 0.14, uv.x) * smoothstep(1.0, 0.86, uv.x) * smoothstep(1.0, 0.7, uv.y);
		hot *= mix(0.15, 1.0, frame);
		ALBEDO = vec3(0.0);
		ROUGHNESS = 1.0;
		EMISSION = heat_ramp(hot) * (0.1 + hot * hot * 1.1) * energy * pulse;
	} else {
		// coulée : uv.x = travers de la rigole, uv.y = long de la rigole (z local), le métal avance vers la cour
		vec2 uv = vec2(v_local.x, v_local.z * size.z / max(size.x, 0.01));
		float flow = nz(vec2(uv.x * 0.6, uv.y * 0.3 + t)).r * 0.6 + nz(vec2(uv.x * 1.4 + 0.5, uv.y * 0.7 + t * 1.6)).b * 0.4;
		// croûte : cellules sombres qui dérivent moins vite que le liquide ; leurs arêtes (G) laissent voir le métal
		vec3 c = nz(vec2(uv.x * 0.5 + 0.2, uv.y * 0.25 + t * 0.5));
		float open = max(smoothstep(0.45, 0.8, c.g), 1.0 - smoothstep(crust - 0.1, crust + 0.1, c.r));
		float center = 1.0 - abs(v_local.x - 0.5) * 2.0;                 // plus chaud au milieu de la rigole
		float hot = clamp(flow * 0.6 + center * 0.45, 0.0, 1.0) * mix(0.1, 1.0, open);
		ALBEDO = mix(crust_color.rgb, vec3(0.0), open);
		ROUGHNESS = mix(0.85, 0.3, open);
		EMISSION = heat_ramp(hot) * hot * energy * pulse;
	}
}
