#include "Tutorial/BSTrainingDanger.h"

#include "Tutorial/BSTrainingDraw.h"

namespace BSTrainingDangerDetail
{
	using namespace BSMenuTint;
	/** Mêmes durées que le HUD de partie. */
	static constexpr float HurtS = 0.9f;
	static constexpr float FlashS = 0.45f;
	static constexpr float LowHealth = 0.3f;
	static constexpr float FarM = 26.f;
	static constexpr float FullTurn = 6.2831853f;

	/** Flèche la plus proche d'une direction d'écran. */
	static const TCHAR* Arrow(const FBSMenuPoint& Way)
	{
		static const TCHAR* const Names[8] = {TEXT("→"), TEXT("↘"), TEXT("↓"), TEXT("↙"), TEXT("←"), TEXT("↖"), TEXT("↑"), TEXT("↗")};
		const float Turn = FMath::Atan2(Way.Y, Way.X) / (FullTurn / 8.f);
		return Names[(FMath::RoundToInt(Turn) + 8) % 8];
	}
}

void FBSTrainingDanger::NoteHurt(float TurnDeg)
{
	HurtTurn = TurnDeg;
	HurtAge = 0.f;
	bAround = false;
}

void FBSTrainingDanger::NoteReveal(const FString& Name, const FString& Epithet, const FBSMenuColor& Accent)
{
	CardName = Name;
	CardSub = Epithet;
	CardTint = Accent;
	CardAge = 0.f;
	Flash(Show.IntroFlash);
}

void FBSTrainingDanger::NoteDeath()
{
	CardAge = 99.f;
	bIntro = false;
	Flash(Show.DeathFlash);
}

void FBSTrainingDanger::Clear()
{
	CardAge = 99.f;
	bIntro = false;
	Threats.Reset();
}

void FBSTrainingDanger::Tick(float Dt)
{
	Clock += Dt;
	HurtAge += Dt;
	FlashAge += Dt;
	CardAge += Dt;
	if (!bIntro && CardAge > 1.2f)
	{
		// Le combat commence : la carte cède la place à la barre de vie
		CardAge = FMath::Max(CardAge, Show.CardS - 0.5f);
	}
	const float Step = Dt / FMath::Max(Show.BandS, 0.05f);
	Bands = bIntro ? FMath::Min(Bands + Step, 1.f) : FMath::Max(Bands - Step, 0.f);
}

float FBSTrainingDanger::BarAlpha() const
{
	const float Card = CardAge < Show.CardS ? FMath::Clamp((Show.CardS - CardAge) / 0.5f, 0.f, 1.f) : 0.f;
	return 1.f - FMath::Max(Bands, Card);
}

void FBSTrainingDanger::PaintUnder(IBSMenuCanvas& C, const FBSMenuEnv& Env) const
{
	using namespace BSTrainingDangerDetail;
	const float W = C.Width();
	const float H = IBSMenuCanvas::Height;
	// Vie basse : battement des quatre bords. Coup reçu : seulement le côté d'où il vient
	const float Low = Health > 0.f && Health < LowHealth ? 0.3f + (Env.bReduceMotion ? 0.f : 0.12f * FMath::Sin(Clock * 5.f)) : 0.f;
	const float Hit = HurtAge < HurtS ? FMath::Square(1.f - HurtAge / HurtS) * (Env.bPhotosensitive ? 0.3f : 0.75f) : 0.f;
	const float Rad = HurtTurn * FullTurn / 360.f;
	const auto Side = [this, Low, Hit](float SideFacing) { const float Facing = bAround ? 0.7f : SideFacing; return FMath::Clamp(FMath::Max(Low, Hit * FMath::Max(Facing, 0.f)), 0.f, 1.f); };
	const float D = H * 0.17f;
	const FBSMenuColor Shift = Melee.WithA(0.f);
	const float Right = Side(FMath::Sin(Rad));
	const float Left = Side(-FMath::Sin(Rad));
	const float Front = Side(FMath::Cos(Rad));
	const float Back = Side(-FMath::Cos(Rad));
	if (Left > 0.01f) { C.Gradient({0.f, 0.f, D, H}, true, {{0.f, Melee.WithA(0.62f * Left)}, {1.f, Shift}}); }
	if (Right > 0.01f) { C.Gradient({W - D, 0.f, D, H}, true, {{0.f, Shift}, {1.f, Melee.WithA(0.62f * Right)}}); }
	if (Front > 0.01f) { C.Gradient({0.f, 0.f, W, D * 0.7f}, false, {{0.f, Melee.WithA(0.62f * Front)}, {1.f, Shift}}); }
	if (Back > 0.01f) { C.Gradient({0.f, H - D * 0.7f, W, D * 0.7f}, false, {{0.f, Shift}, {1.f, Melee.WithA(0.62f * Back)}}); }
	if (Bands > 0.001f)
	{
		const float Tall = Show.BandPx * (Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Bands, 0.f, 1.f));
		const FBSMenuColor Black{0.f, 0.f, 0.f, 0.92f * (Env.bReduceMotion ? Bands : 1.f)};
		C.Box({0.f, 0.f, W, Tall}, Black);
		C.Box({0.f, H - Tall, W, Tall}, Black);
	}
	const float Light = FlashA * FMath::Square(FMath::Clamp(1.f - FlashAge / FlashS, 0.f, 1.f)) * (Env.bPhotosensitive ? 0.2f : 1.f);
	if (Light > 0.005f)
	{
		C.Box({0.f, 0.f, W, H}, FBSMenuColor{0.45f * CardTint.R + 0.55f, 0.45f * CardTint.G + 0.55f, 0.45f * CardTint.B + 0.55f, Light});
	}
}

