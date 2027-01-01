#include "UI/Hud/BSRunHudGauges.h"
#include "Core/BSLangue.h"

#include "UI/Hud/BSRunHudStats.h"
#include "UI/BSComfort.h"
#include "UI/BSHudModels.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSRunHudGaugesDetail
{
	constexpr FBSMenuColor Ink = BSRunHudGauges::NumberPlate;
	constexpr FBSMenuColor GaugeWhite{1.f, 1.f, 1.f, 1.f};
	/** Demi-hauteur de la lame, place de la garde à gauche, longueur de la pointe. */
	constexpr float BladeHalf = 11.f;
	constexpr float GuardW = 20.f;
	constexpr float TipW = 42.f;

	FBSMenuColor Mix(const FBSMenuColor& A, const FBSMenuColor& B, float K)
	{
		return FBSMenuColor{A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K, A.A};
	}

	/** Fenêtre ouverte (second appui, croissants dehors) : blanc chaud. L'orange dirait « feu », l'or « récompense ». */
	constexpr FBSMenuColor OpenWindow{1.f, 0.97f, 0.90f, 1.f};

	/** Contour octogonal d'épaisseur T, posé sur les pans coupés du cadre forgé ; Cut : côté d'un coin coupé. */
	void Octagon(IBSMenuCanvas& C, const FBSMenuRect& R, float Cut, float T, const FBSMenuColor& Tint)
	{
		C.Box({R.X + Cut, R.Y, R.W - 2.f * Cut, T}, Tint);
		C.Box({R.X + Cut, R.Bottom() - T, R.W - 2.f * Cut, T}, Tint);
		C.Box({R.X, R.Y + Cut, T, R.H - 2.f * Cut}, Tint);
		C.Box({R.Right() - T, R.Y + Cut, T, R.H - 2.f * Cut}, Tint);
		// Pans à 45° : marches d'un pixel, sans maillage ; Slate n'offre pas de ligne sur cette surface
		for (float D = 0.f; D < Cut; D += 1.f)
		{
			const float Up = Cut - D - 1.f;
			C.Box({R.X + D, R.Y + Up, T, 1.f}, Tint);
			C.Box({R.Right() - D - T, R.Y + Up, T, 1.f}, Tint);
			C.Box({R.X + D, R.Bottom() - Up - 1.f, T, 1.f}, Tint);
			C.Box({R.Right() - D - T, R.Bottom() - Up - 1.f, T, 1.f}, Tint);
		}
	}

	/** Garde du polygone convexe la part où A·x + B·y ≤ D. */
	TArray<FBSMenuPoint> Cut(const TArray<FBSMenuPoint>& P, float A, float B, float D)
	{
		TArray<FBSMenuPoint> Kept;
		for (int32 I = 0; I < P.Num(); ++I)
		{
			const FBSMenuPoint& From = P[I];
			const FBSMenuPoint& To = P[(I + 1) % P.Num()];
			const float F = A * From.X + B * From.Y - D;
			const float T = A * To.X + B * To.Y - D;
			if (F <= 0.f) { Kept.Add(From); }
			if ((F < 0.f && T > 0.f) || (F > 0.f && T < 0.f))
			{
				const float K = F / (F - T);
				Kept.Add(FBSMenuPoint{From.X + (To.X - From.X) * K, From.Y + (To.Y - From.Y) * K});
			}
		}
		return Kept;
	}

	void Fill(IBSMenuCanvas& C, const TArray<FBSMenuPoint>& P, const FBSMenuColor& Tint)
	{
		if (P.Num() >= 3) { C.Poly(P, Tint); }
	}

	/** Lame à un tranchant : dos droit en haut, pointe à droite. Grow : débord sur tout le tour. */
	TArray<FBSMenuPoint> Blade(float X0, float X1, float Y, float Grow)
	{
		const float H = BladeHalf + Grow;
		return {{X0 - Grow, Y - H}, {X1 - TipW, Y - H}, {X1 + Grow * 1.6f, Y + H * 0.35f}, {X1 - 12.f, Y + H}, {X0 - Grow, Y + H}};
	}

	/**
	 * Ce qui reste de la lame jusqu'à X : la cassure est en dents, pas un trait droit, et se lit comme un métal rompu.
	 * Deux biseaux : dos clair, tranchant plus sombre.
	 */
	void Steel(IBSMenuCanvas& C, const TArray<FBSMenuPoint>& Whole, float X, float Y, const FBSMenuColor& Back, const FBSMenuColor& Edge)
	{
		const float Ridge = Y - 1.f;
		const TArray<FBSMenuPoint> Up = Cut(Whole, 0.f, 1.f, Ridge);
		const TArray<FBSMenuPoint> Low = Cut(Whole, 0.f, -1.f, -Ridge);
		const float Notch = Y + 5.f;
		// Trois pentes qui se répondent, à 40° environ : la limite passe par (X, arête)
		Fill(C, Cut(Up, 1.f, 0.75f, X + 0.75f * Ridge), Back);
		Fill(C, Cut(Cut(Low, 0.f, 1.f, Notch), 1.f, -1.1f, X - 1.1f * Ridge), Edge);
		Fill(C, Cut(Cut(Low, 0.f, -1.f, -Notch), 1.f, 1.2f, X + 6.6f + 1.2f * Notch), Edge);
	}
}

