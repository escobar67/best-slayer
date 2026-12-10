// Particules à planche animée, mélange ADDITIF (éclats, étincelles, éclairs, feu) : voir fx_flipbook.gdshaderinc.
// fog_disabled : le brouillard (bleu de nuit) s'AJOUTE à un mélange additif et virait le feu au rose (vu le 2026-12-10).
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

#include "res://assets/shaders/fx_flipbook.gdshaderinc"
