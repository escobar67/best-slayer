#include "UI/Hud/BSRunHudSignals.h"

#include "UI/Menus/BSMenuDraw.h"

namespace BSRunHudSignalsDetail
{
	/** Données pensées pour 720 px de haut, dessin sur la base 1080. */
	constexpr float U = 1.5f;
	/** hud_gates.gd : bords de l'ellipse et bandes du HUD (base 720). */
	constexpr float Margin = 82.f * U;
	constexpr float TopBand = 110.f * U;
	constexpr float BottomBand = 200.f * U;
	constexpr float Behind = 0.6f;
	/** Pied d'une hampe ou d'un cadre hors de l'image : trop loin, il ne sert plus. */
	constexpr float FarOut = 4000.f;
	constexpr FBSMenuColor DarkInk{0.04f, 0.04f, 0.06f, 1.f};

	bool OnScreen(const FVector& Local, float TanHalf, float Width, FBSMenuPoint& Out)
	{
		if (Local.X < 10.0)
		{
			return false;
		}
		const float K = Width * 0.5f / (static_cast<float>(Local.X) * TanHalf);
		Out = FBSMenuPoint{Width * 0.5f + static_cast<float>(Local.Y) * K, IBSMenuCanvas::Height * 0.5f - static_cast<float>(Local.Z) * K};
		return true;
	}

	void Edge(const FVector& Local, const FBSRunHudSignalEye& Eye, float Inset, float Width, FBSRunHudSignalSpot& Spot)
	{
		// Direction ramenée au sol : le tangage de la caméra ne compte pas
		const float Pitch = FMath::DegreesToRadians(Eye.PitchDeg);
		const float Ahead = static_cast<float>(Local.X) * FMath::Cos(Pitch) - static_cast<float>(Local.Z) * FMath::Sin(Pitch);
		float Dx = static_cast<float>(Local.Y);
		float Dy = -Ahead;
		const float Len = FMath::Sqrt(Dx * Dx + Dy * Dy);
		Dx = Len > 0.1f ? Dx / Len : 0.f;
		Dy = Len > 0.1f ? Dy / Len : 1.f;
		const float Cx = Width * 0.5f;
		const float Cy = IBSMenuCanvas::Height * 0.5f;
		FBSMenuPoint P{Cx + Dx * (Cx - Margin), Cy + Dy * (Cy - Margin)};
		if (Dy > Behind)
		{
			// Derrière le héros : coin bas du demi-tour le plus court, jamais sur les compétences
			P.X = Dx < -0.05f ? Margin : Width - Margin;
		}
		P.Y = FMath::Clamp(P.Y, TopBand, IBSMenuCanvas::Height - BottomBand);
		const float Tx = Cx - P.X;
		const float Ty = Cy - P.Y;
		const float Back = Inset / FMath::Max(FMath::Sqrt(Tx * Tx + Ty * Ty), 1.f);
		Spot.At = FBSMenuPoint{P.X + Tx * Back, P.Y + Ty * Back};
		Spot.Way = FBSMenuPoint{Dx, Dy};
		Spot.bOff = true;
	}

	/** Place prise par une marque et sa légende ; largeur du texte estimée, sans canevas. */
	FBSMenuRect Room(const FBSRunHudSignalSpot& S, const FBSRunHudSignalMark& M, const FBSRunHudSignalTuning& T, float Width)
	{
		const float Words = static_cast<float>(BSRunHudSignals::Caption(M, T).Len()) * T.DistanceFontPx * U * 0.44f;
		if (S.bOff)
		{
			const float Ring = T.EdgeRadiusPx * U;
			const float Half = FMath::Max(Ring + 16.f * U, Words * 0.5f);
			return {S.At.X - Half, S.At.Y - Ring - 27.f * U, 2.f * Half, 2.f * Ring + 52.f * U};
		}
		const float R = T.GlyphPx * U;
		const float Side = (M.Kind == EBSRunHudSignal::Rally ? 2.3f : 1.8f) * R + Words;
		const bool bLeft = S.At.X + Side > Width - 12.f;
		return {S.At.X - (bLeft ? Side : 1.6f * R), S.At.Y - 1.45f * R, Side + 1.6f * R, 2.9f * R};
	}

	bool Inside(const FBSMenuPoint& P, float Width) { return P.X >= 0.f && P.X <= Width && P.Y >= 0.f && P.Y <= IBSMenuCanvas::Height; }

	FBSMenuPoint Off(const FBSMenuPoint& P, float X, float Y) { return FBSMenuPoint{P.X + X, P.Y + Y}; }

