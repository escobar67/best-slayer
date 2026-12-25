#include "PvP/BSPvpCanvas.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSTextFit.h"

namespace BSPvpCanvasImpl
{
	double Cross(const FBSMenuPoint& A, const FBSMenuPoint& B, const FBSMenuPoint& C)
	{
		return static_cast<double>(B.X - A.X) * static_cast<double>(C.Y - A.Y) - static_cast<double>(B.Y - A.Y) * static_cast<double>(C.X - A.X);
	}

	double Area2(const TArray<FBSMenuPoint>& P)
	{
		double Sum = 0.0;
		for (int32 I = 0; I < P.Num(); ++I)
		{
			const FBSMenuPoint& A = P[I];
			const FBSMenuPoint& B = P[(I + 1) % P.Num()];
			Sum += static_cast<double>(A.X) * static_cast<double>(B.Y) - static_cast<double>(B.X) * static_cast<double>(A.Y);
		}
		return Sum;
	}

	bool Inside(const FBSMenuPoint& P, const FBSMenuPoint& A, const FBSMenuPoint& B, const FBSMenuPoint& C)
	{
		return Cross(A, B, P) >= 0.0 && Cross(B, C, P) >= 0.0 && Cross(C, A, P) >= 0.0;
	}

	/** Oreilles d'un polygone simple parcouru dans le sens d'aire positive. */
	TArray<int32> Ears(const TArray<FBSMenuPoint>& P)
	{
		TArray<int32> Out;
		TArray<int32> Left;
		for (int32 I = 0; I < P.Num(); ++I) { Left.Add(I); }
		int32 Guard = P.Num() * P.Num();
		while (Left.Num() > 3 && Guard-- > 0)
		{
			bool bCut = false;
			for (int32 I = 0; I < Left.Num() && !bCut; ++I)
			{
				const int32 A = Left[(I + Left.Num() - 1) % Left.Num()];
				const int32 B = Left[I];
				const int32 C = Left[(I + 1) % Left.Num()];
				if (Cross(P[A], P[B], P[C]) <= 0.0) { continue; }
				bool bClear = true;
				for (const int32 K : Left)
				{
					if (K != A && K != B && K != C && Inside(P[K], P[A], P[B], P[C])) { bClear = false; break; }
				}
				if (!bClear) { continue; }
				Out.Add(A);
				Out.Add(B);
				Out.Add(C);
				Left.RemoveAt(I);
				bCut = true;
			}
			if (!bCut) { break; }
		}
		// Reste convexe ou dégénéré : éventail
		for (int32 I = 1; I + 1 < Left.Num(); ++I)
		{
			Out.Add(Left[0]);
			Out.Add(Left[I]);
			Out.Add(Left[I + 1]);
		}
		return Out;
	}

	/** Décalage d'un sommet le long de la bissectrice de ses deux arêtes (vers l'extérieur), borné sur les pointes. */
	FBSMenuPoint Miter(const FBSMenuPoint& Prev, const FBSMenuPoint& At, const FBSMenuPoint& Next)
	{
		auto Normal = [](const FBSMenuPoint& A, const FBSMenuPoint& B)
		{
			const float Dx = B.X - A.X;
			const float Dy = B.Y - A.Y;
			const float L = FMath::Max(FMath::Sqrt(Dx * Dx + Dy * Dy), 0.0001f);
			return FBSMenuPoint{Dy / L, -Dx / L};
		};
		const FBSMenuPoint N0 = Normal(Prev, At);
		const FBSMenuPoint N1 = Normal(At, Next);
		const float Dot = 1.f + N0.X * N1.X + N0.Y * N1.Y;
		const float K = 1.f / FMath::Max(Dot, 0.4f);
		return FBSMenuPoint{(N0.X + N1.X) * K, (N0.Y + N1.Y) * K};
	}
}

uint32 IBSPvpCanvas::Vertex(float X, float Y, const FBSMenuColor& C)
{
	Batch.Points.Add(FBSMenuPoint{X, Y + ShiftY});
	Batch.Colors.Add(C.Fade(Alpha01));
	return static_cast<uint32>(Batch.Points.Num() - 1);
}

void IBSPvpCanvas::Tri(uint32 A, uint32 B, uint32 C)
{
	Batch.Indices.Add(A);
	Batch.Indices.Add(B);
	Batch.Indices.Add(C);
}

void IBSPvpCanvas::Quad(uint32 A, uint32 B, uint32 C, uint32 D)
{
	Tri(A, B, C);
	Tri(A, C, D);
}

void IBSPvpCanvas::Fill(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C)
{
	TArray<FBSMenuColor> Colors;
	for (int32 I = 0; I < Points.Num(); ++I) { Colors.Add(C); }
	Fill(Points, Colors);
}

void IBSPvpCanvas::Fill(const TArray<FBSMenuPoint>& InPoints, const TArray<FBSMenuColor>& InColors)
{
	const int32 N = InPoints.Num();
	if (N < 3 || InColors.Num() != N) { return; }
	const bool bFlip = BSPvpCanvasImpl::Area2(InPoints) < 0.0;
	TArray<FBSMenuPoint> P;
	TArray<FBSMenuColor> K;
	for (int32 I = 0; I < N; ++I)
	{
		const int32 J = bFlip ? N - 1 - I : I;
		P.Add(InPoints[J]);
		K.Add(InColors[J]);
	}
	const uint32 First = static_cast<uint32>(Batch.Points.Num());
	for (int32 I = 0; I < N; ++I)
	{
		const FBSMenuPoint M = BSPvpCanvasImpl::Miter(P[(I + N - 1) % N], P[I], P[(I + 1) % N]);
		Vertex(P[I].X - M.X * 0.5f, P[I].Y - M.Y * 0.5f, K[I]);
		Vertex(P[I].X + M.X * 0.5f, P[I].Y + M.Y * 0.5f, K[I].WithA(0.f));
	}
	const TArray<int32> Ears = BSPvpCanvasImpl::Ears(P);
	for (int32 I = 0; I + 2 < Ears.Num(); I += 3)
	{
		Tri(First + 2u * static_cast<uint32>(Ears[I]), First + 2u * static_cast<uint32>(Ears[I + 1]), First + 2u * static_cast<uint32>(Ears[I + 2]));
	}
	for (int32 I = 0; I < N; ++I)
	{
		const uint32 A = First + 2u * static_cast<uint32>(I);
		const uint32 B = First + 2u * static_cast<uint32>((I + 1) % N);
		Quad(A, A + 1u, B + 1u, B);
	}
}

void IBSPvpCanvas::RectV(const FBSMenuRect& R, const FBSMenuColor& A, const FBSMenuColor& B)
{
	if (R.W <= 0.f || R.H <= 0.f) { return; }
	const uint32 V = Vertex(R.X, R.Y, A);
	Vertex(R.Right(), R.Y, A);
	Vertex(R.Right(), R.Bottom(), B);
	Vertex(R.X, R.Bottom(), B);
	Quad(V, V + 1u, V + 2u, V + 3u);
}

void IBSPvpCanvas::RectH(const FBSMenuRect& R, const FBSMenuColor& A, const FBSMenuColor& B)
{
	if (R.W <= 0.f || R.H <= 0.f) { return; }
	const uint32 V = Vertex(R.X, R.Y, A);
	Vertex(R.Right(), R.Y, B);
	Vertex(R.Right(), R.Bottom(), B);
	Vertex(R.X, R.Bottom(), A);
	Quad(V, V + 1u, V + 2u, V + 3u);
}

