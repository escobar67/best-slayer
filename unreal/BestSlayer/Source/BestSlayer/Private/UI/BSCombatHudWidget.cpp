#include "UI/BSCombatHudWidget.h"

#include "BSHudPaint.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "EngineUtils.h"
#include "Hero/BSHeroCharacter.h"
#include "UI/BSOfferScreenWidget.h"
#include "Waves/BSWaveDirector.h"

#define LOCTEXT_NAMESPACE "BestSlayerHud"

using namespace BSHudPaint;

namespace
{
	EBSHudPhase ToHudPhase(EBSMatchPhase P)
	{
		switch (P)
		{
		case EBSMatchPhase::Prep: return EBSHudPhase::Prep;
		case EBSMatchPhase::Wave: return EBSHudPhase::Wave;
		case EBSMatchPhase::Break: return EBSHudPhase::Break;
		case EBSMatchPhase::Boss: return EBSHudPhase::Boss;
		case EBSMatchPhase::Victory: return EBSHudPhase::Victory;
		default: return EBSHudPhase::Defeat;
		}
	}

	FLinearColor BandColor(EBSHpBand B)
	{
		switch (B)
		{
		case EBSHpBand::High: return Palette::HpHigh;
		case EBSHpBand::Mid: return Palette::HpMid;
		default: return Palette::HpLow;
		}
	}

	FLinearColor Scaled(const FLinearColor& C, float K)
	{
		return FLinearColor(FMath::Min(C.R * K, 1.f), FMath::Min(C.G * K, 1.f), FMath::Min(C.B * K, 1.f), C.A);
	}

	FText ClockText(int32 Seconds)
	{
		const int32 S = FMath::Max(Seconds, 0);
		return FText::FromString(FString::Printf(TEXT("%d:%02d"), S / 60, S % 60));
	}
}

void UBSCombatHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (TitleFont.Size <= 0.f || !TitleFont.HasValidFont())
	{
		TitleFont = GameFont(TEXT("Cormorant-SemiBold.ttf"), 34.f, TEXT("Bold"));
	}
	if (BodyFont.Size <= 0.f || !BodyFont.HasValidFont())
	{
		BodyFont = GameFont(TEXT("SourceSans3-Body.ttf"), 22.f);
	}
	if (NumberFont.Size <= 0.f || !NumberFont.HasValidFont())
	{
		NumberFont = GameFont(TEXT("SourceSans3-Bold.ttf"), 28.f, TEXT("Bold"));
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSCombatHudWidget::SetTuning(const FBSHudTuning& InTuning)
{
	Tuning = InTuning;
	Health.Configure(Tuning);
	Wave.Configure(Tuning);
	Fade.Configure(Tuning);
	HudScale = Tuning.HudScaleDefault;
	HudOpacity = Tuning.HudOpacityDefault;
}

void UBSCombatHudWidget::SetHudScale(float InScale)
{
	HudScale = BSHudMath::ClampSetting(InScale, Tuning.HudScaleMin, Tuning.HudScaleMax);
}

void UBSCombatHudWidget::SetHudOpacity(float InOpacity)
{
	HudOpacity = BSHudMath::ClampSetting(InOpacity, Tuning.HudOpacityMin, Tuning.HudOpacityMax);
}

ABSWaveDirector* UBSCombatHudWidget::FindDirector()
{
	if (!Director.IsValid() && GetWorld() != nullptr)
	{
		for (TActorIterator<ABSWaveDirector> It(GetWorld()); It; ++It)
		{
			Director = *It;
			break;
		}
	}
	return Director.Get();
}

void UBSCombatHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Temps réel de Slate : le HUD n'est figé ni par le hit-stop ni par la pause des cartes
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	Clock += Dt;

	const ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwningPlayerPawn());
	bHasHero = Hero != nullptr && Hero->Combat != nullptr;
	if (bHasHero)
	{
		Health.Update(Hero->Combat->GetHealth(), Hero->Combat->GetMaxHealth(), Dt);
	}

	ABSWaveDirector* Dir = FindDirector();
	bHasDirector = Dir != nullptr;
	if (bHasDirector)
	{
		const EBSHudPhase Phase = ToHudPhase(Dir->GetMatchPhase());
		Wave.Update(Phase, Dir->GetCurrentWave(), Dir->GetFinalWave(), Dir->GetCountdown(), Dt);
		if (Phase == EBSHudPhase::Boss && BossName.IsEmpty())
		{
			for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
			{
				BossName = FText::FromString(It->GetBossData().Name);
				break;
			}
		}
	}
	Fade.Update(Offer.IsValid() && Offer->IsOfferOpen(), Dt);
}

