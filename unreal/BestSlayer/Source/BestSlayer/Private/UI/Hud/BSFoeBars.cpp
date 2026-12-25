#include "UI/Hud/BSFoeBars.h"

#include "Hero/Common/BSFlatJson.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSFoeBarsDetail
{
	constexpr FBSMenuColor BarInk{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor BarWhite{1.f, 1.f, 1.f, 1.f};
	/** Contour d'encre d'une barre ; une Élite a un filet de plus. */
	constexpr float RimPx = 4.f;
	constexpr float HoldS = 0.12f;
	constexpr float LiftPerS = 30.f;
	/** Marque d'un coup qui se charge : demi-largeur et hauteur. */
	constexpr float MarkHalf = 9.f;
	constexpr float MarkTall = 19.f;

	bool Meet(const FBSMenuRect& A, const FBSMenuRect& B) { return A.X < B.Right() && B.X < A.Right() && A.Y < B.Bottom() && B.Y < A.Bottom(); }
	FBSMenuRect Union(const FBSMenuRect& A, const FBSMenuRect& B)
	{
		const float X = FMath::Min(A.X, B.X);
		const float Y = FMath::Min(A.Y, B.Y);
		return FBSMenuRect{X, Y, FMath::Max(A.Right(), B.Right()) - X, FMath::Max(A.Bottom(), B.Bottom()) - Y};
	}
	/** Largeur d'un nom sans surface pour la mesurer : majuscules de la police des titres. */
	float NameW(const FString& Title) { return BSComfort::Grown(20.f) * 0.55f * static_cast<float>(Title.Len()) + 20.f; }
}

void FBSFoeBarsTuning::Load(const FBSFlatJson& Hud)
{
	Max = Hud.IntOr(TEXT("foe_bars.max"), Max);
	HitS = Hud.NumberOr(TEXT("foe_bars.hit_s"), HitS);
	HoldS = Hud.NumberOr(TEXT("foe_bars.hold_s"), HoldS);
	SlackPx = Hud.NumberOr(TEXT("foe_bars.slack_px"), SlackPx);
	AimOpenS = Hud.NumberOr(TEXT("foe_bars.aim_open_s"), AimOpenS);
	EliteNear = Hud.NumberOr(TEXT("foe_bars.elite_near"), EliteNear);
	KeepS = Hud.NumberOr(TEXT("foe_bars.keep_s"), KeepS);
	BodyK = Hud.NumberOr(TEXT("foe_bars.body_k"), BodyK);
	MinPx = Hud.NumberOr(TEXT("foe_bars.min_px"), MinPx);
	MaxPx = Hud.NumberOr(TEXT("foe_bars.max_px"), MaxPx);
	EliteMinPx = Hud.NumberOr(TEXT("foe_bars.elite_min_px"), EliteMinPx);
	EliteMaxPx = Hud.NumberOr(TEXT("foe_bars.elite_max_px"), EliteMaxPx);
	GapPx = Hud.NumberOr(TEXT("foe_bars.gap_px"), GapPx);
	LiftPx = Hud.NumberOr(TEXT("foe_bars.lift_px"), LiftPx);
	DropPx = Hud.NumberOr(TEXT("foe_bars.drop_px"), DropPx);
	Spare = Hud.IntOr(TEXT("foe_bars.spare"), Spare);
	RestS = Hud.NumberOr(TEXT("foe_bars.rest_s"), RestS);
	DuckPx = Hud.NumberOr(TEXT("foe_bars.duck_px"), DuckPx);
	FadeS = Hud.NumberOr(TEXT("foe_bars.fade_s"), FadeS);
	AimPx = Hud.NumberOr(TEXT("foe_bars.aim_px"), AimPx);
}

FBSMenuRect FBSFoeBars::Rest(const FBSRunHudFoe& F) const
{
	const float K = FMath::Clamp(F.Near, 0.45f, 1.f);
	float W = F.bElite ? 132.f * FMath::Max(K, 0.7f) : FMath::Max(96.f * K, 80.f);
	float H = F.bElite ? 9.f : FMath::Max(8.f * K, 7.f);
	if (Tuning.Max > 0)
	{
		// Aussi large que l'ennemi : au loin, elle ne déborde plus sur ses voisins
		const float Body = F.BodyW > 0.f ? F.BodyW * Tuning.BodyK : 96.f * K;
		W = F.bElite ? FMath::Clamp(Body, Tuning.EliteMinPx, Tuning.EliteMaxPx) : FMath::Clamp(Body, Tuning.MinPx, Tuning.MaxPx);
		H = F.bElite ? 9.f : FMath::Clamp(W * 0.09f, 5.f, 8.f);
	}
	return FBSMenuRect{F.X - W * 0.5f, F.Y - H, W, H};
}

FBSMenuRect FBSFoeBars::Place(const FBar& B) const
{
	FBSMenuRect R = Rest(B.Foe);
	R.Y -= B.Lift;
	return R;
}

FBSMenuRect FBSFoeBars::MarkRoom(const FBSMenuPoint& At)
{
	using namespace BSFoeBarsDetail;
	return FBSMenuRect{At.X - MarkHalf, At.Y - MarkTall, 2.f * MarkHalf, MarkTall}.Grow(3.f);
}

FBSMenuRect FBSFoeBars::NameRoom(const FBar& B) const
{
	const FBSMenuRect R = Place(B);
	if (!B.Foe.bElite || B.Foe.Title.IsEmpty() || !B.bNamed) { return FBSMenuRect{R.X, R.Y, 0.f, 0.f}; }
	const float W = BSFoeBarsDetail::NameW(B.Foe.Title);
	const float Px = BSComfort::Grown(20.f);
	return FBSMenuRect{B.Foe.X - W * 0.5f, R.Y - 7.f - Px, W, Px + 3.f};
}

int32 FBSFoeBars::Aimed(const TArray<FBSRunHudFoe>& Foes, const FBSMenuPoint& Reticle, float SlackPx)
{
	int32 Best = -1;
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		const FBSRunHudFoe& F = Foes[I];
		if (F.bLocked) { return I; }
		if (Reticle.X < 0.f || F.BodyW <= 0.f || F.BodyH <= 0.f) { continue; }
		const bool bUnder = FMath::Abs(Reticle.X - F.X) <= F.BodyW * 0.5f + SlackPx && Reticle.Y >= F.Y - SlackPx && Reticle.Y <= F.Y + F.BodyH + SlackPx;
		if (bUnder && (Best < 0 || F.BodyH > Foes[Best].BodyH)) { Best = I; }
	}
	return Best;
}

