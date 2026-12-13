// Fente des portails (audit AAA 2026-12-09, constat 16, « portails AAA » du 2026-12-10) : couche principale des
// déchirures d'apparition des vagues (shape 0, rouge) et du portail de la Faille (shape 1, violet). Remplace la fente en
// sinus de fx_wave_tear.gdshader et le voile tournant du hub.
//   - Ouverture en deux temps pilotée par `open` (0 → 1) : une fissure incandescente court dans l'air depuis le milieu
//     (0 → 0,45), puis les lèvres se déchirent et s'écartent (0,2 → 1). La fermeture rejoue l'inverse.
//   - Bords irréguliers tirés d'une texture de bruit (fx_noise, deux côtés indépendants), qui frémissent lentement.
//   - Lisière : filet blanc-chaud au ras du bord, couleur saturée autour, braises qui remontent le long du bord ;
//     au-delà de ~1,1 la couleur nourrit la lueur (glow) de l'arène.
//   - Intérieur : vide sombre traversé de filets d'énergie aspirés vers le fond ; vortex tournant pour la Faille
//     (volutes `swirl_tex`) ; éclairs internes (atlas 2×2 `bolt_tex`, une image tirée ~7 fois par seconde, `bolts` = 0
//     en mode photosensible).
//   - `flare` (0 → 1) : éclat bref d'une apparition (lisière et intérieur s'embrasent).
// Le quad tourne autour de l'axe vertical pour faire face à la caméra (jamais vu par la tranche).
// Affichage seulement : le hasard vient du temps du shader et de `seed` (aucun état de partie).
// Coût : 6 à 8 lectures de texture, aucun éclairage, aucune lecture de profondeur. Forward+ et Compatibilité.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

uniform vec4 color : source_color = vec4(0.784, 0.118, 0.18, 1.0);
uniform vec4 void_color : source_color = vec4(0.02, 0.0, 0.012, 1.0);
uniform sampler2D noise_tex : hint_default_black, filter_linear_mipmap, repeat_enable;
uniform sampler2D bolt_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform sampler2D swirl_tex : hint_default_black, filter_linear_mipmap, repeat_disable;
uniform float open = 1.0;
uniform float energy = 1.0;
uniform float flare = 0.0;
// Multiplicateur HDR de la lisière
uniform float glow = 4.0;
// Hauteur de la fente et demi-largeur à pleine ouverture (m)
uniform float length_m = 4.0;
uniform float half_w = 0.5;
// Épaisseur de la lisière et portée du halo (m)
uniform float rim_m = 0.07;
uniform float halo_m = 0.55;
uniform float bolts = 0.8;
// Part de blanc du filet chaud au ras du bord (0 = couleur pure)
uniform float hot_mix = 0.8;
// 0 : déchirure en fuseau ; 1 : vortex ovale (Faille)
uniform int shape = 0;
uniform float seed = 0.0;
// 1 : le quad fait face à la caméra autour de l'axe vertical
uniform float face_camera = 1.0;

varying vec3 lp;

void vertex() {
	lp = VERTEX;
	if (face_camera > 0.5) {
		vec3 c = MODEL_MATRIX[3].xyz;
		vec3 tc = CAMERA_POSITION_WORLD - c;
		tc.y = 0.0;
		tc = length(tc) > 0.001 ? normalize(tc) : vec3(0.0, 0.0, 1.0);
		vec3 up = vec3(0.0, 1.0, 0.0);
		vec3 x = normalize(cross(up, tc));
		float sx = length(MODEL_MATRIX[0].xyz);
		float sy = length(MODEL_MATRIX[1].xyz);
		MODELVIEW_MATRIX = VIEW_MATRIX * mat4(vec4(x * sx, 0.0), vec4(up * sy, 0.0), vec4(tc * sx, 0.0), vec4(c, 1.0));
	}
}

float hash(float n) {
	return fract(sin(n * 12.9898 + seed * 7.13) * 43758.5453);
}

