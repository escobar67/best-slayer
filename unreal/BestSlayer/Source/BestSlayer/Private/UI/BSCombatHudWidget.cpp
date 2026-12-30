#include "UI/BSCombatHudWidget.h"
#include "Core/BSLangue.h"

#include "BSHudPaint.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/BSSettingsSubsystem.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "Hero/BSHeroCharacter.h"
#include "Misc/Paths.h"
#include "Presentation/BSBossStage.h"
#include "UI/BSHudReading.h"
#include "UI/BSOfferScreenWidget.h"
#include "Waves/BSWaveDirector.h"


using namespace BSHudPaint;

namespace
{
	/** Voile rouge des bords au coup reçu (s). */
	constexpr float HurtVeilS = 0.15f;
	/** Arc de direction du coup (s). */
	constexpr float HurtArcS = 0.6f;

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

	/**
	 * Image du HUD lue sur le disque en texture (FImageUtils), puis pinceau Slate dessus : un FSlateImageBrush nommé
	 * par un chemin n'est pas dans la table de ressources de Slate en jeu (carré blanc ou rien).
	 */
	TSharedPtr<FSlateBrush> LoadBrush(const FString& Dir, const TCHAR* File, float Px, TObjectPtr<UTexture2D>& OutTex)
	{
		OutTex = nullptr;
		const FString Path = FPaths::Combine(Dir, File);
		if (Dir.IsEmpty() || !FPaths::FileExists(Path))
		{
			return nullptr;
		}
		OutTex = FImageUtils::ImportFileAsTexture2D(Path);
		if (OutTex == nullptr)
		{
			return nullptr;
		}
		TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(OutTex);
		Brush->ImageSize = FVector2D(Px, Px);
		Brush->DrawAs = ESlateBrushDrawType::Image;
		return Brush;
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
	if (DashKeyLabel.IsEmpty())
	{
		DashKeyLabel = FText::FromString(BS_TR("Maj"));
	}
	if (DashPadLabel.IsEmpty())
	{
		DashPadLabel = FText::FromString(FString(TEXT("RB")));   // settings_model.gd : dash = JOY_BUTTON_RIGHT_SHOULDER
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSCombatHudWidget::NativeDestruct()
{
	BindHero(nullptr);
	BindBoss(nullptr);
	Super::NativeDestruct();
}

void UBSCombatHudWidget::SetTuning(const FBSHudTuning& InTuning)
{
	Tuning = InTuning;
	Health.Configure(Tuning);
	Wave.Configure(Tuning);
	BossBar.Configure(Tuning);
	Fade.Configure(Tuning);
	HudScale = Tuning.HudScaleDefault;
	HudOpacity = Tuning.HudOpacityDefault;
}

void UBSCombatHudWidget::SetIconDirectory(const FString& Dir)
{
	DashIcon = LoadBrush(Dir, TEXT("icon_dash.png"), 128.f, DashIconTex);
	SlotBack = LoadBrush(Dir, TEXT("slot.png"), 160.f, SlotBackTex);
	Bezel = LoadBrush(Dir, TEXT("bezel.png"), 144.f, BezelTex);
}

void UBSCombatHudWidget::SetOfferScreen(UBSOfferScreenWidget* InOffer)
{
	Offer = InOffer;
}

void UBSCombatHudWidget::SetHudScale(float InScale)
{
	HudScale = BSHudMath::ClampSetting(InScale, Tuning.HudScaleMin, Tuning.HudScaleMax);
}

void UBSCombatHudWidget::SetHudOpacity(float InOpacity)
{
	HudOpacity = BSHudMath::ClampSetting(InOpacity, Tuning.HudOpacityMin, Tuning.HudOpacityMax);
}

void UBSCombatHudWidget::SetColorblindMode(int32 Mode)
{
	ColorMode = static_cast<EBSColorblindMode>(FMath::Clamp(Mode, 0, 3));
}

void UBSCombatHudWidget::SetReduceMotion(bool bReduce)
{
	bReduceMotion = bReduce;
	Health.SetReduceMotion(bReduce);
}

FLinearColor UBSCombatHudWidget::Danger(const FLinearColor& C) const
{
	return AdaptDanger(C, Palette, ColorMode);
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

ABSBossBase* UBSCombatHudWidget::FindBoss()
{
	if (!Boss.IsValid() && GetWorld() != nullptr)
	{
		for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
		{
			Boss = *It;
			break;
		}
	}
	return Boss.Get();
}

void UBSCombatHudWidget::BindHero(UBSHeroCombatComponent* Combat)
{
	if (BoundCombat.Get() == Combat)
	{
		return;
	}
	if (UBSHeroCombatComponent* Old = BoundCombat.Get())
	{
		Old->OnHeroHurtBP.RemoveDynamic(this, &UBSCombatHudWidget::HandleHeroHurt);
	}
	BoundCombat = Combat;
	if (Combat != nullptr)
	{
		Combat->OnHeroHurtBP.AddUniqueDynamic(this, &UBSCombatHudWidget::HandleHeroHurt);
	}
}

void UBSCombatHudWidget::HandleHeroHurt(const FBSHeroHurtInfo& Hurt)
{
	// Brûlure (bSoft) et esquive : ni voile ni arc (contrat du combat : lueur orange seulement côté héros)
	// Même seuil que la barre de vie : un petit tic (sous HitMinShare du maximum) ne fait pas clignoter les bords
	const float MaxHp = BoundCombat.IsValid() ? BoundCombat->GetMaxHealth() : 0.f;
	if (Hurt.bSoft || Hurt.bEvaded || Hurt.Taken <= 0 || (MaxHp > 0.f && Hurt.Taken < Tuning.HitMinShare * MaxHp))
	{
		return;
	}
	SinceHurt = 0.f;
	bHurtHasDirection = false;
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = GetOwningPlayerPawn();
	if (Hurt.Source == nullptr || PC == nullptr || PC->PlayerCameraManager == nullptr || Pawn == nullptr)
	{
		return;
	}
	// Direction du coup dans le repère de la caméra : 0 = devant (haut de l'écran), π/2 = à droite
	const FVector To = Hurt.Source->GetActorLocation() - Pawn->GetActorLocation();
	const FRotator Yaw(0.f, PC->PlayerCameraManager->GetCameraRotation().Yaw, 0.f);
	const FVector Fwd = Yaw.Vector();
	const FVector Right = FRotator(0.f, Yaw.Yaw + 90.f, 0.f).Vector();
	const float F = static_cast<float>(FVector::DotProduct(To, Fwd));
	const float R = static_cast<float>(FVector::DotProduct(To, Right));
	if (FMath::Abs(F) + FMath::Abs(R) > 1.f)
	{
		HurtAngle = FMath::Atan2(R, F);
		bHurtHasDirection = true;
	}
}

void UBSCombatHudWidget::RefreshSafeZone(const FGeometry& Geo, float Dt)
{
	SafeRefresh -= Dt;
	if (SafeRefresh > 0.f || !FSlateApplication::IsInitialized())
	{
		return;
	}
	SafeRefresh = 1.f;   // relu chaque seconde (changement d'écran ou de réglage TV), métriques en cache de Slate
	FDisplayMetrics Metrics;
	FSlateApplication::Get().GetCachedDisplayMetrics(Metrics);
	// Marges « title safe » de la plateforme (pixels physiques) → pixels locaux du widget
	const float K = 1.f / FMath::Max(Geo.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	SafePad = FVector4f(static_cast<float>(Metrics.TitleSafePaddingSize.X) * K, static_cast<float>(Metrics.TitleSafePaddingSize.Y) * K,
		static_cast<float>(Metrics.TitleSafePaddingSize.Z) * K, static_cast<float>(Metrics.TitleSafePaddingSize.W) * K);
}

void UBSCombatHudWidget::BindBoss(ABSBossBase* NewBoss)
{
	if (BoundBoss.Get() == NewBoss)
	{
		return;
	}
	if (ABSBossBase* Old = BoundBoss.Get())
	{
		Old->OnStaggerChanged.RemoveDynamic(this, &UBSCombatHudWidget::HandleBossStagger);
		Old->OnStaggered.RemoveDynamic(this, &UBSCombatHudWidget::HandleBossStaggered);
	}
	BoundBoss = NewBoss;
	if (NewBoss != nullptr)
	{
		NewBoss->OnStaggerChanged.AddUniqueDynamic(this, &UBSCombatHudWidget::HandleBossStagger);
		NewBoss->OnStaggered.AddUniqueDynamic(this, &UBSCombatHudWidget::HandleBossStaggered);
	}
}

void UBSCombatHudWidget::HandleBossStagger(float Value, float Maximum)
{
	BossBar.SetStagger(Value, Maximum);
}

void UBSCombatHudWidget::HandleBossStaggered()
{
	BossBar.SetStunned();
}

void UBSCombatHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Temps réel de Slate : le HUD n'est figé ni par le hit-stop ni par la pause des cartes
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	Clock += Dt;
	SinceHurt += Dt;
	SinceDashReady += Dt;
	RefreshSafeZone(MyGeometry, Dt);
	bGamepadLast = FBSHeroKeyWatch::IsOnPad();

	const ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwningPlayerPawn());
	bHasHero = Hero != nullptr && Hero->Combat != nullptr;
	BindHero(bHasHero ? Hero->Combat.Get() : nullptr);
	if (bHasHero)
	{
		Health.Update(Hero->Combat->GetHealth(), Hero->Combat->GetMaxHealth(), Dt);
		if (Health.HitSerial() != SeenHits)
		{
			SeenHits = Health.HitSerial();
			BP_OnHeroHit(Health.LastHitAmount());
		}
		if (Health.IsLow() != bWasLow)
		{
			bWasLow = Health.IsLow();
			BP_OnLowHealthChanged(bWasLow);
		}
		const float Cd = Hero->Combat->GetDashCooldownRatio();
		if (DashCooldown > 0.f && Cd <= 0.f)
		{
			SinceDashReady = 0.f;
			BP_OnDashReady();
		}
		// Secondes restantes déduites de la vitesse de la recharge (le combat ne donne que la part 0..1)
		if (Cd > DashCooldown + 0.05f)
		{
			DashCdStartRatio = Cd;
			DashCdElapsed = 0.f;
		}
		else if (Cd > 0.f)
		{
			DashCdElapsed += Dt;
		}
		const float Spent = DashCdStartRatio - Cd;
		DashSecondsLeft = Cd > 0.f && Spent > 0.02f && DashCdElapsed > 0.05f ? Cd * DashCdElapsed / Spent : 0.f;
		DashCooldown = Cd;
	}

	ABSWaveDirector* Dir = FindDirector();
	bHasDirector = Dir != nullptr;
	if (bHasDirector)
	{
		const EBSHudPhase Phase = ToHudPhase(Dir->GetMatchPhase());
		if (Phase == EBSHudPhase::Boss)
		{
			// Le boss n'est annoncé qu'une fois là : la bannière part avec son vrai nom, jamais « BOSS FINAL » qui change
			if (ABSBossBase* B = FindBoss())
			{
				if (!BossBar.IsActive() || BossLangue != BSLangue::Revision())
				{
					const FBSBossData Named = B->GetBossData();
					BossName = FText::FromString(BSLangue::Tr(Named.Name));
					BossEpithet = FText::FromString(BSLangue::Tr(Named.Epithet));
					BossLangue = BSLangue::Revision();
				}
				if (!BossBar.IsActive())
				{
					const FBSBossData Data = B->GetBossData();
					// Entrée imposée par la partie (partie_courte.json > boss_intro_time) sinon intro_time du boss ;
					// barre cachée pendant reveal_share de l'entrée, comme hud_extra.gd (BossArrival.reveal_time)
					const float Intro = B->IntroTimeOverride >= 0.f ? B->IntroTimeOverride : Data.IntroTime;
					BossBar.Start(Data.PhaseThresholds, Intro, UBSBossStage::RevealOf(B, Intro * FMath::Clamp(Tuning.BossRevealShare, 0.f, 1.f)));
					SeenBossPhase = 1;
					BindBoss(B);
				}
				FedPhase = EBSHudPhase::Boss;
			}
		}
		else
		{
			FedPhase = Phase;
		}
		Wave.Update(FedPhase, Dir->GetCurrentWave(), Dir->GetFinalWave(), Dir->GetCountdown(), Dt);
		const FBSBannerState Banner = Wave.Banner();
		if (Banner.Kind != SeenBanner)
		{
			SeenBanner = Banner.Kind;
			if (Banner.Kind != EBSBannerKind::None)
			{
				BP_OnBanner(static_cast<int32>(Banner.Kind), Banner.Wave);
			}
		}
	}
	if (const ABSBossBase* B = Boss.Get())
	{
		const ABSAstrarique* Astral = Cast<ABSAstrarique>(B);
		BossBar.SetGuard(Astral && !B->IsDead() && Astral->IsGuardClosed(), Astral ? Astral->GetClosedMult() : 1.f);
		BossBar.Update(B->GetHealth(), B->GetMaxHealth(), Dt);
		if (BossBar.Phase() != SeenBossPhase)
		{
			// Carte « PHASE II » seulement en montant (un soin du boss ne rejoue pas la carte)
			if (BossBar.Phase() > SeenBossPhase)
			{
				Wave.ShowBossPhase(BossBar.Phase());
			}
			SeenBossPhase = BossBar.Phase();
			BP_OnBossPhaseMarker(SeenBossPhase);
		}
	}
	else if (BossBar.IsActive())
	{
		BossBar.Stop();
		BindBoss(nullptr);
	}
	Fade.Update(Offer.IsValid() && Offer->IsOfferOpen(), Dt);
}

int32 UBSCombatHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const float Base = Scale1080(Geo);
	const float S = Base * HudScale;
	const float A = HudOpacity * Fade.Alpha() * InWidgetStyle.GetColorAndOpacityTint().A;
	// Bords rouges et arc du coup : visibles même sous les cartes (la vie basse ne se cache pas)
	Layer = PaintEdges(Geo, Out, Layer + 1);
	Layer = PaintHurtDirection(Geo, Out, Layer + 1);
	if (A <= 0.001f)
	{
		return Layer;
	}
	if (bHasHero)
	{
		Layer = PaintVitals(Geo, Out, Layer + 1, S, Base, A);
		Layer = PaintDash(Geo, Out, Layer + 1, S, Base, A);
	}
	if (bHasDirector)
	{
		Layer = BossBar.IsActive() && FedPhase == EBSHudPhase::Boss ? PaintBossBar(Geo, Out, Layer + 1, Base, A)
			: PaintWaveLine(Geo, Out, Layer + 1, S, Base, A);
		Layer = PaintBanner(Geo, Out, Layer + 1, S, Base, A);
	}
	return Layer;
}

int32 UBSCombatHudWidget::PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	const float Pulse = bHasHero ? Health.LowPulse() : 0.f;
	const float Veil = bHasHero ? BSHudMath::FlashAlpha(SinceHurt, HurtVeilS) : 0.f;
	// Vie basse : au plus ≈ 0,36 aux bords (pulse_max 0,6 × 0,6) ; coup reçu : voile bref par-dessus
	const float Edge = FMath::Max(Pulse * 0.6f, Veil * 0.5f);
	if (Edge <= 0.001f)
	{
		return Layer;
	}
	const FVector2f Size = Geo.GetLocalSize();
	const float Depth = FMath::Min(Size.X, Size.Y) * (Veil > Pulse ? 0.06f : 0.08f);
	const FLinearColor Red = Danger(Palette::HpLow);
	const FLinearColor Hard = WithAlpha(Red, Edge);
	const FLinearColor Soft = WithAlpha(Red, Edge * 0.3f);
	const FLinearColor Clear = WithAlpha(Red, 0.f);
	// Assombrissement très léger des bords sous le rouge : le danger se lit sans repeindre l'arène
	const FLinearColor Shade = WithAlpha(Palette::Ink, Pulse * 0.35f);
	const FLinearColor NoShade = WithAlpha(Palette::Ink, 0.f);
	if (Pulse > 0.f)
	{
		Gradient(Out, Layer, Geo, FVector2f(0.f, Size.Y - Depth * 2.f), FVector2f(Size.X, Depth * 2.f), false, {{0.f, NoShade}, {1.f, Shade}});
	}
	// Bandes en dégradé non linéaire (liseré au bord, rien vers le centre) ; haut plus fin : le compteur y vit
	Gradient(Out, Layer + 1, Geo, FVector2f(0.f, 0.f), FVector2f(Size.X, Depth * 0.6f), false, {{0.f, Hard}, {0.3f, Soft}, {1.f, Clear}});
	Gradient(Out, Layer + 1, Geo, FVector2f(0.f, Size.Y - Depth), FVector2f(Size.X, Depth), false, {{0.f, Clear}, {0.7f, Soft}, {1.f, Hard}});
	Gradient(Out, Layer + 1, Geo, FVector2f(0.f, 0.f), FVector2f(Depth, Size.Y), true, {{0.f, Hard}, {0.3f, Soft}, {1.f, Clear}});
	Gradient(Out, Layer + 1, Geo, FVector2f(Size.X - Depth, 0.f), FVector2f(Depth, Size.Y), true, {{0.f, Clear}, {0.7f, Soft}, {1.f, Hard}});
	return Layer + 2;
}

int32 UBSCombatHudWidget::PaintHurtDirection(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	if (!bHurtHasDirection || SinceHurt >= HurtArcS)
	{
		return Layer;
	}
	// Arc rouge autour du centre de l'écran, côté d'où vient le coup (y compris derrière, hors du champ)
	const FVector2f Size = Geo.GetLocalSize();
	const FVector2f C = Size * 0.5f;
	const float Radius = Size.Y * 0.3f;
	const float Life = 1.f - SinceHurt / HurtArcS;
	const float Alpha = Life * Life;
	const FLinearColor Red = Danger(Palette::HpLow);
	constexpr int32 Segs = 18;
	const float Half = FMath::DegreesToRadians(26.f);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		// Passe large et transparente (halo), puis trait fin et vif ; opacité qui s'éteint vers les bouts
		const float Thick = (Pass == 0 ? 14.f : 4.f) * Scale1080(Geo);
		for (int32 I = 0; I < Segs; ++I)
		{
			const float T0 = static_cast<float>(I) / Segs;
			const float T1 = static_cast<float>(I + 1) / Segs;
			const float A0 = HurtAngle - Half + 2.f * Half * T0;
			const float A1 = HurtAngle - Half + 2.f * Half * T1;
			const float Mid = 1.f - FMath::Abs((T0 + T1) - 1.f);
			const FVector2f P0 = C + FVector2f(FMath::Sin(A0), -FMath::Cos(A0)) * Radius;
			const FVector2f P1 = C + FVector2f(FMath::Sin(A1), -FMath::Cos(A1)) * Radius;
			Lines(Out, Layer + Pass, Geo, {P0, P1}, Thick, WithAlpha(Red, (Pass == 0 ? 0.22f : 0.85f) * Alpha * Mid));
		}
	}
	return Layer + 2;
}

