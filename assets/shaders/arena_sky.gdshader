// Ciel des arènes générées (GDD Arène procédurale) : dégradé, nuages, étoiles, lune et déchirure de Faille.
// Chaque univers règle les mêmes paramètres : jour couvert de la Fonderie, nébuleuse des Astres morts,
// nuit du Terminus. Le violet reste celui de la Faille (bible artistique, couleurs réservées).
shader_type sky;

uniform vec3 zenith : source_color = vec3(0.03, 0.035, 0.07);
uniform vec3 horizon : source_color = vec3(0.09, 0.095, 0.14);
uniform vec3 ground : source_color = vec3(0.03, 0.03, 0.04);
uniform vec3 cloud_color : source_color = vec3(0.10, 0.11, 0.16);
uniform float cloud_amount = 0.5;
uniform vec3 rift_color : source_color = vec3(0.57, 0.29, 0.93);
uniform float rift_strength = 0.0;
// direction (azimut en radians) et inclinaison de la déchirure
uniform float rift_azimuth = 0.34;
uniform float rift_slope = 0.62;
uniform float star_amount = 0.0;
uniform vec3 moon_direction = vec3(0.3, 0.55, -0.78);
uniform float moon_size = 0.0;
uniform vec3 moon_color : source_color = vec3(0.78, 0.82, 0.92);

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.37, 289.13))) * 16743.17);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
		mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0)), f.x), f.y);
}

float clouds(vec2 p) {
	return noise(p) * 0.52 + noise(p * 2.1) * 0.28 + noise(p * 4.4) * 0.14 + noise(p * 9.3) * 0.06;
}

void sky() {
	vec2 uv = vec2(atan(EYEDIR.x, -EYEDIR.z), asin(clamp(EYEDIR.y, -1.0, 1.0)));
	float altitude = smoothstep(-0.05, 0.55, uv.y);
	vec3 col = mix(horizon, zenith, altitude);
	col = mix(col, ground, smoothstep(0.0, -0.25, uv.y));
	// nuages : projection plane vers le zénith pour éviter la couture de l'azimut
	vec2 plane = EYEDIR.xz / max(EYEDIR.y + 0.35, 0.12);
	float field = clouds(plane * 1.7 + vec2(3.1, 7.3));
	float cover = smoothstep(1.0 - cloud_amount, 1.0 - cloud_amount * 0.35, field);
	col = mix(col, cloud_color * (0.75 + 0.5 * field), cover * smoothstep(-0.05, 0.12, uv.y));
	// étoiles
	vec2 star = uv * 179.0;
	float dot_star = 1.0 - smoothstep(0.045, 0.155, length(fract(star) - 0.5));
	col += vec3(0.52, 0.57, 0.73) * dot_star * step(0.984, hash(floor(star))) * altitude * star_amount * (1.0 - cover);
	// lune
	if (moon_size > 0.0) {
		float d = distance(EYEDIR, normalize(moon_direction));
		float disc = 1.0 - smoothstep(moon_size * 0.92, moon_size, d);
		float halo = exp(-d * d / (moon_size * moon_size * 18.0)) * 0.35;
		col = mix(col, moon_color * (0.85 + 0.15 * noise(EYEDIR.xy * 60.0)), disc * (1.0 - cover * 0.6));
		col += moon_color * halo * (1.0 - cover * 0.5);
	}
	// déchirure de Faille : ruban violet et couture claire
	if (rift_strength > 0.0) {
		float ribbon = uv.x - rift_azimuth - rift_slope * uv.y + (clouds(uv * vec2(7.0, 11.0)) - 0.5) * 0.20;
		float veil = exp(-ribbon * ribbon * 43.0) * smoothstep(-0.10, 0.12, uv.y);
		col += rift_color * 0.45 * veil * (0.25 + 1.35 * field) * rift_strength;
		float seam = exp(-abs(ribbon) * 72.0) * veil * smoothstep(0.25, 0.72, field);
		col += rift_color * seam * rift_strength;
	}
	COLOR = col;
}
