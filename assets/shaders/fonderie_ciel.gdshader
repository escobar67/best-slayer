// Ciel couvert de La Fonderie (rendu AAA du 2026-12-07, Claude ; moodboard/arene-industrielle.png : plafond de nuages
// gris-bleu, plus clair vers l'horizon, trouée pâle du côté du soleil bas). Remplace le dégradé ProceduralSkyMaterial
// (un aplat uni au-dessus des remparts). Désaturé : aucune couleur réservée (bible d'art §4).
// Cible : Forward+ et Compatibilité. Bruit de valeur calculé (aucune texture), coût fixe par pixel de ciel ;
// pas de TIME : le ciel et sa radiance ne sont calculés qu'une fois (Sky.PROCESS_MODE_QUALITY).
// Réglages : arena_fonderie.json > sky (posés par fonderie_look.gd).
shader_type sky;

group_uniforms couleurs;
uniform vec3 zenith : source_color = vec3(0.17, 0.19, 0.23);
uniform vec3 horizon : source_color = vec3(0.44, 0.47, 0.52);
uniform vec3 cloud_lit : source_color = vec3(0.56, 0.58, 0.62);
uniform vec3 cloud_dark : source_color = vec3(0.2, 0.22, 0.26);
uniform vec3 ground : source_color = vec3(0.12, 0.13, 0.15);
uniform vec3 sun_glow : source_color = vec3(0.62, 0.6, 0.56);
group_uniforms;

group_uniforms nuages;
// Direction du soleil couvert (vers lui), dans le repère du monde
uniform vec3 sun_dir = vec3(0.47, 0.44, -0.67);
// Part du ciel couverte (0 dégagé, 1 plafond fermé)
uniform float cover = 0.78;
// Netteté du bord des nuages (petit = bords doux)
uniform float cover_softness = 0.22;
// Échelle des nuages projetés sur le plafond
uniform float cloud_scale = 1.1;
// Décalage fixe (varie l'aspect sans animer le ciel)
uniform float cloud_offset = 0.0;
// Force du halo voilé autour du soleil
uniform float sun_strength = 0.35;
group_uniforms;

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

// Somme de cinq octaves déroulée (pas de boucle : coût fixe)
float fbm(vec2 p) {
	return noise(p) * 0.46 + noise(p * 2.03 + 1.7) * 0.25 + noise(p * 4.07 + 3.1) * 0.14
		+ noise(p * 8.11 + 5.3) * 0.09 + noise(p * 16.3 + 7.9) * 0.06;
}

void sky() {
	vec3 d = normalize(EYEDIR);
	float alt = clamp(d.y, -1.0, 1.0);
	// Fond : dégradé horizon -> zénith, sol sombre sous l'horizon
	vec3 col = mix(horizon, zenith, smoothstep(-0.02, 0.55, alt));
	col = mix(col, ground, smoothstep(0.0, -0.15, alt));
	// Nuages projetés sur un plafond : la division par l'altitude les serre vers l'horizon (perspective)
	vec2 cuv = d.xz / max(alt + 0.1, 0.04) * cloud_scale + vec2(cloud_offset, cloud_offset * 0.37);
	float n = fbm(cuv);
	float n2 = fbm(cuv * 2.3 + 11.0);
	// Couverture : seuil mobile selon `cover`, bords adoucis par `cover_softness`
	float thr = 1.0 - cover;
	float c = smoothstep(thr * 0.75, thr * 0.75 + cover_softness, n * 0.8 + n2 * 0.3);
	// Relief des nuages : ventres sombres, crêtes claires tournées vers le soleil
	vec3 sd = normalize(sun_dir);
	float toward_sun = max(dot(d, sd), 0.0);
	float lit = smoothstep(0.35, 0.85, n2) * 0.7 + pow(toward_sun, 4.0) * 0.5;
	vec3 cloud = mix(cloud_dark, cloud_lit, clamp(lit, 0.0, 1.0));
	// Les nuages se fondent dans la brume de l'horizon (pas de bord net au ras des remparts)
	float fade = smoothstep(-0.01, 0.12, alt);
	col = mix(col, cloud, c * fade);
	// Halo voilé du soleil bas, atténué par l'épaisseur des nuages
	col += sun_glow * sun_strength * (pow(toward_sun, 24.0) * 0.8 + pow(toward_sun, 5.0) * 0.25) * (1.0 - c * 0.5) * fade;
	COLOR = col;
}
