// Rallonge d'énergie de l'épée du Fantassin (2026-11-14) : une lame de lumière fine prolonge la lame d'acier avec la
// même silhouette (largeur de la lame là où sa pointe commence, effilée jusqu'au nouveau bout). Cœur clair, bords
// doux, filets qui filent vers la pointe ; fondu d'entrée sur la partie qui recouvre la pointe d'acier, pour qu'on ne
// voie pas de marche d'épaisseur entre l'acier et l'énergie. Additif, sans éclairage : présentation seulement.
// Maillage attendu : rubans croisés, UV.x en travers (0..1), UV.y de la base (0) au bout (1).
// Rendu : Compatibility et Forward+ ; coût : aucune texture, quelques smoothstep sur 4 triangles.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.22, 0.72, 1.0, 1.0);
uniform vec4 core : source_color = vec4(0.9, 0.99, 1.0, 1.0);
// Niveau courant (WeaponAura.pulse le fait monter sur un coup puis revenir au repos).
uniform float intensity = 1.0;
uniform float energy = 1.6;
// Part de la longueur, depuis la base, posée sur la pointe d'acier : l'énergie y apparaît en fondu.
uniform float overlap = 0.4;
// Filets : nombre de bandes sur la longueur et vitesse de défilement vers le bout.
uniform float density = 7.0;
uniform float speed = 2.6;

// Décalage en travers du bout par rapport à la base, en largeurs de lame : la rallonge penche vers une pointe en biseau
// (0 pour une lame symétrique).
uniform float lean = 0.0;

void vertex() {
	VERTEX.x += lean * UV.y;
}

void fragment() {
	float v = clamp(UV.y, 0.0, 1.0);
	// demi-largeur de la silhouette à cette hauteur : pleine à la base, nulle au bout
	float half_width = max(1.0 - v, 0.0001);
	float d = abs(UV.x - 0.5) * 2.0 / half_width;
	float body = 1.0 - smoothstep(0.45, 1.0, d);
	float heart = 1.0 - smoothstep(0.0, 0.3, d);
	float streak = 0.5 + 0.5 * sin((v * density - TIME * speed) * 6.2831853);
	float emerge = smoothstep(0.0, overlap, v);
	float a = (body * 0.4 + heart * 0.75) * (0.7 + 0.3 * streak) * emerge * intensity;
	ALBEDO = mix(color.rgb, core.rgb, clamp(heart * 0.85 + streak * 0.15, 0.0, 1.0)) * energy;
	ALPHA = clamp(a * color.a, 0.0, 1.0);
}