namespace BSRunHudGaugesDetail
{
	/** Ce que le chiffre de vie prend de plus vers le haut quand le joueur agrandit les textes. */
	float NumberRise() { return (BSComfort::Grown(36.f) - 36.f) * 0.75f; }
	/** Taille finale d'un chiffre posé au pixel : celle que veut le joueur, jamais sous 20 px, même avec un HUD réduit. */
	float Sized(float Px, float Zoom) { return FMath::Max(BSComfort::Grown(Px), BSComfort::FloorPx / FMath::Max(Zoom, 0.1f)); }
	/** Le temps de sa vie, les textes dessinés sur C gardent la taille demandée. */
	struct FKeepSize
	{
		explicit FKeepSize(IBSMenuCanvas& InC) : C(InC), bWas(InC.bExactText) { C.bExactText = true; }
		~FKeepSize() { C.bExactText = bWas; }
		IBSMenuCanvas& C;
		bool bWas;
	};
	/** Nom gravé sous une plaque : les deux longs perdent leur second mot, sans quoi ils descendraient sous 20 px. */
	// Le reste garde son nom français : BSKeyGlyph y reconnaît la souris, et traduit ce qu'il grave
	FString SlotKey(const FString& Key)
	{
		if (Key == FString(TEXT("Retour arrière"))) { return BS_TR("touche|Retour"); }
		return Key == FString(TEXT("Verr. Maj")) ? BS_TR("Verr.") : Key;
	}
	/** Dessin de la touche sous une case : sa lettre fait au moins 20 px, et suit la taille de texte. */
	float SlotKeyH() { return 34.f * FMath::Clamp(BSComfort::Get().TextScale, 1.f, 1.3f); }
}

namespace BSRunHudGaugesDetail
{
	/** Hasard figé : le même métal à chaque image et sur chaque machine. */
	float Grit(int32 Seed)
	{
		const uint32 V = (static_cast<uint32>(Seed) * 2654435761u) ^ 0x5bd1e995u;
		return static_cast<float>((V ^ (V >> 15)) % 1000u) / 999.f;
	}

	/** Où finit la lame à la hauteur At : tout droit, puis la pointe. */
	float TipAt(float X1, float Y, float At)
	{
		const float Point = Y + BladeHalf * 0.35f;
		if (At <= Point) { return X1 - TipW * FMath::Clamp((Point - At) / (Point - Y + BladeHalf), 0.f, 1.f); }
		return X1 - 12.f * FMath::Clamp((At - Point) / (Y + BladeHalf - Point), 0.f, 1.f);
	}

