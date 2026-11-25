// Coup de lentille plein écran (plan d'ultime de Sévère, 2026-11-25, demande de Juan David) : pendant la préparation
// l'image est légèrement aspirée vers l'héroïne (pincement) ; à la frappe, elle est poussée vers l'extérieur
// (déformation en tonneau) avec une onde qui part de l'héroïne et une séparation des couleurs (rouge / bleu) qui
// retombe en quelques dixièmes de seconde. Lit l'image de l'écran (3D et effets), sous l'interface.
// Cible : Forward+ et Compatibility ; trois lectures de l'écran.
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// Centre de l'effet en coordonnées d'écran (0..1), en général l'héroïne
uniform vec2 center = vec2(0.5, 0.5);
// Largeur / hauteur de l'écran, pour une onde ronde
uniform float aspect = 1.777;
// Déformation globale : < 0 = pincement vers le centre, > 0 = poussée vers l'extérieur (tonneau)
uniform float barrel = 0.0;
// Onde qui part du centre : rayon atteint (part de la hauteur d'écran) et force
uniform float wave_radius = 0.0;
uniform float wave_strength = 0.0;
uniform float wave_width = 0.12;
// Séparation des couleurs (part de l'écran) et assombrissement des bords
uniform float aberration = 0.0;
uniform float vignette = 0.0;

void fragment() {
	vec2 uv = SCREEN_UV;
	vec2 d = uv - center;
	vec2 da = vec2(d.x * aspect, d.y);
	float r = length(da);
	vec2 dir = r > 0.0001 ? normalize(d) : vec2(0.0);
	// Tonneau / pincement : le décalage croît avec la distance au centre
	vec2 off = d * barrel * r;
	// Onde : bande qui pousse l'image vers l'extérieur au passage
	float band = exp(-pow((r - wave_radius) / max(wave_width, 0.001), 2.0));
	off += dir * band * wave_strength;
	vec2 base = uv - off;
	float ab = aberration * (0.4 + r);
	vec3 col;
	col.r = texture(screen_tex, base - dir * ab).r;
	col.g = texture(screen_tex, base).g;
	col.b = texture(screen_tex, base + dir * ab).b;
	col *= 1.0 - vignette * smoothstep(0.35, 1.0, r);
	COLOR = vec4(col, 1.0);
}
