// Distorsion des portails (audit AAA 2026-12-09, constat 16, 2026-12-10) : l'espace se tord autour de la fente. Relit
// l'image opaque de l'écran et la décale par un bruit qui coule vers la fente, avec une légère séparation des couleurs
// (réfraction). Même forme que fx_portal_rift.gdshader (fuseau ou ovale) élargie de `reach_m`, dessinée AVANT la fente
// (render_priority −1). Qualité d'effets moyenne et haute seulement. Forward+ et Compatibilité (hint_screen_texture).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// Décalage d'écran maximal (part de l'écran)
uniform float strength = 0.018;
uniform float open = 1.0;
uniform float energy = 1.0;
uniform float length_m = 4.0;
uniform float half_w = 0.5;
uniform float reach_m = 1.0;
uniform int shape = 0;

varying vec3 lp;

void vertex() {
	lp = VERTEX;
	vec3 c = MODEL_MATRIX[3].xyz;
	vec3 tc = CAMERA_POSITION_WORLD - c;
	tc.y = 0.0;
	tc = length(tc) > 0.001 ? normalize(tc) : vec3(0.0, 0.0, 1.0);
	vec3 up = vec3(0.0, 1.0, 0.0);
	vec3 x = normalize(cross(up, tc));
	float sx = length(MODEL_MATRIX[0].xyz);
	float sy = length(MODEL_MATRIX[1].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(x * sx, 0.0), vec4(up * sy, 0.0), vec4(tc * sx, 0.0), vec4(c, 1.0));
}

void fragment() {
	vec2 p = lp.xy;
	float yn = clamp(p.y / (length_m * 0.5), -1.0, 1.0);
	float sp = shape == 0 ? pow(max(cos(1.5708 * yn), 0.0), 0.7) : sqrt(max(1.0 - yn * yn, 0.0));
	float hw = half_w * sp * smoothstep(0.2, 1.0, open);
	float d = max(abs(p.x) - hw, 0.0);
	float m = exp(-d / reach_m) * smoothstep(0.0, 0.25, sp) * smoothstep(0.0, 0.45, open) * clamp(energy, 0.0, 1.0);
	m *= smoothstep(0.0, 0.2, UV.x) * smoothstep(1.0, 0.8, UV.x) * smoothstep(0.0, 0.12, UV.y) * smoothstep(1.0, 0.88, UV.y);
	float t = TIME;
	vec2 n = vec2(texture(noise_tex, vec2(p.x * 0.35, p.y * 0.22 - t * 0.38)).r,
		texture(noise_tex, vec2(p.x * 0.35 + 0.5, p.y * 0.22 - t * 0.31)).g) - 0.5;
	vec2 pull = vec2(sign(p.x) * 0.5, 0.0);
	vec2 off = (n * 1.5 + pull) * strength * m;
	vec3 c;
	c.r = texture(screen_tex, SCREEN_UV + off * 1.2).r;
	c.g = texture(screen_tex, SCREEN_UV + off).g;
	c.b = texture(screen_tex, SCREEN_UV + off * 0.8).b;
	ALBEDO = c;
	// opacité limitée au voisinage du bord : l'image relue ne contient que l'opaque (une brume transparente derrière
	// serait effacée sur toute la surface du quad)
	ALPHA = clamp(m * m * 1.5, 0.0, 1.0);
}
