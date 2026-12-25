#include "UI/Hud/BSRunHudGauges.h"

#include "UI/Hud/BSRunHudStats.h"
#include "UI/BSComfort.h"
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
	/** Dessin de la touche sous une case : sa lettre fait au moins 20 px, et suit la taille de texte. */
	float SlotKeyH() { return 34.f * FMath::Clamp(BSComfort::Get().TextScale, 1.f, 1.3f); }
}

FString BSRunHudGauges::CrescentLine(const FBSRunHudCrescents& V)
{
	if (V.Total <= 0) { return FString(); }
	if (V.Next == 2) { return FString(TEXT("Croissants déployés · Finisher prêt")); }
	if (V.Next < 0) { return FString(TEXT("Croissants en retour")); }
	return FString(TEXT("Croissants à lancer ")) + FString::FromInt(V.Ready) + FString(TEXT(" / ")) + FString::FromInt(V.Total);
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
	if (V.Trail > Share + 0.001f) { Fill(C, Cut(Whole01, 1.f, 0.f, X0 + Long * FMath::Min(V.Trail, 1.f)), FBSMenuColor::Hex(0x7A6A5C)); }
	if (Share > 0.f)
	{
		// Pleine, la cassure tombe au-delà de la pointe ; à 1 PV il reste un éclat contre la garde
		const float End = Share >= 0.999f ? X1 + 60.f : X0 + FMath::Max(Long * Share, 5.f);
		Steel(C, Whole01, End, Y, Mix(V.Fill, GaugeWhite, 0.30f), Mix(V.Fill, Ink, 0.30f));
		if (V.Flash > 0.f)
		{
			const FBSMenuColor Hot = GaugeWhite.WithA((L.bPhotosensitive ? 0.2f : 0.55f) * V.Flash);
			Steel(C, Whole01, End, Y, Hot, Hot);
		}
		// Fil du tranchant
		C.Box({X0, Y + BladeHalf - 1.5f, FMath::Clamp(End - X0 - 4.f, 0.f, Long - 14.f), 1.5f}, Mix(V.Fill, GaugeWhite, 0.7f));
	}
	// Encoches au quart, sur le dos : la part se lit d'un coup d'œil, sans le chiffre
	for (int32 I = 1; I < 4; ++I)
	{
		const float At = X0 + Long * 0.25f * static_cast<float>(I);
		C.Poly({{At - 4.f, Y - BladeHalf - 0.5f}, {At + 4.f, Y - BladeHalf - 0.5f}, {At, Y - BladeHalf + 6.f}}, Ink.WithA(0.9f));
	}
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
		C.Text(At - 8.f, Base, FString(TEXT("Vies")), BSMenuDraw::Body(20.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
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
	/** Ce que fera la suite (second appui, croissants), à droite des plaques. */
	float Next = Y + 25.f;
	int32 Shown = 0;
	for (const FBSRunHudSlot& One : Slots) { Shown += One.bShown ? 1 : 0; }
	const float Words = X + (Px + L.SlotGap) * static_cast<float>(Shown);
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const FBSRunHudSlot& S = Slots[I];
		if (!S.bShown) { continue; }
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
		if (!bReady && S.bGauge) { Inside = FString::FromInt(FMath::FloorToInt(S.Ready * 100.f)) + FString(TEXT(" %")); }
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
			// Case allumée, ce que fera le second appui juste au-dessus, et le temps qui fond sous la case
			Octagon(C, R.Grow(Px * 0.06f + 3.f), Px * 0.16f, 3.f, OpenWindow);
			if (S.AgainShare >= 0.f)
			{
				const FBSMenuRect Melt{X, Y + Px + 7.f, Px, 5.f};
				C.Box(Melt.Grow(1.f), Ink.WithA(0.9f));
				C.Box({Melt.X, Melt.Y, Px * FMath::Clamp(S.AgainShare, 0.f, 1.f), Melt.H}, OpenWindow);
			}
			FBSMenuTextStyle Word = BSMenuDraw::Strong(22.f, GaugeWhite);
			Word.Shadow = 2.f;
			const float W = C.TextWidth(S.Again, Word);
			C.Box({Words - 8.f, Next - 24.f, W + 20.f, 33.f}, Ink.WithA(0.8f));
			C.Box({Words - 8.f, Next - 24.f, 3.f, 33.f}, OpenWindow);
			C.Text(Words + 4.f, Next, S.Again, Word);
			Next += 38.f;
		}
		// La touche garde sa place, que la barre du second appui soit là ou non
		if (!S.Key.IsEmpty())
		{
			const float KeyH = BSMenuDraw::KeyHeight(C, SlotKeyH());
			const float Kw = BSKeyGlyph::Width(C, S.Key, KeyH);
			// Une touche au nom long se réduit plutôt que de toucher sa voisine
			const float Fit = FMath::Min(1.f, (Px + L.SlotGap - 6.f) / FMath::Max(Kw, 1.f));
			BSKeyGlyph::Draw(C, Mid - Kw * Fit * 0.5f, Y + Px + 14.f + KeyH * 0.5f, S.Key, KeyH * Fit, bReady ? 1.f : 0.55f);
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
