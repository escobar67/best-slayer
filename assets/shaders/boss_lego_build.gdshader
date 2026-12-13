// Grand Recycleur qui se construit pièce par pièce « comme un Lego » (2026-12-12, retour de Juan David : « il apparaît
// petit à petit, c'est pas très beau ; j'aimerais qu'il se construise vraiment comme un Lego »). Remplace le matériau du
// boss pendant son entrée (src/vfx/boss_assemble_arrival.gd) : chaque sommet appartient à la PIÈCE de l'os le plus
// proche (segments d'os en coordonnées monde, mis à jour à chaque image) ; une pièce absente n'est pas dessinée
// (triangles entiers, varying plat : des bords nets, pas de bruit), une pièce qui vient de se poser tombe en place de
// `drop_m` (rebond) et rougeoie un instant comme une soudure. Même rendu que le matériau d'origine (albédo, normales,
// rugosité, métal) ; ombres comprises (le discard vaut aussi dans la passe d'ombre).
// Cible : Forward+ et Compatibility. Réglages : bosses.json > grand_recycleur > arrival > lego.
shader_type spatial;
render_mode diffuse_lambert_wrap, specular_schlick_ggx, cull_back, depth_draw_opaque;

const int MAX_SEGS = 32;
const int MAX_PARTS = 24;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap, repeat_enable;
uniform bool use_tex = true;
uniform vec4 albedo_color : source_color = vec4(1.0);
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap, repeat_enable;
uniform bool use_normal = false;
uniform float normal_depth = 1.0;
uniform float roughness = 0.8;
uniform float metallic = 0.0;
uniform float specular = 0.3;
uniform float rim = 0.3;
uniform float rim_tint = 0.2;

// Segments d'os (monde) et pièce de chacun
uniform vec3 seg_a[32];
uniform vec3 seg_b[32];
uniform int seg_part[32];
uniform int seg_count = 0;
// Par pièce : posée (0/1), chute restante (0..1, 1 = tout en haut), chaleur de soudure (0..1)
uniform float part_on[24];
uniform float part_drop[24];
uniform float part_heat[24];
uniform float drop_m = 0.7;
uniform vec4 hot_color : source_color = vec4(1.0, 0.55, 0.16, 1.0);
uniform float hot_energy = 3.0;

varying flat int v_part;

float seg_dist2(vec3 p, vec3 a, vec3 b) {
	vec3 ab = b - a;
	float t = clamp(dot(p - a, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
	vec3 d = p - (a + ab * t);
	return dot(d, d);
}

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	int best = 0;
	float best_d = 1e20;
	for (int i = 0; i < MAX_SEGS; i++) {
		if (i >= seg_count) {
			break;
		}
		float d = seg_dist2(w, seg_a[i], seg_b[i]);
		if (d < best_d) {
			best_d = d;
			best = seg_part[i];
		}
	}
	v_part = best;
	float drop = part_drop[clamp(best, 0, MAX_PARTS - 1)];
	if (drop > 0.0) {
		// Tombe en place : décalage vers le haut en monde, ramené dans le repère du maillage
		VERTEX += inverse(mat3(MODEL_MATRIX)) * vec3(0.0, drop * drop_m, 0.0);
	}
}

void fragment() {
	int p = clamp(v_part, 0, MAX_PARTS - 1);
	if (part_on[p] < 0.5) {
		discard;
	}
	vec4 c = albedo_color;
	if (use_tex) {
		c *= texture(albedo_tex, UV);
	}
	ALBEDO = c.rgb;
	ROUGHNESS = roughness;
	METALLIC = metallic;
	SPECULAR = specular;
	RIM = rim;
	RIM_TINT = rim_tint;
	if (use_normal) {
		NORMAL_MAP = texture(normal_tex, UV).rgb;
		NORMAL_MAP_DEPTH = normal_depth;
	}
	EMISSION = hot_color.rgb * hot_energy * part_heat[p];
}
