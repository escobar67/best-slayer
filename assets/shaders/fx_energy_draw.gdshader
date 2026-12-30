shader_type spatial;
// Filet d'énergie aspiré (2026-12-30) : ruban continu, brume douce à la queue, cœur fin qui s'allume vers la tête.
// UV.x = avancée dans le filet (0 queue, 1 tête), UV.y = en travers, UV2.x = graine.
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform float energy = 1.6;
uniform sampler2D noise_tex : repeat_enable, filter_linear_mipmap;

void fragment() {
	float x = UV.x;
	float y = abs(UV.y - 0.5) * 2.0;
	float n = texture(noise_tex, vec2(x * 0.55 - TIME * 1.4 + UV2.x, UV.y * 0.3 + UV2.x * 3.0)).r;
	// Brume : bord rongé par le bruit ; cœur : fil clair qui s'affine vers la tête
	float mist = pow(max(1.0 - y, 0.0), 2.0) * smoothstep(0.15, 0.8, n + x * 0.35);
	float core = pow(max(1.0 - y * mix(3.0, 4.5, x), 0.0), 2.0) * x * x;
	float shape = smoothstep(0.0, 0.5, x) * smoothstep(1.0, 0.88, x);
	ALBEDO = mix(COLOR.rgb, vec3(1.0), core * 0.3) * energy * (0.7 + 0.6 * core);
	ALPHA = clamp(mist * 0.5 + core * 0.7, 0.0, 1.0) * shape * COLOR.a;
}