void IBSPvpCanvas::LineTo(const FBSMenuPoint& A, const FBSMenuPoint& B, float W, const FBSMenuColor& Ca, const FBSMenuColor& Cb)
{
	const float Dx = B.X - A.X;
	const float Dy = B.Y - A.Y;
	const float L = FMath::Sqrt(Dx * Dx + Dy * Dy);
	if (L < 0.001f || W <= 0.f) { return; }
	const float Nx = -Dy / L;
	const float Ny = Dx / L;
	// Cœur plein, puis un pixel de fondu de chaque côté ; un trait de moins d'un pixel pâlit au lieu de disparaître
	const float Core = FMath::Max(W * 0.5f - 0.5f, 0.f);
	const float Edge = FMath::Max(W * 0.5f, 0.5f) + 0.5f;
	const float Fade = FMath::Min(W, 1.f);
	const float Off[4] = {-Edge, -Core, Core, Edge};
	const uint32 V = static_cast<uint32>(Batch.Points.Num());
	for (int32 I = 0; I < 4; ++I)
	{
		const float K = (I == 1 || I == 2) ? Fade : 0.f;
		Vertex(A.X + Nx * Off[I], A.Y + Ny * Off[I], Ca.Fade(K));
		Vertex(B.X + Nx * Off[I], B.Y + Ny * Off[I], Cb.Fade(K));
	}
	for (uint32 I = 0; I < 3u; ++I) { Quad(V + I * 2u, V + I * 2u + 1u, V + I * 2u + 3u, V + I * 2u + 2u); }
}

void IBSPvpCanvas::Outline(const TArray<FBSMenuPoint>& P, float W, const FBSMenuColor& C, bool bClosed)
{
	const int32 N = P.Num();
	if (N < 2) { return; }
	if (!bClosed)
	{
		for (int32 I = 0; I + 1 < N; ++I) { Line(P[I], P[I + 1], W, C); }
		return;
	}
	const float Core = FMath::Max(W * 0.5f - 0.5f, 0.f);
	const float Edge = FMath::Max(W * 0.5f, 0.5f) + 0.5f;
	const float Off[4] = {-Edge, -Core, Core, Edge};
	const uint32 V = static_cast<uint32>(Batch.Points.Num());
	for (int32 I = 0; I < N; ++I)
	{
		const FBSMenuPoint M = BSPvpCanvasImpl::Miter(P[(I + N - 1) % N], P[I], P[(I + 1) % N]);
		for (int32 K = 0; K < 4; ++K)
		{
			Vertex(P[I].X + M.X * Off[K], P[I].Y + M.Y * Off[K], C.Fade((K == 1 || K == 2) ? FMath::Min(W, 1.f) : 0.f));
		}
	}
	for (int32 I = 0; I < N; ++I)
	{
		const uint32 A = V + 4u * static_cast<uint32>(I);
		const uint32 B = V + 4u * static_cast<uint32>((I + 1) % N);
		for (uint32 K = 0; K < 3u; ++K) { Quad(A + K, A + K + 1u, B + K + 1u, B + K); }
	}
}

void IBSPvpCanvas::Disc(const FBSMenuPoint& Center, float Radius, const FBSMenuColor& C)
{
	if (Radius <= 0.f) { return; }
	const int32 N = FMath::Clamp(FMath::CeilToInt(Radius * 1.6f), 12, 48);
	TArray<FBSMenuPoint> P;
	for (int32 I = 0; I < N; ++I)
	{
		const float A = 2.f * PI * static_cast<float>(I) / static_cast<float>(N);
		P.Add(FBSMenuPoint{Center.X + FMath::Cos(A) * Radius, Center.Y + FMath::Sin(A) * Radius});
	}
	Fill(P, C);
}

void IBSPvpCanvas::Halo(const FBSMenuPoint& Center, float Radius, const FBSMenuColor& C)
{
	constexpr int32 N = 32;
	// Deux anneaux : l'intensité tombe vite puis traîne, comme une lueur et pas comme un cône
	const uint32 V = Vertex(Center.X, Center.Y, C);
	for (int32 I = 0; I < N; ++I)
	{
		const float A = 2.f * PI * static_cast<float>(I) / static_cast<float>(N);
		Vertex(Center.X + FMath::Cos(A) * Radius * 0.4f, Center.Y + FMath::Sin(A) * Radius * 0.4f, C.Fade(0.32f));
		Vertex(Center.X + FMath::Cos(A) * Radius, Center.Y + FMath::Sin(A) * Radius, C.WithA(0.f));
	}
	for (int32 I = 0; I < N; ++I)
	{
		const uint32 A = V + 1u + 2u * static_cast<uint32>(I);
		const uint32 B = V + 1u + 2u * static_cast<uint32>((I + 1) % N);
		Tri(V, A, B);
		Quad(A, A + 1u, B + 1u, B);
	}
}

void IBSPvpCanvas::Arc(const FBSMenuPoint& Center, float Radius, float FromRad, float ToRad, float W, const FBSMenuColor& C)
{
	constexpr int32 N = 24;
	const float Core = FMath::Max(W * 0.5f - 0.5f, 0.f);
	const float Edge = FMath::Max(W * 0.5f, 0.5f) + 0.5f;
	const float Off[4] = {-Edge, -Core, Core, Edge};
	const uint32 V = static_cast<uint32>(Batch.Points.Num());
	for (int32 I = 0; I <= N; ++I)
	{
		const float A = FromRad + (ToRad - FromRad) * static_cast<float>(I) / static_cast<float>(N);
		for (int32 K = 0; K < 4; ++K)
		{
			const float R = FMath::Max(Radius + Off[K], 0.f);
			Vertex(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R, C.Fade((K == 1 || K == 2) ? 1.f : 0.f));
		}
	}
	for (uint32 I = 0; I < static_cast<uint32>(N); ++I)
	{
		for (uint32 K = 0; K < 3u; ++K) { Quad(V + I * 4u + K, V + I * 4u + K + 1u, V + I * 4u + K + 5u, V + I * 4u + K + 4u); }
	}
}

void IBSPvpCanvas::Text(float X, float Top, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, EBSMenuAlign Align, float AreaW)
{
	if (Text.IsEmpty() || C.A * Alpha01 <= 0.003f) { return; }
	Flush();
	float Left = X;
	if (AreaW > 0.f && Align != EBSMenuAlign::Left)
	{
		Left += (AreaW - DrawnWidth(Text, Font, Px)) * (Align == EBSMenuAlign::Center ? 0.5f : 1.f);
	}
	Aligned = AreaW > 0.f ? Align : EBSMenuAlign::Left;
	EmitText(Left, Top + ShiftY + Ascent(Font) * Px, Text, Font, Px, C.Fade(Alpha01), LetterGap);
}

float IBSPvpCanvas::DrawnWidth(const FString& Text, EBSMenuFont Font, float Px) const
{
	const float W = TextWidth(Text, Font, Px);
	return LetterGap == 0.f ? W : W + LetterGap * static_cast<float>(FMath::Max(BSPvpText::Letters(Text) - 1, 0));
}

void IBSPvpCanvas::ImageUv(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, float InAlpha)
{
	Flush();
	EmitImage(Path, FBSMenuRect{R.X, R.Y + ShiftY, R.W, R.H}, Uv, InAlpha * Alpha01);
}

void IBSPvpCanvas::NineSlice(const FString& Path, const FBSMenuRect& R, float MarginX, float MarginY, float SrcW, float SrcH, float InAlpha)
{
	Flush();
	const float Mx = FMath::Min(MarginX, R.W * 0.5f);
	const float My = FMath::Min(MarginY, R.H * 0.5f);
	const float Xs[4] = {R.X, R.X + Mx, R.Right() - Mx, R.Right()};
	const float Ys[4] = {R.Y, R.Y + My, R.Bottom() - My, R.Bottom()};
	const float U[4] = {0.f, MarginX / SrcW, 1.f - MarginX / SrcW, 1.f};
	const float V[4] = {0.f, MarginY / SrcH, 1.f - MarginY / SrcH, 1.f};
	for (int32 J = 0; J < 3; ++J)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			const FBSMenuRect Q{Xs[I], Ys[J] + ShiftY, Xs[I + 1] - Xs[I], Ys[J + 1] - Ys[J]};
			if (Q.W > 0.f && Q.H > 0.f) { EmitImage(Path, Q, FBSMenuRect{U[I], V[J], U[I + 1] - U[I], V[J + 1] - V[J]}, InAlpha * Alpha01); }
		}
	}
}

