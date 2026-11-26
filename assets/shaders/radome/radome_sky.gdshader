// Ciel de jour du Radôme 12 : bleu froid de haute latitude, nuages cotonneux (fbm) éclairés côté soleil, horizon
// laiteux. Remplace le ciel procédural du blocage.
shader_type sky;
#include "res://assets/shaders/radome/radome_noise.gdshaderinc"

uniform vec3 zenith : source_color = vec3(0.16, 0.36, 0.68);
uniform vec3 horizon : source_color = vec3(0.66, 0.75, 0.86);
uniform vec3 ground : source_color = vec3(0.35, 0.37, 0.38);
uniform vec3 cloud_lit : source_color = vec3(0.97, 0.97, 0.96);
uniform vec3 cloud_shade : source_color = vec3(0.46, 0.51, 0.6);
uniform float coverage = 0.4;

void sky() {
	vec3 d = EYEDIR;
	float h = d.y;
	vec3 col = mix(horizon, zenith, pow(clamp(h, 0.0, 1.0), 0.55));
	if (h < 0.0) {
		col = mix(horizon, ground, clamp(-h * 4.0, 0.0, 1.0));
	} else {
		vec2 uv = d.xz / (h + 0.18) * 0.9;
		float c = rd_fbm(vec3(uv, 0.0) + vec3(TIME * 0.004, 0.0, 0.0));
		float dens = smoothstep(coverage, coverage + 0.16, c) * smoothstep(0.0, 0.08, h);
		float light = clamp(dot(normalize(vec3(d.x, 0.2, d.z)), -LIGHT0_DIRECTION) * 0.5 + 0.5, 0.0, 1.0);
		float top = 1.0 - smoothstep(coverage + 0.05, coverage + 0.45, c);   // bords lumineux, cœur plus sombre
		vec3 cc = mix(cloud_shade, cloud_lit, clamp(light * 0.6 + top * 0.5, 0.0, 1.0));
		col = mix(col, cc, dens);
		float sun = pow(max(dot(d, -LIGHT0_DIRECTION), 0.0), 900.0);
		col += vec3(1.0, 0.95, 0.85) * sun * (1.0 - dens) * 4.0;
	}
	COLOR = col;
}
