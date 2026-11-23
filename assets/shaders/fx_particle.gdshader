// Particules des effets AAA (2026-11-23), passe de dessin d'un GPUParticles3D (fx_bursts.gd). Quatre formes :
//   shape 0 : étincelle étirée dans le sens de la vitesse (le process aligne Y sur la vitesse), éclat d'acier ;
//   shape 1 : braise / point d'énergie toujours face à la caméra ;
//   shape 2 : fumée animée (planche 4×4 fx_smoke.png lue selon l'âge), mélange alpha, éclairage « peint » simple ;
//   shape 3 : éclat en étoile (fx_flare.png) face à la caméra, qui tourne.
// Âge de la particule : INSTANCE_CUSTOM.y (phase 0 → 1 écrite par ParticleProcessMaterial). Couleur : COLOR (rampe).
// Cible : Forward+ et Compatibility ; une lecture de texture. Le mode de mélange étant fixé à la compilation, la fumée
// utilise sa propre variante : fx_particle_smoke.gdshader. Corps commun : fx_particle.gdshaderinc.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

#include "res://assets/shaders/fx_particle.gdshaderinc"
