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
	/** Haut de l'écran pris par le HUD (px, taille 1) : marge sûre et barre de boss avec sa jauge ; annonce sous la barre, ou seule. */
	constexpr float BossDown = 176.f;
	constexpr float BannerBossDown = 306.f;
	constexpr float BannerDown = 262.f;
	constexpr float CenterHalf = 400.f;
	/** Autour du viseur : la cible visée se voit toujours. */
	constexpr float AimHalf = 54.f;
	/** Glissement : 15 px par image à 60 images par seconde, jamais davantage à moins. */
	constexpr float GlidePxS = 900.f;
	constexpr float GlidePx = 15.f;
	constexpr float LeapS = 0.05f;
	constexpr int32 Sides = 8;

	bool Meets(const FBSMenuRect& A, const FBSMenuRect& B) { return A.X < B.Right() && B.X < A.Right() && A.Y < B.Bottom() && B.Y < A.Bottom(); }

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
		const float Words = static_cast<float>(BSRunHudSignals::Caption(M, T).Len() + S.MateLetters) * T.DistanceFontPx * U * 0.44f;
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

	/** Le même ennemi, à l'écran pour les deux. */
	bool SameEnemy(const FBSRunHudSignalMark& A, const FBSRunHudSignalMark& B)
	{
		return A.Kind == EBSRunHudSignal::Enemy && B.Kind == A.Kind && FMath::Abs(A.Anchor.X - B.Anchor.X) + FMath::Abs(A.Anchor.Y - B.Anchor.Y) + FMath::Abs(A.Anchor.Z - B.Anchor.Z) < 5.0;
	}

	/** Légende sur un voile sombre : lisible sur le sol clair comme sur la nuit. */
	void Shade(IBSMenuCanvas& C, float X, float BaselineY, float W, const FBSMenuTextStyle& Style)
	{
		const FBSMenuColor Veil = DarkInk.WithA(0.62f * Style.Color.A);
		const FBSMenuColor None = DarkInk.WithA(0.f);
		C.Gradient({X - 16.f, BaselineY - Style.Px * 0.95f, W + 32.f, Style.Px * 1.3f}, true, {{0.f, None}, {0.14f, Veil}, {0.86f, Veil}, {1.f, None}});
	}

	void Label(IBSMenuCanvas& C, float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style)
	{
		Shade(C, X, BaselineY, C.TextWidth(Text, Style), Style);
		C.Text(X, BaselineY, Text, Style);
	}

	void Brackets(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Tone, const FBSMenuColor& Dark, int32 Mine, int32 Shared)
	{
		const float Arm = FMath::Min(R.W, R.H) * 0.3f;
		for (int32 I = 0; I < 4; ++I)
		{
			// À deux, chacun ses coins opposés ; à quatre, un coin chacun
			if (Shared > 1 && I % Shared != Mine) { continue; }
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

FString BSRunHudSignals::Who(const FBSRunHudSignalMark& Mark)
{
	return Mark.bMine ? FString(TEXT("Toi")) : !Mark.Name.IsEmpty() ? Mark.Name : FString(TEXT("J")) + FString::FromInt(Mark.Slot);
}

FString BSRunHudSignals::Caption(const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning)
{
	const FString Name = Who(Mark);
	return Mark.DistM >= Tuning.ShowDistanceFromM ? Name + FString(TEXT(" · ")) + FString::FromInt(FMath::RoundToInt(Mark.DistM)) + FString(TEXT(" m")) : Name;
}

float BSRunHudSignals::TopTaken(const FBSRunHudSignalEye& Eye)
{
	using namespace BSRunHudSignalsDetail;
	const float Down = Eye.bBanner ? (Eye.bBossBar ? BannerBossDown : BannerDown) : (Eye.bBossBar ? BossDown : 0.f);
	return Down * FMath::Clamp(Eye.HudScale, 0.5f, 1.5f);
}

TArray<FBSMenuRect> BSRunHudSignals::KeptClear(const FBSRunHudSignalEye& Eye, float Width)
{
	using namespace BSRunHudSignalsDetail;
	const float Mid = Width * 0.5f;
	const float High = IBSMenuCanvas::Height * 0.5f;
	const float K = FMath::Clamp(Eye.HudScale, 0.5f, 1.5f);
	TArray<FBSMenuRect> Out;
	Out.Add({Mid - AimHalf, High - AimHalf, 2.f * AimHalf, 2.f * AimHalf});
	const float Down = TopTaken(Eye);
	if (Down > 0.f) { Out.Add({Mid - CenterHalf * K, -100.f, 2.f * CenterHalf * K, Down + 100.f}); }
	return Out;
}

FBSMenuRect BSRunHudSignals::Footprint(const FBSRunHudSignalSpot& Spot, const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning, float Width)
{
	return BSRunHudSignalsDetail::Room(Spot, Mark, Tuning, Width);
}

TArray<FBSRunHudSignalSpot> BSRunHudSignals::Place(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width,
	const TArray<FBSRunHudSignalSpot>& Before, const TArray<int32>& BeforeIds)
{
	using namespace BSRunHudSignalsDetail;
	TArray<FBSRunHudSignalSpot> Out;
	const TArray<FBSMenuRect> Clear = KeptClear(Eye, Width);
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
		// Même ennemi montré par plusieurs joueurs : une seule marque, tous les noms à côté
		if (!S.bOff)
		{
			for (int32 J = 0; J < Out.Num() && S.Lead < 0; ++J)
			{
				if (!Out[J].bOff && Out[J].Lead < 0 && SameEnemy(M, Marks[Out[J].Mark])) { S.Lead = J; }
			}
			if (S.Lead >= 0)
			{
				const int32 Lead = S.Lead;
				S = Out[Lead];
				S.Mark = I;
				S.Lead = Lead;
				S.Mates = S.MateLetters = 0;
				Out.Add(S);
				continue;
			}
			for (int32 J = I + 1; J < Marks.Num(); ++J)
			{
				if (Tuning.AlphaAt(Marks[J].AgeS) <= 0.f || !SameEnemy(M, Marks[J])) { continue; }
				++S.Mates;
				S.MateLetters += Who(Marks[J]).Len() + 1;
			}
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
			for (int32 Try = 0; Try <= Out.Num() + Clear.Num(); ++Try)
			{
				const FBSMenuRect Mine = Room(S, M, Tuning, Width);
				float Shift = 0.f;
				for (int32 Other = 0; Other < Out.Num() + Clear.Num() && Shift == 0.f; ++Other)
				{
					const FBSMenuRect His = Other < Clear.Num() ? Clear[Other] : Room(Out[Other - Clear.Num()], Marks[Out[Other - Clear.Num()].Mark], Tuning, Width);
					if (Meets(Mine, His)) { Shift = bDown ? His.Bottom() - Mine.Y + 2.f : His.Y - Mine.Bottom() - 2.f; }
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
		// Côté de l'image précédente d'abord : une marque ne passe pas de l'autre côté sans y être forcée
		int32 Last = -1;
		for (int32 B = 0; B < Before.Num() && B < BeforeIds.Num(); ++B)
		{
			if (M.Id != 0 && BeforeIds[B] == M.Id && Before[B].bOff == S.bOff) { Last = Before[B].Side; }
		}
		for (int32 Turn = Last >= 0 ? -1 : 0; Turn < Sides && !bPlaced; ++Turn)
		{
			S.Side = Turn < 0 ? Last : Turn;
			S.At = FBSMenuPoint{Start.X + Aside * static_cast<float>(S.Side / 2), Start.Y};
			bPlaced = Stack((S.Side % 2 == 1) != bDownFirst);
		}
		if (!bPlaced) { S.At = Start; }
		S.Free = Start;
		FBSMenuPoint Head;
		S.HeadTop = M.Kind == EBSRunHudSignal::Enemy && !S.bOff && OnScreen(M.Anchor, Eye.TanHalf, Width, Head) ? FMath::Max(Head.Y, 0.f) + 1.6f * R : 0.f;
		S.FrameTop = S.HeadTop;
		if (S.bFeet && Clear.Num() > 1)
		{
			const float Half = (S.Feet.Y - S.HeadTop) * Tuning.BracketAspect * 0.5f;
			const FBSMenuRect& Bar = Clear[1];
			if (S.Feet.X + Half > Bar.X && S.Feet.X - Half < Bar.Right()) { S.FrameTop = FMath::Max(S.FrameTop, Bar.Bottom() + 4.f); }
		}
		Out.Add(S);
	}
	return Out;
}

void BSRunHudSignals::Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
	const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion)
{
	PaintSpots(C, Place(Marks, Tuning, Eye, C.Width()), Marks, Tuning, Colors, Eye, Alpha, bReduceMotion);
}

void BSRunHudSignals::PaintSpots(IBSMenuCanvas& C, const TArray<FBSRunHudSignalSpot>& Spots, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
	const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion)
{
	using namespace BSRunHudSignalsDetail;
	for (int32 I = 0; I < Spots.Num(); ++I)
	{
		const FBSRunHudSignalSpot& S = Spots[I];
		const FBSRunHudSignalMark& M = Marks[S.Mark];
		const float A = Tuning.AlphaAt(M.AgeS) * Alpha;
		const FBSMenuColor Tone = (Colors.Num() > 0 && M.Slot > 0 ? Colors[(M.Slot - 1) % Colors.Num()] : BSMenuTint::Ink).WithA(A);
		const FBSMenuColor Dark = DarkInk.WithA(0.9f * A);
		const float Birth = FMath::Max(1.f - M.AgeS / FMath::Max(Tuning.PopS, 0.01f), 0.f);
		const float Grow = bReduceMotion ? 1.f : 1.f + Tuning.Pop * Birth * Birth;
		const FBSMenuTextStyle Words = BSMenuDraw::Number(FMath::Max(Tuning.DistanceFontPx * U, 20.f), Tone);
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
			// Même cible montrée par plusieurs joueurs : un seul cadre, ses quatre coins partagés entre leurs couleurs
			int32 Mine = 0;
			int32 Shared = 0;
			for (int32 J = 0; J < Spots.Num(); ++J)
			{
				const bool bSame = Spots[J].bFeet && Marks[Spots[J].Mark].Kind == EBSRunHudSignal::Enemy && FMath::Abs(Spots[J].Feet.X - S.Feet.X) < 3.f && FMath::Abs(Spots[J].Feet.Y - S.Feet.Y) < 3.f;
				Mine += bSame && J < I ? 1 : 0;
				Shared += bSame ? 1 : 0;
			}
			// Largeur prise sur la cible entière : le cadre raccourci sous la barre de boss garde ses côtés
			const float Half = FMath::Max(S.Feet.Y - S.HeadTop, 12.f * U) * Tuning.BracketAspect * 0.5f;
			if (S.Feet.Y - S.FrameTop > 40.f * U) { Brackets(C, {S.Feet.X - Half, S.FrameTop, 2.f * Half, S.Feet.Y - S.FrameTop}, Tone, Dark, Mine, Shared); }
		}
		if (S.Lead >= 0) { continue; }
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
		// Noms de tous ceux qui montrent cet ennemi, chacun à sa couleur : « J1 J2 J4 · 14 m »
		TArray<FString> Names;
		TArray<FBSMenuTextStyle> Inks;
		for (int32 J = I; J < Spots.Num() && S.Mates > 0; ++J)
		{
			const FBSRunHudSignalMark& Mate = Marks[Spots[J].Mark];
			if (J != I && Spots[J].Lead != I) { continue; }
			const float Seen = Tuning.AlphaAt(Mate.AgeS) * Alpha;
			Names.Add(Who(Mate) + FString(TEXT(" ")));
			Inks.Add(BSMenuDraw::Number(Words.Px, (Colors.Num() > 0 && Mate.Slot > 0 ? Colors[(Mate.Slot - 1) % Colors.Num()] : BSMenuTint::Ink).WithA(Seen)));
		}
		if (Names.Num() > 0 && M.DistM >= Tuning.ShowDistanceFromM)
		{
			Names.Add(FString(TEXT("· ")) + FString::FromInt(FMath::RoundToInt(M.DistM)) + FString(TEXT(" m")));
			Inks.Add(BSMenuDraw::Number(Words.Px, BSMenuTint::Ink.WithA(A)));
		}
		float Across = Names.Num() > 0 ? 0.f : C.TextWidth(Text, Words);
		for (int32 N = 0; N < Names.Num(); ++N) { Across += C.TextWidth(Names[N], Inks[N]); }
		const bool bLeft = S.At.X + R * 1.8f + Across > C.Width() - 12.f;
		const float Beside = R * (M.Kind == EBSRunHudSignal::Rally && !bLeft ? 2.3f : 1.8f);
		float X = bLeft ? S.At.X - Beside - Across : S.At.X + Beside;
		if (Names.Num() == 0) { Label(C, X, S.At.Y + 9.f, Text, Words); }
		else { Shade(C, X, S.At.Y + 9.f, Across, Words); }
		for (int32 N = 0; N < Names.Num(); ++N)
		{
			C.Text(X, S.At.Y + 9.f, Names[N], Inks[N]);
			X += C.TextWidth(Names[N], Inks[N]);
		}
	}
}

void FBSRunHudSignalGlide::Update(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width, float Dt)
{
	using namespace BSRunHudSignalsDetail;
	Goals = BSRunHudSignals::Place(Marks, Tuning, Eye, Width, Goals, GoalIds);
	GoalIds.Reset();
	Shown = Goals;
	const float Step = FMath::Min(GlidePxS * FMath::Max(Dt, 0.f), GlidePx);
	const float Fade = FMath::Exp(-FMath::Max(Dt, 0.f) / LeapS);
	TArray<FTrail> Next;
	for (FBSRunHudSignalSpot& S : Shown)
	{
		FTrail Trail;
		Trail.Id = Marks[S.Mark].Id;
		Trail.bOff = S.bOff;
		const FBSMenuPoint Goal{S.At.X - S.Free.X, S.At.Y - S.Free.Y};
		Trail.Top = S.FrameTop - S.HeadTop;
		Trail.Gap = Goal; // nouvelle marque : posée à sa place, elle grossit déjà en arrivant
		for (const FTrail& Was : Trails)
		{
			if (Trail.Id == 0 || Was.Id != Trail.Id) { continue; }
			Trail.Top = Was.Top + FMath::Clamp(Trail.Top - Was.Top, -Step, Step);
			const float Dx = Goal.X - Was.Gap.X;
			const float Dy = Goal.Y - Was.Gap.Y;
			const float Far = FMath::Sqrt(Dx * Dx + Dy * Dy);
			const float K = Far > Step ? Step / Far : 1.f;
			Trail.Gap = FBSMenuPoint{Was.Gap.X + Dx * K, Was.Gap.Y + Dy * K};
			Trail.Leap = FBSMenuPoint{Was.Leap.X * Fade, Was.Leap.Y * Fade};
			if (Was.bOff != S.bOff)
			{
				// La cible entre dans l'image ou en sort : la marque rejoint sa nouvelle place depuis l'ancienne
				Trail.Gap = Goal;
				Trail.Leap = FBSMenuPoint{(Was.Free.X + Was.Gap.X + Was.Leap.X - S.At.X) * Fade, (Was.Free.Y + Was.Gap.Y + Was.Leap.Y - S.At.Y) * Fade};
			}
			break;
		}
		Trail.Free = S.Free;
		S.FrameTop = S.HeadTop + Trail.Top;
		S.At = FBSMenuPoint{S.Free.X + Trail.Gap.X + Trail.Leap.X, S.Free.Y + Trail.Gap.Y + Trail.Leap.Y};
		GoalIds.Add(Trail.Id);
		Next.Add(Trail);
	}
	Trails = Next;
}

void FBSRunHudSignalGlide::Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const TArray<FBSMenuColor>& Colors,
	const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion) const
{
	BSRunHudSignals::PaintSpots(C, Shown, Marks, Tuning, Colors, Eye, Alpha, bReduceMotion);
}