	/** Ce qui rend l'acier brossé : reflets, grain en long, fil clair jusqu'à la pointe, coups reçus. Un seul maillage. */
	FBSMenuMesh Brushing(float X0, float X1, float End, float Y, const FBSMenuColor& Tint, float Share)
	{
		FBSMenuMesh M;
		const float Ridge = Y - 1.f;
		// Tout reste en deçà de la cassure, et suit la pointe quand elle est encore là
		const float Break = End - 3.f;
		const auto Stop = [&](float At, float Air) { return FMath::Min(Break, TipAt(X1, Y, At) - Air); };
		/** Bande couchée de From à la cassure ou à la pointe, plus claire ou plus sombre de haut en bas. */
		const auto Band = [&](float From, float To, float Top, float Low, const FBSMenuColor& Up, const FBSMenuColor& Down, float Air)
		{
			const float A = FMath::Min(To, Stop(Top, Air));
			const float B = FMath::Min(To, Stop(Low, Air));
			if (FMath::Min(A, B) - From < 1.f) { return; }
			M.Quad({From, Top}, {A, Top}, {B, Low}, {From, Low}, Up, Up, Down, Down);
		};
		const auto Fade = [&](float Top, float Low, const FBSMenuColor& Up, const FBSMenuColor& Down)
		{
			constexpr int32 Slices = 5;
			for (int32 I = 0; I < Slices; ++I)
			{
				const float A = static_cast<float>(I) / static_cast<float>(Slices);
				const float B = static_cast<float>(I + 1) / static_cast<float>(Slices);
				Band(X0, X1, Top + (Low - Top) * A, Top + (Low - Top) * B, Mix(Up, Down, A).WithA(Up.A + (Down.A - Up.A) * A), Mix(Up, Down, B).WithA(Up.A + (Down.A - Up.A) * B), 0.f);
			}
		};
		// Le dos prend la lumière en haut, le biseau remonte vers le fil
		Fade(Y - BladeHalf, Y - 7.5f, GaugeWhite.WithA(0.34f), GaugeWhite.WithA(0.05f));
		Fade(Y - 7.5f, Ridge, Ink.WithA(0.f), Ink.WithA(0.22f));
		Fade(Ridge, Y + 4.4f, Ink.WithA(0.26f), Ink.WithA(0.f));
		Fade(Y + 4.4f, Y + BladeHalf, GaugeWhite.WithA(0.f), GaugeWhite.WithA(0.26f));
		// Reflets larges, en travers : l'acier n'est jamais d'un seul ton
		const float Flat = FMath::Min(Break, X1 - TipW);
		for (int32 I = 0; I < 4; ++I)
		{
			const float From = X0 + (X1 - X0) * (0.04f + 0.23f * static_cast<float>(I) + 0.08f * Grit(I + 40));
			const float To = FMath::Min(From + 34.f + 40.f * Grit(I + 50), Flat);
			if (To - From < 12.f) { continue; }
			const float Mid = (From + To) * 0.5f;
			const FBSMenuColor Lit = GaugeWhite.WithA(I % 2 == 0 ? 0.24f : 0.12f);
			const FBSMenuColor Off = GaugeWhite.WithA(0.f);
			constexpr int32 Steps = 4;
			for (int32 K = 0; K < Steps; ++K)
			{
				const float A = static_cast<float>(K) / static_cast<float>(Steps);
				const float B = static_cast<float>(K + 1) / static_cast<float>(Steps);
				const FBSMenuColor Ca = Off.WithA(Lit.A * A);
				const FBSMenuColor Cb = Off.WithA(Lit.A * B);
				M.Quad({From + (Mid - From) * A, Y - BladeHalf}, {From + (Mid - From) * B, Y - BladeHalf}, {From + (Mid - From) * B, Y + BladeHalf}, {From + (Mid - From) * A, Y + BladeHalf}, Ca, Cb, Cb, Ca);
				M.Quad({To - (To - Mid) * A, Y - BladeHalf}, {To - (To - Mid) * B, Y - BladeHalf}, {To - (To - Mid) * B, Y + BladeHalf}, {To - (To - Mid) * A, Y + BladeHalf}, Ca, Cb, Cb, Ca);
			}
		}
		// Grain du brossage : traits fins, longs, clairs et sombres mêlés, jusque dans la pointe
		for (int32 I = 0; I < 50; ++I)
		{
			const bool bTip = I >= 44;
			const float From = bTip ? X1 - TipW - 34.f + 30.f * Grit(I * 3 + 1) : X0 + (X1 - X0 - TipW) * Grit(I * 3 + 1);
			const float At = Y - BladeHalf + 1.5f + (2.f * BladeHalf - 5.f) * Grit(I * 3 + 3);
			Band(From, From + 26.f + 96.f * Grit(I * 3 + 2), At, At + 1.f, (I % 2 == 0 ? GaugeWhite : Ink).WithA(0.10f + 0.14f * Grit(I + 90)), (I % 2 == 0 ? GaugeWhite : Ink).WithA(0.10f + 0.14f * Grit(I + 90)), 2.f);
		}
		// Arête, puis fil : la seule ligne franchement blanche. Il remonte jusqu'au bout de la pointe
		const FBSMenuColor Edge = Mix(Tint, GaugeWhite, 0.86f);
		Band(X0, X1, Ridge - 0.5f, Ridge + 0.5f, GaugeWhite.WithA(0.38f), GaugeWhite.WithA(0.38f), 0.f);
		Band(X0, X1 - 12.f, Y + BladeHalf - 3.5f, Y + BladeHalf - 2.f, GaugeWhite.WithA(0.22f), GaugeWhite.WithA(0.22f), 0.f);
		Band(X0, X1 - 12.f, Y + BladeHalf - 2.f, Y + BladeHalf, Edge, Edge, 0.f);
		if (Break >= X1)
		{
			const FBSMenuPoint Point{X1, Y + BladeHalf * 0.35f};
			M.Quad({X1 - 13.5f, Y + BladeHalf - 2.f}, {Point.X - 3.5f, Point.Y}, Point, {X1 - 12.f, Y + BladeHalf}, Edge);
			M.Quad({X1 - TipW, Y - BladeHalf}, Point, {Point.X - 3.5f, Point.Y}, {X1 - TipW, Y - BladeHalf + 1.3f}, GaugeWhite.WithA(0.45f));
		}
		// Usure : une rayure et une brèche de plus à chaque sixième de vie perdue
		const int32 Worn = 1 + FMath::FloorToInt((1.f - Share) * 6.f);
		for (int32 I = 0; I < Worn; ++I)
		{
			const float At = X0 + (X1 - X0) * (0.07f + 0.13f * static_cast<float>((I * 3) % 7) + 0.05f * Grit(I + 7));
			if (At > Flat - 11.f) { continue; }
			const float Deep = 3.f + 3.f * Grit(I + 17);
			const FBSMenuPoint Notch{At - 0.5f, Y + BladeHalf - Deep};
			M.Quad({At - 4.f, Y + BladeHalf + 0.5f}, Notch, Notch, {At + 5.f, Y + BladeHalf + 0.5f}, Ink);
			const float Low = Y - Deep * 0.3f;
			M.Quad({At - 14.f, Y - 7.5f}, {At + 6.f, Low - 1.5f}, {At + 6.f, Low - 0.5f}, {At - 14.f, Y - 6.5f}, Ink.WithA(0.42f));
			M.Quad({At - 14.f, Y - 6.5f}, {At + 6.f, Low - 0.5f}, {At + 6.f, Low + 0.5f}, {At - 14.f, Y - 5.5f}, GaugeWhite.WithA(0.3f));
		}
		return M;
	}

