// Disque de vent de la lame boomerang du Fantassin (refonte des effets, 2026-11-22, Claude) : arcs d'énergie turquoise
// qui tournent autour de la lame, plus vifs au bord, troués par un bruit. Posé à plat sous la lame, il tourne avec elle :
// la lame lit comme une scie d'énergie depuis la caméra de jeu, même de loin. Additif, sans éclairage, aucune texture.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 energy_color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform float energy = 1.8;
uniform float opacity = 0.8;
// Nombre de bras d'énergie et leur courbure
uniform float arms = 3.0;
uniform float twist = 2.2;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float a = atan(p.y, p.x);
	// Bras en spirale : chaque bras est une virgule d'énergie dont la queue s'efface
	float phase = fract((a / 6.2831853) * arms + r * twist);
	float arm = pow(1.0 - phase, 3.0);
	float ring = smoothstep(0.35, 0.9, r) * (1.0 - smoothstep(0.9, 1.0, r));
	float rd = (r - 0.92) * 18.0;
	float rim = exp(-rd * rd) * 0.6;
	float n = noise(vec2(a * 4.0, r * 6.0));
	// Pas de liseré continu : un cercle plein se lirait comme un télégraphe ; seuls les bras d'énergie restent
	float m = (arm * ring * (0.5 + 0.7 * n) + rim * arm * arm * 0.4) * opacity;
	ALBEDO = mix(energy_color.rgb, vec3(1.0), arm * rim) * energy;
	ALPHA = clamp(m, 0.0, 1.0);
}
