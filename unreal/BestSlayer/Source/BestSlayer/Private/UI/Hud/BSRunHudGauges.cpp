#include "UI/Hud/BSRunHudGauges.h"

#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSRunHudGaugesDetail
{
	constexpr FBSMenuColor Ink = BSRunHudGauges::NumberPlate;
	constexpr FBSMenuColor GaugeWhite{1.f, 1.f, 1.f, 1.f};
	constexpr float BarH = 26.f;

	FBSMenuColor Mix(const FBSMenuColor& A, const FBSMenuColor& B, float K)
	{
		return FBSMenuColor{A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K, A.A};
	}

	/** Fenêtre ouverte (second appui, croissants dehors) : une seule couleur, distincte de l'ivoire « prêt ». */
	constexpr FBSMenuColor OpenWindow{1.f, 0.72f, 0.42f, 1.f};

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

	/** Plaque d'encre centrée sur un texte, éteinte sur les bords. */
	void Shade(IBSMenuCanvas& C, float X, float Y, float W, float H)
	{
		C.Gradient({X, Y, W, H}, true, {{0.f, Ink.WithA(0.f)}, {0.12f, Ink.WithA(0.8f)}, {0.88f, Ink.WithA(0.8f)}, {1.f, Ink.WithA(0.f)}});
	}
}

FString BSRunHudGauges::CrescentLine(const FBSRunHudCrescents& V)
{
	if (V.Total <= 0) { return FString(); }
	if (V.Next == 2) { return FString(TEXT("Croissants déployés · Finisher prêt")); }
	if (V.Next < 0) { return FString(TEXT("Croissants en retour")); }
	return FString(TEXT("Croissants à lancer ")) + FString::FromInt(V.Ready) + FString(TEXT(" / ")) + FString::FromInt(V.Total);
}

