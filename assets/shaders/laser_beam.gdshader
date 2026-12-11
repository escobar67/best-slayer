// Faisceau laser du Crapaud (Mère-Crachat, 2026-12-10, retour de Juan David : « un vrai laser AAA, pas une tige »).
// Ruban toujours tourné vers la caméra, tendu de `p0` (bouche du canon) à `p1` (impact), posé ici en coordonnées
// monde : il ne peut donc jamais décoller de la bouche, quelle que soit la pose du modèle. Profil en travers : cœur
// blanc brûlant, gaine acide, halo large et doux ; le long du faisceau : ondes d'énergie qui filent vers l'impact,
// bruit qui fait « bouillir » la gaine, pincement à la bouche. `intensity` = enveloppe du tir (0..1), `width` en m.
// Additif, sans éclairage ni ombre. Rendu : Forward+ et Compatibility ; aucune texture, une fonction de bruit.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, world_vertex_coords;

group_uniforms geometry;
uniform vec3 p0 = vec3(0.0, 3.0, 0.0);
uniform vec3 p1 = vec3(0.0, 0.0, -10.0);
// Largeur totale du ruban (halo compris), en mètres.
uniform float width = 2.0;
group_uniforms look;
uniform vec4 halo_color : source_color = vec4(0.42, 1.0, 0.16, 1.0);
uniform vec4 sheath_color : source_color = vec4(0.62, 1.0, 0.24, 1.0);
uniform vec4 core_color : source_color = vec4(0.96, 1.0, 0.86, 1.0);
uniform float intensity = 1.0;
uniform float energy = 3.0;
// Part de la largeur occupée par le cœur blanc et par la gaine (le reste est le halo).
uniform float core_share = 0.16;
uniform float sheath_share = 0.42;
// Ondes d'énergie le long du faisceau : nombre par mètre et vitesse (m/s) vers l'impact.
uniform float pulse_density = 0.55;
uniform float pulse_speed = 34.0;
// Filaments électriques qui serpentent dans la gaine (« trop primitif », 3e retour de Juan David) : force et nombre.
uniform float filament_strength = 0.0;
// Le faisceau visé sur le héros file souvent droit vers la caméra (placée derrière lui) : il s'efface entre
// `cam_fade_near` et `cam_fade_far` m de la caméra au lieu de remplir l'écran de blanc.
uniform float cam_fade_near = 2.5;
uniform float cam_fade_far = 9.0;

varying float along_m;
varying float len_m;
varying float cam_dist;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

void vertex() {
	vec3 axis = p1 - p0;
	float len = max(length(axis), 0.001);
	vec3 pos = p0 + axis * UV.y;
	vec3 cam = INV_VIEW_MATRIX[3].xyz;
	vec3 side = normalize(cross(axis / len, cam - pos) + vec3(0.0, 0.0001, 0.0));
	// Pincement à la bouche (le faisceau naît de la gueule) puis pleine largeur après 0,6 m
	float pinch = mix(0.45, 1.0, smoothstep(0.0, 0.6 / len, UV.y));
	VERTEX = pos + side * (UV.x - 0.5) * width * pinch;
	cam_dist = length(cam - pos);
	along_m = UV.y * len;
	len_m = len;
}

void fragment() {
	float d = abs(UV.x - 0.5) * 2.0;                       // 0 au centre, 1 au bord du halo
	float boil = noise(vec2(along_m * 1.3 - TIME * 22.0, UV.x * 6.0)) * 0.5
			+ noise(vec2(along_m * 3.1 - TIME * 41.0, UV.x * 13.0)) * 0.5;
	float sheath_edge = sheath_share * (0.85 + 0.3 * boil);
	float core = 1.0 - smoothstep(core_share * 0.5, core_share, d);
	float sheath = 1.0 - smoothstep(sheath_edge * 0.55, sheath_edge, d);
	// Halo arrondi aux deux bouts (sinon le ruban large finit en coin carré visible au sol)
	float caps = smoothstep(0.0, 0.5, along_m) * smoothstep(0.0, 1.2, len_m - along_m);
	float halo = exp(-d * d * 5.5) * (1.0 - smoothstep(0.85, 1.0, d)) * caps;
	// Ondes : bandes plus claires qui courent de la bouche vers l'impact
	float wave = pow(0.5 + 0.5 * sin((along_m * pulse_density - TIME * pulse_speed * pulse_density) * 6.2831), 6.0);
	// Filaments : deux fils fins qui serpentent autour du cœur et filent vers l'impact
	float x = (UV.x - 0.5) * 2.0;
	float fil = 0.0;
	for (int i = 0; i < 2; i++) {
		float fi = float(i);
		float off = (noise(vec2(along_m * 0.35 - TIME * (18.0 + fi * 7.0), fi * 9.1)) - 0.5) * 1.2;
		fil += exp(-pow((x - off) / 0.035, 2.0)) * (0.6 + 0.4 * noise(vec2(along_m * 2.0 - TIME * 50.0, fi)));
	}
	fil *= filament_strength * caps;
	vec3 col = core_color.rgb * fil * 1.4 + halo_color.rgb * halo * (0.55 + 0.25 * boil)
			+ sheath_color.rgb * sheath * (0.9 + 0.6 * wave)
			+ core_color.rgb * core * (1.6 + 0.8 * wave);
	ALBEDO = col * energy * intensity * smoothstep(cam_fade_near, cam_fade_far, cam_dist);
}
