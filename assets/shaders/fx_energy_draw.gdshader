shader_type spatial;
// Filet d'énergie aspiré (2026-12-30) : ruban courbe fait de segments, brume douce à la queue, tête vive et effilée.
// INSTANCE_CUSTOM : x = avancée du bas du segment dans le filet (0 queue, 1 tête), y = celle du haut, z = graine.
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform float energy = 1.6;
uniform sampler2D noise_tex : repeat_enable, filter_linear_mipmap;

varying flat vec3 seg;

void vertex() {
	seg = INSTANCE_CUSTOM.xyz;
}

void fragment() {
	float x = mix(seg.x, seg.y, UV.x);
	float y = abs(UV.y - 0.5) * 2.0;
	float n = texture(noise_tex, vec2(x * 0.55 - TIME * 1.4 + seg.z, UV.y * 0.3 + seg.z * 3.0)).r;
	// Brume : bord rongé par le bruit ; cœur : filet clair qui n'existe que vers la tête
	float mist = pow(max(1.0 - y, 0.0), 1.6) * smoothstep(0.2, 0.75, n + x * 0.45);
	float core = pow(max(1.0 - y * mix(5.0, 3.2, x), 0.0), 1.5) * pow(x, 2.0);
	float shape = smoothstep(0.0, 0.45, x) * smoothstep(1.0, 0.94, x);
	ALBEDO = mix(COLOR.rgb, vec3(1.0), core * 0.35) * energy * (0.75 + 0.5 * core);
	ALPHA = clamp(mist * 0.55 + core * 0.7, 0.0, 1.0) * shape * COLOR.a;
}
