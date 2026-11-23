// Silhouette du héros vue À TRAVERS ce qui le cache (ennemis, décor) — chantier « voir son héros dans la mêlée »,
// 2026-11-23. Passe chaînée après le contour par stencil (src/core/player_outline.gd) : le modèle du héros écrit 1
// dans le tampon de stencil là où il est visible ; cette passe, sans test de profondeur, ne se dessine que là où le
// stencil n'est PAS à 1, donc seulement sur les parties cachées du héros. Remplissage léger et liseré de Fresnel à
// la couleur du joueur : on lit la forme et l'orientation du héros sans masquer l'ennemi devant lui.
// Présentation seulement (ADR-0005).
shader_type spatial;
render_mode unshaded, depth_test_disabled, depth_draw_never, blend_mix, cull_back, shadows_disabled;
stencil_mode read, compare_not_equal, 1;

uniform vec4 tint : source_color = vec4(1.0, 0.95, 0.86, 1.0);
// Opacité du remplissage (0 = seul le liseré se voit)
uniform float fill_alpha : hint_range(0.0, 1.0) = 0.18;
// Opacité ajoutée sur les bords de la silhouette
uniform float rim_alpha : hint_range(0.0, 1.0) = 0.7;
uniform float rim_power : hint_range(0.5, 8.0) = 2.0;

void fragment() {
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), rim_power);
	ALBEDO = tint.rgb;
	ALPHA = clamp(fill_alpha + rim * rim_alpha, 0.0, 1.0);
}