int32 UBSCombatHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const float S = Scale1080(Geo) * HudScale;
	const float A = HudOpacity * Fade.Alpha() * InWidgetStyle.GetColorAndOpacityTint().A;
	// Le bord rouge reste visible sous les cartes : la vie basse ne se cache pas (pas d'opacité du joueur non plus)
	Layer = PaintLowHealthEdges(Geo, Out, Layer + 1);
	if (A <= 0.001f)
	{
		return Layer;
	}
	if (bHasHero)
	{
		Layer = PaintVitals(Geo, Out, Layer + 1, S, A);
	}
	if (bHasDirector)
	{
		Layer = PaintWaveLine(Geo, Out, Layer + 1, S, A);
		Layer = PaintBanner(Geo, Out, Layer + 1, S, A);
	}
	return Layer;
}

int32 UBSCombatHudWidget::PaintLowHealthEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	const float Pulse = bHasHero ? Health.LowPulse() : 0.f;
	if (Pulse <= 0.001f)
	{
		return Layer;
	}
	const FVector2f Size = Geo.GetLocalSize();
	const float Depth = FMath::Min(Size.X, Size.Y) * 0.16f;
	const FLinearColor Edge = WithAlpha(Palette::HpLow, Pulse);
	const FLinearColor Clear = WithAlpha(Palette::HpLow, 0.f);
	// Fondu non linéaire (0 → 35 % → 100 %) : un liseré vif au bord, rien au centre où se joue le combat
	const FLinearColor Mid = WithAlpha(Palette::HpLow, Pulse * 0.35f);
	Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Size.X, Depth), false, {{0.f, Edge}, {0.35f, Mid}, {1.f, Clear}});
	Gradient(Out, Layer, Geo, FVector2f(0.f, Size.Y - Depth), FVector2f(Size.X, Depth), false, {{0.f, Clear}, {0.65f, Mid}, {1.f, Edge}});
	Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Depth, Size.Y), true, {{0.f, Edge}, {0.35f, Mid}, {1.f, Clear}});
	Gradient(Out, Layer, Geo, FVector2f(Size.X - Depth, 0.f), FVector2f(Depth, Size.Y), true, {{0.f, Clear}, {0.65f, Mid}, {1.f, Edge}});
	return Layer + 1;
}

