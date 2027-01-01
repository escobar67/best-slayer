// Portails de Best Slayer : source unique, lue par setup_portal_materials.py (Unreal) et par l'aperçu cloud (WebGL).
// Écrite dans la partie commune à HLSL et GLSL : pas de tableau, pas de conversion implicite d'entier.
// TEX(t, uv) lit une texture sans dérivée, TEXL(t, uv, n) à la réduction n. Réglages communs, posés avant l'appel : Calme (1 : photosensible), Pixel (taille
// d'un pixel à 1 m, en m), Grain (tirage de 0 à 1 par pixel et par image), Vu (part visible d'une plaie, du pied à la pointe). Repère du portail en mètres : x à droite, y vers le haut, z vers l'autre côté.

float H1(float n) { return frac(sin(n * 127.1 + 3.7) * 43758.5453); }
float2 Turn2(float2 p, float a) { float c = cos(a); float s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }

// Bruit de valeur 3D : G de la planche est R décalé d'une tranche, une seule lecture suffit
float N3(float3 x)
{
	float3 i = floor(x);
	float3 f = x - i;
	f = f * f * (3.0 - 2.0 * f);
	float2 uv = i.xy + float2(37.0, 17.0) * i.z + f.xy;
	float2 rg = TEX(Bruit, (uv + 0.5) / 256.0).xy;
	return lerp(rg.x, rg.y, f.z);
}
float Fbm(float3 p)
{
	float v = 0.5 * N3(p);
	p = p * 2.03 + float3(1.7, 9.2, 3.1); v += 0.25 * N3(p);
	p = p * 2.01 + float3(8.3, 2.8, 5.7); v += 0.125 * N3(p);
	p = p * 2.02 + float3(2.1, 6.3, 1.9); v += 0.0625 * N3(p);
	return v / 0.9375;
}

// Bruit cassé (interpolé en ligne droite) : les coudes d'un éclair
float Kink(float x, float s)
{
	float i = floor(x);
	return lerp(H1(i + s * 57.3), H1(i + 1.0 + s * 57.3), x - i) * 2.0 - 1.0;
}
float Bolt1(float x, float s)
{
	return 0.50 * Kink(x, s) + 0.27 * Kink(x * 2.3 + 4.1, s + 1.0) + 0.15 * Kink(x * 5.1 + 1.3, s + 2.0) + 0.08 * Kink(x * 11.7 + 7.7, s + 3.0);
}
// Énergie d'un filament à la distance d, demi-largeur w : cœur net, gaine qui s'éteint vite
float Wire(float d, float w) { float k = w / (abs(d) + w); return k * k; }
// De loin, un fil ne passe jamais sous le pixel : il s'élargit au lieu de disparaître
float Fil(float w, float loin) { return max(w, 0.45 * Pixel * loin); }
// Vie d'un éclair : il claque puis meurt ; option photosensible : il monte et redescend doucement
float Vie(float life, float vite) { return lerp(exp(-life * vite), 0.35 * sin(3.1416 * life), Calme); }
float Tremble(float n) { return lerp(0.55 + 0.45 * H1(n), 0.8, Calme); }

// --------------------------------------------------------------------------------------------- Porte de l'Arène
// Rayon de la brèche selon l'angle, sans couture : le bruit est lu sur un cercle
float Gap(float2 dir, float T)
{
	float slow = N3(float3(dir * 1.9 + 7.0, T * 0.13)) - 0.5;
	float mid = N3(float3(dir * 5.3 + 3.0, T * 0.31)) - 0.5;
	float fin = abs(N3(float3(dir * 9.0 + 5.0, T * 0.23)) - 0.5);
	// Cinq fêlures filent vers les pierres : l'air est brisé, l'ouverture n'est jamais ronde
	float eclat = 0.0;
	for (int i = 0; i < 5; i++)
	{
		float id = float(i);
		float ang = id * 1.2566 + 0.9 * H1(id + 3.0) + 0.05 * sin(T * 0.5 + id * 2.0);
		float ec = length(dir - float2(cos(ang), sin(ang)));
		eclat = max(eclat, (0.16 + 0.16 * H1(id + 11.0)) * saturate(1.0 - ec / (0.16 + 0.14 * H1(id + 17.0))));
	}
	return 0.74 + 0.34 * slow + 0.16 * mid - 0.12 * fin + eclat;
}
// Un brin qui court le long de la brèche
float Strand(float2 dir, float r, float R, float biais, float T, float seed, float spread, float w)
{
	// Chaque brin saute vers un nouveau tracé, puis s'éteint : deux tracés se relaient
	float beat = T * (2.1 + H1(seed)) + H1(seed + 9.0);
	float life = frac(beat);
	float path = floor(beat) * 3.7 + seed * 11.0;
	float2 tour = Turn2(dir, seed * 2.3); // chacun se referme à un autre endroit
	float a = atan2(tour.y, tour.x) * 2.5465; // 16 coudes par tour
	float wrap = smoothstep(7.2, 8.0, abs(a)); // la couture se referme sur le rayon commun
	float d0 = Bolt1(a + 20.0, path) * (1.0 - wrap);
	float d1 = Bolt1(a + 20.04, path) * (1.0 - wrap);
	float slope = ((d1 - d0) / 0.04 * spread * 2.5465 + biais) / max(r, 0.2);
	float d = (r - R - spread * d0) / sqrt(1.0 + min(slope * slope, 6.0));
	// Des arcs séparés, jamais une couronne fermée
	float lit = smoothstep(0.40, 0.66, N3(float3(dir * 1.9 + seed * 3.1, T * 0.9 + seed)));
	return Wire(d, w) * lit * lit * (0.25 + 0.75 * lerp((1.0 - life) * (1.0 - life), sin(3.1416 * life), Calme));
}

