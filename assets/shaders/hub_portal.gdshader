// Voile du portail brisé du hub (Parvis des Astres, 2026-11-15) : lumière froide qui tourne lentement dans le cercle
// de pierre (référence design/art/PNG/hub_concept.png). Additif, sans ombre ni profondeur écrite ; coût fixe par
// pixel (bruit de valeur calculé, pas de texture). Hub seulement : aucune couleur de danger de combat.
// Cible : Forward+ et Compatibilité. Paramètres : teinte du cœur et du bord, intensité, vitesse de rotation (tours/s).
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform vec3 core : source_color = vec3(0.55, 0.85, 0.95);
uniform vec3 rim : source_color = vec3(0.25, 0.55, 0.8);
uniform float strength = 0.6;
uniform float speed = 0.12;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.37, 289.13))) * 16743.17);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
		mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0)), f.x), f.y);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	float r = length(p);
	// spirale sans couture : on fait tourner les coordonnées, plus vite vers le centre (pas d'atan, pas de raccord)
	float turn = TIME * speed * 6.2832 + (1.0 - r) * 2.6;
	vec2 q = mat2(vec2(cos(turn), sin(turn)), vec2(-sin(turn), cos(turn))) * p;
	float n = noise(q * 3.2 + vec2(0.0, -TIME * 0.15)) * 0.65 + noise(q * 7.5 + vec2(3.1, TIME * 0.1)) * 0.35;
	float streaks = smoothstep(0.45, 0.95, n);
	float edge = smoothstep(1.0, 0.82, r);           // bord net du voile
	float glow_rim = smoothstep(0.55, 0.97, r) * edge;
	float centre = smoothstep(0.75, 0.0, r) * 0.35;
	vec3 col = mix(core, rim, smoothstep(0.2, 1.0, r)) * (streaks * 0.8 + centre) + rim * glow_rim * 0.9;
	ALBEDO = col * strength * edge;
}