void IBSPvpCanvas::Flush()
{
	if (Batch.IsEmpty()) { return; }
	EmitMesh(Batch);
	Batch.Reset();
}

int32 BSPvpText::Letters(const FString& Text)
{
	int32 N = 0;
	for (const TCHAR* P = *Text; *P != 0; ++P)
	{
		// UTF-8 : les octets de suite ne sont pas des lettres
		if (sizeof(TCHAR) > 1 || (static_cast<uint32>(*P) & 0xC0u) != 0x80u) { ++N; }
	}
	return N;
}

FString BSPvpText::Head(const FString& Text)
{
	const TCHAR* const P = *Text;
	int32 N = 0;
	while (P[N] != 0 && P[N] != TEXT(':')) { ++N; }
	if (P[N] == 0) { return Text; }
	while (N > 0 && P[N - 1] == TEXT(' ')) { --N; }
	return Text.Mid(0, N);
}

FString BSPvpText::Bare(const FString& Text)
{
	const FString Mark = TEXT("◆ ");
	return Text.StartsWith(Mark) ? Text.Mid(Mark.Len(), Text.Len() - Mark.Len()) : Text;
}

void BSPvpText::Complete(FBSMenuTexts& Texts)
{
	const TCHAR* const Added[][2] = {
		{TEXT("pvp.msg.ko_mine"), TEXT("Vous mettez {who} à terre")},
		{TEXT("pvp.msg.ko_me"), TEXT("{by} vous met à terre")},
		{TEXT("pvp.msg.ko_other"), TEXT("{by} met {who} à terre")},
		{TEXT("pvp.msg.ko_alone"), TEXT("{who} est à terre")},
		{TEXT("pvp.band.change"), TEXT("changer")},
		{TEXT("pvp.band.take"), TEXT("prendre")},
		{TEXT("pvp.band.hold_reroll"), TEXT("tenir : relancer ({n})")},
		{TEXT("pvp.band.no_reroll"), TEXT("plus de relance")},
		{TEXT("pvp.band.later"), TEXT("plus tard")},
		{TEXT("pvp.band.new"), TEXT("Nouveau")},
		{TEXT("pvp.band.owned"), TEXT("Déjà ×{n}")},
		{TEXT("pvp.band.boss"), TEXT("Butin du boss")},
		{TEXT("pvp.band.level"), TEXT("Niveau {n}")},
		{TEXT("pvp.band.waiting"), TEXT("Encore {n} après")},
		{TEXT("pvp.band.capped"), TEXT("(plafond)")},
		{TEXT("pvp.band.wheel"), TEXT("MOLETTE")},
		{TEXT("pvp.band.stick"), TEXT("STICK D")},
		{TEXT("pvp.band.pad_up"), TEXT("CROIX HAUT")},
		{TEXT("pvp.vitals.offer"), TEXT("carte à choisir")},
		{TEXT("pvp.vitals.offers"), TEXT("cartes à choisir")},
		{TEXT("pvp.msg.fanal_hit"), TEXT("Votre Fanal est attaqué")},
		{TEXT("pvp.quit.running"), TEXT("La partie continue pendant ce choix.")},
		{TEXT("pvp.vitals.forge"), TEXT("Forge")},
		{TEXT("pvp.forge.rank"), TEXT("Rang {n} / {max}")},
		{TEXT("pvp.forge.weapon_rank"), TEXT("Arme au rang {n} sur {max}")},
		{TEXT("pvp.forge.weapon_max"), TEXT("Arme au rang maximal")},
		{TEXT("pvp.forge.mutation_say"), TEXT("Forgez votre arme pour l’ouvrir.")},
		{TEXT("pvp.forge.mut_tranchant"), TEXT("Vos attaques s’enchaînent plus vite.")},
		{TEXT("pvp.forge.mut_resonance"), TEXT("Votre compétence revient plus tôt.")},
		{TEXT("pvp.forge.enchant"), TEXT("Enchantement")},
		{TEXT("pvp.forge.enchanted"), TEXT("Enchantement posé")},
		{TEXT("pvp.forge.on_item"), TEXT("Un seul enchantement par objet.")},
		{TEXT("pvp.forge.sealed"), TEXT("Mutation scellée")},
		{TEXT("pvp.forge.needs_rank"), TEXT("Demande une arme de rang {n}")},
		{TEXT("pvp.forge.short_of"), TEXT("{what} : {n}")},
		{TEXT("pvp.forge.no_effect"), TEXT("Déjà au maximum")},
		{TEXT("pvp.forge.res_gold"), TEXT("Or manquant")},
		{TEXT("pvp.forge.res_ferrite"), TEXT("Ferrite manquante")},
		{TEXT("pvp.forge.res_bones"), TEXT("Os manquants")},
		{TEXT("pvp.forge.res_sap"), TEXT("Sève manquante")},
		{TEXT("pvp.forge.buy"), TEXT("forger")},
		{TEXT("pvp.forge.leave"), TEXT("fermer")},
		{TEXT("pvp.forge.pad_leave"), TEXT("START")},
		{TEXT("pvp.key.affix_wheel"), TEXT("CLIC MOLETTE")},
		{TEXT("pvp.forge.wheel_digits"), TEXT("MOLETTE, 1 2 3")},
		{TEXT("pvp.forge.pick"), TEXT("choisir")},
		{TEXT("pvp.forge.pick_all"), TEXT("carte, page")},
		{TEXT("pvp.forge.page"), TEXT("page")},
		{TEXT("pvp.forge.key_pages"), TEXT("← →")},
		{TEXT("pvp.forge.pad_pages"), TEXT("CROIX ← →")},
		{TEXT("pvp.forge.held"), TEXT("{key} TENU")},
		{TEXT("pvp.forge.nothing"), TEXT("Le Forgeron n’a rien pour vous")},
		{TEXT("pvp.guide.forge"), TEXT("Vos ennemis lâchent de l’or : {forge} ouvre la forge dans votre moitié. Un coup reçu la referme.")},
		{TEXT("pvp.msg.form"), TEXT("Transformation : {name}")},
		{TEXT("pvp.msg.awakening"), TEXT("Éveil : {name}")},
		{TEXT("pvp.form.orage"), TEXT("La foudre suit vos coups ; +10 % vitesse d’attaque.")},
		{TEXT("pvp.form.colosse"), TEXT("+30 PV max ; chaque élimination vous soigne.")},
		{TEXT("pvp.form.citadelle_vivante"), TEXT("Votre armure frappe encore plus fort.")},
		{TEXT("pvp.forge.away"), TEXT("La forge ne s’ouvre que dans votre moitié")},
		{TEXT("pvp.forge.hurt"), TEXT("Forge fermée sous les coups : mettez-vous à l’abri")},
		{TEXT("pvp.quit.stay"), TEXT("continuer")},
		{TEXT("pvp.quit.accept"), TEXT("valider")}};
	for (const TCHAR* const* Line : Added)
	{
		if (!Texts.Has(Line[0])) { Texts.Put(Line[0], Line[1]); }
	}
	// Accord et vouvoiement : seulement si la faute est encore là (DECISIONS V-17)
	const TCHAR* const Fixed[][3] = {
		{TEXT("pvp.msg.overflow"), TEXT("NOTRE MOITIÉ DÉBORDE"), TEXT("VOTRE MOITIÉ DÉBORDE")},
		{TEXT("pvp.msg.overflow_sub"), TEXT("{n} monstres de trop : notre Fanal perd des PV"), TEXT("{n} monstres de trop : votre Fanal perd des PV")},
		{TEXT("pvp.msg.overflow_sub_one"), TEXT("1 monstre de trop : notre Fanal perd des PV"), TEXT("1 monstre de trop : votre Fanal perd des PV")},
		{TEXT("pvp.msg.overflow_line"), TEXT("Notre moitié déborde : notre Fanal perd des PV"), TEXT("Votre moitié déborde : votre Fanal perd des PV")},
		{TEXT("pvp.msg.breach_closed"), TEXT("Brèches fermées : retour dans notre moitié"), TEXT("Brèches fermées : retour dans votre moitié")},
		{TEXT("pvp.msg.gift_in"), TEXT("Un cadeau de leur part est arrivé dans notre moitié"), TEXT("Un cadeau de leur part est arrivé dans votre moitié")},
		{TEXT("pvp.msg.send_in"), TEXT("Ils nous envoient : {send} ×{n}"), TEXT("Ils vous envoient : {send} ×{n}")},
		{TEXT("pvp.msg.champion_in"), TEXT("Ils nous envoient : {send} ({affix})"), TEXT("Ils vous envoient : {send} ({affix})")},
		{TEXT("pvp.msg.cursed"), TEXT("Ils nous maudissent : {curse}"), TEXT("Ils vous maudissent : {curse}")},
		{TEXT("pvp.msg.defeat_sub"), TEXT("Notre Fanal est tombé"), TEXT("Votre Fanal est tombé")},
		{TEXT("pvp.hud.my_fanal"), TEXT("NOTRE FANAL"), TEXT("VOTRE FANAL")},
		{TEXT("pvp.lobby.team_mine"), TEXT("Ton équipe"), TEXT("Votre équipe")},
		{TEXT("pvp.msg.send_out"), TEXT("{send} envoyé dans leur moitié"), TEXT("Envoi dans leur moitié : {send}")},
		{TEXT("pvp.msg.champion_out"), TEXT("{send} ({affix}) envoyé dans leur moitié"), TEXT("Envoi dans leur moitié : {send} ({affix})")}};
	for (const TCHAR* const* Line : Fixed)
	{
		if (Texts.Get(Line[0]) == Line[1]) { Texts.Put(Line[0], Line[2]); }
	}
}

