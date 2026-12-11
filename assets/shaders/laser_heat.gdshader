// Brume de chaleur autour du laser du Crapaud (Mère-Crachat), v5 du 2026-12-11 (Juan David : « on ne sent pas la
// chaleur ») : l'air tremble autour du faisceau. Tube de `radius` m tendu de `p0` à `p1` (même pose en monde que
// `laser_tube.gdshader`, UV x = tour, y = longueur), dessiné AVANT les couches additives (render_priority −1) : il
// relit l'image de l'écran et la décale avec un bruit qui file vers l'impact, sans couleur. Plus fort face caméra,
// nul sur la silhouette (aucun bord visible). Rendu : Forward+ et Compatibility (hint_screen_texture), 1 lecture.
shader_type spatial;
render_mode unshaded, blend_mix, cull_back, depth_draw_never, shadows_disabled, world_vertex_coords;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
uniform vec3 p0 = vec3(0.0, 3.0, 0.0);
uniform vec3 p1 = vec3(0.0, 0.0, -10.0);
uniform float radius = 2.0;
uniform float intensity = 1.0;
// Décalage d'écran maximal (part de l'écran) et vitesse du bruit vers l'impact (m/s)
uniform float distortion = 0.01;
uniform float flow_speed = 18.0;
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
	vec3 ref = abs(dir.y) > 0.95 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0);
	vec3 u = normalize(cross(dir, ref));
	vec3 w = cross(u, dir);
	float a = UV.x * TAU_K;
	vec3 n = u * cos(a) + w * sin(a);
	VERTEX = p0 + axis * UV.y + n * radius;
	NORMAL = n;
	w_pos = VERTEX;
	w_nrm = n;
	along_m = UV.y * len;
	len_m = len;
}

void fragment() {
	vec3 cam = INV_VIEW_MATRIX[3].xyz;
	float facing = clamp(abs(dot(normalize(w_nrm), normalize(cam - w_pos))), 0.0, 1.0);
	vec2 q = vec2(along_m * 0.6 - TIME * flow_speed * 0.6, UV.x * 8.0);
	vec2 n = vec2(noise(q), noise(q * 1.7 + 13.1)) - 0.5;
	float caps = smoothstep(0.0, 1.0, along_m) * smoothstep(0.0, 1.0, len_m - along_m);
	float fade = smoothstep(cam_fade_near, cam_fade_far, length(cam - w_pos));
	// Caméra dans le tube (héros pris dans le tir) : les parois rempliraient l'écran d'un aplat aux bords nets
	vec3 axis_dir = normalize(p1 - p0);
	float cam_axis = length(cross(cam - p0, axis_dir));
	fade *= mix(inside_floor, 1.0, smoothstep(radius * 0.9, radius * 2.2, cam_axis));
	float k = facing * facing * facing * caps * fade * intensity;
	ALBEDO = texture(screen_tex, SCREEN_UV + n * 2.0 * distortion * k).rgb;
	ALPHA = clamp(k * 3.0, 0.0, 1.0);
}
