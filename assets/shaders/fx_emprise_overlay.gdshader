// Emprise du Fantassin Consumé (2026-11-25) : surcouche posée sur un ennemi marqué (GeometryInstance3D.material_overlay,
// voir src/gameplay/player/rust_marks.gd). Des fissures d'énergie turquoise rampent sur son corps et s'étendent avec le
// nombre de marques ; une brume froide borde sa silhouette. À trois marques, les veines chauffent à blanc.
// Les fissures sont tracées dans l'espace de l'objet (elles suivent l'ennemi quand il tourne ou s'anime), en mètres
// pour garder la même finesse quelle que soit l'échelle du modèle. Additif, sans éclairage, 3 lectures de texture.
// Cible : Forward+ (Compatibility accepté). Présentation seulement (ADR-0005).
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled, fog_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms couleur;
uniform vec4 vein_color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform vec4 mist_color : source_color = vec4(0.02, 0.3, 0.55, 1.0);
uniform vec4 hot_color : source_color = vec4(0.85, 1.0, 1.0, 1.0);
group_uniforms emprise;
// 0 = aucune marque, 1 = toutes les marques posées
uniform float amount : hint_range(0.0, 1.0) = 0.0;
// 1 quand la prochaine lame fera éclater l'Emprise
uniform float full : hint_range(0.0, 1.0) = 0.0;
group_uniforms forme;
// Taille des fissures (répétitions de la texture par mètre), largeur des veines (part du haut du canal .g),
// énergie des veines, force de la brume de silhouette
uniform float crack_scale = 0.45;
uniform float vein_width = 0.12;
uniform float vein_energy = 2.0;
uniform float mist_strength = 0.9;
// Halo d'énergie autour des veines (0 = fissure nette seule ; DA 2026-12-14 : un halo large vitrifiait l'ennemi)
uniform float halo_strength = 0.3;
uniform float seed = 0.0;

varying vec3 v_pos;
varying vec3 v_nrm;

void vertex() {
	// Espace de l'objet ramené en mètres : la longueur du premier axe du modèle donne son échelle
	v_pos = VERTEX * length(MODEL_MATRIX[0].xyz);
	v_nrm = NORMAL;
}

// Bruit lu sur trois plans, pondérés par l'orientation de la surface (pas d'étirement sur les flancs).
// .r = nuages (étendue de l'Emprise), .g = cellules fissurées (1 sur les fissures) : 3 lectures en tout.
vec2 tri(vec3 p, vec3 n) {
	vec3 w = pow(abs(n), vec3(4.0));
	w /= (w.x + w.y + w.z + 1e-4);
	return texture(noise_tex, p.yz).rg * w.x + texture(noise_tex, p.xz).rg * w.y + texture(noise_tex, p.xy).rg * w.z;
}

void fragment() {
	vec3 p = v_pos * crack_scale + vec3(seed);
	vec3 n = normalize(v_nrm);
	vec2 k = tri(p, n);
	// Fissure nette (cœur de la veine) et halo d'énergie autour
	float vein = smoothstep(1.0 - vein_width, 1.0 - vein_width * 0.35, k.g);
	float halo = smoothstep(1.0 - vein_width * 3.5, 1.0 - vein_width * 0.35, k.g) * halo_strength;
	// Étendue : les fissures gagnent du terrain avec les marques (nuages à grande échelle comme masque)
	float reveal = smoothstep(1.0 - amount * 0.95, 1.1 - amount * 0.95, k.r + 0.2);
	// Pouls : l'énergie bat dans les veines, plus vite quand l'Emprise est prête à éclater
	float pulse = 0.7 + 0.3 * sin(TIME * mix(4.0, 10.0, full) + k.r * 18.0);
	// Plus de marques = veines plus vives ; prête à éclater = encore plus
	float glow = vein_energy * (0.6 + 0.8 * amount) * (1.0 + 0.6 * full);
	vec3 veins = mix(vein_color.rgb, hot_color.rgb, full * 0.5) * (vein + halo) * reveal * pulse * glow;
	// Brume de silhouette : bord froid qui s'épaissit avec les marques
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, 2.6) * mist_strength * (0.25 + 0.75 * amount);
	vec3 mist = mix(mist_color.rgb, vein_color.rgb, 0.45) * rim;
	ALBEDO = (veins + mist) * step(0.001, amount);
}