	/** Le brossage gardé d'une image à l'autre : il ne se recalcule que si la vie, sa couleur ou la place changent. */
	struct FKeptBrushing
	{
		float Of[8] = {};
		FBSMenuMeshRef Mesh;
	};
	FBSMenuMeshRef KeptBrushing(float X0, float X1, float End, float Y, const FBSMenuColor& Tint, float Share)
	{
		static FKeptBrushing Kept;
		const float Of[8] = {X0, X1, End, Y, Tint.R, Tint.G, Tint.B, Share};
		bool bSame = Kept.Mesh != nullptr;
		for (int32 I = 0; I < 8; ++I) { bSame = bSame && Of[I] == Kept.Of[I]; }
		if (!bSame)
		{
			Kept.Mesh = std::make_shared<const FBSMenuMesh>(Brushing(X0, X1, End, Y, Tint, Share));
			for (int32 I = 0; I < 8; ++I) { Kept.Of[I] = Of[I]; }
		}
		return Kept.Mesh;
	}

	/** Lame en acier brossé jusqu'à End. */
	void Brushed(IBSMenuCanvas& C, const TArray<FBSMenuPoint>& Whole, float X0, float X1, float End, float Y, const FBSMenuColor& Tint, float Share)
	{
		Steel(C, Whole, End, Y, Mix(Tint, GaugeWhite, 0.18f), Mix(Tint, Ink, 0.42f));
		if (End - X0 >= 11.f) { C.Mesh(KeptBrushing(X0, X1, End, Y, Tint, Share)); }
	}

	/** Bord en dents de la cassure, de haut en bas. */
	TArray<FBSMenuPoint> BreakLine(float X, float Y)
	{
		return {{X + 7.5f, Y - BladeHalf}, {X, Y - 1.f}, {X + 6.6f, Y + 5.f}, {X - 0.6f, Y + BladeHalf}};
	}

	/** Morceau que le dernier coup a cassé : il bascule, tombe et s'éteint. Plus la perte est grande, plus il est long. */
	void Shards(IBSMenuCanvas& C, const FBSRunHudVitals& V, float X0, float Long, float Y)
	{
		constexpr float LifeS = 0.6f;
		if (V.ShardAge >= LifeS || V.ShardFrom <= V.ShardTo) { return; }
		const float T = V.ShardAge;
		const float Fade = 1.f - FMath::Square(T / LifeS);
		const float From = X0 + Long * V.ShardTo;
		const float Wide = FMath::Clamp(Long * (V.ShardFrom - V.ShardTo), 10.f, 90.f);
		// Les miettes d'abord, le gros éclat par-dessus
		for (int32 I = 3; I >= 0; --I)
		{
			const bool bMain = I == 0;
			const float W = bMain ? Wide * 0.5f : 4.f + 5.f * Grit(I + 60);
			const float H = bMain ? BladeHalf * 0.8f : 3.f + 3.f * Grit(I + 70);
			const float Cx = From + Wide * (bMain ? 0.5f : 0.3f * static_cast<float>(I)) + (bMain ? 60.f : 130.f * (static_cast<float>(I) - 1.4f)) * T;
			const float Cy = Y - (bMain ? 130.f : 190.f + 70.f * Grit(I + 30)) * T + 520.f * T * T;
			const float Turn = (bMain ? 2.6f : 7.f) * T * (I % 2 == 0 ? 1.f : -1.f);
			const float Co = FMath::Cos(Turn);
			const float Si = FMath::Sin(Turn);
			const auto At = [&](float Px, float Py) { return FBSMenuPoint{Cx + Px * Co - Py * Si, Cy + Px * Si + Py * Co}; };
			C.Poly({At(-W - 2.f, -H - 1.f), At(W, -H - 3.f), At(W + 4.f, H * 0.4f), At(-W * 0.4f, H + 3.f)}, Ink.WithA(0.8f * Fade));
			C.Poly({At(-W, -H * 0.5f), At(W - 2.f, -H), At(W + 1.f, H * 0.3f), At(-W * 0.4f, H)}, Mix(BSRunHudGauges::Whole, GaugeWhite, bMain ? 0.35f : 0.7f).WithA(Fade));
			// Le gros éclat garde les deux pans de la lame et son fil clair
			if (bMain)
			{
				C.Poly({At(-W * 0.75f, H * 0.05f), At(W, -H * 0.25f), At(W + 1.f, H * 0.3f), At(-W * 0.4f, H)}, FBSMenuColor::Hex(0x7C868C).WithA(Fade));
				C.Stroke({At(-W * 0.4f, H), At(W + 1.f, H * 0.3f)}, 1.6f, GaugeWhite.WithA(Fade));
			}
		}
	}

