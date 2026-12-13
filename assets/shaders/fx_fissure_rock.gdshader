shader_type spatial;
// Roche des fissures (2026-12-13) : dalles soulevées au bord de la crevasse du Fissureur et éclats de roche des
// gerbes DEBRIS / ROCK (FxBursts). Pierre de l'arène projetée en triplanaire (monde) : les morceaux ont la même
// matière que le sol qu'ils arrachent, sans dépliage UV. Rendu Forward+, 2 lectures de texture par axe.
// Chaleur : face basse et arêtes qui rougeoient (`heat` × INSTANCE_CUSTOM.r pour les dalles, COLOR.a pour les éclats).
render_mode cull_back;

group_uniforms matiere;
uniform sampler2D stone_tex : source_color, filter_linear_mipmap, repeat_enable;
uniform vec3 tint : source_color = vec3(0.42, 0.38, 0.36);
uniform float tex_scale = 1.6;
uniform float roughness_v = 0.9;
group_uniforms chaleur;
uniform vec3 glow : source_color = vec3(1.0, 0.42, 0.08);
uniform float heat = 0.0;
uniform float heat_from_custom = 1.0;
uniform float glow_energy = 2.5;

varying vec3 wpos;
varying vec3 wnrm;
varying float hot_k;
varying float local_h;

void vertex() {
	wpos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wnrm = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
	// Dalles (MultiMesh) : chaleur par instance ; éclats (particules) : alpha de la couleur
	hot_k = heat * mix(COLOR.a, INSTANCE_CUSTOM.r, heat_from_custom);
	local_h = VERTEX.y;
}

void fragment() {
	vec3 b = pow(abs(wnrm), vec3(4.0));
	b /= (b.x + b.y + b.z);
	vec3 s = texture(stone_tex, wpos.zy * tex_scale).rgb * b.x
		+ texture(stone_tex, wpos.xz * tex_scale).rgb * b.y
		+ texture(stone_tex, wpos.xy * tex_scale).rgb * b.z;
	ALBEDO = s * tint;
	ROUGHNESS = roughness_v;
	SPECULAR = 0.3;
	// Lueur : bas de la pièce (côté crevasse) et faces tournées vers le sol
	// Seule la base (quart inférieur, enfoui côté lave) rougeoit : le dessus reste de la pierre sombre
	float low = 1.0 - smoothstep(-0.5, -0.22, local_h);
	float under = clamp(-wnrm.y, 0.0, 1.0);
	EMISSION = glow * hot_k * glow_energy * max(low, under * 0.5);
}