	/** Forme pleine sur son contour sombre. */
	void Solid(IBSMenuCanvas& C, const TArray<TArray<FBSMenuPoint>>& Parts, const TArray<FBSMenuPoint>& Outline, const FBSMenuColor& Tone, const FBSMenuColor& Dark)
	{
		TArray<FBSMenuPoint> Loop = Outline;
		Loop.Add(Outline[0]);
		C.Stroke(Loop, 5.f * U, Dark);
		for (const TArray<FBSMenuPoint>& Part : Parts)
		{
			C.Poly(Part, Tone);
		}
	}

	void Glyph(IBSMenuCanvas& C, EBSRunHudSignal Kind, const FBSMenuPoint& At, float R, const FBSMenuColor& Tone, const FBSMenuColor& Dark)
	{
		const auto P = [&At, R](float X, float Y) { return Off(At, X * R, Y * R); };
		if (Kind == EBSRunHudSignal::Enemy)
		{
			// Croc : pointe en bas, côtés inégaux ; coupé en deux depuis son creux
			const FBSMenuPoint Tip = P(0.f, 1.25f);
			const FBSMenuPoint Notch = P(-0.15f, -0.35f);
			Solid(C, {{Tip, P(-1.f, -0.75f), Notch}, {Tip, Notch, P(0.85f, -0.95f)}}, {Tip, P(-1.f, -0.75f), Notch, P(0.85f, -0.95f)}, Tone, Dark);
		}
		else if (Kind == EBSRunHudSignal::Object)
		{
			const TArray<FBSMenuPoint> Out = {P(0.f, -1.15f), P(1.f, 0.f), P(0.f, 1.15f), P(-1.f, 0.f)};
			Solid(C, {Out}, Out, Tone, Dark);
			C.Poly({P(0.f, -0.483f), P(0.42f, 0.f), P(0.f, 0.483f), P(-0.42f, 0.f)}, Dark);
		}
		else
		{
			const TArray<FBSMenuPoint> Pole = {P(-0.55f, -1.1f), P(-0.55f, 1.25f)};
			const TArray<FBSMenuPoint> Flag = {P(-0.55f, -1.1f), P(1.05f, -0.55f), P(-0.55f, 0.05f)};
			C.Stroke(Pole, 6.5f * U, Dark);
			Solid(C, {Flag}, Flag, Tone, Dark);
			C.Stroke(Pole, 3.f * U, Tone);
		}
	}

	/** Légende sur un voile sombre : lisible sur le sol clair comme sur la nuit. */
	void Label(IBSMenuCanvas& C, float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style)
	{
		const float W = C.TextWidth(Text, Style);
		const FBSMenuColor Veil = DarkInk.WithA(0.62f * Style.Color.A);
		const FBSMenuColor None = DarkInk.WithA(0.f);
		C.Gradient({X - 16.f, BaselineY - Style.Px * 0.95f, W + 32.f, Style.Px * 1.3f}, true, {{0.f, None}, {0.14f, Veil}, {0.86f, Veil}, {1.f, None}});
		C.Text(X, BaselineY, Text, Style);
	}

	void Brackets(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Tone, const FBSMenuColor& Dark)
	{
		const float Arm = FMath::Min(R.W, R.H) * 0.3f;
		for (int32 I = 0; I < 4; ++I)
		{
			const bool bRight = I == 1 || I == 2;
			const bool bLow = I >= 2;
			const FBSMenuPoint Tip{bRight ? R.Right() : R.X, bLow ? R.Bottom() : R.Y};
			const TArray<FBSMenuPoint> Corner = {Off(Tip, 0.f, bLow ? -Arm : Arm), Tip, Off(Tip, bRight ? -Arm : Arm, 0.f)};
			C.Stroke(Corner, 6.5f * U, Dark);
			C.Stroke(Corner, 3.f * U, Tone);
		}
	}
}

void FBSRunHudSignalTuning::Load(const FBSFlatJson& Hud)
{
	const auto Read = [&Hud](const TCHAR* Key, float& V) { V = Hud.NumberOr(FString(TEXT("team_signal.")) + FString(Key), V); };
	Read(TEXT("lifetime_s"), LifetimeS);
	Read(TEXT("fade_s"), FadeS);
	Read(TEXT("glyph_px"), GlyphPx);
	Read(TEXT("bracket_aspect"), BracketAspect);
	Read(TEXT("pop"), Pop);
	Read(TEXT("pop_s"), PopS);
	Read(TEXT("show_distance_from_m"), ShowDistanceFromM);
	Read(TEXT("distance_font_px"), DistanceFontPx);
	Read(TEXT("edge_radius_px"), EdgeRadiusPx);
	Read(TEXT("edge_inset_px"), EdgeInsetPx);
}

float FBSRunHudSignalTuning::AlphaAt(float AgeS) const
{
	return FMath::Clamp((LifetimeS - AgeS) / FMath::Max(FadeS, 0.01f), 0.f, 1.f);
}

