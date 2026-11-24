// Image rémanente du dash et traînée de la lame boomerang : silhouette d'énergie à la couleur du héros (bible §5).
// 2026-11-24 (attaques AAA) : la silhouette est surtout un liseré lumineux (Fresnel) sur un corps presque
// transparent ; les fissures ne sont plus qu'un filet discret. Avant, elles couvraient tout le corps et donnaient un
// rendu « fil de fer ». Cible : Forward+ et Compatibility ; aucune texture ; additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled;

uniform vec4 energy : source_color = vec4(0.25, 0.95, 0.85, 1.0);
uniform float alpha = 1.0;
group_uniforms fissures;
// Taille des cellules (plus grand = fissures plus serrées) et force des fissures (0 = aucune)
uniform float crack_scale = 4.0;
uniform float crack_strength = 0.1;
group_uniforms silhouette;
// Lueur du corps (faces tournées vers la caméra), force et finesse du liseré
uniform float body_glow = 0.1;
uniform float rim_strength = 0.6;
uniform float rim_power = 1.7;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// Cellules de Voronoï : bords = fissures d'énergie
float cracks(vec3 p) {
	vec2 q = p.xy * crack_scale + p.z * 3.0;
	vec2 i = floor(q); vec2 f = fract(q);
	float d1 = 8.0, d2 = 8.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
		vec2 g = vec2(float(x), float(y));
		vec2 o = vec2(hash(i + g), hash(i + g + 17.0));
		float d = length(g + o - f);
		if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
	}
	return 1.0 - smoothstep(0.0, 0.08, d2 - d1);
}

void fragment() {
	float fres = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), rim_power);
	vec3 wp = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
	float c = cracks(wp) * crack_strength;
	float a = (body_glow + fres * rim_strength + c) * alpha;
	// Le liseré tire vers le blanc là où il est le plus fort : lecture « énergie », pas aplat de couleur
	ALBEDO = mix(energy.rgb, vec3(1.0), fres * 0.2) * a * 0.85;
}
