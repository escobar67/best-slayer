// Traîne d'une entaille AAA (2026-11-23) : ruban large et doux qui suit la lame d'énergie, en léger retard, fait de
// filets étirés qui défilent et se dissolvent. Deux usages :
//   mode 0 : voile lumineux additif (couleur du héros) ;
//   mode 1 : distorsion de l'air (réfraction de l'écran derrière la lame, comme une onde de chaleur), sans couleur.
// UV.x : 0 = queue → 1 = tête ; UV.y : 0 = bord extérieur → 1 = intérieur.
// Cible : Forward+ et Compatibility (hint_screen_texture copie l'image opaque). Une à trois lectures de texture.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled, blend_mix;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
uniform int mode = 0;
uniform vec4 color : source_color = vec4(0.2, 0.92, 0.86, 1.0);
uniform float energy = 1.6;
uniform float opacity = 0.6;
uniform float life = 0.0;
uniform float sweep_part = 0.3;
uniform float lag = 0.06;
uniform float seed = 0.0;
// Décalage d'écran maximal de la distorsion (part de l'écran)
uniform float distortion = 0.018;

void fragment() {
	float x = UV.x;
	float y = UV.y;
	float head = clamp(life / sweep_part, 0.0, 1.0) * 1.1 - lag;
	float behind = 1.0 - smoothstep(head - 0.12, head, x);
	float n1 = texture(noise_tex, vec2(x * 1.3 - life * 1.8 + seed, y * 0.4)).b;
	float n2 = texture(noise_tex, vec2(x * 2.7 + seed * 0.5, y * 0.9 - life)).r;
	float tear = smoothstep(life * 1.3 - 0.5, life * 1.3 - 0.15, x + (n2 - 0.5) * 0.6);
	// Profil : plein au bord, s'éteint vers l'intérieur, jamais de bord dur
	float profile = smoothstep(0.0, 0.08, y) * pow(1.0 - y, 1.3);
	float a = profile * behind * tear * (1.0 - life) * (0.35 + 0.85 * n1);
	if (mode == 1) {
		vec2 off = (vec2(n1, n2) - 0.5) * 2.0 * distortion * a;
		ALBEDO = texture(screen_tex, SCREEN_UV + off).rgb;
		ALPHA = clamp(a * 4.0, 0.0, 1.0);
	} else {
		ALBEDO = color.rgb * energy;
		ALPHA = clamp(a * opacity, 0.0, 1.0);
	}
}
