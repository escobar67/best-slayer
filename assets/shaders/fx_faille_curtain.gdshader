// Rideau de la Faille des Manches (mode PvP « Manches de la Faille », 2026-12-20, Claude) : un mur de brume violette
// debout sur le bord du cercle qui se referme. Filaments qui montent, voile plus dense au pied qui s'efface vers le haut,
// lisière brillante au pied, crépitement quand le cercle se resserre (`closing` 0 → 1). Jamais un cercle au sol : le
// cylindre est ouvert, sans couvercle, et son pied fond dans le sol (règle sol-sans-cercles).
// Additif, sans éclairage, deux faces. Cible : Forward+ et Compatibility, aucune texture lue.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform vec4 color : source_color = vec4(0.54, 0.3, 1.0, 1.0);
uniform vec4 core : source_color = vec4(0.85, 0.76, 1.0, 1.0);
uniform float energy = 2.2;
uniform float closing = 0.0;
// Périmètre du cercle (m) : garde la taille des filaments constante quand le rayon change
uniform float perimeter = 138.0;
uniform float alpha_scale = 1.0;
// Fondu près de la caméra (m) : un pan de rideau entre l'œil et le héros ne voile pas tout l'écran
uniform float near_fade_start = 2.5;
uniform float near_fade_end = 7.0;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbm(vec2 p) {
	float v = 0.0;
	float a = 0.5;
	for (int i = 0; i < 4; i++) {
		v += a * noise(p);
		p = p * 2.03 + vec2(1.7, 9.2);
		a *= 0.5;
	}
	return v;
}

void fragment() {
	float h = 1.0 - UV.y;                // 0 au pied, 1 en haut
	float u = UV.x * perimeter / 3.0;    // un motif tous les 3 m environ
	float t = TIME * (0.35 + closing * 0.5);
	// Filaments verticaux qui montent
	float streak = fbm(vec2(u * 1.6, h * 1.2 - t * 1.4));
	float strands = smoothstep(0.45, 0.85, fbm(vec2(u * 4.0, h * 0.6 - t * 0.9)));
	// Voile : dense au pied, s'efface vers le haut ; le pied fond dans le sol sur 0,3 m environ
	float veil = (1.0 - smoothstep(0.0, 0.85, h)) * smoothstep(0.0, 0.035, h);
	float lip = exp(-pow((h - 0.03) * 22.0, 2.0)) * (0.6 + 0.4 * noise(vec2(u * 3.0, t * 3.0)));
	// Crépitement quand la Faille avance
	float crackle = smoothstep(0.88, 0.98, noise(vec2(u * 9.0 + t * 5.0, h * 14.0))) * closing * (1.0 - h);
	float a = veil * (0.25 + streak * 0.55 + strands * 0.45) + lip * 0.7 + crackle * 0.8;
	vec3 col = mix(color.rgb, core.rgb, clamp(lip * 0.7 + crackle + strands * 0.25, 0.0, 1.0));
	ALBEDO = col * energy;
	float near = smoothstep(near_fade_start, near_fade_end, length(VERTEX));
	ALPHA = clamp(a * alpha_scale * near, 0.0, 1.0);
}