int32 UBSCombatHudWidget::PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const
{
	const FVector2f Screen = Geo.GetLocalSize();
	const float HitFlash = Health.HitFlash();
	// Secousse courte de la barre au coup reçu (3 px, amortie) : la perte se sent sans masquer le combat
	const float Shake = bReduceMotion ? 0.f : FMath::Sin(Clock * 95.f) * 3.f * S * HitFlash * HitFlash;
	const float Left = FMath::Max(Tuning.VitalsLeftPx * S, SafePad.X + 24.f * Base) + Shake;
	const float Top = Screen.Y - SafePad.W + Tuning.VitalsTopPx * S;
	const float Width = Tuning.VitalsWidthPx * S;
	const float BarTop = Top + 42.f * S;
	const float BarH = 20.f * S;   // relu depuis la caméra de combat : 16 px se perdaient dans une arène chargée

	// Chiffres : la vie actuelle en grand, le maximum plus discret (jamais l'information par la couleur seule)
	const FSlateFontInfo Big = Readable(NumberFont, 32.f, S, Base);
	const FSlateFontInfo Small = Readable(NumberFont, 22.f, S, Base);
	const FText CurText = FText::FromString(BSLangue::Whole(Health.ShownCurrent()));
	const FVector2f CurSize = Measure(CurText, Big);
	const FLinearColor Red = Danger(Palette::HpLow);
	const FLinearColor CurColor = Health.IsDead() ? Palette::TextDim : FMath::Lerp(Palette::Ivory, Red, HitFlash * 0.7f);
	Text(Out, Layer, Geo, FVector2f(Left, Top), CurText, Big, WithAlpha(CurColor, A));
	Text(Out, Layer, Geo, FVector2f(Left + CurSize.X + 6.f * S, Top + (CurSize.Y - Measure(CurText, Small).Y) * 0.72f),
		FText::FromString(FString(TEXT("/ ")) + BSLangue::Whole(Health.ShownMax())), Small, WithAlpha(Palette::TextDim, A));
	Layer += 2;

	// Plaque de verre sombre + filet d'un pixel + barre d'accent cuivre sur le bord gauche (style sobre)
	const float Pad = 3.f * S;
	const float Hair = FMath::Max(1.f, S);
	Box(Out, Layer, Geo, FVector2f(Left - Pad, BarTop - Pad), FVector2f(Width + 2.f * Pad, BarH + 2.f * Pad), WithAlpha(Palette::Ink, 0.86f * A));
	// Coup reçu : le filet du cadre passe au rouge un instant (lisible sur toutes les couleurs de remplissage)
	Frame(Out, Layer + 1, Geo, FVector2f(Left - Pad, BarTop - Pad), FVector2f(Width + 2.f * Pad, BarH + 2.f * Pad), Hair,
		WithAlpha(FMath::Lerp(Palette::Steel, Red, HitFlash), (0.42f + 0.5f * HitFlash) * A));
	Box(Out, Layer + 1, Geo, FVector2f(Left - Pad - 4.f * S, BarTop - Pad), FVector2f(2.f * S, BarH + 2.f * Pad), WithAlpha(Palette::Copper, 0.9f * A));
	Layer += 2;

	// Traînée de vie perdue (perte en deux temps), gris chaud du jeu : se distingue de la vie ivoire à mi-niveau
	const float Fill = Width * Health.Ratio();
	if (Health.HasTrail())
	{
		Box(Out, Layer, Geo, FVector2f(Left + Fill, BarTop), FVector2f(Width * Health.TrailRatio() - Fill, BarH), WithAlpha(Palette::Trail, 0.9f * A));
		// Liseré noir entre la vie et la traînée : la coupure se lit même quand la vie est ivoire (mi-vie)
		Box(Out, Layer + 3, Geo, FVector2f(Left + Fill, BarTop), FVector2f(FMath::Max(2.f * S, 1.f), BarH), FLinearColor(0.f, 0.f, 0.f, 0.8f * A));
	}
	// Remplissage en relief : plus clair en haut, plus sombre en bas, reflet d'un pixel ; pulse en vie basse
	FLinearColor BaseColor = Danger(BandColor(Health.Band()));
	if (Health.IsLow())
	{
		BaseColor = Scaled(BaseColor, 0.85f + 0.5f * Health.LowPulse());
	}
	if (Fill > 0.5f)
	{
		Gradient(Out, Layer + 1, Geo, FVector2f(Left, BarTop), FVector2f(Fill, BarH), false,
			{{0.f, WithAlpha(Scaled(BaseColor, 1.22f), A)}, {0.45f, WithAlpha(BaseColor, A)}, {1.f, WithAlpha(Scaled(BaseColor, 0.62f), A)}});
		Box(Out, Layer + 2, Geo, FVector2f(Left, BarTop), FVector2f(Fill, Hair), FLinearColor(1.f, 1.f, 1.f, 0.28f * A));
		// Coup reçu : la barre s'assombrit d'un coup puis revient (visible sur l'ivoire comme sur le vert)
		Box(Out, Layer + 2, Geo, FVector2f(Left, BarTop), FVector2f(Fill, BarH), WithAlpha(Palette::Ink, 0.5f * HitFlash * HitFlash * A));
		const float Heal = Health.HealFlash();
		if (Heal > 0.f)
		{
			Gradient(Out, Layer + 2, Geo, FVector2f(Left, BarTop - 10.f * S), FVector2f(Fill, 10.f * S), false,
				{{0.f, WithAlpha(Palette::HpHigh, 0.f)}, {1.f, WithAlpha(Palette::HpHigh, 0.55f * Heal * A)}});
		}
		// Bout lumineux du remplissage : on lit où s'arrête la vie même en mouvement
		Box(Out, Layer + 3, Geo, FVector2f(Left + Fill - 2.f * S, BarTop), FVector2f(2.f * S, BarH), WithAlpha(Scaled(BaseColor, 1.5f), 0.9f * A));
	}
	// Graduations tous les quarts : lecture rapide de la vie restante sans lire les chiffres
	for (int32 Q = 1; Q < 4; ++Q)
	{
		Box(Out, Layer + 4, Geo, FVector2f(Left + Width * Q * 0.25f, BarTop), FVector2f(Hair, BarH), WithAlpha(Palette::Ink, 0.55f * A));
	}
	return Layer + 5;
}