float4 PorteArene(float2 p, float2 demi, float3 oeil, float T, float3 teinte)
{
	float2 q = p / demi;
	float r = length(q);
	float2 dir = q / max(r, 0.001);
	float3 ray = float3(p, 0.0) - oeil;
	float2 glisse = ray.xy / max(ray.z, 0.05); // déplacement par mètre de profondeur
	float3 pale = lerp(teinte, float3(1.0, 1.0, 1.0), 0.55);
	float R = Gap(dir, T);
	float biais = (Gap(normalize(dir + float2(-dir.y, dir.x) * 0.02), T) - R) / 0.02; // pente de la brèche le long du tour
	float bord = r - R; // négatif : on voit l'arène

	// 1. L'arène qui attend, vraiment derrière : elle glisse quand on marche, l'air la tord près de la brèche
	float fond = min(15.0, oeil.z * -0.5);
	float pres = saturate(exp(bord * 9.0 / sqrt(1.0 + min(biais * biais, 1.5)))) * smoothstep(0.20, 0.60, r);
	float2 onde = float2(N3(float3(p * 2.6, T * 1.1)), N3(float3(p * 2.6 + 9.0, T * 1.1))) - 0.5;
	float2 recul = glisse * fond * float2(1.0, 0.45) + float2(1.1, -0.5); // le foyer de l'arène au milieu de la brèche
	float2 vue = (p + recul + onde * (0.03 + 0.55 * pres * pres) + dir * pres * pres * 0.25) / float2(25.5, 10.6);
	float2 uv = float2(0.42 + vue.x, 0.55 - vue.y);
	float flou = log2(max(Pixel * -oeil.z * 80.0, 1.0)); // 80 texels par mètre : lue floue de loin, elle ne scintille pas
	float3 loin;
	float2 ecart = dir * (0.0002 + 0.0005 * pres * pres); // l'air cassé sépare un peu les couleurs
	loin.x = TEXL(Arene, saturate(uv + ecart), flou).x;
	loin.y = TEXL(Arene, saturate(uv), flou).y;
	loin.z = TEXL(Arene, saturate(uv - ecart), flou).z;
	loin = loin * loin * (0.35 + 0.65 * loin) * 1.35;
	// La nuit du parvis l'étalonne : chauds retenus, blancs plafonnés, ombres bleues
	float gris = dot(loin, float3(0.3, 0.55, 0.15));
	float feu = smoothstep(0.10, 0.45, loin.x - loin.z); // seul le foyer garde sa chaleur
	loin = lerp(float3(gris, gris, gris) * float3(0.50, 0.74, 1.10), loin * 1.25, 0.25 + 0.75 * feu);
	loin = loin * 1.15 / (1.0 + 1.3 * max(max(loin.x, loin.y), loin.z)); // rien n'y brille plus que la foudre
	// L'épaisseur de la brèche la met dans l'ombre : sombre contre les lèvres, claire au fond
	loin = loin * lerp(0.08, 1.0, smoothstep(0.04, 0.44, -bord)) * (1.0 - 0.2 * smoothstep(0.0, -0.8, q.y));
	// Brume de distance, éclairée par la brèche
	float brume = Fbm(float3(p * 0.55 + glisse * fond * 0.5 + float2(T * 0.06, 0.0), T * 0.07));
	// Deux nappes à 3 m et 8 m glissent à des vitesses différentes : la salle a des plans
	float nappe = smoothstep(0.42, 0.72, Fbm(float3(p * 0.8 + glisse * 3.0 + float2(T * 0.10, 0.0), T * 0.09 + 3.0)));
	float nappe2 = smoothstep(0.40, 0.75, Fbm(float3(p * 0.6 + glisse * 8.0 - float2(T * 0.07, 0.0), T * 0.06 + 8.0))) * smoothstep(0.35, -0.5, q.y);
	float3 bleu = float3(0.10, 0.17, 0.26);
	loin = lerp(loin, bleu * 0.30, 0.30 * nappe2);
	loin = lerp(loin, bleu * 0.55 + teinte * 0.05, 0.16 * nappe * smoothstep(0.6, -0.3, q.y));
	loin = loin * (1.0 - 0.35 * pres) + lerp(teinte, pale, 0.3) * (0.015 + 0.10 * pres * pres) * brume;

	// 2. La paroi d'orage : un vrai volume, creusé autour de la brèche, éclairé par elle et par ses éclairs
	float3 chaud = TEXL(Arene, float2(0.40, 0.60), 6.0).xyz + TEXL(Arene, float2(0.50, 0.50), 6.0).xyz + TEXL(Arene, float2(0.37, 0.72), 6.0).xyz;
	chaud = chaud * chaud * 0.11;
	float3 lueur = float3(0.0, 0.0, 0.0);
	float reste = 1.0;
	float pas = oeil.z < -16.0 ? 14.0 : 28.0; // la moitié suffit de loin
	float foudre = pow(H1(floor(T * 3.0)), 6.0) * exp(-frac(T * 3.0) * 5.0) * (1.0 - Calme);
	float2 ou = float2(H1(floor(T * 3.0) + 5.0), H1(floor(T * 3.0) + 8.0)) * 1.6 - 0.8;
	for (int i = 0; i < 28; i++)
	{
		if (float(i) >= pas || reste < 0.02) { break; }
		float z = (float(i) + Grain) * 2.94 / pas;
		float3 s = float3(p + glisse * z, z);
		float2 sq = s.xy / demi;
		float sr = length(sq);
		float2 sd = sq / max(sr, 0.001);
		// Les nuées fuient la brèche vers les pierres : aucun enroulement
		float3 c = float3(s.xy * 0.95 - sd * T * 0.22, z * 1.1 + T * 0.10);
		float creux = sr - R + 0.06 * z;
		if (creux < -0.10) { continue; } // la brèche elle-même est vide
		float warp = N3(c * 1.3 + 4.0);
		float n = Fbm(c + warp * 1.1);
		float dens = smoothstep(0.50, 0.60, n + 0.22 * saturate(creux * 2.2) - 0.05) * smoothstep(-0.10, 0.10, creux);
		if (dens > 0.004)
		{
			// Ombre propre : la matière entre ce point et la brèche
			float n2 = Fbm(c + warp * 1.1 - float3(sd * 0.30, 0.0));
			float jour = exp(-5.0 * max(n2 - 0.36, 0.0)) * saturate(0.12 + 6.5 * (n - n2));
			float source = exp(-max(creux, 0.0) * 4.6);
			float3 recu = (lerp(teinte, pale, 0.12) * 1.15 + chaud * 1.5) * source * jour
				+ (float3(0.030, 0.045, 0.075) + teinte * 0.03) * n * saturate(0.3 + 4.0 * (n - n2)) + pale * foudre * 0.9 * exp(-5.0 * length(sq - ou)) * jour;
			float pris = 1.0 - exp(-dens * 30.8 / pas);
			lueur += reste * pris * recu;
			reste *= 1.0 - pris;
		}
	}
	float3 couleur = lueur + reste * lerp(loin, teinte * 0.006, smoothstep(0.0, 0.25, bord));

	// 3. Les brins : une dizaine de fils de foudre très fins, à des profondeurs différentes
	float fin = Pixel * -oeil.z * 0.45 / min(demi.x, demi.y);
	float fils = 0.0;
	fils += 2.10 * Strand(dir, r, R, biais, T, 1.0, 0.055, max(0.0055, 2.5 * fin));
	fils += 1.00 * Strand(dir, r, R + 0.012, biais, T, 2.0, 0.090, max(0.0030, 1.8 * fin));
	fils += 0.90 * Strand(dir, r, R - 0.010, biais, T, 3.0, 0.075, max(0.0026, 1.6 * fin));
	fils += 0.60 * Strand(dir, r, R + 0.050, biais, T, 4.0, 0.150, 0.0020);
	fils += 0.60 * Strand(dir, r, R + 0.100, biais, T, 5.0, 0.190, 0.0018);
	fils += 0.45 * Strand(dir, r, R - 0.045, biais, T, 6.0, 0.120, 0.0016);
	float gaine = exp(-abs(bord) / sqrt(1.0 + min(biais * biais, 1.5)) * 17.0) * (0.35 + 0.9 * N3(float3(dir * 4.0, T * 1.7)));
	fils *= exp(-max(abs(bord) - 0.14, 0.0) * 14.0); // la traîne d'un fil raide s'arrête avant de rayer la vue
	float3 froid = teinte * float3(0.45, 0.85, 1.35); // le blanc reste au cœur du trait, sa gaine est bleue
	couleur += lerp(froid, pale, saturate(fils * 1.6)) * fils * 5.0 + froid * gaine * 0.55;

	// 4. Décharges vers les claveaux
	for (int k = 0; k < 4; k++)
	{
		float id = float(k);
		float beat = T * (0.55 + 0.3 * H1(id + 20.0)) + H1(id + 31.0);
		float life = frac(beat);
		float path = floor(beat) * 5.3 + id * 17.0;
		float ang = H1(path) * 6.2832;
		float2 axe = float2(cos(ang), sin(ang));
		float le = dot(q, axe);
		float la = dot(q, float2(-axe.y, axe.x));
		float t = saturate((le - 0.62) / 0.38);
		float ligne = 0.13 * Bolt1(le * 7.0, path) * sin(3.1416 * saturate(t * 0.9 + 0.1));
		float sl = (0.13 * Bolt1(le * 7.0 + 0.1, path) - 0.13 * Bolt1(le * 7.0, path)) / (0.1 / 7.0);
		float force = Vie(life, 9.0) * Tremble(floor(T * 24.0) + id);
		couleur += pale * 11.0 * force * Wire((la - ligne) / sqrt(1.0 + sl * sl), 0.0032) * step(0.58, le) * smoothstep(1.02, 0.97, r);
	}

	// 5. Étincelles arrachées à la brèche, entre l'œil et l'arène
	for (int m = 0; m < 3; m++)
	{
		float layer = float(m);
		float2 g = (p - glisse * (0.4 + 0.5 * layer)) * (2.6 + 1.3 * layer) + float2(0.25 * sin(T * 0.7 + layer), -T * (0.35 + 0.15 * layer));
		float2 cell = floor(g);
		float h = H1(cell.x + cell.y * 31.0 + layer * 71.0);
		float2 c = frac(g) - 0.5 - 0.35 * float2(sin(h * 40.0 + T), cos(h * 70.0 + T * 1.3));
		float dot1 = 1.0 - smoothstep(0.0, 0.016 + 0.02 * frac(h * 91.0), length(float2(c.x + 0.25 * c.y * sin(h * 50.0), c.y * 0.16))); // filée par sa vitesse
		couleur += lerp(pale, float3(1.0, 0.55, 0.25), step(0.6, frac(h * 7.0))) * dot1 * step(0.91, h) * 4.0 * exp(-abs(bord) * 2.5);
	}
	// L'orage s'effiloche contre la pierre : jamais un disque découpé
	float effile = 0.95 + 0.62 * (Fbm(float3(dir * 3.4 + 2.0, T * 0.21 + r * 1.5)) - 0.5);
	float dans = smoothstep(min(effile + 0.06, 1.04), min(effile - 0.16, 0.90), r);
	return float4(couleur * dans, dans);
}

