// Garde de Brèche (refonte des effets, 2026-11-22, Claude) : rempart de lumière violette en arc devant lui, fait de
// blocs de pierre lumineux (rangées décalées comme un appareil de maçonnerie), bord incandescent, éclat quand un coup
// est encaissé (`hit` 1 → 0). Seule la moitié avant du cylindre est dessinée (`facing`, en coordonnées monde).
// Additif, sans éclairage. Cible : Forward+ et Compatibility, aucune texture lue.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.7, 0.39, 1.0, 1.0);
uniform vec3 facing = vec3(0.0, 0.0, -1.0);
uniform float open = 0.0;
uniform float hit = 0.0;
uniform float energy = 1.6;
// Demi-ouverture de l'arc, en cosinus (0,2 ≈ 78° de part et d'autre)
uniform float arc_cos = 0.2;

varying vec3 local_dir;

void vertex() {
	local_dir = normalize((MODEL_MATRIX * vec4(VERTEX.x, 0.0, VERTEX.z, 0.0)).xyz);
}

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void fragment() {
	float front = dot(local_dir, normalize(facing));
	float arc = smoothstep(arc_cos, arc_cos + 0.25, front);
	// Appareil de blocs : rangées horizontales, joints décalés d'une rangée à l'autre
	vec2 g = vec2(UV.x * 18.0, UV.y * 6.0);
	float row = floor(g.y);
	g.x += mod(row, 2.0) * 0.5;
	vec2 cell = fract(g);
	float joint = 1.0 - smoothstep(0.0, 0.06, min(min(cell.x, 1.0 - cell.x), min(cell.y, 1.0 - cell.y)) * 2.0);
	float block = 0.25 + 0.35 * hash(floor(g));
	// Montée : le mur sort du sol de bas en haut
	float rise = 1.0 - smoothstep(open - 0.05, open, 1.0 - UV.y);
	float fres = pow(1.0 - abs(dot(NORMAL, VIEW)), 2.0);
	float top = smoothstep(0.85, 1.0, 1.0 - UV.y) * 0.8;
	float a = (block * 0.35 + joint * 0.9 + fres * 0.6 + top + hit * 0.8) * arc * rise;
	ALBEDO = mix(color.rgb, vec3(1.0), clamp(joint * 0.3 + hit * 0.5, 0.0, 1.0)) * energy;
	ALPHA = clamp(a * 0.55, 0.0, 1.0);
}