void BSRunHudGauges::PaintVitals(IBSMenuCanvas& Full, const FBSRunHudGaugeLayout& L, const FBSRunHudVitals& V, float Alpha, float Zoom)
{
	using namespace BSRunHudGaugesDetail;
	const FBSMenuLayer Fade(Full, Alpha);
	FBSRunHudZoom C(Full, Zoom, 0.f, IBSMenuCanvas::Height * (1.f - Zoom));
	const FBSMenuRect R{L.Left, L.BarTop, L.BarW, BarH};
	// Le chiffre vit au-dessus de la barre, sur l'encre : la barre peut être ivoire, verte ou rouge sans jamais l'avaler
	C.Gradient({R.X - 14.f, R.Y - 46.f, R.W + 60.f, 43.f}, true, {{0.f, NumberPlate.WithA(0.82f)}, {0.75f, NumberPlate.WithA(0.72f)}, {1.f, NumberPlate.WithA(0.f)}});
	const FString Now = FString::FromInt(V.Current);
	FBSMenuTextStyle Big = BSMenuDraw::Number(36.f, V.bLow ? Mix(NumberInk, V.Fill, 0.35f) : NumberInk);
	Big.Shadow = 2.f;
	const float Base = R.Y - 13.f;
	C.Text(R.X, Base, Now, Big, L.bReduceMotion ? 1.f : 1.f + 0.14f * V.Flash);
	FBSMenuTextStyle Of = BSMenuDraw::Strong(21.f, BSMenuTint::Soft);
	Of.Shadow = 2.f;
	C.Text(R.X + C.TextWidth(Now, Big) + 7.f, Base, FString(TEXT("/ ")) + FString::FromInt(V.Max), Of);

	C.Box(R.Grow(3.f), Ink.WithA(0.84f));
	const float Share = FMath::Clamp(V.Share, 0.f, 1.f);
	if (V.Trail > Share + 0.001f) { C.Box({R.X, R.Y, R.W * FMath::Min(V.Trail, 1.f), R.H}, FBSMenuColor::Hex(0x6B5548)); }
	const FBSMenuRect Life{R.X, R.Y, R.W * Share, R.H};
	if (Share > 0.f) { C.Gradient(Life, false, {{0.f, Mix(V.Fill, GaugeWhite, 0.28f)}, {0.45f, V.Fill}, {1.f, Mix(V.Fill, Ink, 0.45f)}}); }
	if (Life.W > 3.f) { C.Box({Life.Right() - 3.f, R.Y, 3.f, R.H}, Mix(V.Fill, GaugeWhite, 0.65f)); }
	if (V.Flash > 0.f) { C.Box(Life, GaugeWhite.WithA((L.bPhotosensitive ? 0.2f : 0.5f) * V.Flash)); }
	// Repères au quart : la part se lit d'un coup d'œil, sans le chiffre
	for (int32 I = 1; I < 4; ++I) { C.Box({R.X + R.W * 0.25f * static_cast<float>(I) - 0.5f, R.Y, 1.f, R.H}, Ink.WithA(0.45f)); }
	C.Frame(R.Grow(3.f), 1.f, BSMenuTint::Steel.WithA(0.45f));

	if (V.Lives > 0)
	{
		// Vies de réserve : traits droits, pleins tant qu'il en reste, au bout de la barre
		float X = R.Right() - 16.f * static_cast<float>(V.Lives);
		C.Text(X - 12.f, Base, FString(TEXT("Vies")), BSMenuDraw::Body(18.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
		for (int32 I = 0; I < V.Lives; ++I)
		{
			const FBSMenuRect Tick{X + 7.f, Base - 17.f, 7.f, 19.f};
			if (I < V.LivesLeft) { C.Box(Tick, NumberInk); }
			else { C.Frame(Tick, 1.f, BSMenuTint::Dim); }
			X += 16.f;
		}
	}
}

void BSRunHudGauges::PaintSlots(IBSMenuCanvas& Full, const FBSRunHudGaugeLayout& L, const TArray<FBSRunHudSlot>& Slots, const FBSRunHudCrescents& Crescents, float Alpha, float Zoom)
{
	using namespace BSRunHudGaugesDetail;
	const FBSMenuLayer Fade(Full, Alpha);
	FBSRunHudZoom C(Full, Zoom, 0.f, IBSMenuCanvas::Height * (1.f - Zoom));
	const float Px = L.SlotPx;
	const float Y = IBSMenuCanvas::Height - L.SlotBottom - Px - 36.f;
	const float RightEdge = C.Width() - L.SlotRight;
	float X = RightEdge - Px;
	float Above = Y - 22.f;
	for (int32 I = Slots.Num() - 1; I >= 0; --I)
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
			FBSMenuTextStyle Num = BSMenuDraw::Number(S.bGauge ? 22.f : 26.f, GaugeWhite).Aligned(EBSMenuAlign::Center);
			Num.Shadow = 3.f;
			C.Gradient({X + Px * 0.1f, Y + Px * 0.56f, Px * 0.8f, Px * 0.34f}, false, {{0.f, Ink.WithA(0.f)}, {0.45f, Ink.WithA(0.78f)}, {1.f, Ink.WithA(0.86f)}});
			C.Text(Mid, Y + Px * 0.84f, Inside, Num);
		}
		else if (!bIcon) { C.TextFit(X + 4.f, Y + Px * 0.5f + 6.f, Px - 8.f, S.Name, BSMenuDraw::Body(18.f, bReady ? BSMenuTint::Ink : BSMenuTint::Dim)); }
		if (bAgain)
		{
			// Case allumée, ce que fera le second appui juste au-dessus, et le temps qui fond sous la case
			Octagon(C, R.Grow(Px * 0.06f + 3.f), Px * 0.16f, 3.f, OpenWindow);
			if (S.AgainShare >= 0.f)
			{
				const FBSMenuRect Melt{X, Y + Px + 11.f, Px, 6.f};
				C.Box(Melt.Grow(1.f), Ink.WithA(0.9f));
				C.Box({Melt.X, Melt.Y, Px * FMath::Clamp(S.AgainShare, 0.f, 1.f), Melt.H}, OpenWindow);
			}
			const FBSMenuTextStyle Word = BSMenuDraw::Strong(22.f, GaugeWhite).Aligned(EBSMenuAlign::Center);
			const float W = C.TextWidth(S.Again, Word);
			const float At = FMath::Min(Mid, C.Width() - 24.f - W * 0.5f);
			Shade(C, At - W * 0.5f - 24.f, Y - 42.f, W + 48.f, 31.f);
			C.Text(At, Y - 19.f, S.Again, Word);
			Above = Y - 54.f;
		}
		FBSMenuTextStyle Key = BSMenuDraw::Number(20.f, bReady ? BSMenuTint::Ink : BSMenuTint::Soft).Aligned(EBSMenuAlign::Center);
		Key.Shadow = 2.f;
		// La touche garde sa place, que la barre du second appui soit là ou non
		const float Kw = FMath::Max(C.TextWidth(S.Key, Key) + 18.f, 34.f);
		C.Box({Mid - Kw * 0.5f, Y + Px + 21.f, Kw, 24.f}, bReady ? BSMenuTint::Ink : Ink.WithA(0.72f));
		if (bReady)
		{
			Key.Color = Ink;
			Key.Shadow = 0.f;
		}
		C.Text(Mid, Y + Px + 39.f, S.Key, Key);
		X -= Px + 26.f;
	}
	const FString Line = CrescentLine(Crescents);
	if (Line.IsEmpty()) { return; }
	const bool bFinish = Crescents.Next == 2;
	const FBSMenuTextStyle Word = BSMenuDraw::Strong(20.f, bFinish ? GaugeWhite : FBSMenuColor{1.f, 0.79f, 0.56f, 1.f}).Aligned(EBSMenuAlign::Right);
	const float W = C.TextWidth(Line, Word);
	Shade(C, RightEdge - W - 24.f, Above - 23.f, W + 48.f, 32.f);
	C.Text(RightEdge, Above, Line, Word);
	if (bFinish) { C.Box({RightEdge - W, Above + 7.f, W, 2.f}, FBSMenuColor{1.f, 0.55f, 0.2f, 1.f}); }
}
