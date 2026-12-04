// Impact d'un coup du héros (graphismes 2026-11-22) : trois couches dessinées face caméra par un seul shader.
//   mode 0 = éclat en étoile (cœur blanc, rayons fins, halo coloré) ;
//   mode 1 = entaille en croissant (balayage rapide, cœur chauffé à blanc, bord coloré, queue qui se déchire) ;
//   mode 2 = onde de choc (anneau qui s'ouvre, frange brisée par un bruit).
// `life` va de 0 à 1 sur la durée de l'effet ; `spin` tourne le motif dans le plan de l'écran.
// Additif, sans éclairage, sans écriture de profondeur : présentation seulement (ADR-0005).
// Cible : Forward+ et Compatibility (aucune texture lue, ~40 opérations par pixel, panneaux de 1 à 2 m à l'écran).
// `mode` est uniforme pour tout le panneau : le branchement ne diverge pas entre pixels.
// Auteur : Claude (session planifiée), réglages dans assets/data/feedback.json > impact.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, depth_test_disabled;

instance uniform vec4 color : source_color = vec4(0.25, 0.95, 0.85, 1.0);
instance uniform int mode = 0;
instance uniform float life = 0.0;
instance uniform float spin = 0.0;
instance uniform float size = 1.0;
instance uniform float energy = 2.2;
instance uniform float seed = 0.0;
// Part de blanc maximale du cœur de l'éclat : l'ennemi touché garde sa couleur de lecture (rouge, vert…)
instance uniform float white_cap = 0.45;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void vertex() {
	// Panneau face caméra, centré sur l'origine du nœud, tourné de `spin` dans le plan de l'écran
	float c = cos(spin);
	float s = sin(spin);
	vec2 v = mat2(vec2(c, s), vec2(-s, c)) * (VERTEX.xy * size);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0], INV_VIEW_MATRIX[1], INV_VIEW_MATRIX[2], MODEL_MATRIX[3]);
	VERTEX = vec3(v, 0.0);
}

vec4 star(vec2 p) {
	float r = length(p);
	float a = atan(p.y, p.x);
	// Ouverture très rapide puis retrait : l'éclat claque au premier tiers de sa vie
	float grow = smoothstep(0.0, 0.25, life);
	float fade = 1.0 - smoothstep(0.25, 1.0, life);
	float reach = mix(0.35, 1.0, grow);
	float rays = pow(abs(cos(a * 2.0)), 60.0) * (1.0 - smoothstep(0.0, reach, r));
	rays += 0.6 * pow(abs(cos(a * 2.0 + 0.785)), 90.0) * (1.0 - smoothstep(0.0, reach * 0.55, r));
	float core = exp(-r * r * 110.0);
	float halo = exp(-r * r * 14.0) * 0.28;
	float rr = (r - reach * 0.62) * 9.0;
	float ring = exp(-rr * rr) * 0.35 * grow;
	float white = core + rays * 0.7;
	float a_out = (core * 1.3 + rays * 1.2 + halo + ring) * fade;
	vec3 col = mix(color.rgb, vec3(1.0), clamp(white, 0.0, white_cap));
	return vec4(col, a_out * 0.8);
}

vec4 cut(vec2 p) {
	// Croissant : arc d'un cercle de rayon R centré sous le panneau ; x = le long de l'entaille (-1 → 1)
	float R = 1.35;
	vec2 q = p - vec2(0.0, -R + 0.15);
	float d = length(q) - R;
	float x = clamp(p.x, -1.0, 1.0);
	// Balayage : l'entaille se trace de gauche à droite dans le premier dixième de sa vie, puis se déchire par la queue
	float head = 1.0 - smoothstep(life * 10.0 - 1.05, life * 10.0 - 0.9, x);
	float taper = 1.0 - x * x;
	float w = 0.3 * taper * (1.0 - life * 0.4);
	// Corps décalé vers l'intérieur de l'arc (bord tranchant à l'extérieur, comme une lame qui passe)
	float body = 1.0 - smoothstep(w * 0.2, w, abs(d + w * 0.45));
	float core = 1.0 - smoothstep(0.0, w * 0.28, abs(d));
	float n = noise(vec2(x * 7.0 + seed, d * 30.0));
	float tear = smoothstep(life * 1.25 - 0.3, life * 1.25 + 0.02, (x + 1.0) * 0.5 + n * 0.3);
	float gd = d * 4.0;
	float glow = exp(-gd * gd) * 0.3 * taper;
	float m = (body * (0.75 + 0.5 * n) + core * 1.5 + glow) * head * tear;
	vec3 col = mix(color.rgb, vec3(1.0), clamp(core * 1.3 + body * 0.15, 0.0, 1.0));
	return vec4(col, m * (1.0 - life * life));
}

vec4 wave(vec2 p) {
	// Onde brisée : un anneau fin qui s'ouvre, découpé en éclats par un bruit angulaire (pas un cercle plein)
	float r = length(p);
	float a = atan(p.y, p.x);
	float rad = mix(0.25, 0.95, 1.0 - pow(1.0 - life, 3.0));
	float w = mix(0.07, 0.02, life);
	float n = noise(vec2(a * 2.6 + seed, 1.7));
	float shards = smoothstep(0.35, 0.6, n);
	float bt = (r - rad) / w;
	float band = exp(-bt * bt);
	float m = band * shards * (1.0 - life) * 0.9;
	vec3 col = mix(color.rgb, vec3(1.0), band * 0.25);
	return vec4(col, m);
}

void fragment() {
	vec2 p = UV * 2.0 - 1.0;
	vec4 o = mode == 0 ? star(p) : (mode == 1 ? cut(p) : wave(p));
	ALBEDO = o.rgb * energy;
	ALPHA = clamp(o.a * color.a, 0.0, 1.0);
}
