// Mobilier du Débordement (mur central, herses, cadres des Brèches, parapet de la fosse, étendards) : textures CC0 de
// assets/textures/pbr lues en triplanaire dans le repère du maillage (la herse qui descend n'y glisse pas), puis
// désaturées (`saturation`) et teintées (`tint`). DA § 4 : grandes surfaces peu saturées, fer noirci qui se lit par
// la lumière sur son grain, jamais par un aplat. Cible : Forward+, Mobile, Compatibilité.
shader_type spatial;

uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 tint : source_color = vec3(0.3, 0.31, 0.33);
uniform float saturation : hint_range(0.0, 1.0) = 0.3;
uniform float contrast = 1.0;
// gris moyen (linéaire) de la texture d'albédo, mesuré par PvpFurniture.material : la teinte porte la valeur moyenne,
// la texture n'apporte que l'écart autour (sans lui, le fer forgé très sombre sortait noir : tint × 0,3)
uniform float lum_mid = 0.4;
// éclaircissement des faces tournées vers le ciel (poussière, usure) : le volume se lit même sous une lumière plate
uniform float top_wear = 0.15;
uniform float uv_scale = 0.5;
uniform float normal_depth = 1.0;
uniform float roughness_lo = 0.55;
uniform float roughness_hi = 0.9;
uniform float metallic : hint_range(0.0, 1.0) = 0.5;
uniform vec3 glow_color : source_color = vec3(0.0);
uniform float glow = 0.0;

varying vec3 m_pos;
varying vec3 m_nrm;

void vertex() {
	m_pos = VERTEX;
	m_nrm = NORMAL;
}

void fragment() {
	vec3 n = normalize(m_nrm);
	vec3 w = pow(abs(n), vec3(6.0));
	w /= (w.x + w.y + w.z);
	vec2 ux = m_pos.zy * uv_scale;
	vec2 uy = m_pos.xz * uv_scale;
	vec2 uz = m_pos.xy * uv_scale;
	vec3 a = texture(albedo_tex, ux).rgb * w.x + texture(albedo_tex, uy).rgb * w.y + texture(albedo_tex, uz).rgb * w.z;
	float r = texture(rough_tex, ux).r * w.x + texture(rough_tex, uy).r * w.y + texture(rough_tex, uz).r * w.z;
	float lum = dot(a, vec3(0.299, 0.587, 0.114));
	a = mix(vec3(lum), a, saturation);
	// la texture module la teinte autour de son gris moyen : ni aplat, ni texture brute trop claire
	float rel = lum / max(lum_mid, 0.02);
	float up = clamp((MODEL_MATRIX * vec4(n, 0.0)).y, 0.0, 1.0);
	ALBEDO = tint * clamp(mix(1.0, rel, contrast) + (a / max(lum, 0.02) - 1.0) * saturation, 0.35, 1.8) * (1.0 + top_wear * up);
	ROUGHNESS = mix(roughness_lo, roughness_hi, r);
	METALLIC = metallic;
	// Relief : normale de la texture reportée sur la face dominante (repère du maillage)
	vec3 tx = texture(normal_tex, ux).xyz * 2.0 - 1.0;
	vec3 ty = texture(normal_tex, uy).xyz * 2.0 - 1.0;
	vec3 tz = texture(normal_tex, uz).xyz * 2.0 - 1.0;
	vec3 bump = (vec3(0.0, tx.y, tx.x) * w.x + vec3(ty.x, 0.0, ty.y) * w.y + vec3(tz.x, tz.y, 0.0) * w.z) * normal_depth;
	NORMAL = normalize(mat3(VIEW_MATRIX) * (mat3(MODEL_MATRIX) * normalize(n + bump)));
	// Lueur (filets des Brèches, face des emblèmes) : portée par le grain, jamais un aplat ni un blanc pur
	EMISSION = glow_color * glow * (0.55 + 0.9 * lum);
}
