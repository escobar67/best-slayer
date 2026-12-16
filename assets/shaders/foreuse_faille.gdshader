// Colonne de lumière au cœur de la carotte de la Foreuse (vue par les joints des strates) : violet de la Faille en
// nappes qui montent, veiné de sombre — jamais un aplat, jamais blanc. Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;
render_mode unshaded, cull_disabled;

uniform vec3 faille_color : source_color = vec3(0.61, 0.3, 1.0);
uniform float faille_energy = 0.4;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(41.3, 289.1))) * 15731.743);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void fragment() {
	// nappes qui montent + filaments verticaux : le joint se lit comme une lueur vivante, pas comme une bande pleine
	float n = vnoise(UV * vec2(2.2, 3.0) + vec2(0.0, -TIME * 0.5)) * 0.6 + vnoise(UV * vec2(5.0, 8.0) + vec2(TIME * 0.2, -TIME * 0.9)) * 0.4;
	float streak = vnoise(vec2(UV.x * 9.0, UV.y * 1.2 - TIME * 0.7));
	float v = smoothstep(0.35, 0.8, n) * (0.35 + 0.65 * smoothstep(0.3, 0.75, streak));
	ALBEDO = faille_color * faille_energy * (0.06 + 0.94 * v);
}