FString BSPvpText::Fill(const FString& Template, const TArray<FBSPvpArg>& Args)
{
	FString Out;
	int32 I = 0;
	int32 Kept = 0;
	const int32 N = Template.Len();
	while (I < N)
	{
		bool bFound = false;
		if (Template.Mid(I, 1) == FString(TEXT("{")))
		{
			for (const FBSPvpArg& Arg : Args)
			{
				const FString Token = FString(TEXT("{")) + Arg.Key + FString(TEXT("}"));
				if (Template.Mid(I, Token.Len()) == Token)
				{
					Out = Out + Template.Mid(Kept, I - Kept) + Arg.Value;
					I += Token.Len();
					Kept = I;
					bFound = true;
					break;
				}
			}
		}
		if (!bFound) { ++I; }
	}
	return Out + Template.Mid(Kept, N - Kept);
}

TArray<FString> BSPvpText::Words(const FString& Text)
{
	TArray<FString> Out;
	int32 Start = 0;
	for (int32 I = 0; I <= Text.Len(); ++I)
	{
		if (I == Text.Len() || Text.Mid(I, 1) == FString(TEXT(" ")))
		{
			if (I > Start) { Out.Add(Text.Mid(Start, I - Start)); }
			Start = I + 1;
		}
	}
	return Out;
}

namespace BSPvpDrawImpl
{

	struct FGlyph
	{
		IBSPvpCanvas& C;
		FBSMenuRect R;

		FBSMenuPoint P(float X, float Y) const { return FBSMenuPoint{R.X + X * R.W, R.Y + Y * R.H}; }
		void Poly(std::initializer_list<FBSMenuPoint> Pts, const FBSMenuColor& Color) const
		{
			TArray<FBSMenuPoint> Out;
			for (const FBSMenuPoint& Q : Pts) { Out.Add(P(Q.X, Q.Y)); }
			C.Fill(Out, Color);
		}
		void Line(float Ax, float Ay, float Bx, float By, const FBSMenuColor& Color, float W = 0.06f) const
		{
			C.Line(P(Ax, Ay), P(Bx, By), FMath::Max(W * R.W, 1.5f), Color);
		}
		void Ring(float X, float Y, float Radius, const FBSMenuColor& Color, float W, float From, float To) const
		{
			C.Arc(P(X, Y), Radius * R.W, From, To, FMath::Max(W * R.W, 1.5f), Color);
		}
		void Disc(float X, float Y, float Radius, const FBSMenuColor& Color) const { C.Disc(P(X, Y), Radius * R.W, Color); }
	};

	TArray<FBSMenuPoint> Shield(const FBSMenuRect& R)
	{
		const FBSMenuPoint U[7] = {{0.08f, 0.06f}, {0.92f, 0.06f}, {0.92f, 0.5f}, {0.78f, 0.78f}, {0.5f, 0.98f}, {0.22f, 0.78f}, {0.08f, 0.5f}};
		TArray<FBSMenuPoint> Out;
		for (const FBSMenuPoint& Q : U) { Out.Add(FBSMenuPoint{R.X + Q.X * R.W, R.Y + Q.Y * R.H}); }
		return Out;
	}

	TArray<FBSMenuPoint> Lozenge(const FBSMenuRect& R)
	{
		const float Cx = R.X + R.W * 0.5f;
		const float Cy = R.Y + R.H * 0.5f;
		return TArray<FBSMenuPoint>{FBSMenuPoint{Cx, R.Y}, FBSMenuPoint{R.Right(), Cy}, FBSMenuPoint{Cx, R.Bottom()}, FBSMenuPoint{R.X, Cy}};
	}

	int32 HexDigit(const FString& C)
	{
		const FString Digits(TEXT("0123456789abcdef"));
		const FString Upper(TEXT("0123456789ABCDEF"));
		for (int32 I = 0; I < 16; ++I)
		{
			if (C == Digits.Mid(I, 1) || C == Upper.Mid(I, 1)) { return I; }
		}
		return -1;
	}
}

FBSMenuColor BSPvpDraw::Hex(const FString& Text, const FBSMenuColor& Default)
{
	const int32 First = Text.StartsWith(TEXT("#")) ? 1 : 0;
	if (Text.Len() < First + 6) { return Default; }
	uint32 Rgb = 0;
	for (int32 I = 0; I < 6; ++I)
	{
		const int32 D = BSPvpDrawImpl::HexDigit(Text.Mid(First + I, 1));
		if (D < 0) { return Default; }
		Rgb = Rgb * 16u + static_cast<uint32>(D);
	}
	return FBSMenuColor::Hex(Rgb);
}

FBSMenuColor BSPvpDraw::Mix(const FBSMenuColor& A, const FBSMenuColor& B, float T)
{
	return FBSMenuColor{FMath::Lerp(A.R, B.R, T), FMath::Lerp(A.G, B.G, T), FMath::Lerp(A.B, B.B, T), FMath::Lerp(A.A, B.A, T)};
}

void BSPvpDraw::Plate(IBSPvpCanvas& C, const FBSMenuRect& R, float Cut, const FBSPvpPalette& Pal, float Alpha, const FBSMenuColor* Line)
{
	const TArray<FBSMenuPoint> P{FBSMenuPoint{R.X + Cut, R.Y}, FBSMenuPoint{R.Right() - Cut, R.Y}, FBSMenuPoint{R.Right(), R.Y + Cut},
		FBSMenuPoint{R.Right(), R.Bottom() - Cut}, FBSMenuPoint{R.Right() - Cut, R.Bottom()}, FBSMenuPoint{R.X + Cut, R.Bottom()},
		FBSMenuPoint{R.X, R.Bottom() - Cut}, FBSMenuPoint{R.X, R.Y + Cut}};
	TArray<FBSMenuColor> K;
	for (const FBSMenuPoint& Q : P)
	{
		const float T = FMath::Clamp((Q.Y - R.Y) / FMath::Max(R.H, 1.f), 0.f, 1.f);
		K.Add(Mix(Pal.Iron, Pal.IronDark, T).WithA((0.78f + 0.12f * T) * Alpha));
	}
	C.Fill(P, K);
	if (Line != nullptr) { C.Outline(P, 2.f, Line->Fade(Alpha)); }
	else { C.Outline(P, 1.f, Pal.Ink.WithA(0.16f * Alpha)); }
}

