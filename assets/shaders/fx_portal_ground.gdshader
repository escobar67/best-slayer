// Sol des portails (audit AAA 2026-12-09, constat 16, 2026-12-10) : sous la fente, la pierre est brûlée (suie) et
// fendue de veines incandescentes qui s'étendent avec l'ouverture et pulsent vers l'extérieur ; pour la Faille, un
// cercle de runes tourne lentement (`rune_tex`). Onde au sol à chaque apparition (`ring_t` 0 → 1, −1 = aucune).
// Plan couché (PlaneMesh, repère local XZ), −Z local = vers le centre de l'arène : les veines y portent plus loin
// (`forward_k`), elles montrent d'où sortent les ennemis. Bord doux (jamais le bord net d'un télégraphe).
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
	float runes = 0.0;
	if (rune > 0.5) {
		float a = t * rune_spin;
		vec2 ru = mat2(vec2(cos(a), sin(a)), vec2(-sin(a), cos(a))) * (p / (size_m * 0.75)) * 0.5 + 0.5;
		float inb = step(0.0, ru.x) * step(ru.x, 1.0) * step(0.0, ru.y) * step(ru.y, 1.0);
		runes = texture(rune_tex, ru).r * inb * reveal * (0.75 + 0.25 * sin(t * 2.3));
	}
	float ring = ring_t >= 0.0 ? exp(-abs(r - ring_t * 0.95) / 0.035) * (1.0 - ring_t) : 0.0;
	float lit = clamp(energy, 0.0, 1.5) + flare;
	float v = vein * vmask * (0.35 + 0.65 * travel);
	vec3 col = color.rgb * glow * lit * (v * 1.1 + pool * 0.35 + runes * 0.9 + ring * 1.4);
	col += vec3(1.0, 0.92, 0.85) * glow * lit * v * pool * 0.6;
	float a = clamp(soot + v + pool * 0.55 * reveal + runes + ring, 0.0, 1.0);
	ALBEDO = col;
	ALPHA = a * clamp(energy * 2.0 + flare, 0.0, 1.0) * (1.0 - smoothstep(0.8, 1.0, r * 0.9)) * color.a;
}