int32 UBSCombatHudWidget::PaintDash(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const
{
	// Emplacement en biseau de fer en bas à droite (forged_hud > ability_*), icône du jeu, recharge en voile qui descend
	const FVector2f Screen = Geo.GetLocalSize();
	const float Px = Tuning.AbilityPx * S;
	const FVector2f Pos(Screen.X - SafePad.Z - Tuning.AbilityRightPx * S - Px, Screen.Y - SafePad.W - Tuning.AbilityBottomPx * S - Px - 22.f * S);
	const FVector2f Size(Px, Px);
	const bool bReady = DashCooldown <= 0.f;
	if (SlotBack.IsValid())
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(1.f, Pos)), SlotBack.Get(), ESlateDrawEffect::None, WithAlpha(FLinearColor::White, A));
	}
	else
	{
		Box(Out, Layer, Geo, Pos, Size, WithAlpha(Palette::Ink, 0.82f * A));
	}
	if (DashIcon.IsValid())
	{
		const float Inset = Px * 0.16f;
		const FLinearColor Tint = bReady ? FLinearColor::White : FLinearColor(0.55f, 0.57f, 0.6f, 1.f);
		FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(Size - FVector2f(2.f * Inset, 2.f * Inset),
			FSlateLayoutTransform(1.f, Pos + FVector2f(Inset, Inset))), DashIcon.Get(), ESlateDrawEffect::None, WithAlpha(Tint, A));
	}
	else
	{
		// Repli sans l'image : deux chevrons « » (le dash du jeu), dessinés
		const FVector2f C = Pos + Size * 0.5f;
		const float R = Px * 0.18f;
		const FLinearColor Ink = WithAlpha(bReady ? Palette::Ivory : Palette::TextDim, A);
		for (int32 K = 0; K < 2; ++K)
		{
			const float Ox = (K == 0 ? -0.45f : 0.45f) * R;
			Lines(Out, Layer + 1, Geo, {C + FVector2f(Ox - R * 0.6f, -R), C + FVector2f(Ox + R * 0.6f, 0.f), C + FVector2f(Ox - R * 0.6f, R)},
				FMath::Max(2.f * S, 1.f), Ink);
		}
	}
	if (!bReady)
	{
		// Voile de recharge noir (hud_ability_icon.gd : noir 0,5) : la part restante descend du haut ; filet au bord du voile
		const float VeilH = Px * DashCooldown;
		Box(Out, Layer + 2, Geo, Pos, FVector2f(Px, VeilH), FLinearColor(0.f, 0.f, 0.f, 0.55f * A));
		Box(Out, Layer + 3, Geo, FVector2f(Pos.X, Pos.Y + VeilH - FMath::Max(1.5f * S, 1.f)), FVector2f(Px, FMath::Max(2.f * S, 1.f)),
			WithAlpha(Palette::Steel, 0.85f * A));
	}
	if (Bezel.IsValid())
	{
		// Biseau de fer du jeu (bezel.png) : un peu plus large que la case, centre transparent
		const float Over = Px * 0.06f;
		FSlateDrawElement::MakeBox(Out, Layer + 4, Geo.ToPaintGeometry(Size + FVector2f(2.f * Over, 2.f * Over),
			FSlateLayoutTransform(1.f, Pos - FVector2f(Over, Over))), Bezel.Get(), ESlateDrawEffect::None, WithAlpha(FLinearColor::White, A));
	}
	else
	{
		Frame(Out, Layer + 4, Geo, Pos, Size, FMath::Max(1.5f * S, 1.f), WithAlpha(bReady ? Palette::Steel : Palette::TextDim, 0.8f * A));
	}
	// Retour du dash : éclat blanc bref et liseré acier qui s'éteint
	const float Ready = BSHudMath::FlashAlpha(SinceDashReady, Tuning.ReadyFlash);
	if (Ready > 0.f)
	{
		Box(Out, Layer + 5, Geo, Pos, Size, FLinearColor(1.f, 1.f, 1.f, 0.4f * Ready * A));
		Glow(Out, Layer + 5, Geo, Pos, Size, 10.f * S, WithAlpha(Palette::Steel, 0.6f * Ready * A));
	}
	if (!bReady && DashSecondsLeft > Tuning.AbilitySecondsMin)
	{
		// Secondes restantes au centre (hud.json > ability_icon), comme le jeu au-dessus de seconds_min_s
		const FSlateFontInfo SecFont = Readable(NumberFont, Tuning.AbilitySecondsPx, S, Base);
		const float Tall = static_cast<float>(SecFont.Size) * 1.333f;
		TextCentered(Out, Layer + 5, Geo, Pos.X + Px * 0.5f, Pos.Y + (Px - Tall) * 0.5f,
			FText::FromString(BSLangue::Whole(FMath::CeilToInt(DashSecondsLeft))), SecFont, WithAlpha(Palette::Ivory, A), 2.f);
	}
	TextCentered(Out, Layer + 5, Geo, Pos.X + Px * 0.5f, Pos.Y + Px + 4.f * S, DashLabel(),
		Readable(BodyFont, 18.f, S, Base), WithAlpha(Palette::Ivory, 0.9f * A), 1.f);
	return Layer + 7;
}

