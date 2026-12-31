// Dissolution de la dépouille d'un ennemi (2026-12-02, Claude ; GDD Feedback & juice « Mort d'un ennemi :
// dissolution »). Remplace le matériau peint du modèle pendant les dernières secondes de la dépouille : même rendu
// « peint » (Lambert enveloppé, reflets discrets, liseré) tant que `progress` vaut 0, puis la matière se calcine et
// part en morceaux irréguliers bordés d'un liseré brûlant, de la tête vers les pieds.
// Réglages : assets/data/feedback.json > enemy_dissolve (lus par src/vfx/enemy_dissolve.gd, qui suit la même règle de
// seuil que ce shader et la teste). Cible : Forward+ et Compatibility ; une lecture de texture, bruit calculé.
shader_type spatial;
render_mode diffuse_lambert_wrap, specular_schlick_ggx, cull_disabled, depth_draw_opaque;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap, repeat_enable;
uniform bool use_tex = true;
// Couleurs peintes au sommet (Soigneur, membranes du Volant), en sRGB ou linéaires comme dans leur matière d'origine
uniform bool use_vertex_color = false;
uniform bool vertex_color_srgb = false;
uniform vec4 albedo_color : source_color = vec4(1.0);
uniform float roughness = 0.8;
uniform float metallic = 0.0;
uniform float specular = 0.3;
uniform float rim = 0.3;
uniform float rim_tint = 0.2;
// 0 = corps intact, 1 = entièrement dissous
uniform float progress : hint_range(0.0, 1.0) = 0.0;
// Liseré brûlant : couleur du bord extérieur et du cœur, énergie, largeur (en unités de la valeur de dissolution)
uniform vec4 edge_color : source_color = vec4(1.0, 0.91, 0.77, 1.0);
uniform vec4 hot_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform float edge_energy = 3.0;
uniform float edge_width = 0.07;
// Bande calcinée juste derrière le liseré
uniform vec4 char_color : source_color = vec4(0.07, 0.055, 0.05, 1.0);
uniform float char_width = 0.22;
uniform float char_strength = 0.85;
// Bruit (m⁻¹), part du gradient de hauteur (0 = bruit pur, 1 = du haut vers le bas en ligne), hauteur de référence (m)
uniform float noise_scale = 2.6;
uniform float height_bias = 0.35;
uniform float height_m = 2.0;
// Axe « pieds → tête » du corps (unitaire, monde), suivi pendant la chute : un corps couché part quand même de la tête
uniform vec3 up_dir = vec3(0.0, 1.0, 0.0);
// Corps projeté (enemy_ragdoll.gd) : la hauteur se mesure depuis ses pieds, pas depuis l'endroit de sa mort
uniform bool use_origin = false;
uniform vec3 origin_world = vec3(0.0);
uniform float seed = 0.0;
// Faces intérieures montrées par les trous : assombries
uniform float inside_dim = 0.3;

// Bornes utiles du bruit combiné (mesurées : ~95 % des valeurs entre elles)
const float NOISE_LO = 0.22;
const float NOISE_HI = 0.78;

varying vec3 rel_pos;

float hash3(vec3 p) {
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.x + p.y) * p.z);
}

float noise3(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(mix(hash3(i), hash3(i + vec3(1.0, 0.0, 0.0)), f.x),
			mix(hash3(i + vec3(0.0, 1.0, 0.0)), hash3(i + vec3(1.0, 1.0, 0.0)), f.x), f.y);
	float b = mix(mix(hash3(i + vec3(0.0, 0.0, 1.0)), hash3(i + vec3(1.0, 0.0, 1.0)), f.x),
			mix(hash3(i + vec3(0.0, 1.0, 1.0)), hash3(i + vec3(1.0, 1.0, 1.0)), f.x), f.y);
	return mix(a, b, f.z);
}

void vertex() {
	// Position relative à l'origine de la dépouille, dans le monde : le motif ne dépend ni de l'échelle (Élite) ni de
	// l'orientation du modèle, et reste collé au corps pendant la chute
	rel_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz - (use_origin ? origin_world : NODE_POSITION_WORLD);
}

void fragment() {
	vec3 p = rel_pos * noise_scale + vec3(seed, seed * 0.37, -seed * 0.61);
	float n = noise3(p) * 0.65 + noise3(p * 2.3 + 7.1) * 0.35;
	// La somme de deux bruits se concentre autour de 0,5 : ramenée sur 0..1 pour que la dissolution se voie dès le
	// début de l'avancement et jusqu'à la fin (sinon rien ne bouge pendant le premier tiers)
	n = clamp((n - NOISE_LO) / (NOISE_HI - NOISE_LO), 0.0, 1.0);
	float h = clamp(dot(rel_pos, normalize(up_dir)) / max(height_m, 0.01), 0.0, 1.0);
	// Valeur de dissolution : plus elle est basse, plus tôt le point disparaît (le haut part en premier)
	float v = mix(n, 1.0 - h, height_bias);
	// Seuil : à progress = 0 il est sous toute valeur, bandes comprises ; à 1 il atteint 1 (tout est parti)
	float c = mix(-(edge_width + char_width), 1.0, progress);
	if (v < c) {
		discard;
	}
	vec4 base = albedo_color;
	if (use_tex) {
		base *= texture(albedo_tex, UV);
	}
	if (use_vertex_color) {
		base.rgb *= vertex_color_srgb ? pow(COLOR.rgb, vec3(2.2)) : COLOR.rgb;
	}
	float edge = 1.0 - smoothstep(c, c + edge_width, v);
	float charred = 1.0 - smoothstep(c + edge_width, c + edge_width + char_width, v);
	vec3 col = mix(base.rgb, char_color.rgb, clamp(charred, 0.0, 1.0) * char_strength);
	if (!FRONT_FACING) {
		NORMAL = -NORMAL;
		col *= inside_dim;
	}
	ALBEDO = col;
	ROUGHNESS = roughness;
	METALLIC = metallic;
	SPECULAR = specular;
	RIM = rim;
	RIM_TINT = rim_tint;
	// Le liseré n'existe que lorsque la dissolution a commencé
	float on = step(0.0001, progress);
	EMISSION = mix(edge_color.rgb, hot_color.rgb, edge * edge) * edge_energy * edge * on;
}