FBSMenuRect BSPvpDraw::Bezel(IBSPvpCanvas& C, const FBSMenuRect& R, float Alpha)
{
	const FBSMenuRect Inner{R.X + R.W * 0.15f, R.Y + R.H * 0.15f, R.W * 0.7f, R.H * 0.7f};
	C.Rect(Inner, FBSMenuColor{0.03f, 0.035f, 0.045f, 0.92f * Alpha});
	C.Image(TEXT("v3/bezel.png"), R, Alpha);
	return Inner;
}

void BSPvpDraw::Sector(IBSPvpCanvas& C, const FBSMenuRect& R, float Ratio, const FBSMenuColor& Color)
{
	const float K = FMath::Clamp(Ratio, 0.f, 1.f);
	if (K <= 0.f) { return; }
	if (K >= 0.999f) { C.Rect(R, Color); return; }
	const FBSMenuPoint Mid{R.X + R.W * 0.5f, R.Y + R.H * 0.5f};
	const float Radius = FMath::Sqrt(R.W * R.W + R.H * R.H) * 0.5f;
	TArray<FBSMenuPoint> P{Mid};
	// Bords du secteur et coins du carré, dans l'ordre : le voile garde ses angles droits
	const float From = 2.f * PI * (1.f - K);
	const int32 Steps = FMath::Max(FMath::TruncToInt(48.f * K), 2);
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float A = -PI * 0.5f + From + 2.f * PI * K * static_cast<float>(I) / static_cast<float>(Steps);
		P.Add(FBSMenuPoint{FMath::Clamp(Mid.X + FMath::Cos(A) * Radius, R.X, R.Right()), FMath::Clamp(Mid.Y + FMath::Sin(A) * Radius, R.Y, R.Bottom())});
	}
	C.Fill(P, Color);
}

void BSPvpDraw::TeamShape(IBSPvpCanvas& C, bool bAlly, const FBSMenuRect& R, const FBSMenuColor& Color, bool bHollow)
{
	using namespace BSPvpDrawImpl;
	const TArray<FBSMenuPoint> P = bAlly ? Shield(R) : Lozenge(R);
	const FBSMenuColor Black{0.f, 0.f, 0.f, 0.9f * Color.A};
	if (bHollow)
	{
		C.Outline(P, 4.f, Black);
		C.Outline(P, 2.f, Color);
		return;
	}
	C.Fill(P, Color);
	C.Outline(P, 2.f, Black);
	const FBSMenuColor Dark{0.f, 0.f, 0.f, 0.55f * Color.A};
	if (bAlly)
	{
		// Pal de l'écusson : une barre sombre, pour qu'il ne se lise jamais comme un losange tronqué
		const float Cx = R.X + R.W * 0.5f;
		C.Line(FBSMenuPoint{Cx, R.Y + R.H * 0.14f}, FBSMenuPoint{Cx, R.Bottom() - R.H * 0.12f}, FMath::Max(R.W * 0.12f, 1.5f), Dark);
	}
	else { C.Fill(Lozenge(R.Grow(-R.W * 0.28f)), Dark); }
}

