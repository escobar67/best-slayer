// Vide de la Faille EN VOLUME (attaques AAA de Brèche, 2026-11-25) : matière de la déchirure et des traînes de Brèche.
// Le cœur, là où la surface fait face au regard, est un vide presque noir qui assombrit vraiment l'image (mélange
// alpha, pas additif) ; la silhouette brûle d'un violet incandescent (Fresnel) avec un fil lilas pâle sur les lèvres ;
// des éclats crépitent en défilant. Aucun panneau tourné vers la caméra : le maillage est un volume
// (`fx_meshes.gd > rift_volume`, traîne en tube de `fx_trail.gd`), lisible de face, de profil et de dessus.
// `length_axis` choisit l'axe de longueur des UV : 0 = UV.y (déchirure : pied → sommet), 1 = UV.x (traîne : tête → queue).
// Cible : Forward+ et Compatibility ; une à deux lectures de texture.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms couleur;
uniform vec4 void_color : source_color = vec4(0.035, 0.0, 0.07, 1.0);
uniform vec4 edge_color : source_color = vec4(0.7, 0.39, 1.0, 1.0);
uniform vec4 hot_color : source_color = vec4(0.94, 0.86, 1.0, 1.0);
// Énergie HDR de la silhouette (nourrit la lueur de l'arène)
uniform float energy = 3.0;
// Opacité du vide au cœur (0 = seulement le liseré, 1 = vide plein)
uniform float void_opacity = 0.85;
group_uniforms animation;
// 0 → 1 sur la vie de l'effet : s'ouvre vite, tient, se referme (ignorée si persistent = 1)
uniform float life = 0.0;
uniform float persistent = 0.0;
uniform float seed = 0.0;
uniform int length_axis = 0;
// Effacement de la queue (traîne) : 0 = aucun, 1 = la queue s'éteint jusqu'à zéro
uniform float tail_fade = 0.0;

void fragment() {
	float along = length_axis == 0 ? UV.y : UV.x;
	float around = length_axis == 0 ? UV.x : UV.y;
	// Ouverture et fermeture : le seuil d'érosion parcourt la forme (déchirement par lambeaux, jamais un fondu plat)
	float open_t = mix(smoothstep(0.0, 0.12, life) * (1.0 - smoothstep(0.62, 1.0, life)), 1.0, persistent);
	float crackle = texture(noise_tex, vec2(around * 1.3 + seed, along * 2.2 - TIME * 0.9 - seed * 0.31)).r;
	float flow = texture(noise_tex, vec2(along * 1.4 - TIME * 0.6 + seed * 0.5, around * 0.6)).b;
	float keep = smoothstep(1.0 - open_t - 0.08, 1.0 - open_t + 0.08, crackle * 0.8 + 0.2);
	// Silhouette : brûle là où la surface fuit le regard ; cœur : vide sombre
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, 1.5);
	float lip = smoothstep(0.82, 1.0, rim + flow * 0.25);
	vec3 col = mix(void_color.rgb, edge_color.rgb * energy, smoothstep(0.25, 0.8, rim + flow * 0.2));
	col = mix(col, hot_color.rgb * energy * 1.2, lip);
	float a = mix(void_opacity * facing, 1.0, smoothstep(0.2, 0.7, rim)) * keep;
	a *= mix(1.0, 1.0 - along, tail_fade);
	ALBEDO = col;
	ALPHA = clamp(a, 0.0, 1.0);
}
