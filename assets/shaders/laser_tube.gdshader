// Couche de faisceau en VOLUME du laser du Crapaud (Mère-Crachat), 2026-12-11, 4e retour de Juan David : « tellement
// lumineux qu'on ne voit plus la tête », « un carré lumineux autour du rayon », « pas un laser travaillé ».
// Références : lasers lourds d'Armored Core VI et de Destiny 2, rayon de Zarya (Overwatch) : cœur fin et dense,
// gaine colorée qui garde sa couleur (pas de blanc qui noie tout), énergie qui file en stries et en hélices.
// Tube de `radius` m tendu de `p0` (bouche du canon) à `p1` (impact), posé en monde par le shader (le maillage ne
// porte que ses UV : x = tour, y = longueur). Les bords s'effacent selon l'angle de vue (fresnel inversé) : aucun
// bord droit visible, de profil comme de face. Le faisceau est formé de plusieurs couches (cœur, gaine, hélices,
// halo), chacune avec ce shader et ses réglages. Additif, sans éclairage ni ombre. Rendu : Forward+ et
// Compatibility ; aucune texture, une fonction de bruit. Budget : ~4 couches × 48×16 sommets.
shader_type spatial;
// Deux faces : les hélices se voient devant ET derrière l'axe (vraie spirale, pas des chevrons).
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, world_vertex_coords;

group_uniforms geometry;
uniform vec3 p0 = vec3(0.0, 3.0, 0.0);
uniform vec3 p1 = vec3(0.0, 0.0, -10.0);
uniform float radius = 0.5;
// Pincement à la bouche : le faisceau sort fin du canon et prend sa largeur sur `flare_len` m.
uniform float muzzle_pinch = 0.35;
uniform float flare_len = 1.6;
group_uniforms look;
uniform vec4 color : source_color = vec4(0.6, 1.0, 0.24, 1.0);
uniform float intensity = 1.0;
uniform float energy = 1.0;
// Douceur du bord : plus haut = bord plus doux et couche plus fine à l'œil.
uniform float edge_power = 1.5;
// Stries d'énergie qui filent vers l'impact : force (0 = couche lisse), densité (par m) et vitesse (m/s).
uniform float streaks = 0.0;
uniform float streak_density = 0.35;
uniform float streak_speed = 30.0;
// Hélices qui s'enroulent autour du faisceau : force, nombre de brins, pas (tours par m), vitesse (tours/s),
// finesse du brin (plus haut = plus fin).
uniform float helix = 0.0;
uniform float helix_sharpness = 40.0;
// Irrégularité des hélices (v5, « on dirait un ressort ») : les brins ondulent (warp), s'allument et s'éteignent par
// paquets (flicker), et le tube lui-même respire (wobble, part du rayon).
uniform float helix_warp = 0.0;
uniform float helix_flicker = 0.0;
uniform float wobble = 0.0;
uniform float helix_strands = 2.0;
uniform float helix_pitch = 0.22;
uniform float helix_speed = 3.5;
// Anneaux de pression qui courent le long du faisceau : force, espacement (m), vitesse (m/s).
uniform float rings = 0.0;
// Énergie érodée (v6, d'après le laser de minage de Conor McLean / tutoriel 1MAFX que Juan David a montré) : un bruit
// étiré qui file le long du faisceau est découpé au seuil `erosion` : des volutes d'énergie qui naissent, s'étirent
// et se déchirent, au lieu de motifs réguliers. 0 = coupé ; `wisp_stretch` = longueur des volutes (m).
uniform float erosion = 0.0;
uniform float wisp_stretch = 6.0;
uniform float wisp_speed = 26.0;
uniform float ring_spacing = 6.0;
uniform float ring_speed = 40.0;
// Le faisceau qui file vers la caméra (placée derrière le héros visé) s'efface près d'elle.
uniform float cam_fade_near = 2.5;
uniform float cam_fade_far = 9.0;
// Part gardée quand la caméra est dans le tube (0 = couche invisible de l'intérieur).
uniform float inside_floor = 0.15;

const float TAU_K = 6.28318530718;

