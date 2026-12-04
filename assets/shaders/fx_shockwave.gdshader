// Onde de choc d'un coup lourd (chantier « attaques AAA », 2026-11-23) : anneau d'air qui s'élargit au ras du sol et
// déforme l'image derrière lui (réfraction de l'écran), avec un liseré de poussière claire très léger. Volontairement
// SANS anneau coloré : le cercle au sol est réservé aux télégraphes des ennemis (art bible, lisibilité).
// Maillage : PlaneMesh 2×2 (UV centrés), mis à l'échelle du rayon final. Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// 0 → 1 sur la durée de l'onde
instance uniform float life = 0.0;
// Épaisseur de l'anneau (part du rayon) et décalage d'écran maximal (part de l'écran)
uniform float ring_width = 0.16;
instance uniform float distortion = 0.03;
// Liseré de poussière (0 = invisible)
instance uniform vec4 dust_color : source_color = vec4(0.75, 0.78, 0.85, 1.0);
instance uniform float dust = 0.08;

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	// Le front court vite au début puis ralentit (sortie d'explosion)
	float front = 1.0 - pow(1.0 - life, 2.2);
	float band = 1.0 - smoothstep(0.0, ring_width, abs(r - front));
	float n = texture(noise_tex, vec2(atan(p.y, p.x) * 0.5, r * 0.6 - life)).r;
	float a = band * (1.0 - life) * (0.6 + 0.6 * n) * step(r, 1.0);
	vec2 dir = r > 0.001 ? p / r : vec2(0.0);
	vec3 refr = texture(screen_tex, SCREEN_UV + dir * distortion * a).rgb;
	ALBEDO = mix(refr, dust_color.rgb, clamp(a * dust, 0.0, 1.0));
	ALPHA = clamp(a * 3.0, 0.0, 1.0);
}
