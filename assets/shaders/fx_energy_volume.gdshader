// Lame d'énergie EN VOLUME (chantier « attaques AAA », 2026-11-23). Remplace le ruban plat : le maillage est un
// croissant plein à section en lentille (fx_meshes.gd > crescent_volume), donc il garde de l'épaisseur vu de profil,
// de dessus ou de face. Rendu « verre de lumière » : bords tournés vers la caméra transparents, silhouette brillante
// (Fresnel), cœur chauffé à blanc le long du tranchant, matière qui coule vers la tête et se déchire en fin de vie.
// UV.x : 0 = queue → 1 = tête de l'entaille ; UV.y : 0 = tranchant (extérieur) → 1 = dos (intérieur).
// Cible : Forward+ (Compatibility accepté) ; une texture de bruit (2 lectures), additif, sans éclairage.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
group_uniforms couleur;
// Rampe : fond (bords, fin de vie) → corps → cœur (tranchant, tête)
uniform vec4 deep_color : source_color = vec4(0.02, 0.32, 0.55, 1.0);
uniform vec4 body_color : source_color = vec4(0.2, 0.92, 0.86, 1.0);
uniform vec4 core_color : source_color = vec4(0.9, 1.0, 1.0, 1.0);
// Énergie HDR du corps et du cœur (au-delà de ~1,1 la couleur nourrit la lueur de l'arène)
uniform float energy = 1.8;
uniform float core_energy = 4.0;
group_uniforms animation;
uniform float life = 0.0;
// Part de la vie pendant laquelle la tête parcourt l'arc (le geste de la lame)
uniform float sweep_part = 0.3;
uniform float seed = 0.0;
// Force de la silhouette (Fresnel) et de l'érosion de la queue
uniform float rim_power = 2.2;
uniform float erosion = 1.0;

varying float v_side;

void vertex() {
	// COLOR.r porte la position dans l'épaisseur (0 au plan médian, 1 au bord de la lentille) posée par le maillage
	v_side = COLOR.r;
}

void fragment() {
	float x = UV.x;
	float y = UV.y;
	float head = clamp(life / sweep_part, 0.0, 1.0) * 1.1;
	// Seule la partie déjà parcourue par la lame existe ; front légèrement flou
	float behind = 1.0 - smoothstep(head - 0.05, head + 0.01, x);
	float fresh = smoothstep(head - 0.7, head, x);
	// Matière qui coule vers la tête (filets de B) et grain qui bouillonne (R)
	vec2 flow_uv = vec2(x * 1.6 - life * 2.4 + seed, y * 0.55 + seed * 0.37);
	float streak = texture(noise_tex, flow_uv).b;
	float cloud = texture(noise_tex, vec2(x * 2.3 + seed * 0.71, y * 1.1 - life * 1.3)).r;
	// Érosion : la queue se déchire en lambeaux, le seuil remonte vers la tête avec la vie
	float tear = smoothstep(life * 1.25 - 0.45, life * 1.25 - 0.18, x + (cloud - 0.5) * 0.5 * erosion);
	// Silhouette : brille là où la surface fuit le regard
	float facing = abs(dot(normalize(NORMAL), normalize(VIEW)));
	float rim = pow(1.0 - facing, rim_power);
	// Tranchant : bande blanche nette sur le bord extérieur ; corps plein qui s'éteint vers le dos
	float edge = exp(-y * y * 90.0);
	float body = pow(1.0 - y, 0.9) * (0.7 + 0.5 * streak) * smoothstep(1.0, 0.82, y);
	float heat = clamp(edge * 1.3 + fresh * 0.35 * body + rim * 0.25, 0.0, 1.0);
	vec3 col = mix(deep_color.rgb, body_color.rgb, smoothstep(0.0, 0.35, heat + body * 0.4));
	col = mix(col, core_color.rgb, smoothstep(0.6, 1.0, heat));
	float a = (edge * 1.5 + body * 0.85 + rim * 0.55) * (0.45 + 0.55 * fresh);
	a *= behind * tear * (1.0 - life * life);
	// Le cœur de la lentille reste un peu moins dense que ses bords : lecture de volume
	a *= mix(0.7, 1.0, v_side);
	ALBEDO = col * mix(energy, core_energy, smoothstep(0.55, 1.0, heat));
	ALPHA = clamp(a, 0.0, 1.0);
}
