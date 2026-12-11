// Sol des portails (audit AAA 2026-12-09, constat 16, 2026-12-10) : sous la fente, la pierre est brûlée (suie) et
// baignée d'une lueur qui respire. Ni veines, ni cercle de runes, ni onde annulaire depuis le 2026-12-10.
// Plan couché (PlaneMesh, repère local XZ), −Z local = vers le centre de l'arène : la lueur y porte plus loin
// (`forward_k`) et montre d'où sortent les ennemis. Bord doux (jamais le bord net d'un télégraphe).
// Coût : 3 à 4 lectures de texture. Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.784, 0.118, 0.18, 1.0);
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D crack_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D rune_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform float open = 1.0;
uniform float energy = 1.0;
uniform float flare = 0.0;
uniform float glow = 3.0;
// Taille d'une répétition de la texture de fissures (m)
uniform float crack_scale_m = 4.0;
// Rayon de l'effet (m) ; allongement vers −Z (1 = rond)
uniform float size_m = 3.0;
uniform float forward_k = 1.0;
uniform float rune = 0.0;
uniform float rune_spin = 0.25;
uniform float ring_t = -1.0;
uniform float seed = 0.0;

varying vec3 lp;

void vertex() {
	lp = VERTEX;
}

void fragment() {
	vec2 p = lp.xz;
	vec2 q = p;
	if (q.y < 0.0) {
		q.y /= forward_k;
	}
	float r = length(q) / size_m;
	float reveal = smoothstep(0.0, 1.0, open);
	float t = TIME;
	float pool = exp(-r * r * 7.0);
	// fissures (fx_cracks.png, tools/vfx/gen_portal_textures.py) : les grandes portent loin, les fines près du centre
	vec2 cuv = p / crack_scale_m + vec2(seed, seed * 0.7);
	vec2 cr = texture(crack_tex, cuv).rg;
	float n2 = texture(noise_tex, p * 0.35 + vec2(0.4, 0.2 + seed)).g;
	float vein = max(cr.g, cr.r * (1.0 - smoothstep(0.2, 0.6, r)));
	float vmask = 1.0 - smoothstep(reveal * 0.85, reveal * 0.85 + 0.2, r + (n2 - 0.5) * 0.25);
	float travel = 0.5 + 0.5 * sin(r * 16.0 - t * 5.0 + n2 * 3.0);
	float soot = (1.0 - smoothstep(0.0, 0.7, r + (n2 - 0.5) * 0.3)) * 0.5 * reveal;
	// 2026-12-10 (Juan David : plus aucun cercle au sol) : plus de cercle de runes ni d'onde annulaire à chaque
	// apparition ; la sortie se lit par l'éclat des veines (`flare`). `rune`, `rune_tex` et `ring_t` restent déclarés
	// pour les appelants mais ne dessinent plus rien.
	float runes = 0.0 * rune;
	float ring = 0.0 * ring_t;
	float lit = clamp(energy, 0.0, 1.5) + flare;
	// 2026-12-10 (Juan David : « les éclairs au sol en forme de racine d'arbre, à bannir ») : plus de veines peintes ;
	// la lueur du sol, allongée vers le centre de l'arène, dit seule d'où sortent les ennemis
	float v = 0.0 * vein * vmask * travel;
	pool = exp(-r * r * 4.0) * (0.85 + 0.15 * travel);
	vec3 col = color.rgb * glow * lit * (v * 1.1 + pool * 0.35 + runes * 0.9 + ring * 1.4);
	col += vec3(1.0, 0.92, 0.85) * glow * lit * v * pool * 0.6;
	float a = clamp(soot + v + pool * 0.55 * reveal + runes + ring, 0.0, 1.0);
	ALBEDO = col;
	ALPHA = a * clamp(energy * 2.0 + flare, 0.0, 1.0) * (1.0 - smoothstep(0.8, 1.0, r * 0.9)) * color.a;
}
