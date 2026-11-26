// Bruits communs du décor du Radôme 12 (2026-11-26) : valeur 3D lissée et fbm, en coordonnées du monde.
float rd_hash3(vec3 p) {
	p = fract(p * 0.3183099 + 0.1);
	p *= 17.0;
	return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float rd_noise(vec3 x) {
	vec3 i = floor(x);
	vec3 f = fract(x);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(rd_hash3(i + vec3(0, 0, 0)), rd_hash3(i + vec3(1, 0, 0)), f.x),
				   mix(rd_hash3(i + vec3(0, 1, 0)), rd_hash3(i + vec3(1, 1, 0)), f.x), f.y),
			   mix(mix(rd_hash3(i + vec3(0, 0, 1)), rd_hash3(i + vec3(1, 0, 1)), f.x),
				   mix(rd_hash3(i + vec3(0, 1, 1)), rd_hash3(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

float rd_fbm(vec3 p) {
	float v = 0.0;
	float a = 0.5;
	for (int i = 0; i < 5; i++) {
		v += a * rd_noise(p);
		p = p * 2.03 + vec3(1.7, 9.2, 3.1);
		a *= 0.5;
	}
	return v;
}

// Échantillonnage triplanaire (textures cuites dans Blender, tools/blender/radome/textures.py) : trois projections
// fondues selon la normale du monde. `tile` = taille d'une tuile en mètres.
// Macro (et non fonction) : un même paramètre de fonction ne peut pas recevoir des textures de réglages différents.
#define rd_tri(t, p, n, tile) (texture(t, (p).zy / (tile)) * rd_triw(n).x + texture(t, (p).xz / (tile)) * rd_triw(n).y + texture(t, (p).xy / (tile)) * rd_triw(n).z)

vec3 rd_triw(vec3 n) {
	vec3 w = pow(abs(n), vec3(4.0));
	return w / (w.x + w.y + w.z);
}
