// Matière de près des corps (V5, V12) : le calcul, lu par setup_materials.py (matériau maître), par apercu.py (rendu hors moteur) et
// par calcul.py (contrôle de la finition obtenue). Écrit dans la partie commune à HLSL, OSL et C++ : pas de float2 ni de float4, pas de
// composantes groupées (a.xy), pas de saturate sur un vecteur. Un nœud Custom ne sait déclarer qu'une struct : setup_materials.py enveloppe
// ces fonctions dans une. Repère : pose de repos du modèle, en cm à l'échelle du jeu, Z vers le haut. Rien ne glisse quand le corps bouge.

float BsSat(float x)
{
	return min(max(x, 0.0), 1.0);
}

// Où lire le bruit (T_BS_Bruit, quatre motifs par carreau) : une seule lecture, en biais pour varier aussi avec la hauteur
float3 BsBruitUV(float3 Q, float MacroCm)
{
	return float3(Q.x + 0.53 * Q.z, Q.y - 0.61 * Q.z, 0.0) / (4.0 * MacroCm);
}

// Part de détail visible à cette distance. Pas = cm couverts par un pixel ; Loin = pas où le grain ne se lit plus
float BsPres(float Pas, float Loin)
{
	return 1.0 - smoothstep(0.4 * Loin, Loin, Pas);
}

// Dessus où la poudre se pose
float BsDessus(float3 Nr, float Macro)
{
	return smoothstep(0.30, 0.85, Nr.z + 0.5 * (Macro - 0.5));
}