void fragment() {
	float t = TIME;
	vec2 p = lp.xy;
	float ext = smoothstep(0.0, 0.45, open);
	float wid = smoothstep(0.2, 1.0, open);
	float y = p.y / length_m + 0.5;
	float out_m;
	float along;
	vec2 iuv;
	float side_k;
	if (shape == 0) {
		float yc = abs(y - 0.5) * 2.0;
		along = 1.0 - smoothstep(ext - 0.12, ext, yc);
		float n1 = texture(noise_tex, vec2(y * 0.55 + seed, t * 0.03)).r - 0.5;
		float n2 = texture(noise_tex, vec2(y * 1.1 + 0.31 + seed, 0.5 + t * 0.03)).g - 0.5;
		float n3 = texture(noise_tex, vec2(y * 1.1 + 0.77 + seed, 0.2 - t * 0.03)).b - 0.5;
		float n4 = texture(noise_tex, vec2(y * 3.5 + seed, 0.9 + t * 0.05)).a - 0.5;
		float axis = n1 * half_w * 1.1 + sin(y * 9.0 + t * 0.8) * 0.015;
		float sp = pow(max(sin(3.14159 * clamp(y, 0.0, 1.0)), 0.0), 0.7);
		float dx = p.x - axis;
		side_k = dx < 0.0 ? 0.25 : 0.75;
		float rag = (dx < 0.0 ? n2 : n3) * 1.3 + n4 * 0.25;
		float hw = max(half_w * sp * wid * (1.0 + rag), 0.0);
		out_m = abs(dx) - hw;
		iuv = vec2(dx / max(hw, 0.02), y);
	} else {
		float rx = half_w * max(wid, 0.03);
		float ry = length_m * 0.5 * max(ext, 0.02);
		vec2 q = p / vec2(rx, ry);
		float r = length(q);
		float ang = atan(q.y, q.x);
		float n = texture(noise_tex, vec2(cos(ang), sin(ang)) * 0.16 + vec2(seed + t * 0.02, t * 0.015)).r - 0.5;
		float n2 = texture(noise_tex, vec2(cos(ang), sin(ang)) * 0.6 + vec2(0.4 - t * 0.03, seed)).g - 0.5;
		float rr = 1.0 + 0.32 * n + 0.12 * n2;
		out_m = (r - rr) * min(rx, ry);
		along = step(0.001, ext);
		iuv = q / rr;
		side_k = 0.5 + 0.5 * sin(ang);
	}
	float inside = 1.0 - smoothstep(-0.02, 0.012, out_m);
	// --- intérieur : vide sombre et énergie aspirée vers le fond
	vec3 inner;
	if (shape == 0) {
		float f1 = texture(noise_tex, vec2(iuv.x * 0.22 + seed, iuv.y * 1.1 - t * 0.32)).r;
		float f2 = texture(noise_tex, vec2(iuv.x * 0.45 - t * 0.05, iuv.y * 2.4 - t * 0.55)).g;
		float wisp = pow(clamp(f1 * f2 * 2.1, 0.0, 1.0), 3.0);
		float lip = pow(clamp(abs(iuv.x), 0.0, 1.0), 5.0);
		inner = void_color.rgb + color.rgb * glow * (wisp * 0.55 + lip * 0.35);
	} else {
		float r = length(iuv);
		float a = atan(iuv.y, iuv.x);
		float tw = a + 2.4 / (r + 0.25) - t * 1.3;
		vec2 su = vec2(cos(tw), sin(tw)) * min(r, 1.0) * 0.5 + 0.5;
		float sw = texture(swirl_tex, su).r;
		float tw2 = a + 1.4 / (r + 0.3) - t * 0.8 + 2.0;
		float sw2 = texture(swirl_tex, vec2(cos(tw2), sin(tw2)) * min(r, 1.0) * 0.45 + 0.5).r;
		float f = texture(noise_tex, vec2(tw / 6.28318 * 2.0, r * 0.7 - t * 0.35)).r;
		float eye = smoothstep(0.08, 0.6, r);
		inner = void_color.rgb + color.rgb * glow * 0.32 * (sw * 1.1 + sw2 * 0.6 + pow(f, 3.0) * 1.8) * eye
			+ color.rgb * glow * 0.3 * pow(clamp(r, 0.0, 1.0), 4.0);
	}
	// éclairs internes : une image de l'atlas, tirée ~7 fois par seconde, visible une fois sur deux
	float frame = floor(t * 7.0 + seed * 13.0);
	float on = step(0.5, hash(frame)) * bolts;
	float cell = floor(hash(frame + 3.1) * 4.0);
	vec2 cuv = shape == 0 ? vec2(iuv.x * 0.5 + 0.5, (y - 0.5) * 0.9 + 0.5) : iuv * 0.55 + 0.5;
	if (hash(frame + 7.7) > 0.5) {
		cuv.x = 1.0 - cuv.x;
	}
	vec2 cc = vec2(mod(cell, 2.0), floor(cell / 2.0));
	// seuls les filaments vifs de l'image comptent (le nuage autour laverait l'intérieur sombre)
	float bolt = pow(texture(bolt_tex, (clamp(cuv, 0.01, 0.99) + cc) * 0.5).r, 2.5) * on;
	// --- lisière incandescente et halo
	float om = max(out_m, 0.0);
	// langues de lumière qui partent du bord vers l'extérieur (le bruit suit la hauteur ET la distance au bord)
	float flow = texture(noise_tex, vec2(y * 2.2 + side_k + seed, om * 0.9 - t * 0.5)).r;
	float flick = 0.75 + 0.5 * flow;
	float rim = exp(-abs(out_m) / rim_m);
	float hot = exp(-abs(out_m) / (rim_m * 0.35));
	// le halo s'éteint avant le bord du quad (aucun bord droit visible, même pendant un éclat)
	float win = smoothstep(0.0, 0.22, UV.x) * smoothstep(1.0, 0.78, UV.x) * smoothstep(0.0, 0.12, UV.y)
		* smoothstep(1.0, 0.88, UV.y);
	// distance au bord en 2D : au-delà des pointes de la fissure, la hauteur compte aussi (halo arrondi, jamais coupé
	// à l'horizontale)
	float tip = shape == 0 ? max(abs(p.y) - length_m * 0.5 * ext, 0.0) : 0.0;
	float halo = exp(-length(vec2(om, tip)) / halo_m) * (1.0 - inside) * win * step(0.001, ext);
	float pulse = 0.88 + 0.12 * sin(t * 4.1 + y * 5.0);
	float lit = clamp(energy, 0.0, 1.5) * pulse + flare * 1.6;
	vec3 hotc = mix(color.rgb, vec3(1.0, 0.94, 0.88), hot_mix);
	vec3 rimc = mix(color.rgb * 1.15, hotc, hot) * glow * lit * flick;
	vec3 col = inner * (0.6 + 0.4 * lit) + mix(color.rgb, vec3(1.0), 0.35) * glow * 1.2 * bolt * inside;
	col += color.rgb * glow * flare * 0.35 * inside;
	float ends = shape == 0 ? smoothstep(0.0, 0.03, y) * smoothstep(1.0, 0.97, y) : 1.0;
	float rim_a = clamp(rim * (0.55 + 0.6 * flow) + hot, 0.0, 1.0) * along * ends;
	col = mix(col, rimc, rim_a);
	float halo_a = halo * (0.38 + 0.18 * flow) * clamp(lit, 0.0, 1.2);
	col = mix(col, color.rgb * glow * 0.45 * lit, clamp(halo_a * (1.0 - rim_a), 0.0, 1.0));
	float a = max(max(inside * along * ends * 0.97, rim_a), halo_a);
	ALBEDO = col;
	ALPHA = clamp(a * clamp(energy * 2.0 + flare, 0.0, 1.0) * color.a, 0.0, 1.0);
}