	/** Vie basse : le métal rougeoie à la cassure, comme sorti du feu. */
	void Embers(IBSMenuCanvas& C, float End, float X0, float Y, float Heat)
	{
		constexpr FBSMenuColor Coal{1.f, 0.36f, 0.10f, 1.f};
		constexpr FBSMenuColor Bright{1.f, 0.80f, 0.46f, 1.f};
		const float Back = FMath::Min(46.f, FMath::Max(End - X0 - 2.f, 0.f));
		C.Gradient({End - Back, Y - BladeHalf, Back, 2.f * BladeHalf}, true, {{0.f, Coal.WithA(0.f)}, {1.f, Coal.WithA(0.75f * Heat)}});
		C.Glow({End, Y - 7.f, 4.f, 14.f}, 15.f, Coal.WithA(0.42f * Heat));
		C.Stroke(BreakLine(End, Y), 4.5f, Coal.WithA(0.9f * Heat));
		C.Stroke(BreakLine(End, Y), 1.8f, Bright.WithA(Heat));
	}
}

FBSRunHudVitals FBSRunHudVitals::From(const FBSHealthBarModel& Life, const FBSMenuColor& Mid, const FBSMenuColor& Low)
{
	FBSRunHudVitals V;
	V.Share = Life.Ratio();
	V.Trail = Life.HasTrail() ? Life.TrailRatio() : V.Share;
	V.Current = Life.ShownCurrent();
	V.Max = Life.ShownMax();
	V.bLow = Life.Band() == EBSHpBand::Low;
	V.Fill = Life.Band() == EBSHpBand::High ? BSRunHudGauges::Whole : (V.bLow ? Low : Mid);
	V.Flash = FMath::Max(Life.HealFlash(), Life.HitFlash());
	V.ShardFrom = Life.ShardFrom();
	V.ShardTo = Life.ShardTo();
	V.ShardAge = Life.ShardAge();
	V.Ember = V.bLow ? FMath::Clamp(0.55f + 0.75f * Life.LowPulse(), 0.f, 1.f) : 0.f;
	return V;
}

FString BSRunHudGauges::CrescentLine(const FBSRunHudCrescents& V)
{
	if (V.Total <= 0) { return FString(); }
	if (V.Next == 2) { return BS_TR("Croissants déployés · Finisher prêt"); }
	if (V.Next < 0) { return BS_TR("Croissants en retour"); }
	return BS_SAY("Croissants à lancer %d / %d", V.Ready, V.Total);
}

FBSMenuRect BSRunHudGauges::Room(float ScreenW, const FBSRunHudGaugeLayout& L, float Zoom)
{
	const float Top = L.BladeY - 50.f - BSRunHudGaugesDetail::NumberRise();
	const float Bottom = L.BladeY + 26.f + L.SlotPx + 14.f + BSRunHudGaugesDetail::SlotKeyH();
	return FBSMenuRect{ScreenW * 0.5f + (L.Side - 26.f) * Zoom, IBSMenuCanvas::Height - (IBSMenuCanvas::Height - Top) * Zoom, (L.BladeW + 26.f) * Zoom, (Bottom - Top) * Zoom};
}

