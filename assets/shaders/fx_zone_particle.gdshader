// Particules additives des zones au sol (retour AAA du 2026-12-10) : flammes peintes, braises, arcs électriques, bulles
// d'acide qui crèvent. Une seule matière par (zone, couche) ; `mode` choisit le dessin. Visuel local (ADR-0005).
//   mode 0 = flamme : une des 4 flammes de l'atlas (canal R, CC0 Kenney), panneau debout tourné vers la caméra autour
//            de Y, tordue par un bruit qui monte, rongée par le haut en fin de vie ; cœur blanc-jaune → teinte → bord
//            rouge sombre.
//   mode 1 = braise / étincelle : point doux étiré le long de la vitesse (le process aligne Y), refroidit en vieillissant.
//   mode 2 = arc : une des 4 toiles d'arcs de l'atlas (canal G), face caméra, qui crépite par à-coups.
//   mode 3 = bulle : anneau qui gonfle puis crève (éclat bref).
// Âge : INSTANCE_CUSTOM.y (0 → 1) ; hasard de la particule : INSTANCE_CUSTOM.z (anim_offset du process, 0 → 1).
// speed_scale = 0 (arrêt sur image) fige l'âge. Cible : Forward+ et Compatibility ; 1 à 2 lectures de texture.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform sampler2D atlas_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform int mode = 0;
uniform vec4 hot : source_color = vec4(1.0, 0.9, 0.6, 1.0);
uniform vec4 edge : source_color = vec4(0.5, 0.06, 0.02, 1.0);
// Intensité HDR (au-delà de ~1,1 la couleur nourrit la lueur)
uniform float energy = 2.0;
// Torsion des flammes (part de la case) et vitesse du bruit qui monte
uniform float warp = 0.09;
uniform float warp_speed = 1.4;
// Étirement des braises le long de la vitesse
uniform float stretch = 3.0;
// Hauteur des flammes (× largeur) : hautes flammes du centre, courtes langues du bord
uniform float tall = 1.35;
// Variété (2e passe du 2026-12-10) : part de hauteur tirée au hasard par flamme (0 = toutes pareilles) et balancement
// de la pointe (cisaillement, × hauteur) pour que les flammes ne montent pas en bloc
uniform float tall_jitter = 0.45;
uniform float sway = 0.12;
// Fondu près de la caméra (m)
uniform vec2 near_fade = vec2(0.6, 1.6);
// Mode photosensible : crépitement des arcs adouci
uniform float photo = 0.0;

varying float v_age;
varying float v_rnd;
varying float v_near;

void vertex() {
	v_age = INSTANCE_CUSTOM.y;
	v_rnd = INSTANCE_CUSTOM.z;
	vec3 pos = MODEL_MATRIX[3].xyz;
	float sx = length(MODEL_MATRIX[0].xyz);
	vec3 to_cam = CAMERA_POSITION_WORLD - pos;
	v_near = smoothstep(near_fade.x, near_fade.y, length(to_cam));
	to_cam = normalize(to_cam);
	mat4 m;
	if (mode == 0) {
		// Debout : Y monde, face tournée vers la caméra autour de Y ; pied du panneau au point de la particule
		vec3 y = vec3(0.0, 1.0, 0.0);
		vec3 x = normalize(cross(y, to_cam + vec3(0.0001)));
		vec3 z = cross(x, y);
		float th = tall * (1.0 - tall_jitter * 0.5 + tall_jitter * fract(v_rnd * 7.13));
		float lean = sin(TIME * (1.3 + v_rnd) + v_rnd * 6.28) * sway;
		vec3 up = y + x * lean;
		m = mat4(vec4(x * sx, 0.0), vec4(up * sx * th, 0.0), vec4(z * sx, 0.0), vec4(pos + up * sx * th * 0.42, 1.0));
	} else if (mode == 1) {
		vec3 y = normalize(MODEL_MATRIX[1].xyz);
		vec3 x = normalize(cross(y, to_cam));
		vec3 z = cross(x, y);
		m = mat4(vec4(x * sx, 0.0), vec4(y * sx * stretch, 0.0), vec4(z * sx, 0.0), vec4(pos, 1.0));
	} else {
		float a = INSTANCE_CUSTOM.x;
		vec3 cx = INV_VIEW_MATRIX[0].xyz;
		vec3 cy = INV_VIEW_MATRIX[1].xyz;
		vec3 x = cx * cos(a) + cy * sin(a);
		vec3 y = -cx * sin(a) + cy * cos(a);
		m = mat4(vec4(x * sx, 0.0), vec4(y * sx, 0.0), vec4(INV_VIEW_MATRIX[2].xyz * sx, 0.0), vec4(pos, 1.0));
	}
	MODELVIEW_MATRIX = VIEW_MATRIX * m;
}