void BSPvpDraw::Glyph(IBSPvpCanvas& Canvas, const FString& Id, const FBSMenuRect& R, const FBSMenuColor& C)
{
	const BSPvpDrawImpl::FGlyph G{Canvas, R};
	const FBSMenuColor D{0.f, 0.f, 0.f, 0.6f * C.A};
	if (Id == TEXT("pack"))
	{
		// Meute : trois coups de griffe
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = 0.2f + 0.24f * static_cast<float>(I);
			G.Poly({{X + 0.1f, 0.1f}, {X + 0.2f, 0.16f}, {X - 0.02f, 0.92f}, {X - 0.08f, 0.86f}}, C);
		}
	}
	else if (Id == TEXT("barrage"))
	{
		// Tir de barrage : trois carreaux en vol
		for (int32 I = 0; I < 3; ++I)
		{
			const float O = 0.26f * static_cast<float>(I);
			G.Line(0.12f, 0.34f + O, 0.74f, 0.16f + O, C, 0.07f);
			G.Poly({{0.92f, 0.11f + O}, {0.68f, 0.06f + O}, {0.74f, 0.28f + O}}, C);
		}
	}
	else if (Id == TEXT("petards"))
	{
		G.Disc(0.44f, 0.6f, 0.32f, C);
		G.Disc(0.34f, 0.5f, 0.08f, D);
		G.Poly({{0.52f, 0.24f}, {0.7f, 0.3f}, {0.64f, 0.42f}, {0.48f, 0.36f}}, C);
		G.Ring(0.84f, 0.32f, 0.2f, C, 0.06f, PI, PI * 1.5f);
		G.Poly({{0.84f, 0.02f}, {0.9f, 0.1f}, {0.98f, 0.12f}, {0.9f, 0.16f}, {0.84f, 0.24f}, {0.8f, 0.16f}, {0.72f, 0.12f}, {0.8f, 0.1f}}, C);
	}
	else if (Id == TEXT("wall"))
	{
		// Mur : pan de rempart crénelé
		G.Poly({{0.08f, 0.92f}, {0.08f, 0.2f}, {0.26f, 0.2f}, {0.26f, 0.36f}, {0.41f, 0.36f}, {0.41f, 0.2f}, {0.59f, 0.2f}, {0.59f, 0.36f},
			{0.74f, 0.36f}, {0.74f, 0.2f}, {0.92f, 0.2f}, {0.92f, 0.92f}}, C);
		G.Line(0.08f, 0.56f, 0.92f, 0.56f, D, 0.035f);
		G.Line(0.08f, 0.74f, 0.92f, 0.74f, D, 0.035f);
		G.Line(0.5f, 0.56f, 0.5f, 0.74f, D, 0.035f);
		G.Line(0.3f, 0.74f, 0.3f, 0.92f, D, 0.035f);
		G.Line(0.7f, 0.74f, 0.7f, 0.92f, D, 0.035f);
	}
	else if (Id == TEXT("miniboss"))
	{
		// Mini-boss : crâne cornu fendu, jamais la couronne du Champion
		G.Poly({{0.22f, 0.36f}, {0.02f, 0.06f}, {0.3f, 0.2f}}, C);
		G.Poly({{0.78f, 0.36f}, {0.98f, 0.06f}, {0.7f, 0.2f}}, C);
		G.Disc(0.5f, 0.44f, 0.32f, C);
		G.Poly({{0.28f, 0.6f}, {0.72f, 0.6f}, {0.66f, 0.94f}, {0.34f, 0.94f}}, C);
		G.Poly({{0.26f, 0.42f}, {0.46f, 0.46f}, {0.42f, 0.6f}, {0.3f, 0.56f}}, D);
		G.Poly({{0.74f, 0.42f}, {0.54f, 0.46f}, {0.58f, 0.6f}, {0.7f, 0.56f}}, D);
		G.Line(0.42f, 0.8f, 0.42f, 0.94f, D, 0.04f);
		G.Line(0.58f, 0.8f, 0.58f, 0.94f, D, 0.04f);
		G.Line(0.5f, 0.12f, 0.56f, 0.24f, D, 0.035f);
		G.Line(0.56f, 0.24f, 0.48f, 0.34f, D, 0.035f);
	}
	else if (Id == TEXT("champion"))
	{
		G.Poly({{0.1f, 0.78f}, {0.06f, 0.28f}, {0.3f, 0.52f}, {0.5f, 0.14f}, {0.7f, 0.52f}, {0.94f, 0.28f}, {0.9f, 0.78f}}, C);
		G.Poly({{0.1f, 0.84f}, {0.9f, 0.84f}, {0.9f, 0.94f}, {0.1f, 0.94f}}, C);
		G.Poly({{0.5f, 0.52f}, {0.58f, 0.64f}, {0.5f, 0.76f}, {0.42f, 0.64f}}, D);
	}
	else if (Id == TEXT("gift"))
	{
		// Cadeau empoisonné : caisse, ruban, nœud
		G.Poly({{0.12f, 0.44f}, {0.88f, 0.44f}, {0.88f, 0.94f}, {0.12f, 0.94f}}, C);
		G.Poly({{0.06f, 0.28f}, {0.94f, 0.28f}, {0.94f, 0.42f}, {0.06f, 0.42f}}, C);
		G.Line(0.5f, 0.28f, 0.5f, 0.94f, D, 0.1f);
		G.Poly({{0.5f, 0.28f}, {0.22f, 0.04f}, {0.2f, 0.26f}}, C);
		G.Poly({{0.5f, 0.28f}, {0.78f, 0.04f}, {0.8f, 0.26f}}, C);
		G.Disc(0.36f, 0.66f, 0.045f, D);
		G.Disc(0.64f, 0.66f, 0.045f, D);
	}
	else if (Id == TEXT("curse_fog"))
	{
		// Brouillard : croissant de lune voilé
		G.Disc(0.5f, 0.36f, 0.3f, C);
		G.Disc(0.62f, 0.28f, 0.25f, FBSMenuColor{0.04f, 0.04f, 0.04f, C.A});
		for (int32 I = 0; I < 3; ++I)
		{
			const float K = static_cast<float>(I);
			G.Line(0.1f + 0.08f * K, 0.66f + 0.13f * K, 0.9f - 0.1f * (2.f - K), 0.66f + 0.13f * K, C);
		}
	}
	else if (Id == TEXT("curse_heavy"))
	{
		// Chair lourde : poids de fonte à anse ouverte, flèche vers le bas
		G.Ring(0.5f, 0.3f, 0.17f, C, 0.08f, PI, 2.f * PI);
		G.Poly({{0.24f, 0.3f}, {0.76f, 0.3f}, {0.94f, 0.94f}, {0.06f, 0.94f}}, C);
		G.Poly({{0.44f, 0.44f}, {0.56f, 0.44f}, {0.56f, 0.64f}, {0.68f, 0.64f}, {0.5f, 0.84f}, {0.32f, 0.64f}, {0.44f, 0.64f}}, D);
	}
	else if (Id == TEXT("caltrop"))
	{
		// Rancune : chausse-trape à quatre pointes
		for (int32 I = 0; I < 3; ++I)
		{
			const float A = -PI * 0.5f + 2.f * PI * static_cast<float>(I) / 3.f;
			const float Cx = FMath::Cos(A);
			const float Sy = FMath::Sin(A);
			G.Poly({{0.5f + Cx * 0.46f, 0.56f + Sy * 0.46f}, {0.5f - Sy * 0.1f, 0.56f + Cx * 0.1f}, {0.5f + Sy * 0.1f, 0.56f - Cx * 0.1f}}, C);
		}
		G.Disc(0.5f, 0.56f, 0.13f, C);
		G.Disc(0.5f, 0.56f, 0.05f, D);
	}
	else if (Id == TEXT("herse") || Id == TEXT("herse_open"))
	{
		const bool bOpen = Id == TEXT("herse_open");
		G.Ring(0.5f, 0.46f, 0.4f, C, 0.08f, PI, 2.f * PI);
		G.Line(0.1f, 0.46f, 0.1f, 0.96f, C, 0.08f);
		G.Line(0.9f, 0.46f, 0.9f, 0.96f, C, 0.08f);
		const float Bottom = bOpen ? 0.44f : 0.9f;
		for (int32 I = 0; I < 3; ++I)
		{
			const float X = 0.3f + 0.2f * static_cast<float>(I);
			G.Line(X, I == 1 ? 0.14f : 0.2f, X, Bottom, C);
			G.Poly({{X - 0.06f, Bottom}, {X + 0.06f, Bottom}, {X, Bottom + 0.1f}}, C);
		}
		if (!bOpen)
		{
			G.Line(0.14f, 0.5f, 0.86f, 0.5f, C, 0.05f);
			G.Line(0.14f, 0.72f, 0.86f, 0.72f, C, 0.05f);
		}
	}
	else if (Id == TEXT("rapide"))
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const float X = 0.14f + 0.34f * static_cast<float>(I);
			G.Poly({{X, 0.14f}, {X + 0.18f, 0.14f}, {X + 0.46f, 0.5f}, {X + 0.18f, 0.86f}, {X, 0.86f}, {X + 0.28f, 0.5f}}, C);
		}
	}
	else if (Id == TEXT("blinde"))
	{
		G.Poly({{0.14f, 0.14f}, {0.86f, 0.14f}, {0.86f, 0.86f}, {0.14f, 0.86f}}, C);
		G.Disc(0.28f, 0.28f, 0.06f, D);
		G.Disc(0.72f, 0.28f, 0.06f, D);
		G.Disc(0.28f, 0.72f, 0.06f, D);
		G.Disc(0.72f, 0.72f, 0.06f, D);
	}
	else if (Id == TEXT("incendiaire"))
	{
		G.Poly({{0.5f, 0.04f}, {0.78f, 0.46f}, {0.8f, 0.68f}, {0.66f, 0.9f}, {0.5f, 0.96f}, {0.34f, 0.9f}, {0.2f, 0.68f}, {0.26f, 0.46f}, {0.38f, 0.5f}}, C);
		G.Poly({{0.5f, 0.56f}, {0.6f, 0.74f}, {0.5f, 0.88f}, {0.4f, 0.74f}}, D);
	}
	else if (Id == TEXT("instable"))
	{
		G.Poly({{0.58f, 0.04f}, {0.22f, 0.54f}, {0.46f, 0.54f}, {0.36f, 0.96f}, {0.8f, 0.4f}, {0.54f, 0.4f}}, C);
	}
	else if (Id == TEXT("lock"))
	{
		G.Ring(0.5f, 0.4f, 0.2f, C, 0.09f, PI, 2.f * PI);
		G.Poly({{0.2f, 0.42f}, {0.8f, 0.42f}, {0.8f, 0.92f}, {0.2f, 0.92f}}, C);
		G.Disc(0.5f, 0.64f, 0.07f, D);
	}
	else { Canvas.Fill(BSPvpDrawImpl::Lozenge(R.Grow(-R.W * 0.2f)), C); }
}

void BSPvpDraw::Rule(IBSPvpCanvas& C, float CenterX, float Y, float Half, const FBSMenuColor& Color, float W)
{
	const FBSMenuColor Clear = Color.WithA(0.f);
	C.RectH(FBSMenuRect{CenterX - Half, Y - W * 0.5f, Half, W}, Clear, Color);
	C.RectH(FBSMenuRect{CenterX, Y - W * 0.5f, Half, W}, Color, Clear);
}

namespace BSPvpDrawImpl
{
	/** Surface des menus posée sur celle du PvP : les touches y ont le même dessin partout. */
	class FMenuOn : public IBSMenuCanvas
	{
	public:
		explicit FMenuOn(IBSPvpCanvas* InOut, const IBSPvpCanvas& InRuler) : Out(InOut), Ruler(InRuler) {}
		virtual float Width() const override { return Ruler.Width(); }
		virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override { return Ruler.TextWidth(Text, Style.Font, Style.Px); }
		virtual FBSMenuPoint ImageSize(const FString&) const override { return FBSMenuPoint{1.f, 1.f}; }

