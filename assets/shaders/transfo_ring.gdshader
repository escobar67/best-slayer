// Aura de transformation (GDD Objets & raretés R14, R15) : anneau de runes au sol, sous le héros, à la couleur de
// la transformation. Additif, sans ombre ni écriture de profondeur ; coût fixe par pixel (aucune texture).
// Un anneau par transformation ; `band` place l'anneau (0 = centre, 1 = bord du quad) pour les empiler.
// Cible : Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec3 color : source_color = vec3(1.0, 0.3, 0.2);
uniform float strength = 0.9;
// rayon de l'anneau (fraction du quad) et demi-épaisseur
uniform float band = 0.78;
uniform float width = 0.06;
// tours par seconde (signe = sens) et nombre de runes
uniform float speed = 0.08;
uniform float runes = 14.0;
// éclat de l'apparition (1 → 0 : l'anneau naît plus large et plus lumineux)
uniform float burst = 0.0;

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	float a = atan(p.y, p.x) / 6.2832 + 0.5;
	float w = width * (1.0 + burst * 1.5);
	float ring = smoothstep(w, 0.0, abs(r - band));
	// runes : tirets qui tournent, séparés par des vides
	float t = fract(a * runes + TIME * speed * runes);
	float dash = smoothstep(0.0, 0.08, t) * smoothstep(0.62, 0.5, t);
	// fin liseré continu à l'intérieur, qui respire
	float inner = smoothstep(w * 0.35, 0.0, abs(r - (band - w * 2.2))) * (0.55 + 0.45 * sin(TIME * 2.4));
	float glow = ring * (0.35 + 0.65 * dash) + inner * 0.5;
	float fade = smoothstep(1.0, 0.92, r);
	ALBEDO = color * (1.0 + burst * 2.0);
	ALPHA = clamp(glow * fade * strength * (1.0 + burst), 0.0, 1.0);
	ALBEDO *= ALPHA;
}
