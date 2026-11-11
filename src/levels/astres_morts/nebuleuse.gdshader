shader_type sky;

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
	vec2 uv = vec2(atan(EYEDIR.x, -EYEDIR.z), asin(EYEDIR.y));
	float altitude = smoothstep(-0.10, 0.50, uv.y);
	vec3 sky_color = mix(vec3(0.082, 0.087, 0.13), vec3(0.029, 0.032, 0.069), altitude);
	vec2 drift = uv * vec2(6.0, 9.0);
	float field = clouds(drift);
	float ribbon = uv.x - 0.34 - 0.62 * uv.y + (clouds(drift * 1.2) - 0.5) * 0.20;
	float veil = exp(-ribbon * ribbon * 43.0) * smoothstep(-0.13, 0.12, uv.y);
	sky_color += vec3(0.19, 0.11, 0.36) * veil * (0.25 + 1.35 * field);
	float seam = exp(-abs(ribbon) * 72.0) * veil * smoothstep(0.25, 0.72, field);
	sky_color += vec3(0.57, 0.29, 0.93) * seam;
	sky_color += vec3(0.055, 0.058, 0.089) * smoothstep(0.32, 0.76, field);
	vec2 star = uv * 179.0;
	float dot_star = 1.0 - smoothstep(0.045, 0.155, length(fract(star) - 0.5));
	sky_color += vec3(0.52, 0.57, 0.73) * dot_star * step(0.984, hash(floor(star))) * altitude;
	COLOR = sky_color;
}
