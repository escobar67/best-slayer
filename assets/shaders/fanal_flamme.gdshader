// Flamme du Fanal (`fanal_look.gd`) : une flamme de veille, cœur blanc chaud et bord froid (jamais l'orange du feu de
// gameplay, réservé aux dangers). Sphère étirée en goutte et balayée par un bruit qui monte ; additive, sans ombre.
// `strength` (0 à 1) : la flamme rétrécit et pâlit quand les PV baissent ; `gutter` (0 à 1) : elle vacille, se couche,
// manque de s'éteindre (derniers PV). Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled;

uniform vec3 core_color : source_color = vec3(1.0, 0.95, 0.86);
uniform vec3 edge_color : source_color = vec3(0.75, 0.84, 0.93);
uniform float strength = 1.0;
uniform float gutter = 0.0;
uniform float energy = 2.4;
uniform float alpha_scale = 1.0;
uniform float speed = 1.6;

varying float h;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

void vertex() {
	h = clamp(VERTEX.y + 0.5, 0.0, 1.0);   // sphère de rayon 0,5 : 0 au pied, 1 à la pointe
	float t = TIME * speed;
	float taper = mix(1.0, 0.12, pow(h, 1.4));
	VERTEX.xz *= taper;
	VERTEX.y += h * h * 0.35;
	float sway = (vnoise(vec2(t * 0.9, 1.3)) - 0.5) * (0.18 + 0.6 * gutter);
	float lick = (vnoise(vec2(t * 2.3, h * 3.0)) - 0.5) * 0.12 * h;
	VERTEX.x += (sway + lick) * h * h;
	VERTEX.z += (vnoise(vec2(1.7, t * 1.1)) - 0.5) * (0.1 + 0.4 * gutter) * h * h;
	VERTEX.y *= mix(1.0, 0.75 + 0.25 * vnoise(vec2(t * 4.0, 2.0)), gutter);
}

void fragment() {
	float fr = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	float n = vnoise(vec2(UV.x * 7.0, UV.y * 4.0 - TIME * speed * 1.8));
	float body = smoothstep(0.05, 0.75, fr) * (0.65 + 0.35 * n);
	float tip = 1.0 - smoothstep(0.55, 1.0, h);
	vec3 col = mix(edge_color, core_color, smoothstep(0.35, 0.95, fr) * (1.0 - h * 0.6));
	float a = body * mix(1.0, tip, 0.7) * strength * alpha_scale;
	ALBEDO = col * energy * a;
	ALPHA = clamp(a, 0.0, 1.0);
}
