// Brume de chaleur (chantier « attaques AAA », 2026-11-24, Sévère) : l'air tremble au-dessus des grandes flammes.
// Même maillage que la flamme (un peu plus grand), dessiné AVANT elle (render_priority −1) : il relit l'image opaque
// de l'écran et la décale avec un bruit qui monte, sans couleur. Qualité d'effets moyenne et haute seulement.
// UV.x : 0 = pied → 1 = pointe. Cible : Forward+ et Compatibility (hint_screen_texture), 2 lectures + 1 écran.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// Décalage d'écran maximal (part de l'écran)
uniform float distortion = 0.012;
uniform float life = 0.0;
uniform float persistent = 0.0;
uniform float scroll = 1.2;
uniform float seed = 0.0;

void fragment() {
	float t = TIME * scroll + seed;
	vec2 n = vec2(texture(noise_tex, vec2(UV.y + seed, UV.x - t)).r,
		texture(noise_tex, vec2(UV.y * 1.7 - seed, UV.x * 1.3 - t * 1.4)).b) - 0.5;
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float L = persistent > 0.5 ? 0.3 : life;
	// Plus fort au cœur de la flamme et vers son milieu, nul au bord et en fin de vie
	float a = facing * sin(3.14159 * clamp(UV.x, 0.0, 1.0)) * (1.0 - L);
	ALBEDO = texture(screen_tex, SCREEN_UV + n * 2.0 * distortion * a).rgb;
	ALPHA = clamp(a * 3.0, 0.0, 1.0);
}
