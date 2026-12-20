// Cape de fumée (P-Furtif, pvp_stealth.gd) : contour de fumée posé en `material_overlay` sur un héros furtif.
// Bord en rasance (fresnel) gris fumée qui ondule : la silhouette reste lisible, le corps s'efface.
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_back, shadows_disabled;

uniform vec4 smoke : source_color = vec4(0.62, 0.64, 0.67, 1.0);
uniform float strength : hint_range(0.0, 1.0) = 0.8;
uniform float power : hint_range(0.5, 8.0) = 2.5;
uniform float drift : hint_range(0.0, 4.0) = 1.2;

void fragment() {
	float rim = pow(1.0 - clamp(dot(normalize(NORMAL), normalize(VIEW)), 0.0, 1.0), power);
	// ondulation lente (fumée) : bandes verticales décalées dans le temps, jamais un clignotement
	float wave = 0.75 + 0.25 * sin(VERTEX.y * 9.0 + TIME * drift * 3.0 + VERTEX.x * 5.0);
	ALBEDO = smoke.rgb;
	ALPHA = clamp(rim * wave * strength, 0.0, 1.0);
}