// Ce que la Porte laisse sortir, sur un plan devant les pierres : lueur, nuées qui débordent sur l'anneau (elles cassent le
// rond de l'ouverture) et brume qui coule sur les marches. Lumière déjà multipliée, puis couverture.
float4 PorteSouffle(float2 p, float2 demi, float T, float3 teinte)
{
	float2 q = p / demi;
	float r = length(q);
	float n = Fbm(float3(p * 0.55 - q / max(r, 0.3) * T * 0.35, T * 0.16));
	float halo = exp(-max(r - 0.75, 0.0) * 3.4) * smoothstep(0.86, 1.06, r) * (0.25 + 1.3 * smoothstep(0.35, 0.7, n));
	// La brume tombe du seuil, s'étale et s'accroche
	float bas = saturate((-q.y - 0.80) * 2.2) * exp(-max(-q.y - 1.15, 0.0) * 2.6) * exp(-q.x * q.x * 0.9);
	float m = Fbm(float3(p.x * 0.8, p.y * 1.5 + T * 0.45, T * 0.2 + 6.0));
	float brume = bas * smoothstep(0.38, 0.72, m);
	float2 dir = q / max(r, 0.3);
	float3 c = float3(p * 0.85 - dir * T * 0.20, T * 0.12 + 4.0);
	float v = Fbm(c + N3(c * 1.3) * 1.1);
	float v2 = Fbm(c + N3(c * 1.3) * 1.1 - float3(dir * 0.3, 0.0));
	float large = r < 1.0 ? 0.085 : 0.17; // elles mordent peu sur l'ouverture, plus loin sur la pierre
	float nuee = exp(-(r - 1.0) * (r - 1.0) / (large * large)) * smoothstep(0.44, 0.60, v + 0.10 * (0.5 - abs(q.y)));
	float3 clair = lerp(teinte, float3(0.34, 0.40, 0.56), 0.75) * (0.05 + 0.55 * saturate(0.15 + 6.0 * (v - v2)) * exp(-max(r - 0.86, 0.0) * 6.0));
	float couvre = (r < 1.0 ? 0.70 : 0.42) * nuee; // la pierre reste nette sous les nuées
	return float4(lerp(teinte, float3(1.0, 1.0, 1.0), 0.25) * (0.11 * halo + 0.16 * brume) + clair * couvre, couvre);
}