varying vec3 w_pos;
varying vec3 w_nrm;
varying float along_m;
varying float len_m;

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
	vec3 dir = axis / len;
	// Repère stable autour de l'axe (le haut du monde sauf si le faisceau est vertical)
	vec3 ref = abs(dir.y) > 0.95 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0);
	vec3 u = normalize(cross(dir, ref));
	vec3 w = cross(u, dir);
	float a = UV.x * TAU_K;
	vec3 n = u * cos(a) + w * sin(a);
	float m = UV.y * len;
	float pinch = mix(muzzle_pinch, 1.0, smoothstep(0.0, flare_len, m));
	// Le tube respire : bruit sans couture autour de l'axe (cos/sin de l'angle), qui file vers l'impact
	float breathe = 1.0 + wobble * (noise(vec2(m * 0.45 - TIME * 6.0 + cos(a) * 1.3, sin(a) * 1.3)) - 0.5) * 2.0;
	VERTEX = p0 + axis * UV.y + n * radius * pinch * breathe;
	NORMAL = n;
	w_pos = VERTEX;
	w_nrm = n;
	along_m = m;
	len_m = len;
}

void fragment() {
	vec3 cam = INV_VIEW_MATRIX[3].xyz;
	vec3 v = normalize(cam - w_pos);
	// 1 au milieu du tube vu de face, 0 sur sa silhouette : le bord n'existe pas à l'écran
	float facing = clamp(abs(dot(normalize(w_nrm), v)), 0.0, 1.0);
	float body = pow(facing, edge_power);
	// Stries : bruit étiré le long du faisceau, qui file vers l'impact
	float s = noise(vec2(UV.x * 9.0, along_m * streak_density - TIME * streak_speed * streak_density));
	s = s * 0.6 + 0.4 * noise(vec2(UV.x * 23.0, along_m * streak_density * 2.7 - TIME * streak_speed * streak_density * 1.6));
	float streak_k = mix(1.0, 0.25 + 1.6 * smoothstep(0.35, 0.85, s), streaks);
	// Hélices : brins fins qui tournent autour de l'axe en avançant
	float warp = (noise(vec2(along_m * 0.12 - TIME * 1.7, UV.x * 3.0)) - 0.5) * helix_warp;
	float h_phase = UV.x * helix_strands + along_m * helix_pitch * helix_strands - TIME * helix_speed + warp;
	float h = pow(0.5 + 0.5 * cos(h_phase * TAU_K), helix_sharpness);
	// Paquets d'énergie : le brin s'allume et s'éteint par tronçons qui filent (plus de ressort régulier)
	float packets = smoothstep(0.25, 0.75, noise(vec2(along_m * 0.3 - TIME * 14.0, UV.x * 4.0 + floor(h_phase))));
	h *= mix(1.0, 0.15 + 1.6 * packets, helix_flicker);
	// Au loin, les brins deviennent plus fins qu'un pixel (moiré) : on les fond en une lueur moyenne
	float h_blur = smoothstep(0.04, 0.16, fwidth(h_phase));
	float helix_k = mix(1.0, mix(h * 3.0, 0.45, h_blur), helix);
	// Anneaux de pression qui filent vers l'impact
	float r = pow(0.5 + 0.5 * cos((along_m - TIME * ring_speed) / ring_spacing * TAU_K), 24.0);
	float ring_k = 1.0 + rings * r * 2.0;
	// Bouts arrondis : naissance nette mais douce à la bouche, extinction sur 1 m à l'impact
	// Volutes : deux octaves de bruit, étirées le long du faisceau, déformées par un bruit lent, puis érodées
	float wq = along_m / wisp_stretch - TIME * wisp_speed / wisp_stretch;
	float wn = noise(vec2(UV.x * 7.0 + noise(vec2(wq * 0.5, UV.x * 3.0)) * 1.5, wq)) * 0.65
			+ noise(vec2(UV.x * 17.0, wq * 2.3 + 5.0)) * 0.35;
	float wisp_k = mix(1.0, smoothstep(erosion, erosion + 0.18, wn) * 1.8, step(0.001, erosion));
	float caps = smoothstep(0.0, 0.25, along_m) * smoothstep(0.0, 1.0, len_m - along_m);
	float fade = smoothstep(cam_fade_near, cam_fade_far, length(cam - w_pos));
	// Caméra dans le tube (héros pris dans le tir) : les parois rempliraient l'écran d'un aplat aux bords nets
	vec3 axis_dir = normalize(p1 - p0);
	float cam_axis = length(cross(cam - p0, axis_dir));
	fade *= mix(inside_floor, 1.0, smoothstep(radius * 0.9, radius * 2.2, cam_axis));
	ALBEDO = color.rgb * body * streak_k * helix_k * ring_k * wisp_k * caps * fade * energy * intensity;
}