// Deux plans de projection sur trois : ceux que la surface regarde le plus. P1 et P2 = (u, v, axe) en répétitions de planche.
void BsPlans(float3 Q, float3 Nr, float Macro, float Carreau, out float3 P1, out float3 P2, out float W1)
{
	float3 a = float3(abs(Nr.x), abs(Nr.y), abs(Nr.z));
	// Ondulation lente : les motifs se décalent d'un bout à l'autre du corps. Plus forte, elle plie les planches (calcul.py > torsion)
	float3 q = Q / Carreau + float3(0.03, 0.06, 0.02) * (Macro - 0.5);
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

// Ennemi ordinaire : un seul plan, celui que la surface regarde le plus ; le bruit rend la limite irrégulière
float3 BsPlan(float3 Q, float3 Nr, float Macro, float Carreau)
{
	float3 q = Q / Carreau;
	float x = abs(Nr.x) + 0.2 * (Macro - 0.5);
	float y = abs(Nr.y);
	float z = abs(Nr.z);
	float3 r = float3(q.x + 0.19, q.y, 2.0);
	if (x > max(y, z))
	{
		r = float3(q.y + 0.37, 0.0 - q.z, 0.0);
	}
	else if (y > z)
	{
		r = float3(q.x, 0.61 - q.z, 1.0);
	}
	return r;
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

// Emplacement dominant : 1 pour lui, 0 pour les deux autres
float3 BsUn(float3 Zone)
{
	float a = step(max(Zone.y, Zone.z), Zone.x);
	float b = (1.0 - a) * step(Zone.z, Zone.y);
	return float3(a, b, 1.0 - a - b);
}

// Réglage de l'emplacement dominant ; Un = BsUn(Zone)
float3 BsChoix(float3 Un, float3 A, float3 B, float3 C)
{
	return A * Un.x + B * Un.y + C * Un.z;
}

// Ce qui a changé la matière : mise à nu, crasse, filet, poudre. Use = (usure, arêtes, creux) de l'emplacement.
// Etat = pièce posée à la main (-1 coulure, 0 rien, +1 métal mis à nu). Vu = part gardée à cette distance. Force = BsForce(Zone).
void BsUsure(float Force, float Courbe, float Ton, float Macro, float Etat, float Dessus, float3 Use, float CouleForce, float PoudreForce, float Vu,
	out float Nu, out float Crasse, out float Filet, out float Poudre)
{
	float force = Force * Vu;
	float arete = BsSat(Courbe * 2.0 - 1.0);
	float creux = BsSat(1.0 - Courbe * 2.0);
	float part = (Use.x + Use.y * arete) * (0.35 + 1.1 * Macro) + 0.75 * max(Etat, 0.0);
	// Sans usure à cet endroit, une écaille de la planche reste peinte : la même tache ne revient pas à chaque carreau
	Nu = force * smoothstep(1.0 - part - 0.10, 1.0 - part + 0.06, Ton) * smoothstep(0.08, 0.30, part);
	Crasse = force * BsSat(Use.z * (creux + 0.75 * smoothstep(0.42, 0.12, Ton)));
	Filet = force * CouleForce * BsSat(0.0 - Etat);
	Poudre = force * PoudreForce * Dessus * BsSat(0.85 + 1.1 * (0.5 - Ton) - 0.7 * arete);
}

// Couleur du dessous : le métal nu de l'emplacement, ou la laque d'une tôle rapportée d'ailleurs (Etat à fond, là où Laque vaut 1)
float3 BsDessous(float3 NuTeinte, float3 LaqueTeinte, float Laque, float Etat)
{
	return lerp(NuTeinte, LaqueTeinte, Laque * step(0.95, Etat));
}

// Accord = (gain, saturation, compensation de l'usure) ; Moyen = clair ou foncé de la pièce (-1 à 1)
float3 BsCouleur(float3 Base, float Force, float Ton, float Macro, float Moyen, float Vu, float Nu, float Crasse, float Filet, float Poudre, float3 Accord,
	float TonCouleur, float MacroForce, float3 NuTeinte, float3 CrasseTeinte, float3 CouleTeinte, float3 PoudreTeinte)
{
	float gris = dot(Base, float3(0.2126, 0.7152, 0.0722));
	float3 c = lerp(float3(gris, gris, gris), Base, Accord.y) * (Accord.x * lerp(1.0, Accord.z, Vu));
	c = float3(max(c.x, 0.0), max(c.y, 0.0), max(c.z, 0.0));
	// Une écaille restée peinte (ton haut, rien de nu) garde la couleur de la peinture
	float grain = min(Ton, 0.62) - 0.5;
	c = c * max(1.0 + (TonCouleur * grain + MacroForce * (Macro - 0.5)) * 2.0 + Moyen, 0.05);
	c = lerp(Base, c, Force);
	c = lerp(c, NuTeinte * (0.75 + 0.5 * Ton), Nu);
	c = lerp(c, c * CrasseTeinte, Crasse);
	c = lerp(c, c * 0.45 + CouleTeinte * 0.55, Filet);
	return lerp(c, PoudreTeinte * (0.8 + 0.4 * Ton), Poudre);
}

// Rug = (échelle, décalage, effet du ton) de l'emplacement ; NuPbr = (rugosité, métal) du dessous. MetalCible < 0 : le métal de la carte reste
void BsRugMetal(float Rugosite, float Metal, float Force, float Ton, float Nu, float Crasse, float Filet, float Poudre, float3 Rug, float MetalCible,
	float3 NuPbr, float CouleRug, out float R, out float M)
{
	float r = BsSat(Rugosite * Rug.x + Rug.y) - Rug.z * (Ton - 0.5) * 2.0;
	r = lerp(Rugosite, min(max(r, 0.16), 1.0), Force);
	r = lerp(r, NuPbr.x + 0.25 * (0.5 - Ton), Nu);
	r = lerp(r, 0.88, 0.8 * Crasse);
	r = lerp(r, CouleRug, Filet);
	R = min(max(lerp(r, 0.93, Poudre), 0.05), 1.0);
	float m = lerp(lerp(Metal, MetalCible, Force * step(0.0, MetalCible)), NuPbr.y, Nu);
	M = BsSat(m * (1.0 - 0.7 * Crasse) * (1.0 - 0.8 * Filet) * (1.0 - Poudre));
}