// Case `i` (0-3) de l'atlas 2×2
vec2 cell_uv(vec2 uv, float i) {
	vec2 c = vec2(mod(i, 2.0), floor(i / 2.0));
	return (clamp(uv, 0.01, 0.99) + c) * 0.5;
}

void fragment() {
	float age = clamp(v_age, 0.0, 0.999);
	vec3 tint = COLOR.rgb;
	vec3 col = vec3(0.0);
	float a = 0.0;
	if (mode == 0) {
		float idx = floor(v_rnd * 3.999);
		float h = 1.0 - UV.y;                                   // 0 au pied, 1 en haut
		vec2 nuv = vec2(UV.x * 0.6 + v_rnd * 3.0, UV.y * 0.8 + TIME * warp_speed + v_rnd * 5.0);
		vec2 n = vec2(texture(noise_tex, nuv).r, texture(noise_tex, nuv * 1.3 + 0.5).r) - 0.5;
		vec2 uv = UV + n * warp * (0.3 + h);
		float m = texture(atlas_tex, cell_uv(uv, idx)).r;
		// Rongée par le haut en fin de vie ; jaillit du bas au début
		float bite = smoothstep(0.55, 1.0, age);
		float er = smoothstep(bite * 1.1, bite * 1.1 + 0.25, (1.0 - h) * 0.7 + m * 0.6);
		float rise = smoothstep(0.0, 0.18, age);
		m *= er * smoothstep(h - 0.15, h + 0.05, rise * 1.2);
		float heat = clamp(m * 1.3 * (1.0 - h * 0.55), 0.0, 1.0);
		// Corps tiré vers le jaune chaud (sous AgX, un orange saturé très lumineux vire au saumon)
		col = mix(edge.rgb, mix(tint, hot.rgb, 0.25), smoothstep(0.08, 0.45, heat));
		col = mix(col, hot.rgb, smoothstep(0.5, 0.95, heat));
		a = m;
	} else if (mode == 1) {
		vec2 d = (UV - 0.5) * 2.0;
		float dot_v = exp(-dot(d, d) * 5.0);
		float cool = smoothstep(0.2, 1.0, age);
		col = mix(hot.rgb, tint, cool) * (1.0 - 0.6 * cool);
		float blink = 0.75 + 0.25 * sin(TIME * 23.0 + v_rnd * 40.0);
		a = dot_v * blink * (1.0 - smoothstep(0.75, 1.0, age)) * smoothstep(0.0, 0.08, age);
	} else if (mode == 2) {
		float k = floor(TIME * mix(16.0, 5.0, photo) + v_rnd * 10.0);
		float idx = mod(k + floor(v_rnd * 4.0), 4.0);
		float m = texture(atlas_tex, cell_uv(UV, idx)).g;
		float on = mix(step(0.3, fract(sin(k * 78.233 + v_rnd * 12.0) * 43758.5)), 0.8, photo);
		col = mix(tint, hot.rgb, smoothstep(0.4, 0.9, m));
		a = smoothstep(0.08, 0.6, m) * on * (1.0 - smoothstep(0.6, 1.0, age));
	} else {
		vec2 d = (UV - 0.5) * 2.0;
		float r = length(d);
		float pop = smoothstep(0.8, 1.0, age);
		float rad = mix(0.35, 0.85, smoothstep(0.0, 0.8, age)) + pop * 0.15;
		float ring = exp(-pow((r - rad) / mix(0.08, 0.03, pop), 2.0));
		float spec = exp(-dot(d - vec2(-0.25, 0.3) * rad, d - vec2(-0.25, 0.3) * rad) * 40.0);
		col = mix(tint, hot.rgb, spec);
		a = (ring * (0.7 + pop * 1.5) + spec * (1.0 - pop)) * (1.0 - smoothstep(0.92, 1.0, age));
	}
	ALBEDO = col * energy;
	ALPHA = clamp(a * COLOR.a * v_near, 0.0, 1.0);
}
