// Bannière d'équipe du Débordement (`pvp_furniture.gd > emblem`, juge extérieur du 2026-12-18 : des bannières au lieu
// des plaques losanges). Drap de laine sombre teint à la couleur d'équipe, forme d'équipe brodée au fil clair (écusson =
// la mienne, losange = l'adverse, mêmes tracés que le HUD), queue d'aronde en bas. Le haut tient à la hampe, le bas
// ondule au vent (lent, plis verticaux fixes). Double face ; la broderie luit à peine (`charge_glow`) pour se lire de loin.
shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform vec4 cloth_tint : source_color = vec4(0.12, 0.13, 0.16, 1.0);
uniform vec4 charge_color : source_color = vec4(0.74, 0.82, 0.9, 1.0);
uniform float charge_glow = 0.35;
uniform bool ally = true;
// part du drap occupée par la forme (largeur)
uniform float charge_size = 0.62;
// profondeur de l'entaille en queue d'aronde (part de la hauteur)
uniform float tail = 0.16;
uniform float sway_amp = 0.07;
uniform float sway_speed = 1.1;
uniform float pleat_depth = 0.035;
uniform float phase = 0.0;
uniform float aspect = 1.8; // hauteur / largeur du drap
uniform sampler2D noise_tex : filter_linear_mipmap, repeat_enable;
// laine scannée CC0 (Poly Haven « caban ») : trame, relief et rugosité réels ; la teinte vient de `cloth_tint`
uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D cloth_normal : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D cloth_rough : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
// répétitions de la texture sur le drap (largeur, hauteur) et luminance moyenne de l'albédo (pour garder la teinte)
uniform vec2 cloth_tile = vec2(2.0, 3.6);
uniform float cloth_mean = 0.3;

varying float v_fold;

void vertex() {
	// UV.y = 0 en haut (hampe), 1 en bas
	float hang = UV.y * UV.y;
	float pleat = sin(UV.x * 6.2832 * 2.0 + 0.6) * pleat_depth * (0.4 + 0.6 * UV.y);
	float wave = sin(TIME * sway_speed + UV.y * 2.6 + UV.x * 1.3 + phase) * sway_amp * hang;
	float flutter = sin(TIME * sway_speed * 2.3 + UV.y * 7.0 + phase * 1.7) * sway_amp * 0.25 * hang;
	VERTEX.z += pleat + wave + flutter;
	VERTEX.x += sin(TIME * sway_speed * 0.7 + phase) * sway_amp * 0.3 * hang;
	v_fold = pleat / max(pleat_depth, 0.001);
}

// Demi-largeur de l'écusson à la hauteur y (repère centré, y vers le haut, comme `PvpFurniture.shape_points`)
float shield_half(float y) {
	if (y > 0.44) return -1.0;
	if (y >= 0.0) return 0.42;
	if (y >= -0.28) return mix(0.42, 0.28, -y / 0.28);
	if (y >= -0.48) return mix(0.28, 0.0, (-y - 0.28) / 0.2);
	return -1.0;
}

// Distance signée approchée au bord de la forme (positive dedans), en unités de la forme
float shape_dist(vec2 p) {
	if (ally) {
		float w = shield_half(p.y);
		float side = w - abs(p.x);
		float top = 0.44 - p.y;
		return min(side, top);
	}
	return (0.5 - (abs(p.x) + abs(p.y))) * 0.7071;
}

void fragment() {
	vec2 uv = UV;
	// queue d'aronde : entaille en V au milieu du bas
	float notch = tail * (1.0 - abs(uv.x - 0.5) * 2.0);
	if (uv.y > 1.0 - notch) {
		discard;
	}
	// forme centrée dans le haut du drap (repère carré malgré le drap allongé)
	vec2 p = vec2(uv.x - 0.5, (0.42 - uv.y) * aspect) / charge_size;
	float d = shape_dist(p);
	float n = texture(noise_tex, uv * vec2(2.0, 2.0 * aspect)).r;
	// laine scannée, ramenée à la teinte d'équipe (même luminance moyenne) + salissure basse
	vec2 tuv = uv * cloth_tile;
	vec3 scan = texture(albedo_tex, tuv).rgb;
	float lum = dot(scan, vec3(0.299, 0.587, 0.114)) / max(cloth_mean, 0.05);
	float grime = mix(1.0, 0.72, smoothstep(0.55, 1.0, uv.y) * (0.6 + 0.4 * n));
	vec3 cloth = cloth_tint.rgb * clamp(lum, 0.3, 1.8) * grime * (0.9 + 0.2 * n);
	// broderie : champ de la forme au fil teint, liseré clair au bord
	float aa = fwidth(d) * 1.2 + 0.002;
	float fill = smoothstep(-aa, aa, d);
	float rim = fill * (1.0 - smoothstep(0.02, 0.05 + aa, d));
	vec3 thread = charge_color.rgb * (0.55 + 0.1 * sin(uv.y * 900.0));
	vec3 col = mix(cloth, thread * 0.8, fill);
	col = mix(col, charge_color.rgb, rim * 0.85);
	// galon de fer en haut, effiloché en bas
	col *= mix(0.55, 1.0, smoothstep(0.0, 0.04, uv.y));
	ALBEDO = col;
	ROUGHNESS = mix(texture(cloth_rough, tuv).r, 0.7, fill);
	NORMAL_MAP = texture(cloth_normal, tuv).rgb;
	NORMAL_MAP_DEPTH = mix(1.0, 0.4, fill);
	SPECULAR = 0.25;
	// les plis creux restent plus sombres (ombre portée de la laine sur elle-même)
	AO = 0.75 + 0.25 * clamp(v_fold * 0.5 + 0.5, 0.0, 1.0);
	AO_LIGHT_AFFECT = 0.6;
	BACKLIGHT = cloth_tint.rgb * 0.35;
	EMISSION = charge_color.rgb * charge_glow * (fill * 0.35 + rim);
}
