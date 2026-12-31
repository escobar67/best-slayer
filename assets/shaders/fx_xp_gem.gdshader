shader_type spatial;
// Éclat d'expérience (2026-12-31) : verre sombre taillé, seules les arêtes et un reflet qui tourne s'allument. Au sol il
// se voit sans masquer les corps ni concurrencer les dangers ; attiré par le héros (`lit` = 1), il s'embrase.
render_mode unshaded, shadows_disabled;

uniform vec3 tint : source_color = vec3(0.3, 0.9, 1.0);
uniform float lit = 0.0;
uniform float gloss = 1.0;   // 1 = verre ou métal poli, 0 = cendre, os
varying flat vec3 facet;
varying float height;

void vertex() {
	facet = NORMAL;
	height = VERTEX.y;
}

void fragment() {
	vec3 n = normalize((VIEW_MATRIX * MODEL_MATRIX * vec4(facet, 0.0)).xyz);
	float edge = 1.0 - clamp(dot(n, VIEW), 0.0, 1.0);
	float glint = pow(clamp(dot(n, normalize(vec3(0.35, 0.8, 0.5))), 0.0, 1.0), 14.0);
	float up = clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
	vec3 deep = tint * mix(0.22, 0.6, up);
	deep *= mix(0.55, 1.15, smoothstep(-1.0, 0.9, height));   // le pied dans l'ombre : la pièce pose au sol
	vec3 rest = deep + tint * edge * (0.35 + 0.3 * gloss) + vec3(glint * 0.9 * gloss);
	// Allumé, il garde ses facettes : clair en haut, couleur franche au pied, arêtes blanches
	vec3 fire = tint * mix(0.65, 1.2, up) + mix(tint, vec3(1.0), 0.45) * 0.55 * edge * edge + vec3(glint * 0.6);
	ALBEDO = mix(rest, fire, lit);
}