// --------------------------------------------------------------------------------- Portes des vagues et Faille
// Galbe propre à chaque plaie : ventre plus ou moins haut, plus ou moins fendu
float Corps(float h, float graine)
{
	return pow(max(sin(3.1416 * pow(saturate(h), 0.60 + 0.45 * H1(graine + 2.0))), 0.0), 0.75 + 0.5 * H1(graine + 6.0));
}
// Un flanc s'ouvre plus que l'autre, et change de côté en montant : jamais un losange
float Flanc(float h, float cote, float graine) { return 1.0 + 0.45 * cote * sin(h * 5.2 + 6.2832 * H1(graine + 23.0)); }
// Axe (x) et demi-largeur (y) de la plaie à la hauteur h (0 au pied, 1 à la pointe)
float2 Plaie(float h, float cote, float graine, float T)
{
	float corps = Corps(h, graine);
	float axe = (0.42 * Bolt1(h * 4.3, graine) + 0.46 * Kink(h * 2.6, graine + 31.0)) * smoothstep(0.0, 0.2, h) * smoothstep(1.0, 0.8, h) + 0.05 * sin(h * 5.0 + T * 0.9);
	float dents = 0.68 + 0.52 * Bolt1(h * 6.1, graine + 13.0 + cote * 7.0) + 0.13 * (N3(float3(h * 7.0, cote * 9.0 + graine, T * 1.3)) - 0.5);
	return float2(axe, corps * dents * Flanc(h, cote, graine));
}
// Distance signée à la lèvre du côté de p (positive dehors) : x corrigée de la pente (traits), y brute (lueurs, sans stries)
float2 Levre(float2 p, float haut, float large, float ouvert, float graine, float T)
{
	float h = p.y / haut;
	float axe = Plaie(h, 0.0, graine, T).x;
	float cote = p.x > axe ? 1.0 : -1.0;
	float2 a = Plaie(h, cote, graine, T);
	float2 b = Plaie(h + 0.008, cote, graine, T);
	float la = a.x * cote + a.y * large * ouvert;
	float lb = b.x * cote + b.y * large * ouvert;
	float pente = (lb - la) / (0.008 * haut);
	float brut = p.x * cote - la;
	float bout = max(max(p.y - haut, -p.y), 0.0);
	float2 d = float2(brut / sqrt(1.0 + min(pente * pente, 5.0)), brut); // pente bornée : un cran presque plat ne traîne pas de strie
	return bout > 0.0 ? float2(length(float2(max(d.x, 0.0), bout)), length(float2(max(d.y, 0.0), bout))) : d;
}
float Doux(float x, float s) { float i = floor(x); float f = x - i; return lerp(H1(i + s * 57.3), H1(i + 1.0 + s * 57.3), f * f * (3.0 - 2.0 * f)) * 2.0 - 1.0; }
// La même plaie, dents arrondies et sans couture au milieu : lueurs et nuées la suivent sans stries
float LevreDouce(float2 p, float haut, float large, float ouvert, float graine)
{
	float h = saturate(p.y / haut);
	float axe = (0.21 * Doux(h * 4.3, graine) + 0.46 * Doux(h * 2.6, graine + 31.0)) * smoothstep(0.0, 0.2, h) * smoothstep(1.0, 0.8, h);
	float corps = Corps(h, graine);
	float dents = 0.68 + 0.24 * lerp(Doux(h * 6.1, graine + 6.0), Doux(h * 6.1, graine + 20.0), smoothstep(-0.3, 0.3, p.x - axe));
	float melange = smoothstep(-0.3, 0.3, p.x - axe) * 2.0 - 1.0;
	float d = abs(p.x - axe) - dents * corps * Flanc(h, melange, graine) * large * ouvert;
	float bout = max(p.y - haut, -p.y);
	return bout > 0.0 ? length(float2(max(d, 0.0), bout)) : d;
}
float BrinPlaie(float2 p, float d, float haut, float T, float id, float ecart, float w, float cote)
{
	float beat = T * (2.6 + H1(id)) + H1(id + cote * 3.0);
	float life = frac(beat);
	float path = floor(beat) * 3.1 + id * 13.0 + cote * 5.0;
	float y = p.y * 2.6;
	float d0 = Bolt1(y, path);
	float d1 = Bolt1(y + 0.06, path);
	float pente = (d1 - d0) / 0.06 * ecart * 2.6;
	float lit = smoothstep(0.34, 0.62, N3(float3(p.y * 1.5 + id * 5.0, T * 1.2, cote * 4.0 + id)));
	w *= 0.45 + 1.5 * N3(float3(p.y * 2.3 + id * 9.0, T * 0.8 + 4.0, cote * 6.0)); // le courant enfle et s'étrangle
	return Wire((d - ecart * d0) / sqrt(1.0 + min(pente * pente, 5.0)), w) * lit * (0.3 + 0.7 * lerp((1.0 - life) * (1.0 - life), sin(3.1416 * life), Calme)) * smoothstep(-0.05, 0.1, p.y) * smoothstep(haut + 0.05, haut - 0.15, p.y);
}

