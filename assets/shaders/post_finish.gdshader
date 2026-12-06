// Finition de l'image (rendu AAA, 2026-12-06, Claude) : la dernière passe sur la 3D, sous l'interface. Remplace la
// vignette seule (post_vignette.gdshader, gardée comme repli) par quatre réglages de finition « caméra » :
//   1. netteté adaptative (façon AMD CAS) : rend le détail que l'anticrénelage temporel (TAA) adoucit, sans halo sur
//      les bords déjà contrastés ;
//   2. aberration chromatique légère, seulement vers les coins (le centre, où se bat le héros, reste net) ;
//   3. grain de film fin, plus visible dans les ombres que dans les hautes lumières (casse les aplats et le banding) ;
//   4. vignette bleu nuit (même rendu que post_vignette).
// Réglages : arena_grade.json > finish (src/levels/arena/arena_look.gd). Chaque effet à 0 = désactivé.
// Cible : Forward+, Mobile et Compatibilité (canvas_item, hint_screen_texture). Coût : 5 lectures de l'image
// + 2 pour l'aberration, une passe plein écran, aucune boucle ni branche.
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;

group_uniforms netete;
// Force de la netteté (0 = aucune ; 0,4 = TAA rendu net ; au-delà de 0,8 des halos apparaissent)
uniform float sharpen : hint_range(0.0, 1.0) = 0.0;
group_uniforms aberration;
// Décalage rouge / bleu dans les coins, en part de la largeur de l'image (0,002 = 3 px en 1600)
uniform float aberration : hint_range(0.0, 0.01) = 0.0;
// Rayon (part de la demi-diagonale) où l'aberration commence
uniform float aberration_inner : hint_range(0.0, 1.0) = 0.45;
group_uniforms grain;
// Amplitude du grain (0 = aucun ; 0,03 = à peine visible), et part gardée dans les hautes lumières
uniform float grain : hint_range(0.0, 0.2) = 0.0;
uniform float grain_highlights : hint_range(0.0, 1.0) = 0.3;
// Images par seconde du grain (un grain qui change à chaque image scintille ; 24 = cinéma)
uniform float grain_fps = 24.0;
group_uniforms vignette;
// Couleur des coins (bleu nuit presque noir) et opacité maximale dans les coins
uniform vec4 tint : source_color = vec4(0.02, 0.027, 0.06, 1.0);
uniform float strength : hint_range(0.0, 1.0) = 0.42;
// Rayon (en proportion de la demi-diagonale) où la vignette commence, et largeur du fondu
uniform float inner = 0.55;
uniform float soft = 0.6;
group_uniforms;

// Correction d'aspect approchée 16:9 : vignette et aberration restent rondes sur un écran large
const float ASPECT_X = 1.25;
const float HALF_DIAGONAL = 1.6;

float luma(vec3 c) {
	return dot(c, vec3(0.299, 0.587, 0.114));
}

float hash12(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

void fragment() {
	vec2 uv = SCREEN_UV;
	vec2 px = SCREEN_PIXEL_SIZE;
	vec2 p = uv * 2.0 - 1.0;
	p.x *= ASPECT_X;
	float d = length(p) / HALF_DIAGONAL;

	// 1. Netteté adaptative : voisinage en croix, poids négatif d'autant plus faible que le contraste local est fort
	vec3 c = textureLod(screen_tex, uv, 0.0).rgb;
	vec3 n = textureLod(screen_tex, uv + vec2(0.0, -px.y), 0.0).rgb;
	vec3 s = textureLod(screen_tex, uv + vec2(0.0, px.y), 0.0).rgb;
	vec3 w = textureLod(screen_tex, uv + vec2(-px.x, 0.0), 0.0).rgb;
	vec3 e = textureLod(screen_tex, uv + vec2(px.x, 0.0), 0.0).rgb;
	vec3 mn = min(c, min(min(n, s), min(w, e)));
	vec3 mx = max(c, max(max(n, s), max(w, e)));
	// Amplitude CAS : marge restante avant 0 ou 1, rapportée au maximum (bords déjà forts = peu de netteté)
	vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0);
	amp = sqrt(amp);
	vec3 wgt = -amp * mix(0.125, 0.2, sharpen) * sharpen;
	vec3 col = clamp((c + (n + s + w + e) * wgt) / (1.0 + 4.0 * wgt), 0.0, 1.0);

	// 2. Aberration chromatique vers les coins : rouge poussé vers l'extérieur, bleu vers l'intérieur
	vec2 dir = (uv - 0.5);
	float ca = aberration * smoothstep(aberration_inner, 1.0, d);
	col.r = mix(col.r, textureLod(screen_tex, uv + dir * ca * 2.0, 0.0).r, step(1e-6, ca));
	col.b = mix(col.b, textureLod(screen_tex, uv - dir * ca * 2.0, 0.0).b, step(1e-6, ca));

	// 3. Grain de film (cosmétique, hors simulation) : bruit centré, atténué dans les hautes lumières
	float frame = floor(TIME * grain_fps);
	float g = hash12(FRAGCOORD.xy + vec2(frame * 37.0, frame * 91.0)) - 0.5;
	col += g * grain * mix(1.0, grain_highlights, smoothstep(0.2, 0.8, luma(col)));

	// 4. Vignette
	float v = smoothstep(inner, inner + soft, d) * strength;
	col = mix(col, tint.rgb, v);
	COLOR = vec4(col, 1.0);
}