FText UBSCombatHudWidget::DashLabel() const
{
	const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
	return Mine != nullptr ? FText::FromString(Mine->KeyLabel(TEXT("dash"), bGamepadLast)) : (bGamepadLast ? DashPadLabel : DashKeyLabel);
}

int32 UBSCombatHudWidget::PaintWaveLine(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const
{
	const FBSWaveLine& L = Wave.Line();
	if (L.Kind == EBSWaveLineKind::Hidden)
	{
		return Layer;
	}
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const float Top = SafePad.Y + 22.f * S;
	FText Title;
	FText Sub;
	FLinearColor Color = Palette::Ivory;
	switch (L.Kind)
	{
	case EBSWaveLineKind::Prepare:
		Title = FText::FromString(BS_TR("Prépare-toi…"));
		if (L.Seconds >= 0)
		{
			Sub = ClockText(L.Seconds);
		}
		break;
	case EBSWaveLineKind::Wave:
		Title = FText::FromString(BS_SAY("Vague %d / %d", L.Wave, L.Total));
		break;
	case EBSWaveLineKind::BreakNext:
		Title = FText::FromString(BS_SAY("Vague suivante dans %d s", L.Seconds));
		break;
	case EBSWaveLineKind::BreakFinal:
	case EBSWaveLineKind::Boss:
		// Le boss arrive (avant que son acteur n'existe) : compte à rebours, puis la barre du boss prend la place
		Title = L.Kind == EBSWaveLineKind::Boss ? FText::FromString(BS_TR("Boss final"))
			: FText::FromString(BS_SAY("Boss final dans %d s", L.Seconds));
		Color = Palette::Copper;
		break;
	default:
		break;
	}
	const float Flash = Wave.LineFlash();
	const FLinearColor TitleColor = FMath::Lerp(Color, FLinearColor::White, 0.5f * Flash);
	const FVector2f Size = TextCentered(Out, Layer, Geo, Cx, Top, Title, Readable(TitleFont, 34.f, S, Base), WithAlpha(TitleColor, A));
	// Filet sous le titre : il s'élargit d'un coup au changement de vague puis se pose
	const float RuleW = (Size.X + 60.f * S) * (1.f + 0.25f * Flash);
	FadedRule(Out, Layer + 2, Geo, FVector2f(Cx, Top + Size.Y + 6.f * S), RuleW, FMath::Max(1.f, S), WithAlpha(Palette::Steel, (0.5f + 0.4f * Flash) * A));
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Size.Y + 12.f * S, Sub, Readable(BodyFont, 20.f, S, Base), WithAlpha(Palette::TextDim, A));
	}
	return Layer + 4;
}

