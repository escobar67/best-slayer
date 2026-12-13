// Corps commun des particules à planche animée (audit AAA 2026-12-09, constat 16), inclus par fx_flipbook_add.gdshader
// (additif : éclats, étincelles, éclairs, feu) et fx_flipbook_mix.gdshader (mélange alpha : fumée, poussière).
// Planches : assets/vfx/flipbooks/*.png (tools/vfx/gen_flipbooks.py), grille 8×8 lue selon l'âge de la particule.
//   R = chaleur (0 ombre / bord froid → 1 cœur blanc), G = ordre d'érosion, A = densité.
// Teinte : COLOR (couleur de l'émetteur × rampe d'alpha) ; la même planche sert pour toutes les couleurs réservées.
// Érosion de l'alpha (dissolution) : le seuil monte de erode.x à erode.y sur la vie ; les zones de G bas partent
// d'abord (la fumée se déchire au lieu de pâlir).
// Âge : INSTANCE_CUSTOM.y (0 → 1, écrit par ParticleProcessMaterial). speed_scale = 0 (arrêt sur image) fige l'âge,
// donc l'image de la planche : la particule suit le gel.
// Coût : deux lectures de texture (deux images voisines mêlées), aucun éclairage, aucune lecture de profondeur.

uniform sampler2D tex : hint_default_white, filter_linear_mipmap, repeat_disable;
uniform vec2 grid = vec2(8.0, 8.0);
// Nombre de passages de la planche sur la vie de la particule (1 = une fois ; 3 = boucle trois fois)
uniform float loops = 1.0;
// 0 : face caméra (rotation INSTANCE_CUSTOM.x) ; 1 : Y suit la vitesse (traits) ; 2 : à plat au sol (ondes, poussière)
uniform int billboard = 0;
uniform float stretch = 1.0;
// Multiplicateur HDR : au-delà de ~1,1 la couleur nourrit la lueur (glow) de l'arène
uniform float energy = 1.0;
// Part de blanc donnée au cœur chaud (R proche de 1)
uniform float core_white = 0.6;
// Couleur des zones froides (R = 0) : part de la teinte gardée (0 = noir, 1 = teinte pleine)
uniform float cold = 0.35;
// Seuil d'érosion au début et à la fin de la vie, largeur du fondu ; erode_from = âge où l'érosion commence
uniform vec2 erode = vec2(0.0, 0.85);
uniform float erode_soft = 0.18;
uniform float erode_from = 0.2;
// Fondu près de la caméra (m) : une particule ne bouche jamais l'écran
uniform vec2 near_fade = vec2(0.6, 1.6);
// Lisibilité du héros (règle M1 : jamais couvert à plus de 50 % par ses propres effets) : une particule d'un effet du
// héros placée entre la caméra et lui (à moins de hero_radius m de l'axe caméra → buste) perd hero_fade de son opacité.
// hero_fade = 0 : désactivé (effets ennemis, toujours lisibles). hero_pos = pieds du héros local (FxFlipbooks.set_hero).
uniform vec3 hero_pos = vec3(0.0, -1000.0, 0.0);
uniform float hero_fade = 0.0;
uniform float hero_radius = 0.7;
uniform float hero_chest = 0.9;
// Lueur du feu sous la fumée (lot 2 de l'audit AAA, 2026-12-10) : une fumée éclairée par l'explosion qui la crée.
// Couleur ajoutée (HDR, × underglow_energy) au bas du panneau en début de vie, éteinte à l'âge underglow_until.
// underglow_energy = 0 : désactivé (valeur par défaut, aucun changement pour les autres planches).
uniform vec3 underglow : source_color = vec3(1.0, 0.45, 0.12);
uniform float underglow_energy = 0.0;
uniform float underglow_until = 0.4;

varying float v_age;
varying float v_near;
varying float v_hero;

