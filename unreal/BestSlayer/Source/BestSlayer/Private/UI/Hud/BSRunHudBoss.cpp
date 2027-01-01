#include "UI/Hud/BSRunHudBoss.h"

#include "Core/BSLangue.h"
#include "UI/BSComfort.h"
#include "UI/BSHudModels.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSRunHudBossDetail
{
	constexpr float NamePx = 30.f;
	constexpr float WordPx = 20.f;
	constexpr float Inset = 3.f;
	/** Écart entre la vie et la jauge de déséquilibre, et entre un mot et ce qu'il nomme. */
	constexpr float UnderPx = 10.f;
	constexpr float WordGap = 14.f;
	constexpr FBSMenuColor BossInk{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor BossWhite{1.f, 1.f, 1.f, 1.f};
	/** Teintes de hud.json > boss_bar ; violet de la Faille pour la garde. */
	constexpr FBSMenuColor NameTone{1.f, 0.851f, 0.6f, 1.f};
	constexpr FBSMenuColor Ivory{0.957f, 0.902f, 0.784f, 1.f};
	constexpr FBSMenuColor Back{0.071f, 0.047f, 0.055f, 1.f};
	constexpr FBSMenuColor Rim{0.725f, 0.659f, 0.541f, 1.f};
	constexpr FBSMenuColor Shut{0.643f, 0.361f, 1.f, 1.f};
	constexpr FBSMenuColor ShutVeil{0.29f, 0.173f, 0.447f, 1.f};

	FBSMenuColor Blend(const FBSMenuColor& A, const FBSMenuColor& B, float K) { return FBSMenuColor{A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K, A.A}; }

	/** Barre à deux pointes. */
	TArray<FBSMenuPoint> Pointed(const FBSMenuRect& R, float In)
	{
		const float Cap = R.H * 0.5f;
		const float Mid = R.Y + Cap;
		return {{R.X + In, Mid}, {R.X + Cap + In * 0.4f, R.Y + In}, {R.Right() - Cap - In * 0.4f, R.Y + In}, {R.Right() - In, Mid}, {R.Right() - Cap - In * 0.4f, R.Bottom() - In}, {R.X + Cap + In * 0.4f, R.Bottom() - In}};
	}

	/** Ce qui reste d'un polygone convexe d'un côté de X. */
	TArray<FBSMenuPoint> Side(const TArray<FBSMenuPoint>& P, float X, bool bRight)
	{
		TArray<FBSMenuPoint> Out;
		for (int32 I = 0; I < P.Num(); ++I)
		{
			const FBSMenuPoint& A = P[I];
			const FBSMenuPoint& B = P[(I + 1) % P.Num()];
			const bool bA = bRight ? A.X >= X : A.X <= X;
			const bool bB = bRight ? B.X >= X : B.X <= X;
			if (bA) { Out.Add(A); }
			if (bA != bB) { Out.Add(FBSMenuPoint{X, A.Y + (B.Y - A.Y) * (X - A.X) / (B.X - A.X)}); }
		}
		return Out;
	}

	void Part(IBSMenuCanvas& C, const TArray<FBSMenuPoint>& Shape, float From, float To, const FBSMenuColor& Tint)
	{
		if (To - From < 0.5f) { return; }
		const TArray<FBSMenuPoint> Cut = Side(Side(Shape, From, true), To, false);
		if (Cut.Num() >= 3) { C.Poly(Cut, Tint); }
	}
}

FBSRunHudBoss FBSRunHudBoss::From(const FString& InName, const FBSHudTuning& Tuning)
{
	FBSRunHudBoss B;
	B.Name = InName;
	B.BarW = Tuning.BossBarWidthPx;
	B.BarH = Tuning.BossBarHeightPx;
	B.HatchPx = Tuning.BossGuardHatchPx;
	B.StaggerW = Tuning.StaggerWidthPx;
	B.StaggerH = FMath::Max(Tuning.StaggerHeightPx, 8.f);
	return B;
}

FString FBSRunHudBoss::PhaseOf(const FBSBossBarModel& Model)
{
	const int32 Count = Model.Anchors().Num() + 1;
	return Count > 1 ? FString(FBSBossBarModel::Roman(FMath::Min(Model.Phase(), Count))) + FString(TEXT(" / ")) + FString(FBSBossBarModel::Roman(Count)) : FString();
}

float FBSRunHudBoss::BarTop() const { return Top + BSComfort::Grown(BSRunHudBossDetail::NamePx) * 1.2f + 6.f; }

FBSMenuRect FBSRunHudBoss::Bar(float ScreenW, float Zoom) const { const float W = Wide(ScreenW / Zoom) * Zoom; return FBSMenuRect{(ScreenW - W) * 0.5f, BarTop() * Zoom, W, BarH * Zoom}; }

float FBSRunHudBoss::Bottom(float Zoom) const
{
	using namespace BSRunHudBossDetail;
	return (BarTop() + BarH + UnderPx + (bDead ? 0.f : BSComfort::Grown(WordPx) * 1.05f)) * Zoom;
}

void FBSRunHudBoss::Paint(IBSMenuCanvas& Full, const FBSBossBarModel& Model, float Alpha, float Under, float Zoom) const
{
	using namespace BSRunHudBossDetail;
	if (Alpha <= 0.005f || !Model.IsRevealed()) { return; }
	FBSRunHudZoom C(Full, Zoom, 0.f, 0.f);
	const float Cx = C.Width() * 0.5f;
	const float Long = Wide(C.Width());
	const FBSMenuRect R{Cx - Long * 0.5f, BarTop(), Long, BarH};
	{
		const FBSMenuLayer Fade(C, Alpha);
		// Le nom et la phase sur la même ligne : un seul coup d'œil dit qui, et où en est le combat
		FBSMenuTextStyle Who = BSMenuDraw::Title(NamePx, NameTone);
		Who.Shadow = 3.f;
		FBSMenuTextStyle Word = BSMenuDraw::Strong(WordPx, Ivory);
		Word.Shadow = 3.f;
		FBSMenuTextStyle Count = BSMenuDraw::Title(24.f, Ivory);
		Count.Shadow = 3.f;
		const FString Phase = PhaseOf(Model);
		const FString Said = Phase.IsEmpty() ? FString() : BS_TR("PHASE");
		const float SaidW = Phase.IsEmpty() ? 0.f : C.TextWidth(Said, Word) + 9.f;
		const float PhaseW = Phase.IsEmpty() ? 0.f : 26.f + SaidW + C.TextWidth(Phase, Count);
		const float Room = Long - PhaseW;
		const float NameW = FMath::Min(C.TextWidth(Name, Who), Room);
		const float Left = Cx - (NameW + PhaseW) * 0.5f;
		const float Base = R.Y - 12.f;
		C.TextFit(Left, Base, Room, Name, Who, 22.f);
		if (!Phase.IsEmpty())
		{
			// Le chiffre s'éclaire et enfle un instant quand une phase s'ouvre, avec l'encoche franchie
			float Burst = 0.f;
			for (int32 I = 0; I < Model.Anchors().Num(); ++I) { Burst = FMath::Max(Burst, Model.MarkerBurst(I)); }
			C.Text(Left + NameW + 26.f, Base, Said, Word.Tint(Ivory.WithA(0.82f)));
			C.Text(Left + NameW + 26.f + SaidW, Base, Phase, Count.Tint(Blend(Ivory, BossWhite, Burst)), bReduceMotion ? 1.f : 1.f + 0.35f * Burst * Burst);
		}
		PaintLife(C, Model, R);
	}
	if (!bDead)
	{
		const FBSMenuLayer Fade(C, Under);
		PaintStagger(C, Model, R.Bottom() + UnderPx);
	}
}

void FBSRunHudBoss::PaintLife(IBSMenuCanvas& C, const FBSBossBarModel& Model, const FBSMenuRect& R) const
{
	using namespace BSRunHudBossDetail;
	const float X0 = R.X + Inset;
	const float Long = R.W - 2.f * Inset;
	const TArray<FBSMenuPoint> Outer = Pointed(R, 0.f);
	const TArray<FBSMenuPoint> Inner = Pointed(R, Inset);
	TArray<FBSMenuPoint> Edge = Outer;
	Edge.Add(FBSMenuPoint(Outer[0]));
	C.Poly(Pointed(R.Grow(3.f), 0.f), BossInk.WithA(0.45f));
	C.Poly(Outer, Back);
	const float End = X0 + Long * FMath::Clamp(Model.Shown(), 0.f, 1.f);
	if (Model.TrailRatio() > Model.Shown() + 0.0005f)
	{
		const float Torn = Model.HeavyFlash();
		const float From = X0 + Long * Model.Shown(), Till = X0 + Long * Model.TrailRatio();
		if (Torn > 0.f) { C.Glow({From, R.Y, Till - From, R.H}, 14.f, BossWhite.WithA((bPhotosensitive ? 0.3f : 0.75f) * Torn)); }
		Part(C, Inner, End, X0 + Long * Model.TrailRatio(), Blend(Ivory, BossWhite, Torn).WithA(0.9f + 0.1f * Torn));
	}
	if (End - X0 > 0.5f)
	{
		const float Beat = Model.IsLow() && !bReduceMotion ? 0.35f * (0.5f + 0.5f * FMath::Sin(Clock * 2.f * PI * 1.6f)) : 0.f;
		Part(C, Inner, X0, End, Blend(Fill, FillTop, Beat));
		// Lumière du haut, sur la partie droite de la barre
		const float A = R.X + R.H * 0.5f;
		const float B = FMath::Min(End, R.Right() - R.H * 0.5f);
		if (B > A) { C.Gradient({A, R.Y + Inset, B - A, (R.H - 2.f * Inset) * 0.6f}, false, {{0.f, FillTop.WithA(0.9f)}, {1.f, FillTop.WithA(0.f)}}); }
		if (Model.HitFlash() > 0.f) { Part(C, Inner, X0, End, BossWhite.WithA((bPhotosensitive ? 0.15f : 0.35f) * Model.HitFlash())); }
	}
	C.Stroke(Edge, 1.5f, Rim);
	const float Guard = Model.Guard();
	if (Guard > 0.f && End - X0 > 0.5f)
	{
		Part(C, Inner, X0, End, ShutVeil.WithA(0.8f * Guard));
		// Hachures obliques : la protection se lit aussi sans distinguer les couleurs
		const float Lean = R.H - 2.f * Inset;
		const FBSMenuColor Hatch = Blend(Shut, BossWhite, 0.35f).WithA(0.55f * Guard);
		for (float X = X0 + R.H * 0.5f; X < End - 1.f; X += FMath::Max(HatchPx, 3.f))
		{
			const float Run = FMath::Min(Lean, End - 1.f - X);
			const float Low = R.Bottom() - Inset - 1.f;
			C.Stroke({{X, Low}, {X + Run, Low - (Lean - 2.f) * Run / Lean}}, 2.f, Hatch);
		}
		C.Stroke(Edge, 2.5f, Shut.WithA(Guard));
	}
	const float Open = Model.OpenFlash();
	if (Open > 0.f) { Part(C, Inner, X0, End, FBSMenuColor{1.f, 0.92f, 1.f, 0.45f * Open * Open}); }
	for (int32 I = 0; I < Model.Anchors().Num(); ++I)
	{
		const float At = X0 + Long * Model.Anchors()[I];
		const bool bCrossed = I < Model.Phase() - 1;
		C.Box({At - 2.5f, R.Y - 4.f, 5.f, R.H + 8.f}, BossInk.WithA(0.7f));
		C.Box({At - 1.5f, R.Y - 4.f, 3.f, R.H + 8.f}, bCrossed ? Rim.WithA(0.45f) : Ivory);
		const float Burst = Model.MarkerBurst(I);
		if (Burst > 0.f)
		{
			const float W = FMath::Lerp(10.f, 3.f, Burst);
			const float H = R.H + FMath::Lerp(bReduceMotion ? 8.f : 46.f, 8.f, Burst);
			C.Box({At - W * 0.5f, R.Y + (R.H - H) * 0.5f, W, H}, Ivory.WithA(Burst));
		}
	}
	const FString Said = Model.GuardLabel();
	if (!Said.IsEmpty())
	{
		// Pastille sombre : lisible par-dessus les hachures et l'encoche du milieu
		const FBSMenuColor Tone = Open > 0.f ? FBSMenuColor{1.f, 0.94f, 1.f, FMath::Min(Open * 2.7f, 1.f)} : Blend(Shut, BossWhite, 0.45f).WithA(Guard);
		const FBSMenuTextStyle Word = BSMenuDraw::Strong(WordPx, Tone).Aligned(EBSMenuAlign::Center);
		const float W = C.TextWidth(Said, Word) + 24.f;
		const FBSMenuRect Pill{R.X + (R.W - W) * 0.5f, R.Y - 1.f, W, R.H + 2.f};
		C.Box(Pill, FBSMenuColor{0.04f, 0.02f, 0.07f, 0.95f * Tone.A});
		C.Frame(Pill, 1.f, Tone.WithA(0.6f * Tone.A));
		C.Text(R.X + R.W * 0.5f, R.Y + R.H * 0.5f + 7.f, Said, Word);
	}
}

void FBSRunHudBoss::PaintStagger(IBSMenuCanvas& C, const FBSBossBarModel& Model, float Y) const
{
	using namespace BSRunHudBossDetail;
	// Le mot, puis la jauge ivoire qui monte à chaque coup lourd ; étourdi, la fenêtre où frapper, tout passe au blanc
	const bool bStun = Model.IsStunned();
	const FString Said = bStun ? BS_TR("ÉTOURDI") : BS_TR("DÉSÉQUILIBRE");
	FBSMenuTextStyle Word = BSMenuDraw::Strong(WordPx, bStun ? BossWhite : Ivory);
	Word.Shadow = 3.f;
	const float WordW = C.TextWidth(Said, Word);
	const float Long = FMath::Min(StaggerW, Wide(C.Width()) - WordW - WordGap);
	const float Left = C.Width() * 0.5f - (WordW + WordGap + Long) * 0.5f;
	const float High = BSComfort::Grown(WordPx);
	const FBSMenuRect R{Left + WordW + WordGap, Y + High * 0.5f - StaggerH * 0.5f, Long, StaggerH};
	C.Text(Left, Y + High * 0.84f, Said, Word);
	if (bStun)
	{
		const float Beat = bReduceMotion || bPhotosensitive ? 0.6f : 0.5f + 0.5f * FMath::Sin(Clock * 2.f * PI * 3.f);
		C.Glow(R, 10.f, BossWhite.WithA(0.4f * Beat));
	}
	C.Box(R.Grow(2.f), BossInk.WithA(0.85f));
	C.Frame(R.Grow(2.f), 1.f, Rim.WithA(0.7f));
	C.Box({R.X, R.Y, R.W * Model.StaggerRatio(), R.H}, bStun ? BossWhite : Ivory);
}
