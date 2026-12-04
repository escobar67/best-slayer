// Désaturation progressive du décor des arènes (audit du 2026-12-04, point 14, partie 2 ; bible artistique §2 : « plus
// la partie avance, plus le décor se désature pour que les effets de gameplay ressortent »). Inclus par les matériaux du
// décor seulement (sol, pierre, draperies, bronze, cire) : VFX, télégraphes, ennemis, héros et HUD gardent leur
// saturation. Paramètre global posé par src/levels/arena/arena_look.gd (`ArenaGrade.set_decor_saturation`), déclaré
// dans project.godot [shader_globals] ; 1,0 hors de la Cour (hub, autres arènes). Coût : un produit scalaire et un mix
// par pixel du décor, aucune lecture de texture, aucune variante. Cible : Forward+, Mobile et Compatibility.

global uniform float decor_saturation;   // 1 : couleur d'origine, 0 : gris (même luminance)

// Poids de luminance Rec. 709 (couleurs linéaires, celles d'ALBEDO)
const vec3 DECOR_LUMA = vec3(0.2126, 0.7152, 0.0722);

// Albédo linéaire ramené vers sa luminance selon `decor_saturation`.
vec3 decor_desaturate(vec3 c) {
	return mix(vec3(dot(c, DECOR_LUMA)), c, decor_saturation);
}
