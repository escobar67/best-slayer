// Liseré lumineux des ennemis (visuels du combat, 2026-11-15) : passe additive posée sur les matériaux du modèle
// (next_pass) pendant un coup reçu (blanc chaud) ou une préparation d'attaque (couleur du télégraphe). Remplace
// l'ancien aplat d'émission, qui transformait tout le modèle en silhouette de couleur unie et effaçait le détail
// peint. Fresnel : seuls les bords de la silhouette s'allument, le centre garde la texture.
// Cible : Forward+ et Compatibilité. Coût : une passe additive par surface, seulement tant que `strength` > 0
// (la passe est retirée ensuite par src/vfx/rim_flash.gd).
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled, fog_disabled;

group_uniforms rim;
// Couleur du liseré (blanc chaud au coup, couleur sémantique au télégraphe)
uniform vec3 color : source_color = vec3(1.0, 0.95, 0.85);
// Intensité (0 = invisible)
uniform float strength : hint_range(0.0, 4.0) = 0.0;
// Finesse du bord : plus haut = liseré plus fin
uniform float sharpness : hint_range(0.5, 8.0) = 3.0;
// Part de remplissage au centre (0 = bord seul) ; montée au pic blanc d'un coup reçu (feedback.json > flash > core,
// 2026-12-03), retombe à 0 avec le déclin : le corps entier s'allume 2 images puis seul le bord reste
uniform float core : hint_range(0.0, 1.0) = 0.0;
// Léger gonflement le long de la normale (m) : évite le scintillement avec la surface d'origine
uniform float grow = 0.004;
group_uniforms;

void vertex() {
	VERTEX += NORMAL * grow;
}

void fragment() {
	// abs : sur un modèle généré dont des faces ont la normale retournée, dot < 0 donnait un liseré plein sur toute la
	// face, et l'ennemi touché devenait une statue blanche (DA 2026-12-14, « éléments kitsch »)
	float facing = clamp(abs(dot(normalize(NORMAL), normalize(VIEW))), 0.0, 1.0);
	float rim = pow(1.0 - facing, sharpness);
	float glow = (rim + core) * strength;
	ALBEDO = color * glow;
}
