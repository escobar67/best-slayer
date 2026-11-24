// Pierre de taille des remparts de Brèche (chantier « attaques AAA », 2026-11-24 — Claude). Habille les dalles, merlons
// et tambours de pilier (fx_meshes.gd > ashlar) que Brèche fait se lever du sol : marbre ivoire veiné de gris chaud,
// ÉCLAIRÉ par la scène (ombres, lumière de l'arène). Les arêtes chanfreinées (COLOR.r = 1) — les joints de la
// maçonnerie — s'allument d'une lumière ivoire à frange améthyste quand la pierre se lève (`heat` = 1), puis
// s'éteignent. La pierre se défait en fin de vie (`crumble`, découpe alpha : reste dans le passage opaque).
// Langage noble : pierre taillée et ordonnée, jamais la roche brute fendue de la Faille.
// Cible : Forward+ et Compatibility ; 4 lectures de bruit, éclairé, ombres portées.
shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms marbre;
uniform vec4 stone_color : source_color = vec4(0.56, 0.52, 0.47, 1.0);
uniform vec4 stone_shade : source_color = vec4(0.37, 0.34, 0.3, 1.0);
uniform vec4 vein_color : source_color = vec4(0.23, 0.2, 0.18, 1.0);
uniform float roughness = 0.78;
// Échelle des veines du marbre (répétitions par mètre de maillage unitaire)
uniform float grain = 0.8;
// Finesse des veines sombres (part du bruit autour de son milieu)
uniform float vein_width = 0.03;
group_uniforms lumiere;
// Lumière des joints : ivoire, avec une frange améthyste (les gemmes de ses remparts)
uniform vec4 light_color : source_color = vec4(1.0, 0.93, 0.82, 1.0);
uniform vec4 fringe_color : source_color = vec4(0.72, 0.45, 1.0, 1.0);
// Énergie HDR des joints à la levée (au-delà de ~1,1 elle nourrit la lueur de l'arène)
uniform float joint_energy = 2.6;
group_uniforms animation;
// 1 à la levée → ~0,1 éteint ; animé par le script
uniform float heat = 1.0;
// 0 = pierre entière → 1 = défaite
uniform float crumble = 0.0;
uniform float seed = 0.0;

varying vec3 v_local;
varying float v_joint;

void vertex() {
	v_local = VERTEX;
	v_joint = COLOR.r;
}

void fragment() {
	// Projection sur deux plans mêlés (pas de couture visible sur les faces du bloc)
	vec2 uv1 = v_local.xy * grain + vec2(seed, seed * 0.3);
	vec2 uv2 = v_local.zy * grain + vec2(seed * 0.7, 0.13) + v_local.x * 0.2;
	float n = mix(texture(noise_tex, uv1).r, texture(noise_tex, uv2).r, 0.5);
	float b = mix(texture(noise_tex, uv1 * 1.9).b, texture(noise_tex, uv2 * 1.9).b, 0.5);
	// Veines du marbre : traits fins et sombres là où le bruit traverse sa valeur moyenne
	float vein = 1.0 - smoothstep(0.0, vein_width, abs(n - 0.5));
	vec3 marble = mix(stone_shade.rgb, stone_color.rgb, smoothstep(0.25, 0.7, b));
	ALBEDO = mix(marble, vein_color.rgb, vein * 0.55);
	ROUGHNESS = roughness;
	// Joints (chanfreins) : lumière ivoire au cœur, frange améthyste sur la silhouette
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 2.5);
	vec3 glow = mix(light_color.rgb, fringe_color.rgb, clamp(rim * 1.4, 0.0, 0.7));
	EMISSION = glow * (v_joint * joint_energy + rim * 0.12) * heat;
	// Défaite : découpe alpha qui ronge la pierre par plaques (aucun tri de transparence)
	ALPHA = 0.02 + 0.98 * (n * 0.6 + b * 0.4);
	ALPHA_SCISSOR_THRESHOLD = crumble;
}
