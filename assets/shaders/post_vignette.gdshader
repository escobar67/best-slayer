// Vignette du rendu « peint » (graphismes 2026-11-22, Claude) : assombrit doucement les coins de l'image pour tenir le
// regard au centre, là où se battent le héros et les ennemis. Dessinée sous l'interface (CanvasLayer négatif),
// au-dessus de la 3D. Cible : tous les rendus ; une soustraction de couleur par pixel, aucune texture lue.
shader_type canvas_item;

// Couleur des coins (bleu nuit presque noir) et opacité maximale dans les coins
uniform vec4 tint : source_color = vec4(0.02, 0.027, 0.06, 1.0);
uniform float strength : hint_range(0.0, 1.0) = 0.42;
// Rayon (en proportion de la demi-diagonale) où la vignette commence, et largeur du fondu
uniform float inner = 0.55;
uniform float soft = 0.6;

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	// Correction d'aspect approchée 16:9 : la vignette reste ronde sur un écran large
	p.x *= 1.25;
	float d = length(p) / 1.6;
	float v = smoothstep(inner, inner + soft, d);
	COLOR = vec4(tint.rgb, v * strength);
}
