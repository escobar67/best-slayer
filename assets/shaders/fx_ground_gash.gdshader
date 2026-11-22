// Entaille au sol (refonte des effets, 2026-11-22, Claude) : la dalle est fendue par le coup. Trait brisé au cœur
// d'énergie (chauffé à blanc puis à la couleur du héros), bords roussis sombres, petites fêlures latérales. Remplace les
// cercles + éclairs génériques pour les coups du Fantassin. `rays` = 1 pour une fente droite, 8 pour l'étoile de l'ultime.
// Panneau posé à plat sur le sol. UV centré : x le long de la fente (−1 → 1), y en travers.
// Mélange alpha (pas additif) : le roussi peut assombrir le sol. Cible : Forward+ et Compatibility, aucune texture lue.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 energy_color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform vec4 scorch_color : source_color = vec4(0.03, 0.035, 0.05, 1.0);
uniform float energy = 3.0;
// 0 → 1 sur la durée de l'effet : le cœur s'ouvre vite, refroidit, puis le roussi s'efface
uniform float life = 0.0;
uniform float rays = 1.0;
uniform float seed = 0.0;
// Largeur du cœur et du roussi (en proportion de la demi-largeur du panneau)
uniform float core_width = 0.05;
uniform float scorch_width = 0.22;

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
	float along;
	float across;
	float sd = seed;
	// Centre de l'étoile : les rayons s'y superposent et formaient une tache blanche ; ils partent un peu plus loin
	float hub = 1.0;
	if (rays > 1.5) {
		// Étoile : on replie l'angle sur le rayon le plus proche
		float a = atan(p.y, p.x);
		float sector = 6.2831853 / rays;
		float k = floor(a / sector + 0.5);
		float da = a - k * sector;
		float r = length(p);
		along = r * 2.0 - 1.0;
		across = sin(da) * r;
		sd += k * 3.1;
		hub = smoothstep(0.12, 0.32, r);
	} else {
		along = p.x;
		across = p.y;
	}
	// Ouverture : la fente se propage du départ (−1) vers le bout (1) dans le premier quart de vie
	float reach = mix(-1.0, 1.05, smoothstep(0.0, 0.22, life));
	float open = 1.0 - smoothstep(reach - 0.08, reach, along);
	// Fente brisée : la ligne médiane zigzague
	// Coupe nette de lame (pas un éclair) : la ligne ne dévie que très peu
	float jag = (noise(vec2(along * 3.0 + sd, 0.5)) - 0.5) * 0.035;
	float taper = 1.0 - pow(abs(along), 3.0);
	float d = abs(across - jag);
	float core = (1.0 - smoothstep(core_width * 0.3, core_width, d / max(taper, 0.05))) * taper;
	// Fêlures latérales : traits courts qui partent du cœur
	float cracks_n = noise(vec2(along * 26.0 + sd, across * 4.0));
	float cracks = smoothstep(0.88, 0.97, cracks_n) * (1.0 - smoothstep(0.0, scorch_width * 0.4, d)) * taper * 0.5;
	float scorch = (1.0 - smoothstep(scorch_width * 0.3, scorch_width, d)) * taper * (0.55 + 0.45 * noise(vec2(along * 9.0, across * 9.0 + sd)));
	// Refroidissement : blanc → couleur du héros → éteint ; le roussi reste plus longtemps
	float heat = 1.0 - smoothstep(0.05, 0.75, life);
	// Halo d'énergie autour de la coupe : reste lisible même vue en enfilade depuis la caméra de jeu
	float hd = d / max(core_width * 3.5 * taper, 0.01);
	float halo = exp(-hd * hd) * 0.55 * taper;
	float glow = (core + cracks * 0.6 + halo) * heat;
	vec3 hot = mix(energy_color.rgb, vec3(1.0), clamp(heat * heat * core, 0.0, 1.0)) * energy;
	float scorch_a = scorch * 0.7 * (1.0 - smoothstep(0.6, 1.0, life));
	ALBEDO = mix(scorch_color.rgb, hot, clamp(glow * 1.5, 0.0, 1.0));
	ALPHA = clamp(max(scorch_a, glow) * open * hub, 0.0, 1.0);
}
