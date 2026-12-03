// Trou de visibilité autour du héros dans le décor (audit visuel du 2026-12-03, axe 5 : occlusion caméra en mêlée).
// Inclus par les matériaux du décor, appelé en tête de fragment() :
//     if (occlusion_cut(SCREEN_UV, VIEWPORT_SIZE, VERTEX, FRAGCOORD.xy, CAMERA_POSITION_WORLD,
//             (INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz)) { discard; }
// Les faces tournées vers le ciel (sol d'une estrade, dessus d'un muret) ne sont jamais percées : on ne marche pas
// sur du vide.
// Un pixel du décor est retiré (trame 4×4 douce, lissée par le TAA) quand il est ENTRE la caméra de jeu et le héros
// et près du héros à l'écran (ellipse), ou quand il frôle l'objectif. Le reste du décor, les collisions, le bras de
// caméra et les ombres ne changent pas : les passes d'ombre (autre point de vue que `occl_cam`) ne coupent rien.
// Paramètres globaux posés chaque image par src/vfx/hero_occlusion.gd, déclarés dans project.godot [shader_globals].
// Présentation seulement (ADR-0005). Cible : Forward+ et Mobile. Coût : une dizaine d'opérations par pixel du
// décor, aucune lecture de texture ; rien quand la force et le fondu près de l'objectif sont nuls (hors partie).

global uniform vec4 occl_hero;   // xy : centre du héros (UV écran), z : profondeur du héros (m), w : force 0..1
global uniform vec4 occl_shape;  // x : rayon (part de la hauteur d'écran), y : allongement vertical, z : marge (m), w : fondu
global uniform vec3 occl_cam;    // position monde de la caméra de jeu
global uniform vec2 occl_near;   // décor effacé à moins de x m de l'objectif, entier au-delà de y m

float occlusion_bayer4(vec2 frag) {
	ivec2 p = ivec2(mod(frag, 4.0));
	int i = p.x + p.y * 4;
	// Matrice de Bayer 4×4 (0..15), seuils centrés
	int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
	return (float(m[i]) + 0.5) / 16.0;
}

// Seuil de la normale (monde) au-delà duquel une face est un sol marchable, jamais percé
const float OCCLUSION_FLOOR_NORMAL_Y = 0.7;
// Profondeur (m) sur laquelle le trou passe de partiel (obstacle collé au héros) à franc (obstacle près de la caméra)
const float OCCLUSION_GAP_RAMP_M = 1.5;

bool occlusion_cut(vec2 screen_uv, vec2 viewport_size, vec3 vertex, vec2 frag, vec3 cam_world, vec3 normal_world) {
	if (distance(cam_world, occl_cam) > 0.05 || normal_world.y > OCCLUSION_FLOOR_NORMAL_Y) {
		return false;   // passe d'ombre, sonde de reflets ou autre caméra
	}
	float depth = -vertex.z;
	float cut = 0.0;
	if (occl_near.y > occl_near.x) {
		cut = 1.0 - smoothstep(occl_near.x, occl_near.y, depth);
	}
	if (occl_hero.w > 0.0 && depth < occl_hero.z - occl_shape.z) {
		vec2 d = (screen_uv - occl_hero.xy) * viewport_size / max(viewport_size.y, 1.0);
		d.y /= max(occl_shape.y, 0.01);
		float r = length(d) / max(occl_shape.x, 0.001);
		// Plus l'obstacle est loin devant le héros (près de la caméra), plus le trou est franc
		float gap = clamp((occl_hero.z - occl_shape.z - depth) / OCCLUSION_GAP_RAMP_M, 0.0, 1.0);
		float hole = (1.0 - smoothstep(1.0 - occl_shape.w, 1.0, r)) * occl_hero.w * mix(0.6, 1.0, gap);
		cut = max(cut, hole);
	}
	return cut > occlusion_bayer4(frag);
}
