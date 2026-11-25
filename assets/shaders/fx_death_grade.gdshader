// Étalonnage de la mort du héros local (2026-11-25, caméras de séquence, GDD Feedback & juice R-F8) : l'image se
// désature et se referme doucement en vignette pendant que la caméra s'élève au-dessus du corps. Fondu seulement,
// aucun flash (compatible avec le mode photosensibilité). Calque sous l'interface : le HUD reste net et en couleurs.
// Auteur : Claude. Cible : Forward+ et Compatibilité ; une seule lecture de l'écran par pixel, aucune boucle. Nom en
// fx_ comme les autres calques d'écran du projet (fx_screen_punch).
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// 0 = image normale, 1 = étalonnage complet
uniform float amount : hint_range(0.0, 1.0) = 0.0;
// Saturation gardée au plus fort (0 = noir et blanc)
uniform float saturation : hint_range(0.0, 1.0) = 0.25;
// Assombrissement des coins au plus fort
uniform float vignette : hint_range(0.0, 1.0) = 0.5;
// Teinte froide mêlée aux ombres
uniform vec4 tint : source_color = vec4(0.10, 0.08, 0.13, 1.0);
uniform float tint_mix : hint_range(0.0, 1.0) = 0.25;

void fragment() {
	vec3 c = texture(screen_tex, SCREEN_UV).rgb;
	float l = dot(c, vec3(0.299, 0.587, 0.114));
	vec3 g = mix(vec3(l), c, mix(1.0, saturation, amount));
	// Ombres légèrement teintées (pas les hautes lumières : le corps reste lisible)
	g = mix(g, g * (1.0 - tint_mix) + tint.rgb * tint_mix, amount * (1.0 - l));
	vec2 p = SCREEN_UV * 2.0 - 1.0;
	p.x *= 1.25;
	float v = smoothstep(0.45, 1.45, length(p));
	g *= 1.0 - v * vignette * amount;
	COLOR = vec4(g, 1.0);
}