void BSRunHudGauges::PaintVitals(IBSMenuCanvas& Full, const FBSRunHudGaugeLayout& L, const FBSRunHudVitals& V, float Alpha, float Zoom)
{
	using namespace BSRunHudGaugesDetail;
	const FBSMenuLayer Fade(Full, Alpha);
	FBSRunHudZoom C(Full, Zoom, 0.f, IBSMenuCanvas::Height * (1.f - Zoom));
	const float X = C.Width() * 0.5f + L.Side;
	const float X0 = X + GuardW;
	const float X1 = X + L.BladeW;
	const float Y = L.BladeY;
	// Le chiffre vit au-dessus de la lame, sur l'encre : elle peut être claire ou rouge sans jamais l'avaler
	const float Rise = NumberRise();
	C.Gradient({X0 - 12.f, Y - 50.f - Rise, L.BladeW, 38.f + Rise}, true, {{0.f, NumberPlate.WithA(0.f)}, {0.05f, NumberPlate.WithA(0.82f)}, {0.6f, NumberPlate.WithA(0.72f)}, {1.f, NumberPlate.WithA(V.Lives > 0 ? 0.6f : 0.f)}});
	const FString Now = FString::FromInt(V.Current);
	FBSMenuTextStyle Big = BSMenuDraw::Number(Sized(36.f, Zoom), V.bLow ? Mix(NumberInk, V.Fill, 0.35f) : NumberInk);
	Big.Shadow = 2.f;
	const float Base = Y - BladeHalf - 9.f;
	FBSMenuTextStyle Of = BSMenuDraw::Strong(Sized(21.f, Zoom), BSMenuTint::Soft);
	Of.Shadow = 2.f;
	{
		const FKeepSize Keep(C);
		C.Text(X0, Base, Now, Big, L.bReduceMotion ? 1.f : 1.f + 0.14f * V.Flash);
		C.Text(X0 + C.TextWidth(Now, Big) + 8.f, Base, FString(TEXT("/ ")) + FString::FromInt(V.Max), Of);
	}

	const TArray<FBSMenuPoint> Whole01 = Blade(X0, X1, Y, 0.f);
	const float Long = X1 - X0;
	const float Share = FMath::Clamp(V.Share, 0.f, 1.f);
	Fill(C, Blade(X0, X1, Y, 4.f), Ink.WithA(0.86f));
	// La part perdue garde la forme de la lame, éteinte
	Fill(C, Whole01, FBSMenuColor::Hex(0x1C2127));
	if (V.Trail > Share + 0.001f) { Steel(C, Whole01, V.Trail >= 0.999f ? X1 + 60.f : X0 + Long * V.Trail, Y, FBSMenuColor::Hex(0x857364), FBSMenuColor::Hex(0x564A41)); }
	if (Share > 0.f)
	{
		// Pleine, la cassure tombe au-delà de la pointe ; à 1 PV il reste un éclat contre la garde
		const float End = Share >= 0.999f ? X1 + 60.f : X0 + FMath::Max(Long * Share, 5.f);
		Brushed(C, Whole01, X0, X1, End, Y, V.Fill, Share);
		if (V.Flash > 0.f)
		{
			const FBSMenuColor Hot = GaugeWhite.WithA((L.bPhotosensitive ? 0.2f : 0.55f) * V.Flash);
			Steel(C, Whole01, End, Y, Hot, Hot);
		}
		if (V.Ember > 0.f && Share < 0.97f) { Embers(C, End, X0, Y, L.bPhotosensitive ? 0.8f : V.Ember); }
	}
	// Encoches au quart, sur le dos : la part se lit d'un coup d'œil, sans le chiffre
	for (int32 I = 1; I < 4; ++I)
	{
		const float At = X0 + Long * 0.25f * static_cast<float>(I);
		C.Poly({{At - 4.f, Y - BladeHalf - 0.5f}, {At + 4.f, Y - BladeHalf - 0.5f}, {At, Y - BladeHalf + 6.f}}, Ink.WithA(0.9f));
	}
	if (!L.bReduceMotion) { Shards(C, V, X0, Long, Y); }
	// Garde : rouge avec la vie basse, comme la lame
	const FBSMenuColor Metal = V.bLow ? V.Fill : BSMenuTint::Steel;
	C.Poly({{X0 - 13.f, Y - 19.f}, {X0 - 5.f, Y - 22.f}, {X0 - 3.f, Y + 22.f}, {X0 - 11.f, Y + 19.f}}, Ink.WithA(0.9f));
	C.Poly({{X0 - 11.f, Y - 16.f}, {X0 - 6.f, Y - 18.f}, {X0 - 5.f, Y + 18.f}, {X0 - 10.f, Y + 16.f}}, Metal);

	if (V.HeatMax > 0)
	{
		// Chaleur de l'arme : un poinçon par cran, blanc une fois gagné ; empilés contre la garde, au plus près du héros
		const float Step = 34.f / static_cast<float>(FMath::Max(V.HeatMax, 2) - 1);
		const bool bFull = V.Heat >= V.HeatMax;
		for (int32 I = 0; I < V.HeatMax; ++I)
		{
			const float Cy = Y + 17.f - Step * static_cast<float>(I);
			const float Cx = X - 6.f;
			const auto Punch = [Cx, Cy](float R) { return TArray<FBSMenuPoint>{{Cx, Cy - R}, {Cx + R, Cy}, {Cx, Cy + R}, {Cx - R, Cy}}; };
			const bool bLit = I < V.Heat;
			if (bLit && bFull && !L.bPhotosensitive) { C.Glow({Cx - 3.f, Cy - 3.f, 6.f, 6.f}, 14.f, GaugeWhite.WithA(0.5f)); }
			C.Poly(Punch(8.f), Ink.WithA(0.85f));
			C.Poly(Punch(5.5f), bLit ? GaugeWhite : BSMenuTint::Steel.WithA(0.3f));
		}
	}
	if (V.Lives > 0)
	{
		// Vies de réserve : traits droits, pleins tant qu'il en reste, vers la pointe
		float At = X1 - 4.f - 16.f * static_cast<float>(V.Lives);
		C.Text(At - 8.f, Base, BS_TR("Vies"), BSMenuDraw::Body(20.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
		for (int32 I = 0; I < V.Lives; ++I)
		{
			const FBSMenuRect Tick{At + 7.f, Base - 17.f, 7.f, 19.f};
			if (I < V.LivesLeft) { C.Box(Tick, NumberInk); }
			else { C.Frame(Tick, 1.f, BSMenuTint::Dim); }
			At += 16.f;
		}
	}
}

void BSRunHudGauges::PaintSlots(IBSMenuCanvas& Full, const FBSRunHudGaugeLayout& L, const TArray<FBSRunHudSlot>& Slots, const FBSRunHudCrescents& Crescents, float Alpha, float Zoom)
{
	using namespace BSRunHudGaugesDetail;
	const FBSMenuLayer Fade(Full, Alpha);
	FBSRunHudZoom C(Full, Zoom, 0.f, IBSMenuCanvas::Height * (1.f - Zoom));
	const float Px = L.SlotPx;
	const float Y = L.BladeY + 26.f;
	float X = C.Width() * 0.5f + L.Side;
	/** Ce que feront les croissants, à droite des plaques. */
	const float Next = Y + 25.f;
	int32 Shown = 0;
	bool bLesson = false;
	for (const FBSRunHudSlot& One : Slots)
	{
		Shown += One.bShown ? 1 : 0;
		bLesson = bLesson || One.bLesson;
	}
	const float Words = X + (Px + L.SlotGap) * static_cast<float>(Shown);
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const FBSRunHudSlot& S = Slots[I];
		if (!S.bShown) { continue; }
		// Pendant une leçon, la plaque à presser reste seule en pleine lumière
		const FBSMenuLayer Light(C, bLesson && !S.bLesson ? 0.35f : 1.f);
		const bool bAgain = !S.Again.IsEmpty();
		const bool bReady = S.Ready >= 1.f || bAgain;
		const FBSMenuColor Tone = S.bGauge ? BSMenuTint::Ink : BSMenuTint::Steel;
		const FBSMenuRect R{X, Y, Px, Px};
		const float Mid = X + Px * 0.5f;
		if (bAgain && !L.bPhotosensitive) { C.Glow(R, 20.f, OpenWindow.WithA(0.35f)); }
		if (C.ImageSize(TEXT("v3/slot.png")).X > 0.f) { C.Image(TEXT("v3/slot.png"), R, {0.f, 0.f, 1.f, 1.f}, GaugeWhite); }
		else { C.Box(R, Ink.WithA(0.82f)); }
		// En recharge, l'icône baisse mais se reconnaît ; le chiffre se pose dans le bas de la case
		const float Shade01 = bReady ? 1.f : 0.62f;
		const bool bIcon = C.ImageSize(S.Icon).X > 0.f;
		if (bIcon) { C.Image(S.Icon, R.Grow(-Px * 0.16f), {0.f, 0.f, 1.f, 1.f}, FBSMenuColor{Shade01, Shade01, Shade01, 1.f}); }
		if (!bReady)
		{
			const float Veil = Px * (1.f - FMath::Clamp(S.Ready, 0.f, 1.f));
			// La case se remplit par le bas : la part prête est éclairée, le reste dans l'ombre
			C.Box({X, Y, Px, Veil}, FBSMenuColor{0.f, 0.f, 0.f, 0.36f});
			C.Box({X, Y + Veil, Px, Px - Veil}, Tone.WithA(0.2f));
			// Le niveau se lit sur les bords : le chiffre reste net au milieu
			const float Level = Y + FMath::Max(Veil - 2.f, 0.f);
			C.Box({X, Level, Px * 0.2f, 3.f}, Tone);
			C.Box({X + Px * 0.8f, Level, Px * 0.2f, 3.f}, Tone);
		}
		if (C.ImageSize(TEXT("v3/bezel.png")).X > 0.f) { C.Image(TEXT("v3/bezel.png"), R.Grow(Px * 0.06f), {0.f, 0.f, 1.f, 1.f}, bReady ? GaugeWhite : FBSMenuColor{0.62f, 0.66f, 0.74f, 1.f}); }
		else { C.Frame(R, 1.5f, (bReady ? Tone : BSMenuTint::Dim).WithA(0.8f)); }
		// Prêt : l'icône en pleine couleur et la touche sur ivoire, partout ; l'ultime, événement, allume aussi son bord
		const bool bUltimate = bReady && S.bGauge;
		if (bUltimate)
		{
			Octagon(C, R.Grow(Px * 0.06f + 3.f), Px * 0.16f, 3.f, BSMenuTint::Ink);
		}
		if (S.Flash > 0.f)
		{
			C.Box(R, GaugeWhite.WithA((L.bPhotosensitive ? 0.15f : 0.4f) * S.Flash));
			C.Frame(R.Grow(L.bReduceMotion ? 0.f : 10.f * (1.f - S.Flash)), 2.f, Tone.WithA(S.Flash));
		}
		// Au centre : secondes de recharge ou charge de l'ultime
		FString Inside;
		// Second appui : jamais de chiffre, il se lirait comme une recharge ; la barre sous la case fond
		if (!bReady && S.bGauge) { Inside = FString::FromInt(FMath::FloorToInt(S.Ready * 100.f)) + FString(BSLangue::PercentSign()); }
		else if (!bReady && S.Seconds > 0.f) { Inside = FString::FromInt(FMath::CeilToInt(S.Seconds)) + FString(TEXT(" s")); }
		if (!Inside.IsEmpty())
		{
			FBSMenuTextStyle Num = BSMenuDraw::Number(Sized(S.bGauge ? 22.f : 26.f, Zoom), GaugeWhite).Aligned(EBSMenuAlign::Center);
			Num.Shadow = 3.f;
			C.Gradient({X + Px * 0.1f, Y + Px * 0.56f, Px * 0.8f, Px * 0.34f}, false, {{0.f, Ink.WithA(0.f)}, {0.45f, Ink.WithA(0.78f)}, {1.f, Ink.WithA(0.86f)}});
			const FKeepSize Keep(C);
			// Dans la case, un chiffre se réduit, il ne se coupe jamais
			Num.Px *= FMath::Min(1.f, Px * 0.86f / FMath::Max(C.TextWidth(Inside, Num), 1.f));
			C.Text(Mid, Y + Px * 0.84f, Inside, Num);
		}
		else if (!bIcon) { C.TextFit(X + 4.f, Y + Px * 0.5f + 6.f, Px - 8.f, S.Name, BSMenuDraw::Body(18.f, bReady ? BSMenuTint::Ink : BSMenuTint::Dim)); }
		if (bAgain)
		{
			// Case allumée, ce que fera l'appui écrit sous sa touche, et le temps qui fond sous la case
			Octagon(C, R.Grow(Px * 0.06f + 3.f), Px * 0.16f, 3.f, OpenWindow);
			if (S.AgainShare >= 0.f)
			{
				const FBSMenuRect Melt{X, Y + Px + 7.f, Px, 5.f};
				C.Box(Melt.Grow(1.f), Ink.WithA(0.9f));
				C.Box({Melt.X, Melt.Y, Px * FMath::Clamp(S.AgainShare, 0.f, 1.f), Melt.H}, OpenWindow);
			}
		}
		// La touche garde sa place, que la barre du second appui soit là ou non
		if (!S.Key.IsEmpty())
		{
			const float KeyH = BSMenuDraw::KeyHeight(C, SlotKeyH());
			const FString Key = SlotKey(S.Key);
			const float Kw = BSKeyGlyph::Width(C, Key, KeyH);
			// Une touche au nom long se réduit plutôt que de toucher sa voisine
			const float Fit = FMath::Min(1.f, (Px + L.SlotGap - 6.f) / FMath::Max(Kw, 1.f));
			BSKeyGlyph::Draw(C, Mid - Kw * Fit * 0.5f, Y + Px + 14.f + KeyH * 0.5f, Key, KeyH * Fit, bReady ? 1.f : 0.55f);
		}
		if (bAgain)
		{
			// Le mot est sous SA touche, centré : à droite des plaques, il se lirait comme celui de l'ultime
			FBSMenuTextStyle Word = BSMenuDraw::Strong(Sized(21.f, Zoom), GaugeWhite);
			Word.Shadow = 2.f;
			const FKeepSize Keep(C);
			const float W = C.TextWidth(S.Again, Word);
			const float Left = FMath::Max(Mid - W * 0.5f, C.Width() * 0.5f + L.Side - 18.f);
			const float Top = Y + Px + 14.f + BSMenuDraw::KeyHeight(C, SlotKeyH()) + 3.f;
			C.Box({Left - 8.f, Top, W + 16.f, Word.Px * 1.22f}, Ink.WithA(0.8f));
			C.Text(Left, Top + Word.Px * 0.92f, S.Again, Word);
		}
		X += Px + L.SlotGap;
	}
	const FString Line = CrescentLine(Crescents);
	if (Line.IsEmpty()) { return; }
	const bool bFinish = Crescents.Next == 2;
	FBSMenuTextStyle Word = BSMenuDraw::Strong(20.f, bFinish ? GaugeWhite : BSMenuTint::Ink);
	Word.Shadow = 2.f;
	const float W = C.TextWidth(Line, Word);
	C.Box({Words - 8.f, Next - 23.f, W + 20.f, 32.f}, Ink.WithA(0.78f));
	C.Box({Words - 8.f, Next - 23.f, 3.f, 32.f}, bFinish ? OpenWindow : BSMenuTint::Steel);
	C.Text(Words + 4.f, Next, Line, Word);
}
