// Ciel de jour du Radôme 12 (rendu « AAA », 2026-11-27) : bleu froid de haute latitude, deux couches de nuages
// (cumulus bombés à bords lumineux et ventres gris, voile d'altitude), éclairage des nuages vers le soleil par
// échantillonnage décalé (auto-ombrage), liseré argenté à contre-jour, halo du soleil, horizon laiteux.
shader_type sky;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 zenith : source_color = vec3(0.08, 0.23, 0.55);
uniform vec3 horizon : source_color = vec3(0.68, 0.76, 0.86);
uniform vec3 ground : source_color = vec3(0.33, 0.35, 0.36);
uniform vec3 cloud_lit : source_color = vec3(1.0, 0.98, 0.95);
uniform float cloud_gain = 1.6;   // sommets des cumulus plus lumineux que le ciel (contraste de la planche)
uniform vec3 cloud_shade : source_color = vec3(0.33, 0.37, 0.45);
uniform float coverage = 0.36;
uniform float sharpness = 0.1;
uniform float cirrus = 0.35;
uniform float rays = 0.18;   // rayons crépusculaires dans les trouées autour du soleil

// Cellules de Worley 2D : distance au germe le plus proche (forme ronde et bourgeonnante des cumulus)
float worley(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	float d = 1.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			vec2 g = vec2(float(x), float(y));
			vec2 o = vec2(rd_hash3(vec3(i + g, 1.0)), rd_hash3(vec3(i + g, 7.0)));
			d = min(d, length(g + o - f));
		}
	}
	return d;
}

// Densité des cumulus : grosses cellules arrondies érodées par un bruit fin (bords en chou-fleur), sans traînées
float clouds(vec2 uv) {
	vec2 p = uv + vec2(TIME * 0.003, 0.0);
	float cells = 1.0 - worley(p * 1.1);
	float cells2 = 1.0 - worley(p * 2.6 + vec2(3.7, 1.9));
	float shape = cells * 0.65 + cells2 * 0.35;
	float erode = rd_fbm(vec3(p * 5.0, 2.0));
	float mask = smoothstep(0.35, 0.65, rd_fbm(vec3(p * 0.35, 5.0)));   // zones de ciel dégagé
	return (shape - erode * 0.35) * (0.6 + 0.6 * mask);
}

void sky() {
	vec3 d = EYEDIR;
	float h = d.y;
	vec3 sun_dir = LIGHT0_DIRECTION;   // pointe vers le soleil dans un shader de ciel (corrigé le 2026-11-27 : signe inversé)
	float sun_dot = max(dot(d, sun_dir), 0.0);
	vec3 col = mix(horizon, zenith, pow(clamp(h, 0.0, 1.0), 0.5));
	col += vec3(1.0, 0.9, 0.75) * pow(sun_dot, 8.0) * 0.25;   // halo
	if (h < 0.0) {
		col = mix(horizon, ground, clamp(-h * 4.0, 0.0, 1.0));
	} else {
		vec2 uv = d.xz / (h + 0.12) * 0.55;   // plan de nuages en perspective
		float c = clouds(uv);
		float dens = smoothstep(coverage, coverage + sharpness, c) * smoothstep(0.0, 0.1, h);
		// auto-ombrage : densité un peu plus loin vers le soleil
		vec2 toward = normalize(sun_dir.xz + vec2(1e-4)) * 0.12;
		float c2 = clouds(uv + toward);
		float shadow = clamp((c2 - c) * 6.0 + 0.5, 0.0, 1.0);
		float lit = clamp(1.0 - shadow * 0.9, 0.0, 1.0);
		vec3 cc = mix(cloud_shade, cloud_lit * cloud_gain, lit * lit);
		float edge = dens * (1.0 - dens) * 4.0;
		cc += vec3(1.0, 0.95, 0.85) * edge * pow(sun_dot, 4.0) * 0.8;   // liseré argenté à contre-jour
		cc = mix(cc, horizon, smoothstep(0.25, 0.0, h) * 0.5);           // perspective aérienne
		// voile de cirrus en altitude
		float ci = smoothstep(0.55, 0.85, rd_fbm(vec3(uv.x * 0.4, uv.y * 2.5, 3.0))) * cirrus * smoothstep(0.05, 0.4, h);
		col = mix(col, vec3(0.95, 0.96, 0.98), ci * (1.0 - dens));
		col = mix(col, cc, dens);
		// rayons : bandes angulaires autour du soleil, visibles là où les nuages sont minces, plus forts près du soleil
		vec3 sx = normalize(cross(sun_dir, vec3(0.0, 1.0, 0.0)));
		vec3 sy = cross(sx, sun_dir);
		float ang = atan(dot(d, sy), dot(d, sx));
		float beams = smoothstep(0.35, 0.95, rd_fbm(vec3(ang * 4.0, 0.0, 1.0))) * pow(sun_dot, 7.0);   // larges et doux
		col += vec3(1.0, 0.95, 0.85) * beams * (1.0 - dens * 0.7) * rays * smoothstep(0.0, 0.3, h + 0.2);
		float sun = pow(sun_dot, 1200.0);
		col += vec3(1.0, 0.95, 0.85) * sun * (1.0 - dens) * 6.0;
	}
	COLOR = col;
}