void FBSFoeBars::Update(const TArray<FBSRunHudFoe>& Foes, const FBSMenuRect& Hero, const FBSMenuPoint& Reticle, float Dt, const TArray<FBSMenuRect>& Shut)
{
	using namespace BSFoeBarsDetail;
	for (FBar& B : Bars) { B.bSeen = false; }
	for (const FBSRunHudFoe& F : Foes)
	{
		FBar* Mine = nullptr;
		for (FBar& B : Bars)
		{
			if (B.Foe.Key == F.Key) { Mine = &B; }
		}
		if (!Mine)
		{
			FBar New;
			// Blessé loin des yeux : le voir n'est pas le frapper
			New.Shown = F.bElite || Tuning.Max > 0 ? F.Health : 1.f;
			New.Last = New.Shown;
			New.Hold = HoldS;
			Bars.Add(New);
			Mine = &Bars.Last();
		}
		Mine->Foe = F;
		Mine->bSeen = true;
		Mine->Since = F.Health < Mine->Last - 0.0005f ? 0.f : Mine->Since + Dt;
		if (Mine->Since <= 0.f) { Mine->Hold = HoldS; }
		Mine->Last = F.Health;
		// La perte reste blanche un court instant, puis rejoint la vie
		Mine->Hold -= Dt;
		if (Mine->Hold <= 0.f) { Mine->Shown -= FMath::Max((Mine->Shown - F.Health) * 9.f, 0.25f) * Dt; }
		Mine->Shown = FMath::Max(Mine->Shown, F.Health);
	}
	for (int32 I = Bars.Num() - 1; I >= 0; --I)
	{
		if (!Bars[I].bSeen) { Bars.RemoveAt(I); }
	}
	Choose(Reticle, Dt, Shut);
	for (FBar& B : Bars)
	{
		// Une barre posée sur le héros s'efface presque : il se lit d'abord
		FBSMenuRect Bar = Place(B);
		if (B.Foe.bElite && !B.Foe.Title.IsEmpty())
		{
			// Ses affixes, écrits au-dessus, débordent souvent de la barre
			const float Tw = FMath::Max(11.f * static_cast<float>(B.Foe.Title.Len()) + 20.f, Bar.W);
			Bar = FBSMenuRect{B.Foe.X - Tw * 0.5f, Bar.Y - 27.f, Tw, Bar.H + 27.f};
		}
		const bool bOver = Hero.W > 0.f && Meet(Bar, Hero.Grow(Tuning.HeroMarginPx));
		B.Veil = bOver ? FMath::Max(B.Veil - Tuning.VeilPerS * Dt, Tuning.Faded) : FMath::Min(B.Veil + Tuning.VeilPerS * Dt, 1.f);
	}
}

