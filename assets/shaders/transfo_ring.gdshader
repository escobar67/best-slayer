// Aura de transformation (GDD Objets & raretés R14, R15) : lueur diffuse au sol, sous le héros, à la couleur de
// la transformation (plus d'anneau de runes depuis le 2026-12-10). Additif, sans ombre ni écriture de profondeur ; coût fixe par pixel (aucune texture).
// Une lueur par transformation ; `band` règle sa portée (fraction du quad) : les lueurs empilées s'élargissent.
// Cible : Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec3 color : source_color = vec3(1.0, 0.3, 0.2);
uniform float strength = 0.9;
// portée de la lueur (fraction du quad) ; `width` gardé pour compatibilité (inutilisé)
uniform float band = 0.78;
uniform float width = 0.06;
// tours par seconde (signe = sens) et nombre de runes
uniform float speed = 0.08;
uniform float runes = 14.0;
// éclat de l'apparition (1 → 0 : l'anneau naît plus large et plus lumineux)
uniform float burst = 0.0;

float hash21(vec2 q) {
	q = fract(q * vec2(123.34, 456.21));
	q += dot(q, q + 45.32);
	return fract(q.x * q.y);
}

float vnoise(vec2 q) {
	vec2 i = floor(q);
	vec2 f = fract(q);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), u.x),
			mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), u.x), u.y);
}

void fragment() {
	// 2026-12-10 (Juan David : « je ne veux plus voir ces cercles ») : plus d'anneau de runes ni de liseré. L'aura est
	// une lueur diffuse sous le héros, jusqu'à `band`, dont le contour est cassé par des langues de lumière qui
	// tournent lentement (`speed`) ; `runes` règle le nombre de langues. Aucun trait net.
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float a = atan(p.y, p.x);
	float reach = band * (1.0 + burst * 0.4);
	float tongues = vnoise(vec2(a * runes / 6.2832 * 2.0 + TIME * speed * runes, r * 3.0 - TIME * 0.6));
	float rr = r / max(reach, 0.05) * (1.0 - (tongues - 0.5) * 0.45);
	float pool = exp(-rr * rr * 2.2);
	float fade = smoothstep(1.0, 0.8, r);
	float breath = 0.85 + 0.15 * sin(TIME * 2.4);
	ALBEDO = color * (1.0 + burst * 2.0);
	ALPHA = clamp(pool * fade * breath * strength * 0.55 * (1.0 + burst), 0.0, 1.0);
	ALBEDO *= ALPHA;
}