FString BSRunHudSignals::Caption(const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning)
{
	const FString Who = Mark.bMine ? FString(TEXT("Toi")) : FString(TEXT("J")) + FString::FromInt(Mark.Slot);
	return Mark.DistM >= Tuning.ShowDistanceFromM ? Who + FString(TEXT(" · ")) + FString::FromInt(FMath::RoundToInt(Mark.DistM)) + FString(TEXT(" m")) : Who;
}

TArray<FBSRunHudSignalSpot> BSRunHudSignals::Place(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width)
{
	using namespace BSRunHudSignalsDetail;
	TArray<FBSRunHudSignalSpot> Out;
	const float R = Tuning.GlyphPx * U;
	for (int32 I = 0; I < Marks.Num(); ++I)
	{
		const FBSRunHudSignalMark& M = Marks[I];
		if (Tuning.AlphaAt(M.AgeS) <= 0.f)
		{
			continue;
		}
		FBSRunHudSignalSpot S;
		S.Mark = I;
		FBSMenuPoint Foot;
		const bool bBody = OnScreen(M.Feet, Eye.TanHalf, Width, Foot) && Inside(Foot, Width);
		const bool bTop = OnScreen(M.Anchor, Eye.TanHalf, Width, S.At);
		if (!(bTop && Inside(S.At, Width)) && !bBody)
		{
			Edge(M.Anchor, Eye, Tuning.EdgeInsetPx * U, Width, S);
		}
		else
		{
			if (!bTop) { S.At = FBSMenuPoint{Foot.X, 0.f}; }
			// Boss tout près : sa tête sort de l'image, la marque reste au bord, au-dessus de son corps
			S.At.X = FMath::Clamp(S.At.X, 1.7f * R, Width - 1.7f * R);
			S.At.Y = FMath::Clamp(S.At.Y, 1.7f * R, IBSMenuCanvas::Height - 1.7f * R);
			S.bFeet = OnScreen(M.Feet, Eye.TanHalf, Width, S.Feet) && FMath::Abs(S.Feet.Y) < FarOut && FMath::Abs(S.Feet.X) < FarOut;
		}
		// Marques et légendes ne se recouvrent jamais : la nouvelle s'empile, puis passe à la colonne voisine si l'image manque de place
		const FBSMenuPoint Start = S.At;
		const FBSMenuRect First = Room(S, M, Tuning, Width);
		const float Skirt = (Tuning.EdgeRadiusPx + 27.f) * U;
		const float Top = FMath::Min(First.Y, S.bOff ? TopBand - Skirt : 0.f);
		const float Bottom = FMath::Max(First.Bottom(), S.bOff ? IBSMenuCanvas::Height - BottomBand + Skirt : IBSMenuCanvas::Height);
		const float Aside = (Start.X < Width * 0.5f ? 1.f : -1.f) * (First.W + 2.f);
		const bool bDownFirst = S.bOff && Start.Y < IBSMenuCanvas::Height * 0.45f;
		const auto Stack = [&](bool bDown)
		{
			for (int32 Try = 0; Try <= Out.Num(); ++Try)
			{
				const FBSMenuRect Mine = Room(S, M, Tuning, Width);
				float Shift = 0.f;
				for (const FBSRunHudSignalSpot& Was : Out)
				{
					const FBSMenuRect His = Room(Was, Marks[Was.Mark], Tuning, Width);
					if (Mine.X < His.Right() && His.X < Mine.Right() && Mine.Y < His.Bottom() && His.Y < Mine.Bottom())
					{
						Shift = bDown ? His.Bottom() - Mine.Y + 2.f : His.Y - Mine.Bottom() - 2.f;
						break;
					}
				}
				if (Shift == 0.f)
				{
					return Mine.Y >= Top && Mine.Bottom() <= Bottom;
				}
				S.At.Y += Shift;
			}
			return false;
		};
		bool bPlaced = false;
		for (int32 Turn = 0; Turn < 8 && !bPlaced; ++Turn)
		{
			S.At = FBSMenuPoint{Start.X + Aside * static_cast<float>(Turn / 2), Start.Y};
			bPlaced = Stack((Turn % 2 == 1) != bDownFirst);
		}
		if (!bPlaced) { S.At = Start; }
		Out.Add(S);
	}
	return Out;
}