void FBSTrainingDanger::PaintOver(IBSMenuCanvas& C, const FBSMenuEnv& Env, float Room, float Zoom) const
{
	using namespace BSTrainingDangerDetail;
	const float H = IBSMenuCanvas::Height;
	const FBSMenuPoint Mid{Room * 0.5f, H * 0.5f};
	for (const FBSTrainingThreat& T : Threats)
	{
		const bool bNow = T.Kind != FBSTrainingThreat::EKind::Foe;
		const bool bWindup = T.Kind == FBSTrainingThreat::EKind::Windup;
		const float Near = FMath::Clamp(1.f - T.DistM / FarM, 0.25f, 1.f);
		const float A = bNow ? FMath::Max(Near, 0.75f) : FMath::Max(0.85f * Near, 0.7f);
		const float Reach = FMath::Min(Room * 0.36f / FMath::Max(FMath::Abs(T.Way.X), 0.001f), H * 0.33f / FMath::Max(1.f, 0.87f * Zoom) / FMath::Max(FMath::Abs(T.Way.Y), 0.001f));
		const FBSMenuPoint At{Mid.X + T.Way.X * Reach, Mid.Y + T.Way.Y * Reach};
		const float Beat = bWindup && !Env.bReduceMotion ? 1.f + 0.18f * FMath::Abs(FMath::Sin(Clock * 9.f)) : 1.f;
		const float Px = (T.Kind == FBSTrainingThreat::EKind::Boss ? 58.f : (bNow ? 46.f : 40.f)) * Beat * Zoom;
		const FBSMenuColor Tint = T.bRanged || T.Kind == FBSTrainingThreat::EKind::Shot ? Shot : Melee;
		// Éclaircie : lisible même sur la zone rouge ou le métal en fusion
		const FBSMenuColor Bright{0.72f * Tint.R + 0.28f, 0.72f * Tint.G + 0.28f, 0.72f * Tint.B + 0.28f, A};
		const FBSMenuRect Seat{At.X - Px * 0.36f, At.Y - Px * 0.36f, Px * 0.72f, Px * 0.72f};
		C.Glow(Seat, Px * 0.5f, InkGround.WithA(0.75f * A));
		C.Text(At.X, At.Y + Px * 0.34f, FString(Arrow(T.Way)), BSMenuDraw::Strong(Px, Bright).Aligned(EBSMenuAlign::Center));
		if (bWindup)
		{
			// Coup imminent : barre blanche sous la flèche, lisible sans la couleur
			C.Box({At.X - 15.f, At.Y + Px * 0.48f, 30.f, 3.f}, FBSMenuColor{1.f, 1.f, 1.f, A});
		}
	}
	if (CardAge < Show.CardS && !CardName.IsEmpty())
	{
		// Épithète, nom, filet à la couleur du boss : sous sa barre de vie, le boss reste visible
		const float In = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(CardAge, 0.f, 0.35f);
		FBSTrainingScaled Big(C, Zoom, 0.f);
		const float Center = Mid.X / Zoom;
		const FBSMenuLayer Layer(Big, In * FMath::Clamp((Show.CardS - CardAge) / 0.5f, 0.f, 1.f));
		const FBSMenuTextStyle Name = BSMenuDraw::Title(Show.NamePx).Aligned(EBSMenuAlign::Center);
		const FBSMenuTextStyle Sub = BSMenuDraw::Label(Show.EpithetPx, Copper).Aligned(EBSMenuAlign::Center);
		const FString Upper = BSMenuFormat::Upper(CardSub);
		const float Wide = FMath::Min(FMath::Max(Big.TextWidth(CardName, Name), Big.TextWidth(Upper, Sub)) + 420.f, Room / Zoom - 40.f);
		const float Top = 136.f;
		Big.Gradient({Center - Wide * 0.5f, Top, Wide, 132.f}, true, {{0.f, InkGround.WithA(0.f)}, {0.25f, InkGround.WithA(0.72f)}, {0.75f, InkGround.WithA(0.72f)}, {1.f, InkGround.WithA(0.f)}});
		Big.Text(Center, Top + 32.f, Upper, Sub);
		Big.Text(Center, Top + 94.f, CardName, Name, Env.bReduceMotion ? 1.f : 1.18f - 0.18f * In);
		const float Rule = Wide * 0.8f * In;
		Big.Gradient({Center - Rule * 0.5f, Top + 116.f, Rule, 2.f}, true, {{0.f, CardTint.WithA(0.f)}, {0.5f, CardTint}, {1.f, CardTint.WithA(0.f)}});
	}
}
