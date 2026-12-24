// Matière de près des corps (V5, V12) : le calcul, lu par setup_materials.py (matériau maître) et par apercu.py (rendu hors
// moteur). Écrit dans la partie commune à HLSL et à OSL : pas de float2 ni de float4, pas de composantes groupées (a.xy), pas de
// saturate sur un vecteur. Un nœud Custom ne sait déclarer qu'une struct : setup_materials.py enveloppe ces fonctions dans une.
// Repère : pose de repos du modèle, en cm à l'échelle du jeu, Z vers le haut. Rien ne glisse quand le corps bouge.

float BsSat(float x)
{
	return min(max(x, 0.0), 1.0);
}

// Une coordonnée entière brassée, axe par axe : les huit coins d'une maille n'en demandent que deux
float3 BsBrasse(float3 i)
{
	float3 p = i * 0.3183099 + float3(0.1, 0.1, 0.1);
	return (p - floor(p)) * 17.0;
}

float BsCoin(float a, float b, float c)
{
	float h = a * b * c * (a + b + c);
	return h - floor(h);
}

// Bruit de valeur [0, 1], un motif par unité
float BsNoise(float3 p)
{
	float3 i = floor(p);
	float3 f = p - i;
	float3 u = f * f * (float3(3.0, 3.0, 3.0) - f * 2.0);
	float3 a = BsBrasse(i);
	float3 b = BsBrasse(i + float3(1.0, 1.0, 1.0));
	float bas = lerp(lerp(BsCoin(a.x, a.y, a.z), BsCoin(b.x, a.y, a.z), u.x), lerp(BsCoin(a.x, b.y, a.z), BsCoin(b.x, b.y, a.z), u.x), u.y);
	float haut = lerp(lerp(BsCoin(a.x, a.y, b.z), BsCoin(b.x, a.y, b.z), u.x), lerp(BsCoin(a.x, b.y, b.z), BsCoin(b.x, b.y, b.z), u.x), u.y);
	return lerp(bas, haut, u.z);
}

// Grande échelle : variation qui casse la répétition (Macro), filets qui descendent (Coule), dessus où la poudre se pose
// (Dessus), et part de détail visible à cette distance (Pres ; Pas = cm couverts par un pixel).
void BsBruits(float3 Q, float3 Nr, float Pas, float MacroCm, float CouleCm, out float Macro, out float Coule, out float Dessus, out float Pres)
{
	float3 m = Q / MacroCm;
	Macro = BsSat((0.65 * BsNoise(m) + 0.35 * BsNoise(m * 2.7 + float3(11.3, 11.3, 11.3)) - 0.2) / 0.6);
	float3 s = float3(Q.x, Q.y, Q.z * 0.10) / CouleCm;
	// Un filet naît large et finit mince : la grande échelle déplace son seuil
	float fil = 0.82 * BsNoise(s) + 0.18 * Macro;
	Coule = smoothstep(0.56, 0.70, fil) * BsSat(1.15 - abs(Nr.z));
	Dessus = smoothstep(0.30, 0.85, Nr.z + 0.5 * (Macro - 0.5));
	Pres = 1.0 - smoothstep(0.9, 2.5, Pas);
}

// Deux plans de projection sur trois : ceux que la surface regarde le plus. P1 et P2 = (u, v, axe) en répétitions de planche.
void BsPlans(float3 Q, float3 Nr, float Macro, float Carreau, out float3 P1, out float3 P2, out float W1)
{
	float3 a = float3(abs(Nr.x), abs(Nr.y), abs(Nr.z));
	// Ondulation lente : les motifs se décalent d'un bout à l'autre du corps
	float3 q = Q / Carreau + float3(0.21, 0.47, 0.13) * (Macro - 0.5);
	float3 px = float3(q.y + 0.37, 0.0 - q.z, 0.0);
	float3 py = float3(q.x, 0.61 - q.z, 1.0);
	float3 pz = float3(q.x + 0.19, q.y, 2.0);
	float w1 = a.x;
	float w2 = a.y;
	P1 = px;
	P2 = py;
	if (a.x <= a.y && a.x <= a.z)
	{
		P1 = pz;
		w1 = a.z;
	}
	else if (a.y <= a.z)
	{
		P2 = pz;
		w2 = a.z;
	}
	w1 = w1 * w1 * w1;
	w2 = w2 * w2 * w2;
	w1 = w1 * w1;
	w2 = w2 * w2;
	W1 = w1 / max(w1 + w2, 0.000001);
}