void FBSFoeBars::Choose(const FBSMenuPoint& Reticle, float Dt, const TArray<FBSMenuRect>& Shut)
{
	using namespace BSFoeBarsDetail;
	if (Tuning.Max <= 0)
	{
		for (FBar& B : Bars)
		{
			B.bPicked = B.Foe.bElite || B.Foe.Health < 0.9995f;
			B.Fade = B.bPicked ? 1.f : 0.f;
		}
		return;
	}
	TArray<FBSRunHudFoe> Seen;
	for (const FBar& B : Bars) { Seen.Add(B.Foe); }
	const int32 Sight = Aimed(Seen, Reticle, Tuning.AimPx);
	// Rang : visé, Élite proche, coup qui se charge, barre qui vient de paraître, Élite lointaine, puis frappés du plus récent au plus ancien
	struct FRank { int32 At = 0; int32 Tier = 0; float Order = 0.f; };
	TArray<FRank> Line;
	for (int32 I = 0; I < Bars.Num(); ++I)
	{
		FBar& B = Bars[I];
		B.AimS = I == Sight ? B.AimS + Dt : 0.f;
		const bool bHeld = B.bPicked && B.PickedS < Tuning.HoldS;
		FRank R;
		R.At = I;
		const float Far = 1.f - FMath::Clamp(B.Foe.Near, 0.f, 1.f);
		if (I == Sight && (B.bPicked || B.Foe.bLocked || B.AimS >= Tuning.AimOpenS)) { R.Tier = 0; }
		else if (B.Foe.bElite && B.Foe.Near >= Tuning.EliteNear - (B.bPicked ? 0.05f : 0.f)) { R.Tier = 1; R.Order = Far; }
		else if (B.Foe.bWindup) { R.Tier = 2; R.Order = Far - (B.bPicked ? 0.2f : 0.f); }
		else if (bHeld) { R.Tier = 3; R.Order = B.PickedS; }
		else if (B.Foe.bElite) { R.Tier = 4; R.Order = Far; }
		else if (B.Since < Tuning.HitS) { R.Tier = 5; R.Order = B.Since - (B.bPicked ? Tuning.KeepS : 0.f) + Far; }
		else { continue; }
		if (!B.bPicked && B.GoneS < Tuning.RestS && !B.Foe.bLocked && !B.Foe.bElite) { continue; } // à peine éteinte, elle ne revient pas aussitôt
		int32 Where = Line.Num();
		while (Where > 0 && (R.Tier < Line[Where - 1].Tier || (R.Tier == Line[Where - 1].Tier && R.Order < Line[Where - 1].Order))) { --Where; }
		Line.Insert(R, Where);
	}
	for (FBar& B : Bars)
	{
		B.bWas = B.bPicked;
		B.bPicked = false;
	}
	TArray<FBSMenuRect> Taken;
	int32 Given = 0;
	const float Rim = RimPx + Tuning.GapPx * 0.5f;
	for (const FRank& R : Line)
	{
		FBar& B = Bars[R.At];
		// Pleine, la rangée garde pourtant un instant la barre qui vient de paraître : elle ne s'éteint pas sous l'œil
		if (Given >= Tuning.Max + (B.bWas && B.PickedS < Tuning.HoldS ? Tuning.Spare : 0)) { continue; }
		// Des places gardées pour les coups qui se chargent : une barre de blessé ne s'ouvre pas pour céder la sienne aussitôt
		if (R.Tier == 5 && !B.bWas && Given >= Tuning.Max - Tuning.Spare) { continue; }
		// La place la plus basse où elle ne touche personne ; trop haut, l'Élite perd son nom, une autre sa barre
		const auto Fit = [&](bool bNamed, float Most, float& Up)
		{
			FBar Try = B;
			Try.Lift = 0.f;
			Try.bNamed = bNamed;
			const auto RoomOf = [&]()
			{
				const FBSMenuRect Name = NameRoom(Try);
				const FBSMenuRect Bar = Place(Try).Grow(Rim);
				return Name.W > 0.f ? Union(Bar, Name) : Bar;
			};
			// D'abord sous les plaques du HUD, qui la cacheraient
			for (int32 Turn = 0; Turn < Shut.Num(); ++Turn)
			{
				for (const FBSMenuRect& S : Shut)
				{
					const FBSMenuRect Room = RoomOf();
					if (Meet(Room, S)) { Try.Lift -= S.Bottom() - Room.Y + 0.5f; }
				}
			}
			if (Try.Lift < -Tuning.DuckPx - (B.bWas ? Tuning.SlackPx : 0.f)) { return false; }
			// Au plus près de la tête : vers le haut, sinon un peu plus bas, sur le corps
			const float Rest = Try.Lift;
			for (const float Way : {1.f, -1.f})
			{
				Try.Lift = Rest;
				for (int32 Turn = 0; Turn <= Taken.Num(); ++Turn)
				{
					const FBSMenuRect Room = RoomOf();
					const FBSMenuRect* Under = nullptr;
					for (const FBSMenuRect& T : Taken)
					{
						if (Meet(Room, T)) { Under = &T; }
					}
					for (const FBSMenuRect& S : Shut)
					{
						if (Meet(Room, S)) { Under = &S; }
					}
					if (!Under)
					{
						Up = Try.Lift;
						return true;
					}
					Try.Lift += Way > 0.f ? Room.Bottom() - Under->Y + 0.5f : Room.Y - Under->Bottom() - 0.5f;
					if (Try.Lift > Most || Try.Lift < Rest - (Most - Tuning.LiftPx + Tuning.DropPx)) { break; }
				}
			}
			return false;
		};
		// Une barre montrée a un peu plus de marge que celle qui arrive : à la limite, elle ne bat pas
		const float Most = Tuning.LiftPx + (B.bWas ? Tuning.SlackPx : 0.f);
		const bool bTitled = B.Foe.bElite && !B.Foe.Title.IsEmpty();
		const bool bRested = !B.bWas || B.NamedS >= Tuning.HoldS;
		bool bNamed = true;
		float Up = 0.f;
		bool bFits = (!bTitled || !B.bWas || B.bNamed || bRested) && Fit(true, bTitled && B.bWas && !B.bNamed ? Tuning.LiftPx - Tuning.SlackPx : Most, Up);
		if (!bFits && bTitled)
		{
			bNamed = false;
			bFits = Fit(false, Most, Up);
		}
		if (!bFits) { continue; }
		B.bPicked = true;
		B.NamedS = B.bWas && bNamed == B.bNamed ? B.NamedS + Dt : 0.f;
		B.bNamed = bNamed;
		// Une barre qui paraît est déjà à sa place ; ensuite elle glisse
		B.Lift = B.Fade <= 0.f ? Up : FMath::Lerp(B.Lift, Up, FMath::Clamp(LiftPerS * Dt, 0.f, 1.f));
		if (FMath::Abs(B.Lift - Up) < 0.5f) { B.Lift = Up; }
		FBar There = B;
		There.Lift = Up;
		FBSMenuRect Room = Place(There).Grow(Rim);
		if (NameRoom(There).W > 0.f) { Room = Union(Room, NameRoom(There)); }
		Taken.Add(Room);
		++Given;
	}
	for (int32 I = 0; I < Bars.Num(); ++I)
	{
		FBar& B = Bars[I];
		B.PickedS = B.bPicked && B.bWas ? B.PickedS + Dt : 0.f;
		B.GoneS = B.bPicked ? 0.f : B.GoneS + Dt;
		B.bMarked = B.Foe.bWindup && !B.bPicked;
		if (!B.bMarked) { continue; }
		// Au-dessus de sa tête, sinon plus haut, sinon sur lui : un coup qui part se voit toujours
		float Low = B.Foe.Y;
		for (const FBSMenuRect& S : Shut)
		{
			if (Meet(MarkRoom({B.Foe.X, Low}), S)) { Low = S.Bottom() + MarkTall + 4.f; }
		}
		B.Mark = {B.Foe.X, Low};
		for (const float Shift : {0.f, -MarkTall, -2.f * MarkTall, MarkTall, 2.f * MarkTall, 3.f * MarkTall})
		{
			bool bFree = true;
			for (const FBSMenuRect& T : Taken) { bFree = bFree && !Meet(MarkRoom({B.Foe.X, Low + Shift}), T); }
			for (const FBSMenuRect& S : Shut) { bFree = bFree && !Meet(MarkRoom({B.Foe.X, Low + Shift}), S); }
			if (!bFree) { continue; }
			B.Mark.Y = Low + Shift;
			break;
		}
	}
	const float Step = Dt / FMath::Max(Tuning.FadeS, 0.01f);
	for (FBar& B : Bars) { B.Fade = FMath::Clamp(B.Fade + (B.bPicked ? Step : -Step), 0.f, 1.f); }
}

