// Aura d'énergie autour d'une arme : coque gonflée le long des normales, filets de bruit qui s'écoulent,
// lueur plus forte sur la silhouette. Additif, sans éclairage : présentation seulement.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.22, 0.72, 1.0, 1.0);
uniform vec4 core : source_color = vec4(0.85, 0.97, 1.0, 1.0);
uniform float intensity = 1.0;
uniform float energy = 1.6;
uniform float width = 0.03;
uniform float speed = 1.6;
uniform float density = 6.0;
// Sens d'écoulement : repère de l'arme (lame : vers la pointe) ou du monde (flammes : vers le haut).
uniform vec3 flow = vec3(0.0, 1.0, 0.0);
uniform bool world_flow = false;
// Fondu d'entrée le long de `flow`, dans le repère de l'arme (ex. la lame seule, pas la garde).
uniform float mask_from = -1000.0;
uniform float mask_to = -999.0;
// Gonflement de la coque (1 = aura épaisse ; proche de 0 = liseré collé à l'arme).
uniform float swell = 1.0;
// Reflet qui court le long de `flow` entre glint_from et glint_to (repère de l'arme), glint = force (0 = aucun).
uniform float glint = 0.0;
uniform float glint_from = 0.0;
uniform float glint_to = 1.0;
uniform float glint_speed = 0.6;
uniform float glint_width = 0.08;

varying vec3 local_pos;
varying vec3 noise_pos;

float hash(vec3 p) {
	p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
	p *= 17.0;
	return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float noise(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
			mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

void vertex() {
	local_pos = VERTEX;
	vec3 p = world_flow ? (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz : VERTEX;
	noise_pos = p * density - flow * TIME * speed;
	float bulge = noise(noise_pos * 0.7);
	VERTEX += NORMAL * width * (0.35 + 1.1 * bulge) * swell * clamp(intensity, 0.4, 1.8);
}

void fragment() {
	float rim = pow(1.0 - abs(dot(normalize(NORMAL), normalize(VIEW))), 2.0);
	float n = noise(noise_pos) * 0.65 + noise(noise_pos * 2.3 + 7.0) * 0.35;
	float wisps = smoothstep(0.38, 0.82, n);
	float mask = smoothstep(mask_from, mask_to, dot(local_pos, flow));
	// Surtout sur la silhouette et par filets : la matière de l'arme reste lisible au travers
	float a = (0.04 + 0.96 * rim) * (0.10 + 1.0 * wisps) * intensity * mask;
	float along = dot(local_pos, flow);
	float sweep = mix(glint_from, glint_to, fract(TIME * glint_speed));
	float band = glint * exp(-pow((along - sweep) / max(glint_width, 0.001), 2.0)) * mask;
	a += band * (0.35 + 0.65 * rim);
	ALBEDO = mix(color.rgb, core.rgb, clamp(wisps * rim * 1.4 + band, 0.0, 1.0)) * energy;
	ALPHA = clamp(a * color.a, 0.0, 1.0);
}
