// Corps commun des particules AAA (2026-11-23), inclus par fx_particle.gdshader (additif) et
// fx_particle_smoke.gdshader (mélange alpha, fumée). Voir l'en-tête de fx_particle.gdshader.

// Masque en niveaux de gris (étincelle, éclat) ou planche de fumée (alpha) : lu en linéaire, sans conversion sRGB
uniform sampler2D tex : hint_default_white, filter_linear_mipmap;
uniform int shape = 1;
// Multiplicateur HDR : au-delà de ~1,1 la couleur nourrit la lueur (glow) de l'arène
uniform float energy = 2.5;
// Étirement de l'étincelle (longueur / largeur)
uniform float stretch = 5.0;
// Fumée : couleur de l'ombre (côté opposé à la lumière) et force du liseré coloré au début de vie
uniform vec4 shadow_tint : source_color = vec4(0.16, 0.17, 0.2, 1.0);
uniform vec4 glow_tint : source_color = vec4(0.2, 0.92, 0.86, 1.0);
uniform float glow_start = 0.5;

varying float v_age;

void vertex() {
	v_age = INSTANCE_CUSTOM.y;
	vec3 pos = MODEL_MATRIX[3].xyz;
	vec3 sx = vec3(length(MODEL_MATRIX[0].xyz), length(MODEL_MATRIX[1].xyz), length(MODEL_MATRIX[2].xyz));
	vec3 to_cam = normalize(CAMERA_POSITION_WORLD - pos);
	mat4 m;
	if (shape == 0) {
		// Billboard à axe Y fixe : Y suit la vitesse, la face tourne vers la caméra autour de cet axe
		vec3 y = normalize(MODEL_MATRIX[1].xyz);
		vec3 x = normalize(cross(y, to_cam));
		vec3 z = cross(x, y);
		m = mat4(vec4(x * sx.x, 0.0), vec4(y * sx.y * stretch, 0.0), vec4(z * sx.z, 0.0), vec4(pos, 1.0));
	} else {
		// Face caméra, rotation dans le plan de l'écran (INSTANCE_CUSTOM.x = angle écrit par le process)
		float a = INSTANCE_CUSTOM.x;
		vec3 cx = INV_VIEW_MATRIX[0].xyz;
		vec3 cy = INV_VIEW_MATRIX[1].xyz;
		vec3 x = cx * cos(a) + cy * sin(a);
		vec3 y = -cx * sin(a) + cy * cos(a);
		m = mat4(vec4(x * sx.x, 0.0), vec4(y * sx.x, 0.0), vec4(INV_VIEW_MATRIX[2].xyz * sx.x, 0.0), vec4(pos, 1.0));
	}
	MODELVIEW_MATRIX = VIEW_MATRIX * m;
}

void fragment() {
	vec2 uv = UV;
	vec4 c = COLOR;
	if (shape == 2) {
		// Planche 4×4 : image selon l'âge (les deux images voisines sont mêlées pour adoucir)
		float f = clamp(v_age, 0.0, 0.999) * 15.0;
		float f0 = floor(f);
		vec2 cell0 = vec2(mod(f0, 4.0), floor(f0 / 4.0));
		vec2 cell1 = vec2(mod(f0 + 1.0, 4.0), floor((f0 + 1.0) / 4.0));
		float d0 = texture(tex, (uv + cell0) * 0.25).a;
		float d1 = texture(tex, (uv + min(cell1, vec2(3.0))) * 0.25).a;
		float dens = mix(d0, d1, fract(f));
		// « Lumière » peinte : haut éclairé, bas dans l'ombre ; cœur teinté d'énergie au tout début
		float lit = mix(0.55, 1.0, 1.0 - uv.y);
		vec3 col = mix(shadow_tint.rgb, c.rgb, lit);
		col = mix(col, glow_tint.rgb * energy, glow_start * (1.0 - smoothstep(0.0, 0.25, v_age)) * dens);
		ALBEDO = col;
		ALPHA = clamp(dens * c.a, 0.0, 1.0);
	} else {
		float lum;
		if (shape == 0) {
			lum = texture(tex, uv).r;
		} else if (shape == 3) {
			lum = texture(tex, uv).r;
		} else {
			vec2 d = uv * 2.0 - 1.0;
			lum = exp(-dot(d, d) * 5.0);
		}
		// Le cœur tire vers le blanc : une étincelle chauffée reste lisible sur toutes les couleurs
		vec3 col = mix(c.rgb, vec3(1.0), smoothstep(0.7, 1.0, lum) * 0.6);
		ALBEDO = col * energy * lum;
		ALPHA = clamp(lum * c.a, 0.0, 1.0);
	}
}