// Pente d'une planche (R, G) ramenée dans le repère du modèle, selon son plan
float3 BsPente(float3 T, float Axe)
{
	float su = T.x * 2.0 - 1.0;
	float sv = T.y * 2.0 - 1.0;
	float3 g = float3(su, sv, 0.0);
	if (Axe < 0.5)
	{
		g = float3(0.0, su, 0.0 - sv);
	}
	else if (Axe < 1.5)
	{
		g = float3(su, 0.0, 0.0 - sv);
	}
	return g;
}

// Emplacement dominant : son poids, fondu à zéro au bord de sa zone
float BsForce(float3 Zone)
{
	return smoothstep(0.5, 0.9, max(Zone.x, max(Zone.y, Zone.z)));
}

// Réglage de l'emplacement dominant parmi A, B, C
float3 BsChoix(float3 Zone, float3 A, float3 B, float3 C)
{
	float3 r = C;
	if (Zone.x >= Zone.y && Zone.x >= Zone.z)
	{
		r = A;
	}
	else if (Zone.y >= Zone.z)
	{
		r = B;
	}
	return r;
}

// Ce qui a changé la matière : mise à nu, crasse, filet, poudre. Use = (usure, arêtes, creux) de l'emplacement.
void BsUsure(float3 Zone, float Courbe, float Ton, float Macro, float Coule, float Dessus, float3 Use, float CouleForce, float PoudreForce,
	out float Nu, out float Crasse, out float Filet, out float Poudre)
{
	float force = BsForce(Zone);
	float arete = BsSat(Courbe * 2.0 - 1.0);
	float creux = BsSat(1.0 - Courbe * 2.0);
	float part = Use.x * (0.55 + 0.9 * Macro) + Use.y * arete * (0.35 + 0.9 * Macro);
	Nu = force * smoothstep(1.0 - part - 0.10, 1.0 - part + 0.06, Ton);
	Crasse = force * BsSat(Use.z * (creux + 0.75 * smoothstep(0.42, 0.12, Ton)));
	Filet = force * CouleForce * Coule * BsSat(0.75 + 0.8 * creux - 0.5 * arete);
	Poudre = force * PoudreForce * Dessus * BsSat(0.85 + 1.1 * (0.5 - Ton) - 0.7 * arete);
}

float3 BsCouleur(float3 Base, float3 Zone, float Ton, float Macro, float Nu, float Crasse, float Filet, float Poudre, float3 Accord, float TonCouleur,
	float MacroForce, float3 NuTeinte, float3 CrasseTeinte, float3 CouleTeinte, float3 PoudreTeinte)
{
	float force = BsForce(Zone);
	// Accord avec la famille de finition : luminosité et saturation de cet emplacement
	float gris = dot(Base, float3(0.2126, 0.7152, 0.0722));
	float3 c = lerp(float3(gris, gris, gris), Base, Accord.y) * Accord.x;
	c = float3(max(c.x, 0.0), max(c.y, 0.0), max(c.z, 0.0));
	c = c * max(1.0 + TonCouleur * (Ton - 0.5) * 2.0, 0.05) * (1.0 + MacroForce * (Macro - 0.5) * 2.0);
	c = lerp(Base, c, force);
	c = lerp(c, NuTeinte * (0.75 + 0.5 * Ton), Nu);
	c = lerp(c, c * CrasseTeinte, Crasse);
	c = lerp(c, c * 0.45 + CouleTeinte * 0.55, Filet);
	return lerp(c, PoudreTeinte * (0.8 + 0.4 * Ton), Poudre);
}

// Rug = (échelle, décalage, effet du ton) de l'emplacement ; NuPbr = (rugosité, métal) du dessous
void BsRugMetal(float Rugosite, float Metal, float3 Zone, float Ton, float Nu, float Crasse, float Filet, float Poudre, float3 Rug, float MetalCible,
	float3 NuPbr, float CouleRug, out float R, out float M)
{
	float force = BsForce(Zone);
	float r = BsSat(Rugosite * Rug.x + Rug.y) - Rug.z * (Ton - 0.5) * 2.0;
	r = lerp(Rugosite, min(max(r, 0.16), 1.0), force);
	r = lerp(r, NuPbr.x + 0.25 * (0.5 - Ton), Nu);
	r = lerp(r, 0.88, 0.8 * Crasse);
	r = lerp(r, CouleRug, Filet);
	R = min(max(lerp(r, 0.93, Poudre), 0.05), 1.0);
	float m = lerp(lerp(Metal, MetalCible, force), NuPbr.y, Nu);
	M = BsSat(m * (1.0 - 0.7 * Crasse) * (1.0 - 0.8 * Filet) * (1.0 - Poudre));
}