int32 UBSCombatHudWidget::PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const
{
	const FVector2f Screen = Geo.GetLocalSize();
	const float HitFlash = Health.HitFlash();
	// Secousse courte de la barre au coup reçu (3 px, amortie) : la perte se sent sans masquer le combat
	const float Shake = FMath::Sin(Clock * 95.f) * 3.f * S * HitFlash * HitFlash;
	const float Left = Tuning.VitalsLeftPx * S + Shake;
	const float Top = Screen.Y + Tuning.VitalsTopPx * S;
	const float Width = Tuning.VitalsWidthPx * S;
	const float BarTop = Top + 36.f * S;
	const float BarH = 16.f * S;

	// Chiffres : la vie actuelle en grand, le maximum plus discret (jamais l'information par la couleur seule)
	const FSlateFontInfo Big = Sized(NumberFont, 28.f * S);
	const FSlateFontInfo Small = Sized(NumberFont, 20.f * S);
	const FText CurText = FText::AsNumber(Health.ShownCurrent());
	const FVector2f CurSize = Measure(CurText, Big);
	const FLinearColor CurColor = Health.IsDead() ? Palette::TextDim
		: FMath::Lerp(Palette::Ivory, Palette::Trail * 1.15f, HitFlash * 0.6f);
	Text(Out, Layer, Geo, FVector2f(Left, Top), CurText, Big, WithAlpha(CurColor, A));
	Text(Out, Layer, Geo, FVector2f(Left + CurSize.X + 6.f * S, Top + (CurSize.Y - Measure(CurText, Small).Y) * 0.72f),
		FText::Format(LOCTEXT("HpMax", "/ {0}"), FText::AsNumber(Health.ShownMax())), Small, WithAlpha(Palette::TextDim, A));
	Layer += 2;

	// Plaque de verre sombre + filet d'un pixel + barre d'accent cuivre sur le bord gauche (style sobre)
	const float Pad = 3.f * S;
	Box(Out, Layer, Geo, FVector2f(Left - Pad, BarTop - Pad), FVector2f(Width + 2.f * Pad, BarH + 2.f * Pad), WithAlpha(Palette::Ink, 0.86f * A));
	Frame(Out, Layer + 1, Geo, FVector2f(Left - Pad, BarTop - Pad), FVector2f(Width + 2.f * Pad, BarH + 2.f * Pad), FMath::Max(1.f, S),
		WithAlpha(Palette::Steel, 0.42f * A));
	Box(Out, Layer + 1, Geo, FVector2f(Left - Pad - 4.f * S, BarTop - Pad), FVector2f(2.f * S, BarH + 2.f * Pad), WithAlpha(Palette::Copper, 0.9f * A));
	Layer += 2;

	// Traînée de vie perdue (perte en deux temps)
	const float Fill = Width * Health.Ratio();
	if (Health.HasTrail())
	{
		Box(Out, Layer, Geo, FVector2f(Left + Fill, BarTop), FVector2f(Width * Health.TrailRatio() - Fill, BarH), WithAlpha(Palette::Trail, 0.9f * A));
	}
	// Remplissage en relief : plus clair en haut, plus sombre en bas, reflet d'un pixel ; pulse en vie basse
	FLinearColor Base = BandColor(Health.Band());
	if (Health.IsLow())
	{
		Base = Scaled(Base, 0.85f + 0.5f * Health.LowPulse());
	}
	if (Fill > 0.5f)
	{
		Gradient(Out, Layer + 1, Geo, FVector2f(Left, BarTop), FVector2f(Fill, BarH), false,
			{{0.f, WithAlpha(Scaled(Base, 1.22f), A)}, {0.45f, WithAlpha(Base, A)}, {1.f, WithAlpha(Scaled(Base, 0.62f), A)}});
		Box(Out, Layer + 2, Geo, FVector2f(Left, BarTop), FVector2f(Fill, FMath::Max(1.f, S)), FLinearColor(1.f, 1.f, 1.f, 0.28f * A));
		// Coup reçu : la barre blanchit puis revient ; soin : halo vert jade
		Box(Out, Layer + 2, Geo, FVector2f(Left, BarTop), FVector2f(Fill, BarH), FLinearColor(1.f, 1.f, 1.f, 0.45f * HitFlash * HitFlash * A));
		const float Heal = Health.HealFlash();
		if (Heal > 0.f)
		{
			Gradient(Out, Layer + 2, Geo, FVector2f(Left, BarTop - 10.f * S), FVector2f(Fill, 10.f * S), false,
				{{0.f, WithAlpha(Palette::HpHigh, 0.f)}, {1.f, WithAlpha(Palette::HpHigh, 0.55f * Heal * A)}});
		}
		// Bout lumineux du remplissage : on lit où s'arrête la vie même en mouvement
		Box(Out, Layer + 3, Geo, FVector2f(Left + Fill - 2.f * S, BarTop), FVector2f(2.f * S, BarH), WithAlpha(Scaled(Base, 1.5f), 0.9f * A));
	}
	// Graduations tous les quarts : lecture rapide de la vie restante sans lire les chiffres
	for (int32 Q = 1; Q < 4; ++Q)
	{
		Box(Out, Layer + 4, Geo, FVector2f(Left + Width * Q * 0.25f, BarTop), FVector2f(FMath::Max(1.f, S), BarH), WithAlpha(Palette::Ink, 0.55f * A));
	}
	return Layer + 5;
}

