// Vague d'énergie EN VOLUME (chantier « attaques AAA », 2026-11-24, Brèche — Claude). Habille un croissant plein
// (fx_meshes.gd > crescent_volume) dressé à mi-hauteur qui s'élargit depuis le point d'impact de ses remparts : un front
// lumineux (bord extérieur, UV.y = 0) suivi d'un corps qui se défait en filets, silhouette brillante (Fresnel), bouts
// de l'arc fondus. Symétrique le long de l'arc (contrairement à fx_energy_volume, qui balaie d'un bout à l'autre).
// Jamais posée au sol : ce n'est pas un anneau de télégraphe, c'est un front dressé qui traverse les ennemis.
// UV.x : le long de l'arc (0 → 1) ; UV.y : 0 = front (extérieur) → 1 = arrière (intérieur). COLOR.r = bord de lentille.
// Cible : Forward+ et Compatibility ; 2 lectures de bruit, additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms couleur;
// Rampe : fond (frange, fin de vie) → corps → cœur (le front)
uniform vec4 deep_color : source_color = vec4(0.24, 0.17, 0.36, 1.0);
uniform vec4 body_color : source_color = vec4(0.93, 0.89, 0.81, 1.0);
uniform vec4 core_color : source_color = vec4(1.0, 0.98, 0.94, 1.0);
uniform float energy = 1.4;
uniform float core_energy = 2.6;
uniform float opacity = 1.0;
group_uniforms animation;
// 0 = départ → 1 = éteinte (animée par le script pendant que la vague s'élargit)
uniform float life = 0.0;
uniform float seed = 0.0;
// Netteté du front lumineux (plus grand = front plus fin)
uniform float front_sharpness = 40.0;
// Part de l'arc fondue à chaque bout
uniform float end_fade = 0.14;

varying float v_side;

void vertex() {
	v_side = COLOR.r;
}

void fragment() {
	float x = UV.x;
	float y = UV.y;
	float ends = smoothstep(0.0, end_fade, x) * smoothstep(1.0, 1.0 - end_fade, x);
	// Filets qui fuient vers l'arrière (B) et nuages qui rongent la vague en fin de vie (R)
	float streak = texture(noise_tex, vec2(x * 3.0 + seed, y * 0.6 + life * 2.0)).b;
	float cloud = texture(noise_tex, vec2(x * 2.2 + seed * 0.3 - life * 0.6, y * 1.3)).r;
	float front = exp(-y * y * front_sharpness);
	float body = pow(1.0 - y, 1.5) * (0.45 + 0.65 * streak);
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, 2.0);
	float heat = clamp(front * 1.2 + rim * 0.3, 0.0, 1.0);
	vec3 col = mix(deep_color.rgb, body_color.rgb, smoothstep(0.0, 0.4, heat + body * 0.5));
	col = mix(col, core_color.rgb, smoothstep(0.6, 1.0, heat));
	// Érosion : l'arrière part le premier, le front tient jusqu'au bout
	float keep = smoothstep(life * 1.15 - 0.12, life * 1.15 + 0.08, cloud * 0.75 + (1.0 - y) * 0.35);
	float a = (front * 1.2 + body * 0.7 + rim * 0.4) * ends * keep * (1.0 - life * life);
	a *= mix(0.7, 1.0, v_side);
	ALBEDO = col * mix(energy, core_energy, smoothstep(0.55, 1.0, heat));
	ALPHA = clamp(a * opacity, 0.0, 1.0);
}
