// Air qui tremble au-dessus d'une zone de feu (retour AAA du 2026-12-10) : panneau debout tourné vers la caméra autour
// de Y, qui relit l'image de l'écran et la décale avec un bruit qui monte, sans couleur. Plus fort en bas au centre,
// nul aux bords. `strength` 0-1 suit la naissance et la fin de la zone. Qualité d'effets haute seulement.
// Cible : Forward+ et Compatibility (hint_screen_texture) ; 3 lectures de bruit + 1 de l'écran.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
// Décalage d'écran maximal (part de l'écran)
uniform float distortion = 0.008;
uniform float scroll = 0.9;
// Finesse des ondulations (2e passe du 2026-12-10 : « une vraie distorsion de chaleur visible ») : 1 = larges volutes,
// plus haut = filets serrés qui montent, comme l'air au-dessus d'un brasier
uniform float ripple = 1.0;
uniform float strength = 1.0;
uniform float seed = 0.0;

void vertex() {
	vec3 pos = MODEL_MATRIX[3].xyz;
	vec3 to_cam = normalize(CAMERA_POSITION_WORLD - pos);
	vec3 y = vec3(0.0, 1.0, 0.0);
	vec3 x = normalize(cross(y, to_cam + vec3(0.0001)));
	vec3 z = cross(x, y);
	float sx = length(MODEL_MATRIX[0].xyz);
	float sy = length(MODEL_MATRIX[1].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(x * sx, 0.0), vec4(y * sy, 0.0), vec4(z * sx, 0.0), vec4(pos, 1.0));
}

void fragment() {
	float t = TIME * scroll + seed;
	// Deux octaves : volutes lentes + filets fins qui montent plus vite (étirés en hauteur)
	vec2 n = vec2(texture(noise_tex, vec2(UV.x * 1.4 * ripple + seed, UV.y * 1.1 * ripple + t)).r,
		texture(noise_tex, vec2(UV.x * 2.1 * ripple - seed, UV.y * 1.7 * ripple + t * 1.3)).r) - 0.5;
	n.x += (texture(noise_tex, vec2(UV.x * 4.0 * ripple + seed * 0.5, UV.y * 1.5 * ripple + t * 2.2)).r - 0.5) * 0.6;
	float side = 1.0 - pow(abs(UV.x - 0.5) * 2.0, 2.0);
	// QuadMesh : UV.y = 0 en haut. Plus fort en bas (au ras de la zone), nul en haut et tout au bord du sol
	float a = side * smoothstep(0.0, 0.7, UV.y) * (1.0 - smoothstep(0.9, 1.0, UV.y)) * strength;
	ALBEDO = texture(screen_tex, SCREEN_UV + n * 2.0 * distortion * a).rgb;
	ALPHA = clamp(a * 3.0, 0.0, 1.0);
}