// p : x autour de l'axe, y depuis le sol (m). oeil : même repère, z négatif. ouvert : 0 fêlure, 1 ouverte. elan : souffle d'une sortie
float4 Dechirure(float2 p, float3 oeil, float T, float3 teinte, float haut, float large, float ouvert, float elan, float graine)
{
	float3 ray = float3(p, 0.0) - oeil;
	float2 glisse = ray.xy / max(ray.z, 0.05);
	float3 pale = lerp(teinte, float3(1.0, 1.0, 1.0), 0.50);
	// Le fond : le rouge tire vers la forge ; derrière le violet, une clarté lilas, presque blanche
	float3 braise = teinte.z > teinte.x ? lerp(teinte, float3(0.85, 0.72, 1.0), 0.45) * 0.55 : lerp(teinte, float3(1.0, 0.35, 0.12), 0.20);
	// Une sortie écarte les lèvres d'une onde qui monte du sol vers la pointe
	float onde = p.y / haut - 0.25 - 0.7 * (1.0 - elan);
	float ample = ouvert * (1.0 + elan * (0.14 + 0.42 * exp(-onde * onde * 22.0)));
	float loin = -oeil.z;
	float2 dd = Levre(p, haut, large, ample, graine, T);
	float d = dd.x;
	float cote = p.x > Plaie(p.y / haut, 0.0, graine, T).x ? 1.0 : -1.0;
	float dedans = smoothstep(0.012, -0.012, d) * saturate(ouvert * 6.0);
	float3 couleur = float3(0.0, 0.0, 0.0);

	// 1. Le gouffre : des murs de nuées qui s'enfoncent, rougis par les lèvres, avec un brasier loin derrière
	if (dedans > 0.001)
	{
		float reste = 1.0;
		float3 lueur = float3(0.0, 0.0, 0.0);
		float pas = loin > 14.0 ? 12.0 : 24.0; // la moitié suffit de loin
		for (int i = 0; i < 24; i++)
		{
			if (float(i) >= pas || reste < 0.02) { break; }
			float z = (float(i) + Grain) * 3.6 / pas;
			float2 s = p + glisse * z;
			float creux = -LevreDouce(s, haut, large * (1.0 + 0.10 * z), ample, graine); // recul par rapport aux lèvres
			// Les nuées sont aspirées vers le fond, puis recrachées quand un monstre sort
			float3 c = float3(s.x * 1.25, s.y * 0.95 - T * 0.30, z * 1.2 + T * (0.55 - 1.6 * elan) + graine);
			float warp = N3(c * 1.4 + 3.0);
			float n = Fbm(c + warp * 0.85);
			float mur = saturate(1.0 - creux * 1.5 / (0.25 + 0.22 * z));
			float dens = smoothstep(0.46, 0.64, n + 0.26 * mur - 0.05);
			if (dens > 0.004)
			{
				float n2 = Fbm(c + warp * 0.85 + float3(0.16, 0.14, -0.24));
				float jour = exp(-3.6 * max(n2 - 0.38, 0.0)) * saturate(0.25 + 4.6 * (n - n2));
				float levre = exp(-max(creux, 0.0) * (teinte.z > teinte.x ? 7.0 : 4.4) - z * 0.45);
				float2 foyer = s - float2(0.0, haut * 0.42);
				float fond = smoothstep(0.5, 3.4, z) * exp(-dot(foyer, foyer) * 0.55);
				float3 recu = lerp(teinte, pale, 0.10) * 1.9 * levre * jour + braise * (0.03 * n * n + (1.1 + 3.6 * elan) * fond * (0.35 + jour)) * exp(-z * 0.18);
				float pris = 1.0 - exp(-dens * 24.0 / pas);
				lueur += reste * pris * recu;
				reste *= 1.0 - pris;
			}
		}
		// Le brasier du fond, entre les nuées : c'est lui qui découpe le monstre qui sort
		float2 f = p + glisse * 3.6 - float2(0.0, haut * 0.42);
		lueur += reste * braise * (0.9 + 3.6 * elan) * exp(-dot(f, f) * 0.9) * (0.5 + 0.9 * Fbm(float3(f * 1.6, T * 0.8)));
		couleur = lueur;
	}

	// 2. Les lèvres : cinq brins très fins de chaque côté, plus serrés que l'œil ne compte
	float fils = 0.0;
	fils += 1.30 * BrinPlaie(p, d, haut, T, 1.0, 0.050, max(0.0130, 0.8 * Pixel * loin), cote);
	fils += 1.00 * BrinPlaie(p, d - 0.015, haut, T, 2.0, 0.100, Fil(0.0080, loin), cote);
	fils += 0.90 * BrinPlaie(p, d + 0.015, haut, T, 3.0, 0.080, Fil(0.0070, loin), cote);
	fils += 0.60 * BrinPlaie(p, d - 0.070, haut, T, 4.0, 0.120, 0.0055, cote);
	fils += 0.50 * BrinPlaie(p, d + 0.090, haut, T, 5.0, 0.110, 0.0045, cote);
	fils += 0.45 * BrinPlaie(p, d - 0.160, haut, T, 6.0, 0.170, 0.0042, cote);
	float douce = LevreDouce(p, haut, large, ample, graine);
	fils *= exp(-max(abs(douce) - 0.22, 0.0) * 9.0); // même règle : aucune strie dans le gouffre
	couleur += pale * fils * (5.0 + 3.0 * elan) + teinte * exp(-abs(douce) * 7.0) * (0.25 + 0.5 * N3(float3(p * 2.2, T * 2.0)));

	// 3. Dehors : l'air s'embrase et part en lambeaux vers le haut
	float hors = max(douce - 0.05, 0.0);
	float la = Fbm(float3(p.x * 1.9, p.y * 1.0 - T * 1.1, T * 0.35 + graine));
	float lambeau = smoothstep(0.40, 0.68, la + 0.30 * exp(-hors * 3.0) - 0.06) * exp(-hors * (3.4 - 1.2 * elan));
	couleur += lerp(teinte, braise, 0.5) * (1.0 - dedans) * (0.34 * lambeau + 0.08 * exp(-hors * 2.2)) * (0.35 + 0.65 * ouvert) * smoothstep(-0.1, 0.25, p.y);

	// La plaie brûle au pied : l'air y rougeoie au ras des dalles et des braises en montent
	float pied = exp(-max(p.y, 0.0) * 3.2) * exp(-p.x * p.x * 0.55) * smoothstep(-0.12, 0.05, p.y);
	couleur += teinte * pied * (0.10 + 0.55 * elan + 0.22 * ouvert) * (0.35 + 1.1 * Fbm(float3(p.x * 1.6, p.y * 2.6 - T * 0.9, T * 0.4 + graine))) * (1.0 - 0.6 * dedans);
	for (int b = 0; b < 3; b++)
	{
		float id = float(b);
		float2 g = float2(p.x + 0.12 * sin(p.y * 3.0 + T * 1.3 + id * 2.0), p.y - T * (0.9 + 0.35 * id)) * (2.4 + 0.9 * id);
		float2 cell = floor(g);
		float hz = H1(cell.x + cell.y * 31.0 + id * 71.0);
		float2 c = frac(g) - 0.5 - 0.3 * float2(sin(hz * 40.0), cos(hz * 70.0));
		float grain2 = 1.0 - smoothstep(0.0, max(0.018 + 0.030 * frac(hz * 91.0), 1.3 * Pixel * loin), length(float2(c.x + 0.3 * c.y * sin(hz * 50.0), c.y * 0.30)));
		couleur += lerp(pale, braise, 0.80) * grain2 * step(0.84, hz) * (0.6 + 2.4 * frac(hz * 37.0) + 3.0 * elan) * (1.0 - 0.6 * dedans) * ouvert * exp(-hors * 2.2) * smoothstep(0.0, 0.15, p.y) * smoothstep(haut, haut * 0.35, p.y);
	}

	// 4. Des éclairs s'arrachent des lèvres, se ramifient et meurent en l'air
	for (int k = 0; k < 6; k++)
	{
		float id = float(k);
		float beat = T * (0.8 + 0.6 * H1(id + 20.0)) + H1(id + 31.0 + graine);
		float life = frac(beat);
		float path = floor(beat) * 5.3 + id * 17.0 + graine;
		float c2 = H1(path) < 0.5 ? -1.0 : 1.0;
		float hh = 0.25 + 0.68 * H1(path + 2.0);
		float2 pl = Plaie(hh, c2, graine, T);
		float2 de = float2(pl.x + c2 * pl.y * large * ample, hh * haut);
		float ang = lerp(-0.25, 1.05, H1(path + 3.0));
		float2 axe = float2(c2 * cos(ang), sin(ang));
		float2 v = p - de;
		float le = dot(v, axe);
		float lo = (0.5 + 0.9 * H1(path + 4.0)) * (1.0 + 0.5 * elan);
		float t = saturate(le / lo);
		float ligne = 0.34 * Bolt1(le * 3.0, path) * t;
		float l2 = 0.34 * Bolt1(le * 3.0 + 0.1, path) * t;
		float pente = (l2 - ligne) * 30.0;
		float la2 = dot(v, float2(-axe.y, axe.x));
		float force = Vie(life, 7.0 - 3.0 * elan) * Tremble(floor(T * 24.0) + id) * smoothstep(0.35, 0.7, ouvert + step(0.6, H1(path + 8.0)));
		float trait = Wire((la2 - ligne) / sqrt(1.0 + pente * pente), max(0.0075 * (1.0 - 0.75 * t), 0.3 * Pixel * loin));
		// Une branche part aux deux cinquièmes
		float tb = saturate((le - 0.4 * lo) / (0.5 * lo));
		float brb = 0.34 * Bolt1(0.4 * lo * 3.0, path) * 0.4 + (le - 0.4 * lo) * (H1(path + 5.0) < 0.5 ? -0.75 : 0.75) + 0.16 * Bolt1(le * 5.0, path + 6.0) * tb;
		trait += 0.55 * Wire((la2 - brb) * 0.75, 0.0045 * (1.0 - tb)) * step(0.4 * lo, le) * step(le, 0.9 * lo);
		couleur += (pale * 8.0 * trait + teinte * 0.05 * exp(-abs(la2 - ligne) * 14.0) * (1.0 - t)) * force * step(0.0, le) * step(le, lo) * smoothstep(0.25, 0.7, p.y); // jamais jusqu'au sol
	}
	// 5. La Faille seule : des éclats de l'autre monde flottent autour d'elle, arrachés à l'air
	float flotte = 0.0;
	if (teinte.z > teinte.x)
	{
		for (int e = 0; e < 9; e++)
		{
			float id = float(e);
			float cote2 = frac(id * 0.5) > 0.25 ? -1.0 : 1.0;
			float gros = H1(id + 43.0) * H1(id + 53.0); // beaucoup d'esquilles, peu de grands éclats
			float hf = haut * (0.16 + 0.085 * id);
			float cx = Plaie(hf / haut, cote2, graine, T).x + cote2 * (large * 1.05 + 0.12 + 0.75 * H1(id + 41.0));
			float2 v = p - float2(cx * (0.35 + 0.65 * min(ouvert, 1.0)), hf + 0.10 * sin(T * (0.7 + 0.2 * id) + id * 2.0));
			v = Turn2(v, cote2 * (-0.3 + 1.3 * H1(id + 47.0)) + 0.16 * sin(T * 0.6 + id));
			float hh = 0.07 + 0.50 * gros;
			float ww = hh * (0.22 + 0.30 * H1(id + 45.0)) * (v.x > 0.0 ? 1.0 : 0.45 + 0.4 * H1(id + 49.0)) * (0.35 + 0.65 * abs(cos(T * 0.45 + id * 1.7))); // il tourne sur lui-même
			// Éclat de verre : deux facettes, une arête, un bord cassé
			float k = v.y / hh + 0.25;
			float bordE = (abs(v.x) - ww * (1.0 - saturate(k > 0.0 ? k / 1.25 : -k / 0.75))) * 0.93;
			float hors2 = max(k - 1.25, -0.75 - k) * hh; // au-delà des pointes, la distance repart : pas de trait infini
			bordE = hors2 > 0.0 ? length(float2(bordE, hors2)) : bordE;
			float plein = smoothstep(0.006, -0.006, bordE) * saturate(ouvert * 2.0);
			float2 w = p + glisse * (1.5 + id) + v * 1.5;
			float ciel = Fbm(float3(w * 1.3, T * 0.25 + id));
			float face = v.x > 0.06 * sin(v.y * 9.0 + id) ? 1.0 : 0.45;
			couleur = couleur * (1.0 - plein) + plein * face * (teinte * 0.10 + braise * 0.9 * smoothstep(0.45, 0.75, ciel));
			couleur += pale * 3.2 * Wire(bordE, Fil(0.004, loin)) * saturate(ouvert * 2.0) * (face > 0.9 ? 1.0 : 0.06) * smoothstep(0.35, 0.65, N3(float3(v * 7.0, id + T * 0.6))) + teinte * 0.10 * exp(-max(bordE, 0.0) * 9.0) * saturate(ouvert);
			flotte = max(flotte, plein);
		}
	}
	// L'éclair de l'annonce descend du ciel ; refermée, la fêlure se rétracte vers son milieu
	float hv = clamp(p.y / haut, 0.0, 1.0);
	float vu = smoothstep(Vu.x - 0.03, Vu.x, hv) * smoothstep(Vu.y + 0.03, Vu.y, hv);
	return float4(couleur * vu, max(dedans, flotte) * vu);
}
