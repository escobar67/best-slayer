shader_type spatial;
// Filament de soin du Soigneur (2026-12-31) : un câble de vapeur claire qui pend de la lanterne au blessé et se tend à
// mesure que le soin arrive ; des gouttes de lumière y coulent VERS le blessé (on lit qui est soigné, et par qui).
// `column` = 1 : la même matière dressée au-dessus de la lanterne, qui se perd vers le haut.
// Posé sur un cylindre unité (y de -0,5 à 0,5), étiré par le nœud de la lanterne (0) à la cible (1).
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec3 tint : source_color = vec3(0.91, 1.0, 0.96);
uniform float power = 0.0;    // 0 = le filament vient d'apparaître, 1 = impulsion
uniform float flow = 0.0;     // avance des gouttes (tours), cumulée par soigneur.gd : TIME × vitesse sauterait quand la vitesse change
uniform float burst = -1.0;   // front lumineux de l'impulsion, de la lanterne (0) au blessé (1) ; < 0 = aucun
uniform float span_m = 4.0;
uniform float sag_m = 0.5;
uniform float column = 0.0;
varying float along;
varying float bead;
varying float front;

void vertex() {
	along = VERTEX.y + 0.5;
	float wave = 0.5 + 0.5 * cos(6.2832 * (along * span_m / 0.9 - flow));
	bead = pow(wave, 10.0) * (1.0 - column);
	front = burst < 0.0 ? 0.0 : exp(-pow((along - burst) * 6.0, 2.0)) * (1.0 - column);
	VERTEX.xz *= (0.5 + 0.35 * power) * (1.0 + 1.3 * bead + 0.7 * front);
	vec4 w = MODEL_MATRIX * vec4(VERTEX, 1.0);
	w.y -= 4.0 * along * (1.0 - along) * sag_m;
	VERTEX = (inverse(MODEL_MATRIX) * w).xyz;
}

void fragment() {
	float core = pow(clamp(abs(dot(normalize(NORMAL), VIEW)), 0.0, 1.0), 1.8);
	float reveal = 1.0 - smoothstep(power * 2.6, power * 2.6 + 0.25, along);   // il pousse depuis la lanterne
	float body = mix(0.28 + 0.3 * power, 0.6 * pow(max(1.0 - along, 0.0), 1.6), column);
	ALBEDO = tint * (0.7 + 0.9 * bead + 1.8 * front);
	ALPHA = clamp(core * (body + bead * 0.75 + front) * mix(reveal, 1.0, column) * smoothstep(0.0, 0.12, power), 0.0, 1.0);
}