	protected:
		virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override { Out->Rect(R, C); }
		virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override
		{
			for (int32 I = 0; I + 1 < Stops.Num(); ++I)
			{
				const float A = Stops[I].At;
				const float B = Stops[I + 1].At;
				if (bAlongX) { Out->RectH({R.X + R.W * A, R.Y, R.W * (B - A), R.H}, Stops[I].Color, Stops[I + 1].Color); }
				else { Out->RectV({R.X, R.Y + R.H * A, R.W, R.H * (B - A)}, Stops[I].Color, Stops[I + 1].Color); }
			}
		}
		virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override { Out->ImageUv(Path, R, Uv, Tint.A); }
		virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override
		{
			const float Px = Style.Px * Scale;
			const float W = Ruler.TextWidth(Text, Style.Font, Px);
			const float Left = X - (Style.Align == EBSMenuAlign::Center ? W * 0.5f : (Style.Align == EBSMenuAlign::Right ? W : 0.f));
			Out->Text(Left, BaselineY - IBSPvpCanvas::Ascent(Style.Font) * Px, Text, Style.Font, Px, Style.Color);
		}
		virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override { Out->Halo({R.X + R.W * 0.5f, R.Y + R.H * 0.5f}, FMath::Max(R.W, R.H) * 0.5f + Spread, C); }
		virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override { Out->Fill(Points, C); }
		virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override { Out->Outline(Points, T, C, false); }

	private:
		IBSPvpCanvas* Out;
		const IBSPvpCanvas& Ruler;
	};

	constexpr float KeyGap = 6.f;
	/** Dessin un peu plus haut que l'ancien cabochon, centré sur lui : les lignes gardent leur pas. */
	float GlyphHeight(float Px) { return FMath::Max(BSPvpDraw::KeycapHeight(Px) * 1.12f, 32.5f); }
}

void BSPvpDraw::OnMenus(IBSPvpCanvas& C, TFunctionRef<void(IBSMenuCanvas&)> Paint)
{
	BSPvpDrawImpl::FMenuOn Menu(&C, C);
	Paint(Menu);
}

TArray<FString> BSPvpDraw::KeyNames(const FString& Label, bool& bHeld)
{
	const FString Tail(TEXT(" TENU"));
	bHeld = Label.EndsWith(Tail);
	const FString Whole = bHeld ? Label.Mid(0, Label.Len() - Tail.Len()) : Label;
	TArray<FString> Out;
	int32 From = 0;
	for (int32 I = 0; I <= Whole.Len(); ++I)
	{
		if (I < Whole.Len() && !(Whole.Mid(I, 2) == FString(TEXT(", ")))) { continue; }
		const FString One = Whole.Mid(From, I - From);
		From = I + 2;
		if (One == FString(TEXT("CROIX ← →")))
		{
			Out.Add(TEXT("Croix ←"));
			Out.Add(TEXT("Croix →"));
			continue;
		}
		const TCHAR* const Same[][2] = {{TEXT("CLIC G"), TEXT("Clic gauche")}, {TEXT("CLIC D"), TEXT("Clic droit")}, {TEXT("Clic G"), TEXT("Clic gauche")}, {TEXT("Clic D"), TEXT("Clic droit")},
			{TEXT("CLIC MOLETTE"), TEXT("Clic molette")}, {TEXT("MOLETTE"), TEXT("Molette")}, {TEXT("STICK G"), TEXT("Stick G")}, {TEXT("STICK D"), TEXT("Stick D")}, {TEXT("CROIX HAUT"), TEXT("Croix ↑")},
			{TEXT("START"), TEXT("Start")}, {TEXT("VUE"), TEXT("Vue")}, {TEXT("MAJ"), TEXT("Maj")}, {TEXT("ESPACE"), TEXT("Espace")}, {TEXT("ENTRÉE"), TEXT("Entrée")}, {TEXT("ÉCHAP"), TEXT("Échap")}, {TEXT("TAB"), TEXT("Tab")}};
		FString Name = One;
		for (const auto& Pair : Same) { if (One == FString(Pair[0])) { Name = Pair[1]; } }
		if (!Name.IsEmpty()) { Out.Add(Name); }
	}
	return Out;
}

float BSPvpDraw::KeycapWidth(const IBSPvpCanvas& C, const FString& Label, float Px)
{
	using namespace BSPvpDrawImpl;
	const FMenuOn Menu(nullptr, C);
	bool bHeld = false;
	float W = 0.f;
	for (const FString& Name : KeyNames(Label, bHeld)) { W += BSKeyGlyph::Width(Menu, Name, GlyphHeight(Px)) + (W > 0.f ? KeyGap : 0.f); }
	return bHeld ? W + KeyGap + C.TextWidth(TEXT("tenu"), EBSMenuFont::Label, Px) : W;
}

float BSPvpDraw::Keycap(IBSPvpCanvas& C, float X, float Y, const FString& Label, float Px, const FBSPvpPalette& Pal, float Alpha, const FBSMenuColor* Line)
{
	using namespace BSPvpDrawImpl;
	const float H = GlyphHeight(Px);
	const float Mid = Y + KeycapHeight(Px) * 0.5f;
	const float From = X;
	FMenuOn Menu(&C, C);
	bool bHeld = false;
	const bool bWas = C.bExactText;
	C.bExactText = true;
	for (const FString& Name : KeyNames(Label, bHeld))
	{
		if (X > From) { X += KeyGap; }
		BSKeyGlyph::Draw(Menu, X, Mid, Name, H, Alpha);
		X += BSKeyGlyph::Width(Menu, Name, H);
	}
	C.bExactText = bWas;
	if (Line != nullptr) { C.Rect({From, Mid + H * 0.5f + 1.5f, X - From, 2.f}, Line->WithA(Alpha)); }
	if (bHeld)
	{
		const FString Held(TEXT("tenu"));
		C.Text(X + KeyGap, Mid - Px * 0.63f, Held, EBSMenuFont::Label, Px, Pal.Ink.WithA(0.85f * Alpha));
		X += KeyGap + C.TextWidth(Held, EBSMenuFont::Label, Px);
	}
	return X - From;
}

void FBSPvpFitCanvas::EmitMesh(const FBSPvpMesh& Mesh)
{
	FPart P;
	P.Mesh = Mesh;
	// Les formes d'un lot ne partagent aucun sommet, et leurs sommets se suivent : une forme finit où une autre commence
	uint32 Last = 0;
	float X0 = 0.f, X1 = 0.f, Y0 = 0.f, Y1 = 0.f, A = 0.f;
	bool bOpen = false;
	const auto Close = [&]()
	{
		if (!bOpen || A < 0.1f) { return; }
		P.Plates.Add(FBSMenuRect{X0, Y0, X1 - X0, Y1 - Y0});
		P.Solid.Add(A);
	};
	for (int32 I = 0; I + 2 < Mesh.Indices.Num(); I += 3)
	{
		const uint32 Low = FMath::Min(Mesh.Indices[I], FMath::Min(Mesh.Indices[I + 1], Mesh.Indices[I + 2]));
		if (!bOpen || Low > Last)
		{
			Close();
			const FBSMenuPoint& First = Mesh.Points[static_cast<int32>(Low)];
			X0 = X1 = First.X;
			Y0 = Y1 = First.Y;
			A = 0.f;
			bOpen = true;
			Last = Low;
		}
		for (int32 K = 0; K < 3; ++K)
		{
			const uint32 At = Mesh.Indices[I + K];
			const FBSMenuPoint& Q = Mesh.Points[static_cast<int32>(At)];
			X0 = FMath::Min(X0, Q.X);
			X1 = FMath::Max(X1, Q.X);
			Y0 = FMath::Min(Y0, Q.Y);
			Y1 = FMath::Max(Y1, Q.Y);
			A = FMath::Max(A, Mesh.Colors[static_cast<int32>(At)].A);
			Last = FMath::Max(Last, At);
		}
	}
	Close();
	Parts.Add(P);
}