float FBSFoeBars::Veil(uint32 Key) const
{
	for (const FBar& B : Bars)
	{
		if (B.Foe.Key == Key) { return B.Veil; }
	}
	return 1.f;
}

void FBSFoeBars::Paint(IBSMenuCanvas& C, float Alpha, bool bPhotosensitive) const
{
	using namespace BSFoeBarsDetail;
	if (Alpha <= 0.005f) { return; }
	const FBSMenuLayer L(C, Alpha);
	for (const FBar& B : Bars)
	{
		if (!B.bMarked) { continue; }
		const float X = B.Mark.X;
		const float Y = B.Mark.Y;
		C.Box(FBSMenuRect{X - MarkHalf, Y - MarkTall, 2.f * MarkHalf, 4.f}.Grow(2.f), BarInk.WithA(0.9f));
		C.Poly({{X - MarkHalf - 3.f, Y - MarkTall + 6.f}, {X + MarkHalf + 3.f, Y - MarkTall + 6.f}, {X, Y + 3.f}}, BarInk.WithA(0.9f));
		C.Box({X - MarkHalf, Y - MarkTall, 2.f * MarkHalf, 4.f}, BSMenuTint::Red);
		C.Poly({{X - MarkHalf + 1.f, Y - MarkTall + 8.f}, {X + MarkHalf - 1.f, Y - MarkTall + 8.f}, {X, Y - 1.f}}, BSMenuTint::Red);
	}
	// Deux passes : les Élites restent au-dessus de la foule
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBar& B : Bars)
		{
			const FBSRunHudFoe& F = B.Foe;
			if (F.bElite != (Pass == 1) || B.Fade <= 0.01f) { continue; }
			const FBSMenuRect R = Place(B);
			const FBSMenuLayer Clear(C, B.Veil * B.Fade); // presque effacée quand elle couvre le héros
			C.Box(R.Grow(4.f), BarInk.WithA(0.55f)); // détachée d'un décor orangé ou d'un sol clair
			C.Box(R.Grow(2.f), BarInk.WithA(0.92f));
			if (!F.bElite) { C.Frame(R.Grow(2.f), 1.f, BarWhite.WithA(0.24f)); } // la part perdue se voit aussi dans le noir
			if (B.Shown > F.Health + 0.002f) { C.Box({R.X, R.Y, R.W * FMath::Clamp(B.Shown, 0.f, 1.f), R.H}, BarWhite); }
			const FBSMenuColor Fill = F.bElite || F.bSent ? F.Tint : BSMenuTint::Red;
			C.Box({R.X, R.Y, R.W * FMath::Clamp(F.Health, 0.f, 1.f), R.H}, Fill);
			C.Box({R.X, R.Y, R.W * FMath::Clamp(F.Health, 0.f, 1.f), FMath::Max(R.H * 0.3f, 1.5f)}, BarWhite.WithA(0.28f));
			if (B.Since < 0.12f) { C.Box(R, BarWhite.WithA(bPhotosensitive ? 0.2f : 0.55f * (1.f - B.Since / 0.12f))); }
			if (F.bSent)
			{
				const float Y = R.Y + R.H * 0.5f;
				const float P = R.H * 0.9f + 2.f;
				for (const float Side : {-1.f, 1.f})
				{
					const float X = Side < 0.f ? R.X - 4.f : R.Right() + 4.f;
					C.Poly({{X, Y - P}, {X + Side * P, Y}, {X, Y + P}}, F.Tint);
				}
			}
			if (F.bElite)
			{
				C.Frame(R.Grow(3.f), 1.f, F.Tint.WithA(0.8f));
				if (F.Title.IsEmpty() || !B.bNamed) { continue; }
				FBSMenuTextStyle Name = BSMenuDraw::Strong(BSComfort::Grown(20.f), F.Tint).Aligned(EBSMenuAlign::Center);
				Name.Shadow = 2.f;
				const float Tw = C.TextWidth(F.Title, Name) + 20.f;
				C.Gradient({F.X - Tw * 0.5f, R.Y - 7.f - Name.Px, Tw, Name.Px + 3.f}, true, {{0.f, BarInk.WithA(0.f)}, {0.15f, BarInk.WithA(0.8f)}, {0.85f, BarInk.WithA(0.8f)}, {1.f, BarInk.WithA(0.f)}});
				C.Text(F.X, R.Y - 9.f, F.Title, Name);
			}
		}
	}
}
