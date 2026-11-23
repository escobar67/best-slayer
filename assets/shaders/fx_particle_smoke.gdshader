// Variante « fumée » des particules AAA (2026-11-23) : mélange alpha au lieu de l'additif (la fumée assombrit).
// Corps commun : fx_particle.gdshaderinc ; règle `shape = 2`. Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

#include "res://assets/shaders/fx_particle.gdshaderinc"
