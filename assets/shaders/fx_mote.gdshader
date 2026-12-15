// fx_mote.gdshader — Best Slayer, fil « graphismes AAA » (2026-12-14).
// Particule d'ambiance (cendre, escarbille, poussière) : billboard rond et doux, additif, sans ombrage.
// La couleur vient de la particule (COLOR, rampe de CPUParticles3D) ; `energy` > 1 la fait passer au-dessus du seuil
// de lueur (escarbilles), ≤ 1 la garde discrète (cendres, poussière). Forward+ / Mobile ; coût : 1 quad, pas de texture.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

group_uniforms Apparence;
uniform float energy = 1.0;      // multiplicateur HDR de la couleur (≥ 1,5 : lueur)
uniform float softness = 0.55;   // part du rayon en fondu (0 = disque net, 1 = tout en fondu)
group_uniforms;

void vertex() {
	// face caméra, en gardant l'échelle de la particule
	float s = length(MODEL_MATRIX[0].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0] * s, INV_VIEW_MATRIX[1] * s, INV_VIEW_MATRIX[2] * s, MODEL_MATRIX[3]);
}

void fragment() {
	float d = length(UV - vec2(0.5)) * 2.0;
	float a = 1.0 - smoothstep(1.0 - softness, 1.0, d);
	ALBEDO = COLOR.rgb * energy * a * COLOR.a;   // additif : l'alpha module la couleur
}
