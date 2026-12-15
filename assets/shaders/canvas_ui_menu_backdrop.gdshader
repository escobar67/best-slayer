// Fond d'un menu ouvert en pleine partie (forge v3) : le jeu reste visible, mais flouté, désaturé et assombri,
// avec un bord plus sombre. Le menu se lit sans que le combat derrière lui fasse concurrence.
// Auteur : Claude (fil « HUD et menus »). Cible : Forward+ et Mobile ; 1 lecture de texture (mipmap de l'écran, pas de
// boucle). Le flou passe par le niveau de mipmap plutôt que par deux passes : coût fixe, suffisant derrière un menu.
shader_type canvas_item;

uniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;
uniform float blur_lod = 2.6;     // niveau de mipmap lu : plus haut = plus flou
uniform float desaturate = 0.6;   // 0 = couleurs du jeu, 1 = gris
uniform float brightness = 0.32;  // part de lumière gardée au centre
uniform float vignette = 0.55;    // assombrissement supplémentaire des bords
uniform vec3 tint : source_color = vec3(0.05, 0.045, 0.04);

void fragment() {
	vec3 c = textureLod(screen_tex, SCREEN_UV, blur_lod).rgb;
	float l = dot(c, vec3(0.299, 0.587, 0.114));
	c = mix(c, vec3(l), desaturate);
	vec2 d = (UV - 0.5) * vec2(1.0, 0.8);
	float v = smoothstep(0.18, 0.78, length(d));
	c = c * brightness * (1.0 - vignette * v) + tint * (1.0 - v) * 0.35;
	COLOR = vec4(c, 1.0);
}