void FBSPvpFitCanvas::EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap)
{
	FPart P;
	P.Kind = 1;
	P.Text = Text;
	P.Style.Font = Font;
	P.Style.Px = Px;
	P.Style.Color = C;
	P.Style.Align = Aligned;
	P.Style.Tracking = Px > 0.f ? Gap * 1000.f / Px : 0.f;
	P.bExact = bExactText;
	P.R = FBSMenuRect{X, BaselineY, TextWidth(Text, Font, Px) + (Gap == 0.f ? 0.f : Gap * static_cast<float>(FMath::Max(BSPvpText::Letters(Text) - 1, 0))), Px};
	Parts.Add(P);
}

void FBSPvpFitCanvas::EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, float InAlpha)
{
	FPart P;
	P.Kind = 2;
	P.Text = Path;
	P.R = R;
	P.Uv = Uv;
	P.Style.Color.A = InAlpha;
	Parts.Add(P);
}

void FBSPvpFitCanvas::Finish()
{
	Flush();
	/** Reçoit le résultat : un maillage revient par son numéro (l'étendue d'une lueur), ses plaques ne se dessinent pas. */
	class FBack : public IBSMenuCanvas
	{
	public:
		FBack(IBSPvpCanvas& InOut, const TArray<FPart>& InParts, bool bInContrast) : Out(InOut), All(InParts), bDense(bInContrast) {}
		virtual float Width() const override { return Out.Width(); }
		virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override
		{
			const float Gap = Style.Tracking * Style.Px / 1000.f;
			return Out.TextWidth(Text, Style.Font, Style.Px) + (Gap == 0.f ? 0.f : Gap * static_cast<float>(FMath::Max(BSPvpText::Letters(Text) - 1, 0)));
		}
		virtual FBSMenuPoint ImageSize(const FString&) const override { return FBSMenuPoint{1.f, 1.f}; }

	protected:
		virtual void DrawBox(const FBSMenuRect&, const FBSMenuColor&) override {}
		virtual void DrawGradient(const FBSMenuRect&, bool, const TArray<FBSMenuStop>&) override {}
		virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override { Out.PutImage(Path, R, Uv, Tint.A); }
		virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override
		{
			const float Share = Style.Align == EBSMenuAlign::Center ? 0.5f : (Style.Align == EBSMenuAlign::Right ? 1.f : 0.f);
			Out.PutText(X - TextWidth(Text, Style) * Share, BaselineY, Text, Style.Font, Style.Px * Scale, Style.Color, Style.Tracking * Style.Px / 1000.f);
		}
		virtual void DrawGlow(const FBSMenuRect&, float Number, const FBSMenuColor&) override
		{
			FBSPvpMesh Mesh = All[FMath::RoundToInt(Number)].Mesh;
			if (bDense)
			{
				// Contraste : mêmes plaques épaissies que dans les menus
				for (FBSMenuColor& C : Mesh.Colors) { if (C.R + C.G + C.B < 0.6f && C.A > 0.25f) { C.A = 1.f - (1.f - C.A) * 0.4f; } }
			}
			Out.PutMesh(Mesh);
		}

	private:
		IBSPvpCanvas& Out;
		const TArray<FPart>& All;
		bool bDense;
	};
	const FBSComfort Comfort = BSComfort::Get();
	FBack Back(Inner, Parts, Comfort.bContrast);
	FBSTextFit Fit(Back, Comfort.TextScale, Comfort.bContrast, 0.f);
	for (int32 I = 0; I < Parts.Num(); ++I)
	{
		const FPart& P = Parts[I];
		if (P.Kind == 0)
		{
			for (int32 K = 0; K < P.Plates.Num(); ++K) { Fit.Box(P.Plates[K], FBSMenuColor{1.f, 1.f, 1.f, P.Solid[K]}); }
			Fit.Glow(FBSMenuRect{0.f, 0.f, 1.f, 1.f}, static_cast<float>(I), FBSMenuColor{1.f, 1.f, 1.f, 1.f});
		}
		else if (P.Kind == 1)
		{
			// Un texte centré à la main se reconnaît à sa place au milieu de sa plaque : il doit grandir des deux côtés
			FBSMenuTextStyle Style = P.Style;
			const float Mid = P.R.X + P.R.W * 0.5f;
			if (Style.Align == EBSMenuAlign::Left)
			{
				float Small = 1.0e9f;
				for (int32 J = 0; J < I; ++J)
				{
					for (const FBSMenuRect& R : Parts[J].Plates)
					{
						const bool bHolds = R.X <= P.R.X && R.Right() >= P.R.Right() && R.Y <= P.R.Y - P.R.H * 0.5f && R.Bottom() >= P.R.Y && R.H >= P.R.H;
						if (!bHolds || R.W * R.H >= Small) { continue; }
						Small = R.W * R.H;
						Style.Align = FMath::Abs(R.X + R.W * 0.5f - Mid) < 1.5f ? EBSMenuAlign::Center : EBSMenuAlign::Left;
					}
				}
			}
			const float Share = Style.Align == EBSMenuAlign::Center ? 0.5f : (Style.Align == EBSMenuAlign::Right ? 1.f : 0.f);
			Fit.bExactText = P.bExact;
			Fit.Text(P.R.X + P.R.W * Share, P.R.Y, P.Text, Style);
			Fit.bExactText = false;
		}
		else { Fit.Image(P.Text, P.R, P.Uv, P.Style.Color); }
	}
	Fit.Solve();
	Fit.Replay();
	Parts.Reset();
}

TArray<FString> BSPvpDraw::Wrap(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width)
{
	TArray<FString> Out;
	FString Line;
	for (const FString& W : BSPvpText::Words(Text))
	{
		const FString Next = Line.IsEmpty() ? W : Line + FString(TEXT(" ")) + W;
		if (!Line.IsEmpty() && C.TextWidth(Next, Font, Px) > Width)
		{
			Out.Add(Line);
			Line = W;
		}
		else { Line = Next; }
	}
	if (!Line.IsEmpty()) { Out.Add(Line); }
	return Out;
}

FString BSPvpDraw::Fit(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width)
{
	if (C.TextWidth(Text, Font, Px) <= Width) { return Text; }
	const FString Dots(TEXT("\u2026"));
	const FString Space(TEXT(" "));
	FString Out;
	for (const FString& W : BSPvpText::Words(Text))
	{
		const FString Next = Out.IsEmpty() ? W : Out + Space + W;
		if (C.TextWidth(Next + Space + Dots, Font, Px) > Width) { break; }
		Out = Next;
	}
	while (Out.EndsWith(TEXT(" ")) || Out.EndsWith(TEXT(":")) || Out.EndsWith(TEXT(",")) || Out.EndsWith(TEXT("."))) { Out = Out.Mid(0, Out.Len() - 1); }
	return Out.IsEmpty() ? Dots : Out + Space + Dots;
}

TArray<FString> BSPvpDraw::TwoLines(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width)
{
	const TArray<FString> W = BSPvpText::Words(Text);
	TArray<FString> Best{Text};
	if (W.Num() < 2 || C.TextWidth(Text, Font, Px) <= Width) { return Best; }
	float BestW = 1.0e9f;
	for (int32 Cut = 1; Cut < W.Num(); ++Cut)
	{
		FString A = W[0];
		FString B = W[Cut];
		for (int32 I = 1; I < Cut; ++I) { A = A + FString(TEXT(" ")) + W[I]; }
		for (int32 I = Cut + 1; I < W.Num(); ++I) { B = B + FString(TEXT(" ")) + W[I]; }
		const float Wide = FMath::Max(C.TextWidth(A, Font, Px), C.TextWidth(B, Font, Px));
		if (Wide < BestW)
		{
			BestW = Wide;
			Best = TArray<FString>{A, B};
		}
	}
	return Best;
}