void vertex() {
	v_age = INSTANCE_CUSTOM.y;
	vec3 pos = MODEL_MATRIX[3].xyz;
	float sx = length(MODEL_MATRIX[0].xyz);
	vec3 to_cam = CAMERA_POSITION_WORLD - pos;
	v_near = smoothstep(near_fade.x, near_fade.y, length(to_cam));
	// Distance de la particule (bord de son panneau) à l'axe caméra → buste du héros, seulement devant lui
	vec3 cam = CAMERA_POSITION_WORLD;
	vec3 axis = hero_pos + vec3(0.0, hero_chest, 0.0) - cam;
	float along = dot(pos - cam, axis) / max(dot(axis, axis), 0.0001);
	vec3 closest = cam + axis * clamp(along, 0.0, 1.0);
	float gap = length(pos - closest) - length(MODEL_MATRIX[0].xyz) * 0.5;
	float in_front = 1.0 - smoothstep(0.95, 1.05, along);
	v_hero = 1.0 - hero_fade * in_front * (1.0 - smoothstep(hero_radius * 0.5, hero_radius, gap));
	to_cam = normalize(to_cam);
	mat4 m;
	float a = INSTANCE_CUSTOM.x;
	if (billboard == 1) {
		// Y suit la vitesse (le process aligne Y), la face tourne vers la caméra autour de cet axe
		vec3 y = normalize(MODEL_MATRIX[1].xyz);
		vec3 x = normalize(cross(y, to_cam));
		vec3 z = cross(x, y);
		m = mat4(vec4(x * sx, 0.0), vec4(y * sx * stretch, 0.0), vec4(z * sx, 0.0), vec4(pos, 1.0));
	} else if (billboard == 2) {
		// Couché au sol : X local → plan horizontal tourné de l'angle de la particule, Y local → −Z, normale vers le haut
		vec3 x = vec3(cos(a), 0.0, sin(a));
		vec3 z = vec3(-sin(a), 0.0, cos(a));
		m = mat4(vec4(x * sx, 0.0), vec4(-z * sx, 0.0), vec4(vec3(0.0, sx, 0.0), 0.0), vec4(pos, 1.0));
	} else {
		vec3 cx = INV_VIEW_MATRIX[0].xyz;
		vec3 cy = INV_VIEW_MATRIX[1].xyz;
		vec3 x = cx * cos(a) + cy * sin(a);
		vec3 y = -cx * sin(a) + cy * cos(a);
		m = mat4(vec4(x * sx, 0.0), vec4(y * sx * stretch, 0.0), vec4(INV_VIEW_MATRIX[2].xyz * sx, 0.0), vec4(pos, 1.0));
	}
	MODELVIEW_MATRIX = VIEW_MATRIX * m;
}

vec4 cell(float f, vec2 uv) {
	float total = grid.x * grid.y;
	f = clamp(f, 0.0, total - 1.0);
	vec2 c = vec2(mod(f, grid.x), floor(f / grid.x));
	return texture(tex, (uv + c) / grid);
}

void fragment() {
	float total = grid.x * grid.y;
	float age = clamp(v_age, 0.0, 0.9999);
	float f = fract(age * loops) * (total - 1.0);
	float f0 = floor(f);
	// Image suivante : en boucle, la dernière rejoint la première
	float f1 = loops > 1.0 ? mod(f0 + 1.0, total) : min(f0 + 1.0, total - 1.0);
	vec4 s = mix(cell(f0, UV), cell(f1, UV), fract(f));
	float th = mix(erode.x, erode.y, smoothstep(erode_from, 1.0, age));
	float dens = s.a * smoothstep(th, th + erode_soft, s.g * 0.6 + s.a * 0.4 + 0.001);
	vec3 tint = COLOR.rgb;
	vec3 col = mix(tint * cold, tint, smoothstep(0.0, 0.6, s.r));
	col = mix(col, vec3(1.0), smoothstep(0.65, 1.0, s.r) * core_white);
	// Lueur par-dessous : plus forte en bas du panneau (UV.y → 1) et sur les zones denses, qui s'éteint avec l'âge
	float glow = underglow_energy * (1.0 - smoothstep(0.0, max(underglow_until, 0.01), age))
		* mix(0.35, 1.0, smoothstep(0.2, 1.0, UV.y));
	ALBEDO = col * energy + underglow * glow;
	ALPHA = clamp(dens * COLOR.a * v_near * v_hero, 0.0, 1.0);
}