void BSRunHudSignals::Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
	const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion)
{
	using namespace BSRunHudSignalsDetail;
	const TArray<FBSRunHudSignalSpot> Spots = Place(Marks, Tuning, Eye, C.Width());
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		const FBSRunHudSignalSpot& S = Spots[I];
		const FBSRunHudSignalMark& M = Marks[S.Mark];
		const float A = Tuning.AlphaAt(M.AgeS) * Alpha;
		const FBSMenuColor Tone = (Colors.Num() > 0 && M.Slot > 0 ? Colors[(M.Slot - 1) % Colors.Num()] : BSMenuTint::Ink).WithA(A);
		const FBSMenuColor Dark = DarkInk.WithA(0.9f * A);
		const float Birth = FMath::Max(1.f - M.AgeS / FMath::Max(Tuning.PopS, 0.01f), 0.f);
		const float Grow = bReduceMotion ? 1.f : 1.f + Tuning.Pop * Birth * Birth;
		const FBSMenuTextStyle Words = BSMenuDraw::Number(FMath::Max(Tuning.DistanceFontPx * U, 18.f), Tone);
		const FString Text = Caption(M, Tuning);
		if (S.bOff)
		{
			const float Ring = Tuning.EdgeRadiusPx * U * (1.f + (Grow - 1.f) * 0.35f);
			C.Circle(S.At, Ring, 0.f, DarkInk.WithA(0.72f * A));
			C.Circle(S.At, Ring, 6.f * U, Dark);
			C.Circle(S.At, Ring, 3.f * U, Tone);
			const FBSMenuPoint Side{-S.Way.Y, S.Way.X};
			const auto Around = [&S, &Side](float Along, float Across) { return Off(S.At, S.Way.X * Along + Side.X * Across, S.Way.Y * Along + Side.Y * Across); };
			const TArray<FBSMenuPoint> Chevron = {Around(Ring + 15.f * U, 0.f), Around(Ring + 3.f * U, 10.f * U), Around(Ring + 3.f * U, -10.f * U)};
			Solid(C, {Chevron}, Chevron, Tone, Dark);
			Glyph(C, M.Kind, S.At, Ring * 0.5f, Tone, DarkInk.WithA(0.f));
			// Légende sous la pastille : le chevron ne la touche que si la cible est derrière, elle passe alors au-dessus
			const float Y = S.Way.Y > 0.5f ? S.At.Y - Ring - 9.f * U : S.At.Y + Ring + 19.f * U;
			Label(C, S.At.X - C.TextWidth(Text, Words) * 0.5f, Y, Text, Words);
			continue;
		}
		const float R = Tuning.GlyphPx * U * Grow;
		if (M.Kind == EBSRunHudSignal::Enemy && S.bFeet)
		{
			// Le cadre part du haut de la cible, même quand la marque a été repoussée plus haut
			FBSMenuPoint Head;
			OnScreen(M.Anchor, Eye.TanHalf, C.Width(), Head);
			const float H = FMath::Max(S.Feet.Y - FMath::Max(Head.Y, 1.7f * R) - R * 1.6f, 12.f * U);
			const float W = H * Tuning.BracketAspect;
			// Même cible montrée par plusieurs joueurs : un cadre par couleur, l'un autour de l'autre
			float Out = 0.f;
			for (int32 J = 0; J < I; ++J)
			{
				const bool bSame = Spots[J].bFeet && FMath::Abs(Spots[J].Feet.X - S.Feet.X) < 3.f && FMath::Abs(Spots[J].Feet.Y - S.Feet.Y) < 3.f;
				Out += bSame && Marks[Spots[J].Mark].Kind == EBSRunHudSignal::Enemy ? 7.f * U : 0.f;
			}
			Brackets(C, {S.Feet.X - W * 0.5f - Out, S.Feet.Y - H - Out, W + 2.f * Out, H + 2.f * Out}, Tone, Dark);
		}
		if (M.Kind == EBSRunHudSignal::Rally && S.bFeet)
		{
			const TArray<FBSMenuPoint> Pole = {S.Feet, Off(S.At, 0.f, 1.2f * R)};
			C.Stroke(Pole, 6.f * U, Dark);
			C.Stroke(Pole, 3.f * U, Tone);
		}
		C.Circle(S.At, R * 1.55f, 0.f, DarkInk.WithA(0.42f * A));
		// La hampe du fanion tombe droit sur le point montré
		Glyph(C, M.Kind, M.Kind == EBSRunHudSignal::Rally ? Off(S.At, 0.55f * R, 0.f) : S.At, R, Tone, Dark);
		// À droite de la marque, jamais sur la cible ; à gauche quand le bord de l'image est trop près
		const float Across = C.TextWidth(Text, Words);
		const bool bLeft = S.At.X + R * 1.8f + Across > C.Width() - 12.f;
		const float Beside = R * (M.Kind == EBSRunHudSignal::Rally && !bLeft ? 2.3f : 1.8f);
		Label(C, bLeft ? S.At.X - Beside - Across : S.At.X + Beside, S.At.Y + 9.f, Text, Words);
	}
}
