// Pierre de la Faille (attaques AAA de Brèche, 2026-11-25) : basalte sombre et mat arraché au sol, veiné de fissures
// violettes qui brûlent à la naissance du bloc puis refroidissent. Éclairé par la scène (facettes nettes du maillage
// `fx_meshes.gd > rock_shard / rock_slab`), jamais blanc : la pierre reste une grande surface désaturée, le violet
// (couleur de la Faille) n'est que dans les veines, le pied et un liseré. Un seul matériau partagé par tous les blocs :
// chaque bloc règle sa chaleur par un paramètre d'instance (`glow`), ce qui garde le regroupement des appels de dessin.
// UV.y : 0 = base → 1 = pointe (éclats) ; dalles : projection du dessus. Une à deux lectures de texture.
// Cible : Forward+ et Compatibility.
shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform vec4 stone_color : source_color = vec4(0.14, 0.135, 0.16, 1.0);
uniform vec4 stone_light : source_color = vec4(0.28, 0.265, 0.3, 1.0);
uniform vec4 vein_color : source_color = vec4(0.7, 0.39, 1.0, 1.0);
uniform vec4 hot_color : source_color = vec4(0.93, 0.82, 1.0, 1.0);
// Énergie HDR des veines à pleine chaleur (au-delà de ~1,1 elles nourrissent la lueur)
uniform float vein_energy = 4.0;
// Finesse des veines (plus grand = veines plus fines)
uniform float vein_sharpness = 34.0;
// Chaleur du bloc : 1 à la naissance (veines et pied incandescents), 0 refroidi ; réglée par bloc
instance uniform float glow = 1.0;
instance uniform float seed = 0.0;

varying vec3 v_obj;
varying vec3 v_nrm;

void vertex() {
	v_obj = VERTEX;
	v_nrm = NORMAL;
}

void fragment() {
	// Projection sur le plan dominant de la facette (les pans sont plats : aucune couture dans un pan), en espace
	// objet : la texture suit le bloc quand il bascule et n'est jamais étirée en stries le long d'un pan vertical
	vec3 an = abs(v_nrm);
	vec2 p = an.y > max(an.x, an.z) ? v_obj.xz : (an.x > an.z ? v_obj.zy : v_obj.xy);
	p = p * 1.6 + vec2(seed * 0.37, seed * 0.19);
	float grain = texture(noise_tex, p).r;
	float grain2 = texture(noise_tex, p * 2.7 + 0.5).g;
	vec3 albedo = mix(stone_color.rgb, stone_light.rgb, smoothstep(0.25, 0.85, grain * 0.6 + grain2 * 0.5));
	// Veines : fils fins là où un bruit doux passe à mi-valeur ; plus présentes vers le pied (la Faille monte du sol)
	float n = texture(noise_tex, p * 0.32 + vec2(0.13, 0.71)).r;
	float vein = exp(-pow((n - 0.5) * vein_sharpness, 2.0));
	float foot = 1.0 - smoothstep(0.0, 0.35, UV.y);
	float heat = clamp(glow, 0.0, 1.5);
	float lit = vein * (0.45 + 0.55 * foot) * heat + foot * foot * 0.5 * heat;
	// Liseré : les arêtes qui fuient le regard prennent un fil violet (silhouette lisible sur le sol sombre)
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, 4.0) * (0.2 + 0.5 * heat);
	ALBEDO = albedo;
	ROUGHNESS = mix(0.95, 0.7, grain2);
	SPECULAR = 0.25;
	vec3 vein_rgb = mix(vein_color.rgb, hot_color.rgb, smoothstep(1.2, 1.9, lit * heat));
	EMISSION = vein_rgb * (lit * vein_energy + rim);
}