int32 UBSCombatHudWidget::PaintBossBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Base, float A) const
{
	// La barre de la partie, à la même place : ce qu'on apprend à l'entraînement sert ensuite
	FBSRunHudBoss Bar = FBSRunHudBoss::From(BossName.ToString(), Tuning);
	Bar.Top += SafePad.Y / FMath::Max(Base * HudScale, 0.01f);
	Bar.Fill = FBSHudReading::Ink(Danger(Palette::BossFill));
	Bar.FillTop = FBSHudReading::Ink(Danger(Palette::BossFillTop));
	Bar.bReduceMotion = bReduceMotion;
	Bar.Clock = Clock;
	float Bottom = 0.f;
	return FBSHudReading::PaintBoss(Out, Layer, Geo, Bar, BossBar, A, A, HudScale, BossText, Bottom);
}

int32 UBSCombatHudWidget::PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Base, float A) const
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
		Title = FText::FromString(BS_SAY("VAGUE %d", B.Wave));
		break;
	case EBSBannerKind::LastWave:
		Title = FText::FromString(BS_SAY("VAGUE %d", B.Wave));
		Sub = FText::FromString(BS_TR("Dernière vague avant le boss !"));
		break;
	case EBSBannerKind::BossIncoming:
		// Nom en grand et épithète dessous (la barre du haut porte déjà le nom : pas de « Boss final » répété)
		Title = BossName.IsEmpty() ? FText::FromString(BS_TR("BOSS FINAL")) : FText::FromString(BSLangue::Upper(BossName.ToString()));
		Sub = BossEpithet;
		Color = Palette::Copper;
		Line = Palette::Copper;
		break;
	case EBSBannerKind::BossPhase:
		// Carte de phase (hud_boss_show.gd > show_phase) : nom du boss, « PHASE II » en grand
		Title = FText::FromString(BS_SAY("PHASE %s", FBSBossBarModel::Roman(B.Wave)));
		Sub = BossName;
		Color = Palette::Copper;
		Line = Palette::Copper;
		break;
	case EBSBannerKind::Victory:
		Title = FText::FromString(BS_TR("VICTOIRE"));
		Color = Palette::Gold;
		Line = Palette::Gold;
		break;
	case EBSBannerKind::Defeat:
		Title = FText::FromString(BS_TR("DÉFAITE"));
		Color = Palette::TextDim;
		break;
	default:
		return Layer;
	}
	const float Alpha = B.Alpha * A;
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	// Sous la barre du boss et sa jauge quand elles sont là (hud.json > announce > boss_top_px)
	const float Top = SafePad.Y + (BossBar.IsRevealed() ? Tuning.BannerBossTopPx : Tuning.BannerTopPx) * S;
	// Police à taille fixe ; le grossissement d'apparition passe par une transformation de rendu (fluide, sans
	// nouvelle taille de glyphes à chaque image)
	const FSlateFontInfo TitleF = Readable(TitleFont, Tuning.BannerTitlePx, S, Base);
	const FSlateFontInfo SubF = Readable(BodyFont, Tuning.BannerSubPx, S, Base);
	const FVector2f TitleSize = Measure(Title, TitleF);
	const float SubH = Sub.IsEmpty() ? 0.f : Measure(Sub, SubF).Y + 4.f * S;
	const float Pad = Tuning.BannerPadPx * 0.5f * S;   // banner > pad_px : marge totale autour du texte
	const float BandH = TitleSize.Y + SubH + 2.f * Pad;
	const float BandW = FMath::Max(TitleSize.X + 420.f * S, 760.f * S);

	// Bande de verre qui s'efface sur les côtés (pas de boîte : la bannière se pose sur l'arène)
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.72f * Alpha);
	const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
	Gradient(Out, Layer, Geo, FVector2f(Cx - BandW * 0.5f, Top), FVector2f(BandW, BandH), true,
		{{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top), BandW * 0.8f, FMath::Max(1.f, S), WithAlpha(Line, 0.75f * Alpha));
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top + BandH), BandW * 0.8f, FMath::Max(1.f, S), WithAlpha(Line, 0.75f * Alpha));
	TextCenteredScaled(Out, Layer + 2, Geo, Cx, Top + Pad, Title, TitleF, WithAlpha(Color, Alpha), bReduceMotion ? 1.f : B.Scale, 3.f * S);
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Pad + TitleSize.Y + 4.f * S, Sub, SubF, WithAlpha(Palette::Ivory, 0.9f * Alpha));
	}
	return Layer + 4;
}

