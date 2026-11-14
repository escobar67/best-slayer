// Ciel nocturne de la Cour des Astres Morts (chantier arène, 2026-11-14) : nuit bleu ardoise, nuages lourds en
// couches, halo de lune derrière l'astrolabe (nord), étoiles rares, horizon brumeux plus clair.
// Désaturé : aucune couleur réservée (le violet de la Faille est banni du ciel de l'arène).
// Cible : Forward+ et Compatibilité ; bruit de valeur calculé (pas de texture), coût fixe par pixel de ciel.
shader_type sky;

uniform vec3 zenith : source_color = vec3(0.025, 0.03, 0.05);
uniform vec3 horizon : source_color = vec3(0.13, 0.15, 0.2);
uniform vec3 cloud_lit : source_color = vec3(0.24, 0.27, 0.34);
uniform vec3 cloud_dark : source_color = vec3(0.05, 0.055, 0.075);
uniform vec3 moon_glow : source_color = vec3(0.45, 0.5, 0.62);
// Direction de la lune (vers le nord, au-dessus de l'astrolabe)
uniform vec3 moon_dir = vec3(-0.15, 0.42, -0.9);
// Décalage fixe des nuages : pas de TIME, le ciel et ses reflets ne sont calculés qu'une fois
uniform float cloud_offset = 0.0;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.37, 289.13))) * 16743.17);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
		mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0)), f.x), f.y);
}

// somme de quatre octaves (pas de boucle : coût fixe)
float fbm(vec2 p) {
	return noise(p) * 0.5 + noise(p * 2.03) * 0.25 + noise(p * 4.1) * 0.15 + noise(p * 8.3) * 0.1;
}

void sky() {
	vec3 d = normalize(EYEDIR);
	float alt = clamp(d.y, -1.0, 1.0);
	vec3 col = mix(horizon, zenith, smoothstep(-0.05, 0.6, alt));
	// sous l'horizon : brume uniforme (le vide sous la cour)
	col = mix(col, horizon * 0.8, smoothstep(0.0, -0.2, alt));
	// nuages projetés sur un plafond : plus serrés vers l'horizon
	vec2 cuv = d.xz / max(d.y + 0.12, 0.05) * 1.3 + vec2(cloud_offset, 0.0);
	float c = fbm(cuv);
	float c2 = fbm(cuv * 2.7 + 3.1);
	float cover = smoothstep(0.42, 0.78, c * 0.75 + c2 * 0.35);
	vec3 md = normalize(moon_dir);
	float moon = max(dot(d, md), 0.0);
	vec3 cloud = mix(cloud_dark, cloud_lit, smoothstep(0.4, 0.9, c2) * 0.6 + pow(moon, 6.0) * 0.8);
	col = mix(col, cloud, cover * smoothstep(-0.02, 0.08, alt));
	// halo de lune voilé par les nuages
	col += moon_glow * (pow(moon, 40.0) * 0.6 + pow(moon, 6.0) * 0.12) * (1.0 - cover * 0.6);
	// étoiles rares dans les trouées
	vec2 star = vec2(atan(d.x, -d.z), asin(alt)) * 160.0;
	float s = (1.0 - smoothstep(0.04, 0.14, length(fract(star) - 0.5))) * step(0.986, hash(floor(star)));
	col += vec3(0.55, 0.6, 0.72) * s * (1.0 - cover) * smoothstep(0.1, 0.4, alt);
	COLOR = col;
}