int32 UBSCombatHudWidget::PaintWaveLine(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const
{
	const FBSWaveLine& L = Wave.Line();
	if (L.Kind == EBSWaveLineKind::Hidden)
	{
		return Layer;
	}
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const float Top = 22.f * S;
	FText Title;
	FText Sub;
	FLinearColor Color = Palette::Ivory;
	switch (L.Kind)
	{
	case EBSWaveLineKind::Prepare:
		Title = LOCTEXT("Prepare", "Prépare-toi…");
		if (L.Seconds >= 0)
		{
			Sub = ClockText(L.Seconds);
		}
		break;
	case EBSWaveLineKind::Wave:
		Title = FText::Format(LOCTEXT("WaveOf", "Vague {0} / {1}"), FText::AsNumber(L.Wave), FText::AsNumber(L.Total));
		break;
	case EBSWaveLineKind::BreakNext:
		Title = FText::Format(LOCTEXT("BreakNext", "Vague suivante dans {0} s"), FText::AsNumber(L.Seconds));
		break;
	case EBSWaveLineKind::BreakFinal:
		Title = FText::Format(LOCTEXT("BreakFinal", "Boss final dans {0} s"), FText::AsNumber(L.Seconds));
		Color = Palette::Copper;
		break;
	case EBSWaveLineKind::Boss:
		Title = LOCTEXT("BossFinal", "Boss final");
		Color = Palette::Copper;
		break;
	default:
		break;
	}
	const float Flash = Wave.LineFlash();
	const FLinearColor TitleColor = FMath::Lerp(Color, FLinearColor::White, 0.5f * Flash);
	const FVector2f Size = TextCentered(Out, Layer, Geo, Cx, Top, Title, Sized(TitleFont, 34.f * S), WithAlpha(TitleColor, A));
	// Filet sous le titre : il s'élargit d'un coup au changement de vague puis se pose
	const float RuleW = (Size.X + 60.f * S) * (1.f + 0.25f * Flash);
	FadedRule(Out, Layer + 2, Geo, FVector2f(Cx, Top + Size.Y + 6.f * S), RuleW, FMath::Max(1.f, S), WithAlpha(Palette::Steel, (0.5f + 0.4f * Flash) * A));
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Size.Y + 12.f * S, Sub, Sized(BodyFont, 20.f * S), WithAlpha(Palette::TextDim, A));
	}
	return Layer + 4;
}

int32 UBSCombatHudWidget::PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const
{
	const FBSBannerState B = Wave.Banner();
	if (B.Kind == EBSBannerKind::None || B.Alpha <= 0.001f)
	{
		return Layer;
	}
	FText Title;
	FText Sub;
	FLinearColor Color = Palette::Ivory;
	FLinearColor Line = Palette::Steel;
	switch (B.Kind)
	{
	case EBSBannerKind::WaveStart:
		Title = FText::Format(LOCTEXT("BannerWave", "VAGUE {0}"), FText::AsNumber(B.Wave));
		break;
	case EBSBannerKind::LastWave:
		Title = FText::Format(LOCTEXT("BannerWave", "VAGUE {0}"), FText::AsNumber(B.Wave));
		Sub = LOCTEXT("BannerLastWave", "Dernière vague avant le boss !");
		break;
	case EBSBannerKind::BossIncoming:
		Title = BossName.IsEmpty() ? LOCTEXT("BannerBoss", "BOSS FINAL") : BossName;
		Sub = BossName.IsEmpty() ? FText::GetEmpty() : LOCTEXT("BannerBossSub", "Boss final");
		Color = Palette::Copper;
		Line = Palette::Copper;
		break;
	case EBSBannerKind::Victory:
		Title = LOCTEXT("BannerVictory", "VICTOIRE");
		Color = Palette::Gold;
		Line = Palette::Gold;
		break;
	case EBSBannerKind::Defeat:
		Title = LOCTEXT("BannerDefeat", "DÉFAITE");
		Color = Palette::TextDim;
		break;
	default:
		return Layer;
	}
	const float Alpha = B.Alpha * A;
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const float Top = Tuning.BannerTopPx * S;
	const FSlateFontInfo TitleF = Sized(TitleFont, Tuning.BannerTitlePx * S * B.Scale);
	const FSlateFontInfo SubF = Sized(BodyFont, Tuning.BannerSubPx * S);
	const FVector2f TitleSize = Measure(Title, TitleF);
	const float SubH = Sub.IsEmpty() ? 0.f : Measure(Sub, SubF).Y + 4.f * S;
	const float Pad = 18.f * S;
	const float BandH = TitleSize.Y + SubH + 2.f * Pad;
	const float BandW = FMath::Max(TitleSize.X + 420.f * S, 760.f * S);

	// Bande de verre qui s'efface sur les côtés (pas de boîte : la bannière se pose sur l'arène)
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.72f * Alpha);
	const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
	Gradient(Out, Layer, Geo, FVector2f(Cx - BandW * 0.5f, Top), FVector2f(BandW, BandH), true,
		{{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top), BandW * 0.8f, FMath::Max(1.f, S), WithAlpha(Line, 0.75f * Alpha));
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top + BandH), BandW * 0.8f, FMath::Max(1.f, S), WithAlpha(Line, 0.75f * Alpha));
	TextCentered(Out, Layer + 2, Geo, Cx, Top + Pad, Title, TitleF, WithAlpha(Color, Alpha), 3.f * S);
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Pad + TitleSize.Y + 4.f * S, Sub, SubF, WithAlpha(Palette::Ivory, 0.9f * Alpha));
	}
	return Layer + 4;
}

#undef LOCTEXT_NAMESPACE
