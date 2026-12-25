#include "Match/BSMatchHud.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Enemies/BSBestiaryLines.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/HitResult.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSBossBase.h"
#include "Components/SlateWrapperTypes.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchPlayerController.h"
#include "Presentation/BSBossStage.h"
#include "Rendering/DrawElements.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSHudDataLoader.h"
#include "UI/BSOfferModels.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Hud/BSMerchantScreen.h"
#include "UI/Hud/BSRunHudWidget.h"
#include "UI/Menus/BSMenuWidget.h"
#include "../UI/BSHudGuides.h"
#include "../UI/BSHudPaint.h"
#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "UI/Menus/BSKeyGlyph.h"

namespace
{
	/** Durées d'affichage des messages de la partie (s). */
	constexpr double MatchSmallToastS = 2.8;
	/** Titre des bannières : lu d'un coup d'œil en plein combat, sans couvrir l'arène (px à 1080p). */
	constexpr float MatchBandTitleMinPx = 66.f;
	constexpr float MatchBandTitleMaxPx = 80.f;
	/** Le dernier coup se regarde, bandes noires et ralenti, avant le bilan. */
	constexpr float MatchEndDelayS = 2.4f;
	const FLinearColor MatchCurse = FLinearColor(FColor(190, 140, 255));

	float MatchToastAlpha(double Age, double Life)
	{
		return static_cast<float>(FMath::Clamp(Age / 0.2, 0.0, 1.0) * FMath::Clamp((Life - Age) / 0.5, 0.0, 1.0));
	}

	/** Mêmes couleurs que l'écran des cartes (BSOfferScreenWidget.cpp > RarityColor). */
	FLinearColor MatchRarityColor(const FString& Rarity)
	{
		switch (BSOfferMath::RarityFromId(Rarity))
		{
		case EBSRarity::Rare: return FLinearColor(FColor(61, 123, 255));
		case EBSRarity::SuperRare: return FLinearColor(FColor(163, 91, 255));
		case EBSRarity::Epique: return FLinearColor(FColor(255, 63, 164));
		case EBSRarity::Legendaire: return FLinearColor(FColor(255, 201, 60));
		case EBSRarity::Unique: return FLinearColor(FColor(244, 238, 255));
		default: return BSHudPaint::Palette::Ivory;
		}
	}

	/** Couleur du HUD moteur vers celle des dessins sans moteur. */
	FBSMenuColor MatchTint(const FLinearColor& C)
	{
		const FColor S = C.ToFColorSRGB();
		return FBSMenuColor{static_cast<float>(S.R) / 255.f, static_cast<float>(S.G) / 255.f, static_cast<float>(S.B) / 255.f, 1.f};
	}

	FText MatchText(const FString& Text) { return FText::FromString(Text); }
}

// --- AHUD -----------------------------------------------------------------------------------------------------------

void ABSMatchHud::BeginPlay()
{
	Super::BeginPlay();
	if (UBSCombatHudWidget* Old = GetCombatHud())
	{
		Old->RemoveFromParent();
	}
	APlayerController* PC = GetOwningPlayerController();
	MatchHud = PC ? CreateWidget<UBSMatchHudWidget>(PC, UBSMatchHudWidget::StaticClass()) : nullptr;
	if (MatchHud)
	{
		Pictures = UBSMenuSubsystem::PicturesFor(*this);
		MatchHud->Setup(GetOfferScreen(), Pictures);
		MatchHud->AddToViewport(10);
		RunHud = CreateWidget<UBSRunHudWidget>(PC, UBSRunHudWidget::StaticClass());
		if (RunHud)
		{
			RunHud->Setup(MatchHud, GetOfferScreen(), Pictures);
			RunHud->AddToViewport(11);
		}
	}
}

void ABSMatchHud::ReadTop(bool& bOutBanner, float& OutScale) const
{
	bOutBanner = MatchHud && MatchHud->IsAnnouncing();
	OutScale = MatchHud ? MatchHud->GetHudScale() : 1.f;
}

float ABSMatchHud::ReadAlpha() const { return MatchHud ? MatchHud->RunAlpha() : 1.f; }

void ABSMatchHud::SetCombatHudVisible(bool bShow)
{
	if (MatchHud) { MatchHud->SetShown(bShow); }
}

// --- État -----------------------------------------------------------------------------------------------------------

void UBSMatchHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	TitleFont = BSHudPaint::GameFont(TEXT("Cormorant-SemiBold.ttf"), 40.f, TEXT("Bold"));
	BodyFont = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), 20.f);
	NumberFont = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 20.f, TEXT("Bold"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSMatchHudWidget::Setup(UBSOfferScreenWidget* InOffer, UBSMenuTextures* InPictures)
{
	Offer = InOffer;
	Pictures = InPictures;
	TArray<FString> Errors;
	FBSHudDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Tuning, Errors); // erreurs déjà au journal (ABSCombatHud)
	Health.Configure(Tuning);
	Wave.Configure(Tuning);
	BossBar.Configure(Tuning);
	Fade.Configure(Tuning);
	FBSHudDataLoader::LoadPalette(UBSGameDataSubsystem::ResolveDataDirectory(), DangerPalette, Errors);
	ReadAim();
	ReadShow();
	ReadOptions();
	Reading.Start(*this);
}

void UBSMatchHudWidget::SetShown(bool bShow)
{
	if (bShow && !bShown) { ReadOptions(); } // un menu se ferme : ses réglages ont pu changer
	bShown = bShow;
}

float UBSMatchHudWidget::RunAlpha() const
{
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	const ABSMatchDirector* D = Director();
	return bMenuOver || !D || D->IsOver() || (PC && PC->IsHalted()) ? 0.f : HudAlpha();
}

FBSRunHudGaugeLayout UBSMatchHudWidget::GaugeLayout() const
{
	FBSRunHudGaugeLayout L;
	L.Left = Tuning.VitalsLeftPx;
	L.BarTop = IBSMenuCanvas::Height + Tuning.VitalsTopPx;
	L.BarW = Tuning.VitalsWidthPx * 0.72f;
	L.bReduceMotion = bReduceMotion;
	L.bPhotosensitive = bPhotosensitive;
	return L;
}

void UBSMatchHudWidget::ReadAim()
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors))
	{
		return; // déjà signalé par ABSCombatHud
	}
	const auto Num = [&Json](const TCHAR* Key, float& Value) { Value = Json.NumberOr(FString(TEXT("aim_cursor.")) + Key, Value); };
	Aim.bOn = Json.BoolOr(TEXT("aim_cursor.enabled"), true);
	const TArray<float> Rgb = Json.Numbers(TEXT("aim_cursor.color"));
	if (Rgb.Num() >= 3) { Aim.Color = FLinearColor(Rgb[0], Rgb[1], Rgb[2]); }
	Num(TEXT("size"), Aim.Size);
	Num(TEXT("fade_s"), Aim.FadeS);
	Num(TEXT("crosshair.alpha"), Aim.Alpha);
	Num(TEXT("crosshair.dot_px"), Aim.Dot);
	Num(TEXT("crosshair.tick_px"), Aim.Tick);
	Num(TEXT("crosshair.gap_px"), Aim.Gap);
	Num(TEXT("crosshair.width_px"), Aim.Width);
	Num(TEXT("crosshair.outline_px"), Aim.Outline);
	Num(TEXT("crosshair.outline_alpha"), Aim.OutlineAlpha);
	Num(TEXT("crosshair.spread_px"), Aim.Spread);
	Num(TEXT("crosshair.spread_hold_s"), Aim.SpreadHoldS);
	Num(TEXT("crosshair.spread_back_s"), Aim.SpreadBackS);
	Num(TEXT("crosshair.target_px"), Aim.Target);
	Num(TEXT("crosshair.target_width_px"), Aim.TargetWidth);
	Num(TEXT("crosshair.target_alpha"), Aim.TargetAlpha);
	Num(TEXT("crosshair.target_margin_m"), Aim.TargetMarginM);
	Num(TEXT("crosshair.target_range_m"), Aim.TargetRangeM);
	Num(TEXT("crosshair.target_fade_s"), Aim.TargetFadeS);
}

void UBSMatchHudWidget::ReadShow()
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), BossJson, Errors);
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Json, Errors))
	{
		return; // déjà signalé par le volant du héros
	}
	const auto Num = [&Json](const TCHAR* Key, float& Value) { Value = Json.NumberOr(FString(TEXT("boss_show.")) + Key, Value); };
	Num(TEXT("card_seconds"), Show.CardS);
	Num(TEXT("letterbox_px"), Show.BandPx);
	Num(TEXT("letterbox_in_s"), Show.BandS);
	Num(TEXT("name_font_px"), Show.NamePx);
	Num(TEXT("epithet_font_px"), Show.EpithetPx);
	Num(TEXT("intro.flash_alpha"), Show.IntroFlash);
	Num(TEXT("phase.flash_alpha"), Show.PhaseFlash);
	Num(TEXT("death.flash_alpha"), Show.DeathFlash);
}

void UBSMatchHudWidget::ReadIcons(const FString& Hero)
{
	IconHero = Hero;
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors);
	const auto Icon = [this, &Json](const FString& Key)
	{
		const FString File = FPaths::GetCleanFilename(Json.TextOr(TEXT("forged_hud.icons.") + Key, FString()));
		const FString Path = File.IsEmpty() ? FString() : TEXT("v3/") + File;
		if (Pictures && !Path.IsEmpty()) { Pictures->Find(Path); } // lue maintenant, pas en plein combat
		return Path;
	};
	SlotIcons[0] = Icon(TEXT("dash"));
	SlotIcons[1] = Icon(Hero + TEXT(".skill"));
	SlotIcons[2] = Icon(Hero + TEXT(".ult"));
	for (int32 I = 0; I < SlotCount; ++I) { Reading.Focus.SetIcon(I, SlotIcons[I]); }
}

void UBSMatchHudWidget::ReadOptions()
{
	const FBSMenuSettings Options = BSMenuDataLoader::LoadSettings();
	HudScale = BSHudMath::ClampSetting(Options.HudScale, Tuning.HudScaleMin, Tuning.HudScaleMax);
	HudOpacity = BSHudMath::ClampSetting(Options.HudOpacity, Tuning.HudOpacityMin, Tuning.HudOpacityMax);
	ColorMode = static_cast<EBSColorblindMode>(FMath::Clamp(Options.Colorblind, 0, 3));
	bReduceMotion = Options.bReduceMotion;
	bPhotosensitive = Options.bPhotosensitive;
	Reading.bCaptions = Options.bCaptions;
	bOfferReserve = Options.bOfferReserve;
	Health.SetReduceMotion(bReduceMotion);
	if (UBSOfferScreenWidget* Cards = Offer.Get())
	{
		Cards->bReduceMotion = bReduceMotion;
		Cards->bPhotosensitive = bPhotosensitive;
	}
	if (ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer()))
	{
		PC->SetLookOptions(Options.MouseSensitivity, Options.PadSensitivity, Options.bInvertY);
		if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(PC->GetPawn()))
		{
			Rig->SetReduceMotion(bReduceMotion);
			Rig->SetAimAssist(Options.bAimAssist);
		}
		if (UBSHeroViewComponent* Look = PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UBSHeroViewComponent>() : nullptr) { Look->bAimAssist = Options.bAimAssist; }
		if (UBSHeroLensComponent* Lens = PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UBSHeroLensComponent>() : nullptr)
		{
			Lens->Shots = static_cast<EBSHeroShotChoice>(BSMenuOptions::CinematicOf(Options));
		}
	}
	ABSVfxWorld::SetPhotosensitive(this, Options.bPhotosensitive);
}

bool UBSMatchHudWidget::IsFoeAimed(const UBSMatchHeroRig& Rig) const
{
	const APlayerController* PC = GetOwningPlayer();
	const AActor* Hero = Rig.GetOwner();
	if (!PC || !PC->PlayerCameraManager || !Hero)
	{
		return false;
	}
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const FVector To = From + UBSHeroViewComponent::AimAxis(*PC) * Aim.TargetRangeM * 100.f;
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Skip;
	Skip.AddIgnoredActor(Hero);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, From, To, Solid, Skip))
	{
		return false;
	}
	const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Hit.GetActor());
	const ABSBossBase* Big = Cast<ABSBossBase>(Hit.GetActor());
	if (!(Foe && !Foe->IsDead()) && !(Big && !Big->IsDead()))
	{
		return false;
	}
	return FVector::Dist(Hero->GetActorLocation(), Hit.ImpactPoint) <= (Rig.GetReachM() + Aim.TargetMarginM) * 100.f;
}

void UBSMatchHudWidget::WatchAim(const ABSMatchDirector& D, const UBSMatchHeroRig* Rig, float Dt)
{
	const bool bShow = Aim.bOn && UBSSettingsSubsystem::Current().bAimCursor && Rig && !D.IsOver() && !D.IsHeroDown() && !D.GetHudStall();
	AimShown = FMath::FInterpConstantTo(AimShown, bShow ? 1.f : 0.f, Dt, 1.f / FMath::Max(Aim.FadeS, 0.01f));
	if (!Rig)
	{
		return;
	}
	// Écart tenu un instant à chaque attaque, puis retour
	AimSpread = 1.f - FMath::Clamp((Rig->SinceAttack() - Aim.SpreadHoldS) / FMath::Max(Aim.SpreadBackS, 0.01f), 0.f, 1.f);
	AimTarget = FMath::FInterpConstantTo(AimTarget, bShow && !FBSHudReading::LockOf(GetOwningPlayer(), FVector2f(GetCachedGeometry().GetLocalSize())).bOn && IsFoeAimed(*Rig) ? 1.f : 0.f, Dt, 1.f / FMath::Max(Aim.TargetFadeS, 0.01f));
}

void UBSMatchHudWidget::WatchMenus()
{
	// Les menus ne connaissent que le HUD de combat, retiré de l'écran ici : sa visibilité dit si un écran est ouvert
	const ABSCombatHud* Hud = GetOwningPlayer() ? Cast<ABSCombatHud>(GetOwningPlayer()->GetHUD()) : nullptr;
	const UBSCombatHudWidget* Asked = Hud ? Hud->GetCombatHud() : nullptr;
	const bool bOver = Asked && Asked->GetVisibility() == ESlateVisibility::Collapsed;
	if (bMenuOver && !bOver) { ReadOptions(); }
	bMenuOver = bOver;
}

FLinearColor UBSMatchHudWidget::Danger(const FLinearColor& C) const
{
	return BSHudPaint::AdaptDanger(C, DangerPalette, ColorMode);
}

ABSMatchDirector* UBSMatchHudWidget::Director() const
{
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	return PC ? PC->FindDirector() : nullptr;
}

bool UBSMatchHudWidget::OnPad() const
{
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	return PC && PC->IsOnGamepad();
}

FString UBSMatchHudWidget::KeyLabel(const TCHAR* ActionId) const
{
	const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get();
	return Mine != nullptr ? Mine->KeyLabel(ActionId, OnPad()) : FString();
}

EBSHudPhase UBSMatchHudWidget::PhaseOf(const ABSMatchDirector& D)
{
	if (D.IsOver())
	{
		return D.IsVictory() ? EBSHudPhase::Victory : EBSHudPhase::Defeat;
	}
	switch (D.GetRun().GetFlow().GetStage())
	{
	case EBSWaveStage::Prep: return EBSHudPhase::Prep;
	case EBSWaveStage::Wave: return EBSHudPhase::Wave;
	case EBSWaveStage::Boss: return EBSHudPhase::Boss;
	default: return EBSHudPhase::Break;
	}
}

void UBSMatchHudWidget::WatchBoss(float Dt, float LiveDt)
{
	const ABSMatchDirector* D = Director();
	ABSBossBase* Now = D ? D->GetBoss() : nullptr;
	if (Now != Boss.Get())
	{
		if (ABSBossBase* Before = Boss.Get())
		{
			Before->OnStaggerChanged.RemoveDynamic(this, &UBSMatchHudWidget::HandleStagger);
			Before->OnStaggered.RemoveDynamic(this, &UBSMatchHudWidget::HandleStaggered);
		}
		Boss = Now;
		BossBar.Stop();
		SeenPhase = 1;
		BossDeadAge = 0.f;
		bBarClosed = false;
		if (Now)
		{
			const FBSBossData Data = Now->GetBossData();
			BossName = Data.Name;
			BossEpithet = Data.Epithet;
			const float Intro = Now->IntroTimeOverride >= 0.f ? Now->IntroTimeOverride : Data.IntroTime;
			Now->OnStaggerChanged.AddUniqueDynamic(this, &UBSMatchHudWidget::HandleStagger);
			Now->OnStaggered.AddUniqueDynamic(this, &UBSMatchHudWidget::HandleStaggered);
			Show.bStaged = UBSBossStage::RevealOf(Now, -1.f) >= 0.f;
			Show.RevealS = UBSBossStage::RevealOf(Now, Intro * FMath::Clamp(Tuning.BossRevealShare, 0.f, 1.f));
			Show.Age = 0.f;
			Show.bRevealed = false;
			Show.Accent = FLinearColor(FColor::FromHex(BossJson.TextOr(Now->BossId.ToString() + TEXT(".model.telegraph"), TEXT("#E0331F"))));
			// Double Boss : la barre passe à celui que le joueur frappe, déjà entré en scène ; ni carte-titre ni éclair
			const bool bMet = Now->GetBossState() != EBSBossState::Intro;
			if (bMet)
			{
				Show.bRevealed = true;
				Show.CardAge = 1000.f;
				Show.FlashAge = 1000.f;
				SeenPhase = Now->GetBossPhase();
			}
			BossBar.Start(Data.PhaseThresholds, bMet ? 0.f : Intro, bMet ? 0.f : Show.RevealS);
		}
	}
	TickBossShow(Now, Dt, LiveDt);
	if (!Now || bBarClosed)
	{
		return;
	}
	if (Now->IsDead() && BossDeadAge <= 0.f)
	{
		Show.FlashAge = 0.f;
		Show.FlashAlpha = Show.DeathFlash;
	}
	BossDeadAge = Now->IsDead() ? BossDeadAge + Dt : 0.f;
	if (BossDeadAge > 1.5f)
	{
		// Boss vaincu : la barre rend sa place à la vague, au compte à rebours et au nombre d'ennemis
		bBarClosed = true;
		BossBar.Stop();
		return;
	}
	{
		const ABSAstrarique* Astral = Cast<ABSAstrarique>(Now);
		BossBar.SetGuard(Astral && !Astral->IsDead() && Astral->IsGuardClosed(), Astral ? Astral->GetClosedMult() : 1.f);
	}
	BossBar.Update(Now->GetHealth(), Now->GetMaxHealth(), Dt);
	if (Now->GetBossPhase() > SeenPhase)
	{
		SeenPhase = Now->GetBossPhase();
		if (!Now->IsDead())
		{
			Wave.ShowBossPhase(SeenPhase);
			Show.FlashAge = 0.f;
			Show.FlashAlpha = Show.PhaseFlash;
		}
	}
}

void UBSMatchHudWidget::TickBossShow(const ABSBossBase* Now, float Dt, float LiveDt)
{
	const bool bIntro = Now && Now->GetBossState() == EBSBossState::Intro;
	Show.Bands = FMath::FInterpConstantTo(Show.Bands, bIntro && UBSBossStage::HoldsView(GetWorld()) ? 1.f : 0.f, LiveDt, 1.f / FMath::Max(Show.BandS, 0.05f));
	Show.CardAge += LiveDt;
	Show.FlashAge += LiveDt;
	if (!Now || Show.bRevealed)
	{
		return;
	}
	Show.Age += Dt;
	if (Show.Age < Show.RevealS && bIntro)
	{
		return;
	}
	Show.bRevealed = true;
	Show.CardAge = 0.f;
	Show.FlashAge = 0.f;
	Show.FlashAlpha = Show.IntroFlash;
	if (ABSMatchDirector* D = Director()) { D->PunchBossReveal(Show.bStaged); }
}

bool UBSMatchHudWidget::AimAt(const FVector& World, float Aspect, float Safe, FVector2D& OutWay, FVector2f* OutSpot) const
{
	return BSHudGuides::AimAt(GetOwningPlayer(), World, Aspect, Safe, OutWay, OutSpot);
}

void UBSMatchHudWidget::WatchThreats(const ABSMatchDirector& D)
{
	Threats.Reset();
	const AActor* Hero = D.GetRig() ? D.GetRig()->GetOwner() : nullptr;
	if (!Hero || D.IsOver() || D.IsHeroDown())
	{
		return;
	}
	const FVector2D Size(GetCachedGeometry().GetLocalSize());
	const float Aspect = Size.Y > 1.0 ? static_cast<float>(Size.X / Size.Y) : 16.f / 9.f;
	const FVector Here = Hero->GetActorLocation();
	const auto Look = [&](const FVector& At, FBSMatchThreat::EKind Kind)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.DistM = static_cast<float>(FVector::Dist(Here, At)) / 100.f;
		if (T.DistM <= BSMatchPlay::ThreatFarM && AimAt(At, Aspect, 0.95f, T.Way)) { Threats.Add(T); }
	};
	for (const TWeakObjectPtr<ABSBossBase>& Up : D.GetBosses())
	{
		if (const ABSBossBase* Big = Up.Get(); Big && !Big->IsDead()) { Look(Big->GetActorLocation(), FBSMatchThreat::EKind::Boss); }
	}
	for (const TWeakObjectPtr<ABSEnemyBase>& Weak : D.GetEnemies())
	{
		if (const ABSEnemyBase* Foe = Weak.Get(); Foe && !Foe->IsDead())
		{
			Look(Foe->GetActorLocation(), Foe->IsWindingUp() ? FBSMatchThreat::EKind::Windup : FBSMatchThreat::EKind::Foe);
		}
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		// Seulement les tirs qui viennent vers le héros
		const FVector At = It->GetActorLocation();
		if (!It->IsReflected() && FVector::DotProduct(It->GetDirection(), Here - At) > 0.0) { Look(At, FBSMatchThreat::EKind::Shot); }
	}
	constexpr int32 MaxArrows = 4;
	BSMatchPlay::PickThreats(Threats, MaxArrows);
}

void UBSMatchHudWidget::HandleStagger(float Value, float Maximum) { BossBar.SetStagger(Value, Maximum); }
void UBSMatchHudWidget::HandleStaggered() { BossBar.SetStunned(); }

void UBSMatchHudWidget::HandleHurt(const FVector& From)
{
	HurtFrom = From;
	HurtAge = 0.f;
}

void UBSMatchHudWidget::FeedSlot(int32 Index, const TCHAR* Name, const TCHAR* ActionId, float ReadyShare, bool bGauge, float Dt)
{
	FSlot& Cell = Slots[Index];
	Cell.bShown = ReadyShare >= 0.f;
	Cell.Name = Name;
	Cell.Key = KeyLabel(ActionId);
	Cell.bGauge = bGauge;
	const float Now = FMath::Clamp(ReadyShare, 0.f, 1.f);
	Cell.SinceReady = Now >= 1.f && Cell.Ready < 1.f ? 0.f : Cell.SinceReady + Dt;
	Cell.Ready = Now;
	if (!bGauge) { Cell.Clock.Update(1.f - Now, Dt); }
}

void UBSMatchHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Clock += InDeltaTime;
	WatchMenus();
	// L'offre de cartes et la pause figent la partie : recharges, entrée du boss et bannières attendent avec elle
	const float LiveDt = GetWorld()->IsPaused() ? 0.f : InDeltaTime;
	const float GameDt = LiveDt * UGameplayStatics::GetGlobalTimeDilation(this);
	HurtAge += LiveDt;
	Fade.Update(Offer.IsValid() && Offer->IsOfferOpen(), InDeltaTime);
	const ABSMatchDirector* D = Director();
	if (!D || !D->IsRunning())
	{
		return;
	}
	WatchBoss(GameDt, LiveDt);
	// Les menus du jeu tiennent la fin : le HUD laisse la place à la mise en scène dès le dernier coup
	constexpr float ShownFadeS = 0.25f;
	const bool bWanted = bShown && !(D->IsOver() && ABSMatchGameMode::MenusInCharge(this));
	ShownK = FMath::FInterpConstantTo(ShownK, bWanted ? 1.f : 0.f, InDeltaTime, 1.f / ShownFadeS);
	const bool bUp = !D->IsHeroDown();
	FeedK = bReduceMotion ? (bFeed ? 1.f : 0.f) : FMath::FInterpConstantTo(FeedK, bFeed ? 1.f : 0.f, LiveDt, 5.f);
	SkillsK = FMath::FInterpConstantTo(SkillsK, bUp ? 1.f : 0.f, LiveDt, 1.f / FMath::Max(bUp ? Tuning.KoFadeInS : Tuning.KoFadeOutS, 0.01f));
	const FBSWaveFlow& Flow = D->GetRun().GetFlow();
	Wave.Update(PhaseOf(*D), Flow.GetWave(), Flow.GetFinalWave(), static_cast<float>(Flow.GetCountdown()), GameDt);
	EndAge = D->IsOver() ? EndAge + InDeltaTime : 0.f;
	if (D->IsBossFalling()) { EndAge = FMath::Min(EndAge, MatchEndDelayS); } // bilan après la chute du boss
	if (!bOptionsPushed)
	{
		bOptionsPushed = true;
		ReadOptions();
	}
	WatchAim(*D, D->GetRig(), LiveDt);
	WatchThreats(*D);
	WatchReading(*D, LiveDt);
	if (UBSMatchHeroRig* Rig = D->GetRig())
	{
		if (HurtRig.Get() != Rig)
		{
			HurtRig = Rig;
			Rig->OnHurt.AddUObject(this, &UBSMatchHudWidget::HandleHurt);
		}
		if (IconHero != Rig->HeroId.ToString()) { ReadIcons(Rig->HeroId.ToString()); }
		Health.Update(Rig->GetHealth(), Rig->GetMaxHealth(), LiveDt);
		const auto Ready = [](float Cooldown) { return Cooldown < 0.f ? -1.f : 1.f - Cooldown; };
		FeedSlot(0, TEXT("Dash"), TEXT("dash"), Ready(Rig->GetDashCooldown()), false, GameDt);
		FeedSlot(1, Rig->CanRecallBlade() ? TEXT("Rappeler la lame") : TEXT("Compétence"), TEXT("skill"), Ready(Rig->GetSkillCooldown()), false, GameDt);
		FeedSlot(2, TEXT("Ultime"), TEXT("ultimate"), Rig->GetUltimate(), true, GameDt);
		if (!Rig->GetSkillAgain(Again, AgainS, AgainShare)) { Again.Reset(); }
		if (!Rig->GetCrescents(Crescents.Total, Crescents.Ready, Crescents.Next)) { Crescents.Total = 0; }
	}
}

void UBSMatchHudWidget::WatchReading(const ABSMatchDirector& D, float Dt)
{
	Reading.Hear(Wave.Banner());
	const bool bNamed = Boss.IsValid() && !bBarClosed;
	if (D.GetToasts().Num() == 0) { HeardToast = 0; } // partie neuve : ses numéros repartent de 1
	for (const FBSMatchToast& T : D.GetToasts())
	{
		if (T.Serial <= HeardToast) { continue; }
		HeardToast = T.Serial;
		if (T.bBig) { Reading.Say(T.Title, T.Sub, T.Color, static_cast<float>(T.LifeS), T.Kind, bNamed); }
	}
	FBSHudReading::FNow Live;
	const UBSMatchHeroRig* Rig = D.GetRig();
	Live.Hero = Rig && !D.IsHeroDown() ? Rig->GetOwner() : nullptr;
	bool bBack = false;
	for (int32 I = 0; I < SlotCount; ++I)
	{
		Live.Ready[I] = Slots[I].bShown ? Slots[I].Ready : -1.f;
		bBack = bBack || (I < 2 && Slots[I].bShown && Slots[I].Ready < 1.f);
	}
	const double Left = D.GetRun().GetFlow().GetCountdown();
	Live.bBusy = D.GetAliveEnemies() > 0 || (Boss.IsValid() && !bBarClosed) || Health.Band() != EBSHpBand::High || HurtAge < 1.f || bBack
		|| (Left > 0.0 && Left <= 5.0) || D.GetHudStall() != nullptr || !D.GetPrompt().IsEmpty() || Reading.News.IsShowing() || D.IsHeroDown();
	Live.bHush = Show.Bands > 0.f || Show.CardAge < Show.CardS || D.IsHeroDown() || D.IsOver();
	Live.bDown = D.IsHeroDown();
	for (const TWeakObjectPtr<ABSBossBase>& Up : D.GetBosses())
	{
		const ABSBossBase* Big = Up.Get();
		if (Big) { Live.See(*Big); }
	}
	Reading.Update(Live, Dt);
}

// --- Dessin ---------------------------------------------------------------------------------------------------------

int32 UBSMatchHudWidget::PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	using namespace BSHudPaint;
	const float A = FMath::Max(Health.LowPulse(), (bPhotosensitive ? 0.15f : 0.5f) * Health.HitFlash()) * ShownK;
	if (A <= 0.01f)
	{
		return Layer;
	}
	const FVector2f Size(Geo.GetLocalSize());
	const float D = Size.Y * 0.16f;
	const FLinearColor Red = WithAlpha(Danger(Palette::HpLow), 0.55f * A);
	const FLinearColor Clear = WithAlpha(Danger(Palette::HpLow), 0.f);
	Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(D, Size.Y), true, {{0.f, Red}, {1.f, Clear}});
	Gradient(Out, Layer, Geo, FVector2f(Size.X - D, 0.f), FVector2f(D, Size.Y), true, {{0.f, Clear}, {1.f, Red}});
	Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Size.X, D * 0.7f), false, {{0.f, Red}, {1.f, Clear}});
	Gradient(Out, Layer, Geo, FVector2f(0.f, Size.Y - D * 0.7f), FVector2f(Size.X, D * 0.7f), false, {{0.f, Clear}, {1.f, Red}});
	return Layer + 1;
}

int32 UBSMatchHudWidget::PaintAim(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const float A = AimShown * Aim.Alpha * HudAlpha();
	const float Around = HudAlpha() * SkillsK; // rythme et recharges se lisent là, viseur affiché ou non
	if (A <= 0.01f && Around <= 0.01f)
	{
		return Layer;
	}
	FVector2f Mid = FVector2f(Geo.GetLocalSize()) * 0.5f;
	Mid.Y *= 1.f + UBSHeroViewComponent::AimScreenDrop(GetOwningPlayer());
	const float K = S * Aim.Size;
	const float Rim = Aim.Outline * K;
	const float Wide = FMath::Max(Aim.Width * K, 1.f);
	const FLinearColor Light = WithAlpha(Aim.Color, A);
	const FLinearColor Dark(0.f, 0.f, 0.f, A * Aim.OutlineAlpha);
	const auto Bar = [&](const FVector2f& Center, const FVector2f& Size)
	{
		Box(Out, Layer, Geo, Center - Size * 0.5f - FVector2f(Rim, Rim), Size + FVector2f(2.f * Rim, 2.f * Rim), Dark);
		Box(Out, Layer + 1, Geo, Center - Size * 0.5f, Size, Light);
	};
	const float Dot = FMath::Max(2.f * Aim.Dot * K, 2.f);
	Bar(Mid, FVector2f(Dot, Dot));
	const float Long = Aim.Tick * K;
	const float Out4 = (Aim.Gap + Aim.Spread * AimSpread) * K + Long * 0.5f;
	for (const float Side : {-1.f, 1.f})
	{
		Bar(Mid + FVector2f(Side * Out4, 0.f), FVector2f(Long, Wide));
		Bar(Mid + FVector2f(0.f, Side * Out4), FVector2f(Wide, Long));
	}
	if (AimTarget > 0.01f)
	{
		// Ennemi visé et à portée : quatre coins
		const float R = Aim.Target * K;
		const float Leg = R * 0.45f;
		const float Thick = FMath::Max(Aim.TargetWidth * K, 1.f);
		for (const float X : {-1.f, 1.f})
		{
			for (const float Y : {-1.f, 1.f})
			{
				const FVector2f Tip = Mid + FVector2f(X * R, Y * R);
				const TArray<FVector2f> Corner = {Tip - FVector2f(0.f, Y * Leg), Tip, Tip - FVector2f(X * Leg, 0.f)};
				Lines(Out, Layer, Geo, Corner, Thick + 2.f * Rim, WithAlpha(Dark, AimTarget * Aim.TargetAlpha));
				Lines(Out, Layer + 1, Geo, Corner, Thick, WithAlpha(Light, AimTarget * Aim.TargetAlpha));
			}
		}
	}
	return Reading.PaintFocus(Out, Layer + 2, Geo, Pictures, GetOwningPlayer(), Mid, HudScale, Around, bReduceMotion, bPhotosensitive);
}

int32 UBSMatchHudWidget::PaintGuides(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	if (D.GetHudStall()) { return Layer; }
	BSHudGuides::FStyle Look = GuideStyle(S);
	const float Px = FVector2f(Geo.GetLocalSize()).Y / IBSMenuCanvas::Height;
	Look.FeedMin = FVector2D(FeedBox.X * Px, FeedBox.Y * Px);
	Look.FeedMax = FVector2D(FeedBox.Right() * Px, FeedBox.Bottom() * Px);
	Look.FeedK = FeedK * FeedK * (3.f - 2.f * FeedK);
	return BSHudGuides::Paint(Geo, Out, Layer, GetOwningPlayer(), D.GetGuides(), Look);
}

BSHudGuides::FStyle UBSMatchHudWidget::GuideStyle(float S) const
{
	return BSHudGuides::FStyle{TitleFont, BodyFont, NumberFont, BasePx, S, HudAlpha(), Clock, bReduceMotion};
}

int32 UBSMatchHudWidget::PaintThreats(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const float Shown = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const FLinearColor Shot = FLinearColor(FColor(155, 255, 60)); // vert acide des tirs
	TArray<FVector2D> Spots;
	for (const FBSMatchThreat& T : Threats)
	{
		// Pointe pleine, plus près du centre que les repères creux des événements
		const bool bNow = T.Kind != FBSMatchThreat::EKind::Foe;
		const float A = Shown * (bNow ? FMath::Max(BSMatchPlay::ThreatAlpha(T.DistM), 0.6f) : 0.6f * BSMatchPlay::ThreatAlpha(T.DistM));
		const FVector2f Dir(static_cast<float>(T.Way.X), static_cast<float>(T.Way.Y));
		const FVector2f Side(-Dir.Y, Dir.X);
		const float Reach = FMath::Min(Screen.X * 0.32f / FMath::Max(FMath::Abs(Dir.X), 0.001f), Screen.Y * 0.22f / FMath::Max(FMath::Abs(Dir.Y), 0.001f));
		const bool bWindup = T.Kind == FBSMatchThreat::EKind::Windup;
		const float Beat = bWindup && !bReduceMotion ? 1.f + 0.18f * FMath::Abs(FMath::Sin(Clock * 9.f)) : 1.f;
		const float K = S * Beat * (T.Kind == FBSMatchThreat::EKind::Boss ? 1.5f : (bNow ? 1.2f : 0.85f));
		const FVector2f At = Screen * 0.5f + Dir * Reach;
		if (A > 0.05f) { Spots.Add(FVector2D(At.X, At.Y)); }
		const TArray<FVector2f> Head = {At + Dir * 16.f * K, At - Dir * 9.f * K + Side * 13.f * K, At - Dir * 9.f * K - Side * 13.f * K};
		TArray<FVector2f> Rim = Head;
		Rim.Add(Head[0]);
		Lines(Out, Layer, Geo, Rim, 5.f * S, WithAlpha(Palette::Ink, 0.75f * A));
		const FLinearColor Tone = WithAlpha(T.Kind == FBSMatchThreat::EKind::Shot ? Danger(Shot) : Danger(Palette::HpLow), A);
		ConvexFill(Out, Layer + 1, Geo, Head, {Tone, Tone, Tone});
		if (bWindup)
		{
			// Coup imminent : barre blanche derrière la pointe, lisible sans la couleur
			Lines(Out, Layer + 1, Geo, {At - Dir * 16.f * K + Side * 13.f * K, At - Dir * 16.f * K - Side * 13.f * K}, 3.f * S, WithAlpha(FLinearColor::White, A));
		}
	}
	BSHudGuides::NoteThreats(GetOwningPlayer(), Spots);
	return Layer + 2;
}

int32 UBSMatchHudWidget::PaintBossShow(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const FVector2f Screen(Geo.GetLocalSize());
	if (Show.Bands > 0.001f)
	{
		const float Tall = Show.BandPx * S * (bReduceMotion ? 1.f : BSHudMath::EaseOut(Show.Bands));
		const FLinearColor Black(0.f, 0.f, 0.f, 0.92f * (bReduceMotion ? Show.Bands : 1.f));
		Box(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Screen.X, Tall), Black);
		Box(Out, Layer, Geo, FVector2f(0.f, Screen.Y - Tall), FVector2f(Screen.X, Tall), Black);
	}
	constexpr float FlashS = 0.45f;
	const float Flash = Show.FlashAlpha * FMath::Square(FMath::Clamp(1.f - Show.FlashAge / FlashS, 0.f, 1.f)) * (bPhotosensitive ? 0.2f : 1.f);
	if (Flash > 0.005f)
	{
		Box(Out, Layer + 1, Geo, FVector2f(0.f, 0.f), Screen, WithAlpha(FMath::Lerp(Show.Accent, FLinearColor::White, 0.55f), Flash));
	}
	if (Show.CardAge < Show.CardS && Boss.IsValid() && !Boss->IsDead())
	{
		// Épithète, nom, filet à la couleur du boss ; sous la barre de vie, pour garder le boss visible
		const float A = MatchToastAlpha(Show.CardAge, Show.CardS) * HudOpacity * Fade.Alpha() * ShownK;
		const float In = BSHudMath::EaseOut(FMath::Clamp(Show.CardAge / 0.35f, 0.f, 1.f));
		const float Cx = Screen.X * 0.5f;
		const FSlateFontInfo SmallF = Readable(BodyFont, Show.EpithetPx, S, BasePx);
		const FSlateFontInfo BigF = Readable(TitleFont, Show.NamePx, S, BasePx);
		const FVector2f Small = Measure(MatchText(BossEpithet), SmallF);
		const FVector2f Big = Measure(MatchText(BossName), BigF);
		const float Top = Tuning.BannerBossTopPx * S;
		const float Wide = FMath::Max(Big.X, Small.X) + 420.f * S;
		const FLinearColor Ink = WithAlpha(Palette::Ink, 0.72f * A);
		const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
		Gradient(Out, Layer + 2, Geo, FVector2f(Cx - Wide * 0.5f, Top - 12.f * S), FVector2f(Wide, Small.Y + Big.Y + 34.f * S), true, {{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
		TextCentered(Out, Layer + 3, Geo, Cx, Top, MatchText(BossEpithet), SmallF, WithAlpha(Palette::Copper, A), 2.f * S);
		TextCenteredScaled(Out, Layer + 3, Geo, Cx, Top + Small.Y, MatchText(BossName), BigF, WithAlpha(Palette::Ivory, A), bReduceMotion ? 1.f : FMath::Lerp(1.18f, 1.f, In), 4.f * S);
		FadedRule(Out, Layer + 3, Geo, FVector2f(Cx, Top + Small.Y + Big.Y + 10.f * S), (bReduceMotion ? 1.f : In) * Wide * 0.8f, FMath::Max(2.f * S, 1.f), WithAlpha(Show.Accent, A));
	}
	return Layer + 5;
}

int32 UBSMatchHudWidget::PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	using namespace BSHudPaint;
	FBSRunHudVitals V = FBSRunHudVitals::From(Health, MatchTint(Palette::HpMid), MatchTint(Danger(Palette::HpLow)));
	V.Heat = Reading.Beat().Heat;
	V.HeatMax = Reading.Beat().HeatMax;
	if (const ABSMatchDirector* D = Director(); D && D->IsRunning() && D->GetRun().GetState().IsSolo())
	{
		// À plusieurs, relèves et retours n'en consomment pas
		V.Lives = D->GetRun().GetState().GetConfig().SoloRespawns;
		V.LivesLeft = D->GetRun().GetState().RespawnsLeft();
	}
	const FBSComfort Comfort = BSComfort::Get();
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, Pictures);
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, Reading.Gauges, [&](IBSMenuCanvas& C)
	{
		BSRunHudGauges::PaintVitals(C, GaugeLayout(), V, HudAlpha() * CalmAlpha(), HudScale);
	});
	return Canvas.LastLayer();
}

int32 UBSMatchHudWidget::PaintSlots(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
{
	if (SkillsK <= 0.005f) { return Layer; } // à terre, rien ne cache le corps
	const ABSMatchDirector* Match = Director();
	const bool bDown = Match && Match->IsHeroDown();
	TArray<FBSRunHudSlot> Row;
	for (int32 i = 0; i < SlotCount; ++i)
	{
		const FSlot& Cell = Slots[i];
		FBSRunHudSlot S;
		S.Icon = SlotIcons[i];
		S.Name = Cell.Name;
		S.Key = Cell.Key;
		S.bShown = Cell.bShown;
		S.bGauge = Cell.bGauge;
		S.Ready = Cell.Ready;
		S.Seconds = !Cell.bGauge && Cell.Clock.Left() > Tuning.AbilitySecondsMin ? Cell.Clock.Left() : -1.f;
		S.Flash = BSHudMath::FlashAlpha(Cell.SinceReady, Tuning.ReadyFlash);
		if (i == 1 && !bDown)
		{
			S.Again = Again;
			S.AgainS = AgainS;
			S.AgainShare = AgainShare;
		}
		Row.Add(S);
	}
	const FBSComfort Comfort = BSComfort::Get();
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, Pictures);
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, Reading.Board, [&](IBSMenuCanvas& C)
	{
		BSRunHudGauges::PaintSlots(C, GaugeLayout(), Row, Crescents, HudAlpha() * CalmAlpha() * FMath::Sin(SkillsK * UE_HALF_PI), HudScale);
	});
	return Canvas.LastLayer();
}

int32 UBSMatchHudWidget::PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, float& OutBottom) const
{
	using namespace BSHudPaint;
	float A = HudAlpha() * Reading.Aside();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const FBSMatchState& State = D.GetRun().GetState();

	// Temps de partie et série, en haut à droite
	const FSlateFontInfo ClockF = Readable(NumberFont, 24.f, S, BasePx);
	const FBSWaveFlow& Flow = D.GetRun().GetFlow();
	const FString Special = Flow.GetWaveName(D.GetRun().GetRift().GetConfig().WaveLabel);
	const FString Remain = BSMatchPlay::WaveLeftText(Flow.GetWaveLeft());
	const bool bBossUp = BossBar.IsRevealed() && Boss.IsValid();
	// La barre d'un boss prend la place de la ligne de vague : ce que la vague dit encore passe devant l'horloge
	FString Clocked = BSMatchPlay::ClockText(State.Clock());
	if (bBossUp && !Remain.IsEmpty()) { Clocked = Remain + TEXT("   ·   ") + Clocked; }
	if (bBossUp && !Special.IsEmpty()) { Clocked = Special + TEXT("   ·   ") + Clocked; }
	const FText Time = MatchText(Clocked);
	const float Right = Screen.X - 40.f * S;
	Text(Out, Layer, Geo, FVector2f(Right - Measure(Time, ClockF).X, 28.f * S), Time, ClockF, WithAlpha(Palette::Ivory, 0.9f * A));
	if (!D.GetHudStall()) { BSHudGuides::PaintStreak(Geo, Out, Layer, State.GetStreak(), State.StreakLeft(), GuideStyle(S)); } // l'étal prend la place de la série

	if (bBossUp)
	{
		// Se remplit sous les yeux du joueur, pendant que le reste du HUD est encore effacé
		const float BarA = Fade.Alpha() * HudOpacity * ShownK;
		const FSlateFontInfo NameF = Readable(TitleFont, 30.f, S, BasePx);
		const FVector2f NameSize = TextCentered(Out, Layer, Geo, Cx, 6.f * S, MatchText(BossName), NameF, WithAlpha(FLinearColor(FColor(255, 217, 153)), BarA), 2.f * S);
		const float W = Tuning.BossBarWidthPx * S;
		const float H = Tuning.BossBarHeightPx * S;
		const float X0 = Cx - W * 0.5f;
		const float Y0 = 6.f * S + NameSize.Y + 6.f * S;
		const float Inset = 3.f * S;
		const float InnerW = W - 2.f * Inset;
		const auto Flat = [](const TArray<FVector2f>& Poly, const FLinearColor& C)
		{
			TArray<FLinearColor> Cols;
			Cols.Init(C, Poly.Num());
			return Cols;
		};
		const TArray<FVector2f> Outer = BossShape(X0, Y0, W, H, 0.f);
		const TArray<FVector2f> Inner = BossShape(X0, Y0, W, H, Inset);
		ConvexFill(Out, Layer, Geo, Outer, Flat(Outer, WithAlpha(Palette::BossBack, BarA)));
		if (BossBar.TrailRatio() > BossBar.Shown() + 0.0005f)
		{
			const TArray<FVector2f> Trail = ClipX(Inner, X0 + Inset + InnerW * BossBar.Shown(), X0 + Inset + InnerW * BossBar.TrailRatio());
			ConvexFill(Out, Layer + 1, Geo, Trail, Flat(Trail, WithAlpha(Palette::BossTrail, 0.9f * BarA)));
		}
		if (InnerW * BossBar.Shown() > 0.5f)
		{
			const TArray<FVector2f> Life = ClipX(Inner, X0 + Inset, X0 + Inset + InnerW * BossBar.Shown());
			TArray<FLinearColor> Cols;
			for (const FVector2f& P : Life)
			{
				Cols.Add(WithAlpha(FMath::Lerp(Palette::BossFillTop, Palette::BossFill, FMath::Clamp((P.Y - Y0) / H * 1.6f, 0.f, 1.f)), BarA));
			}
			ConvexFill(Out, Layer + 2, Geo, Life, Cols);
			if (BossBar.HitFlash() > 0.f) { ConvexFill(Out, Layer + 3, Geo, Life, Flat(Life, FLinearColor(1.f, 1.f, 1.f, 0.35f * BossBar.HitFlash() * BarA))); }
		}
		TArray<FVector2f> Rim = Outer;
		Rim.Add(Outer[0]);
		Lines(Out, Layer + 4, Geo, Rim, FMath::Max(1.5f * S, 1.f), WithAlpha(Palette::BossFrame, BarA));
		BossGuard(Out, Layer + 4, Geo, X0, Y0, W, H, Inset, S, BossBar, Tuning.BossGuardHatchPx, BarA);
		for (int32 i = 0; i < BossBar.Anchors().Num(); ++i)
		{
			const FVector2f At(X0 + Inset + InnerW * BossBar.Anchors()[i], Y0 + H * 0.5f);
			const bool bCrossed = i < BossBar.Phase() - 1;
			const FVector2f Notch(3.f * S, H + 8.f * S);
			Box(Out, Layer + 5, Geo, At - Notch * 0.5f, Notch, WithAlpha(bCrossed ? Palette::BossBack : Palette::BossTrail, BarA));
			if (BossBar.MarkerBurst(i) > 0.f)
			{
				const float Burst = BossBar.MarkerBurst(i);
				const FVector2f Wide(FMath::Lerp(10.f, 3.f, Burst) * S, H + FMath::Lerp(46.f, 8.f, Burst) * S);
				Box(Out, Layer + 6, Geo, At - Wide * 0.5f, Wide, WithAlpha(Palette::BossTrail, Burst * BarA));
			}
		}
		BossGuardLabel(Out, Layer + 7, Geo, X0, Y0, W, H, S, BossBar, Readable(TitleFont, 15.f, S, BasePx), BarA);
		OutBottom = Y0 + H + (BossBar.IsStunned() ? 58.f : 34.f) * S;
		return Boss->IsDead() ? Layer + 9 : PaintStagger(Geo, Out, Layer + 9, S, Y0 + H + 10.f * S);
	}

	FString Line;
	const FBSWaveLine& L = Wave.Line();
	const FString Seconds = L.Seconds >= 0 ? FString::Printf(TEXT(" dans %d s"), L.Seconds) : FString();
	switch (L.Kind)
	{
	case EBSWaveLineKind::Prepare: Line = L.Seconds >= 0 ? FString::Printf(TEXT("Prépare-toi : %d"), L.Seconds) : FString(TEXT("Prépare-toi")); break;
	case EBSWaveLineKind::Wave: Line = BSMatchPlay::WaveText(L.Wave, L.Total, Special); break;
	case EBSWaveLineKind::BreakNext:
	case EBSWaveLineKind::BreakFinal: Line = (D.GetRun().GetFlow().IsBossNext() ? TEXT("Boss") : TEXT("Vague suivante")) + Seconds; break;
	default: return Layer;
	}
	bool bUrgent = false;
	const FString Event = D.GetEventLine(bUrgent);
	float Share = 0.f;
	bool bNear = false;
	const bool bEscort = D.GetEscort(Share, bNear);
	A = HudAlpha() * Reading.Goal(L.Seconds > 0 || !Event.IsEmpty() || bEscort);
	const FSlateFontInfo LineF = Readable(TitleFont, 30.f, S, BasePx);
	const FVector2f LineSize = TextCentered(Out, Layer, Geo, Cx, 24.f * S, MatchText(Line), LineF,
		WithAlpha(FMath::Lerp(Palette::Ivory, FLinearColor::White, Wave.LineFlash()), A), 2.f * S);
	FadedRule(Out, Layer, Geo, FVector2f(Cx, 24.f * S + LineSize.Y + 4.f * S), 260.f * S, FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.6f * A));
	float Under = 24.f * S + LineSize.Y + 10.f * S;
	if (L.Kind == EBSWaveLineKind::Wave)
	{
		FString Counts = FString::FromInt(D.GetAliveEnemies()) + FString(D.GetAliveEnemies() > 1 ? TEXT(" ennemis") : TEXT(" ennemi"));
		if (!Remain.IsEmpty()) { Counts += FString(TEXT("  ·  ")) + Remain; }
		const FText Left = MatchText(Counts);
		TextCentered(Out, Layer, Geo, Cx, Under, Left, Readable(BodyFont, 18.f, S, BasePx), WithAlpha(Palette::TextDim, A));
		Under += Row(28.f) * S;
	}
	if (L.Kind == EBSWaveLineKind::BreakNext) { Under += BSHudGuides::PaintComing(Geo, Out, Layer, Under, D.GetRun().GetFlow().GetNewcomers(), A, GuideStyle(S)); }
	if (!Event.IsEmpty()) { Under += BSHudGuides::PaintEvent(Geo, Out, Layer, Under, Event, bUrgent, GuideStyle(S)); }
	OutBottom = Under;
	if (bEscort)
	{
		// Trajet du convoi : la jauge monte tant que le joueur reste près, sinon le HUD le rappelle
		const float Wide = 260.f * S;
		const FLinearColor Tone = bNear ? Palette::Gold : Palette::TextDim;
		Box(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f - 2.f * S, Under - 2.f * S), FVector2f(Wide + 4.f * S, 10.f * S), WithAlpha(Palette::Ink, 0.78f * A));
		Box(Out, Layer + 1, Geo, FVector2f(Cx - Wide * 0.5f, Under), FVector2f(Wide * Share, 6.f * S), WithAlpha(Tone, A));
		OutBottom = Under + 12.f * S + Row(30.f) * S;
		const FString Words = bNear ? FString::Printf(TEXT("Escorte : %d %%"), FMath::FloorToInt(Share * 100.f)) : FString(TEXT("Convoi arrêté : reste près de lui pour l'escorter"));
		TextCentered(Out, Layer + 1, Geo, Cx, Under + 12.f * S, MatchText(Words), Readable(BodyFont, 18.f, S, BasePx), WithAlpha(bNear ? Palette::Ivory : Palette::TextDim, A), 2.f * S);
	}
	return Layer + 2;
}

void UBSMatchHudWidget::Band(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FString& Title,
	const FString& Sub, const FLinearColor& Color, float Alpha, float Scale) const
{
	using namespace BSHudPaint;
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const FSlateFontInfo TitleF = Readable(TitleFont, FMath::Clamp(Tuning.BannerTitlePx, MatchBandTitleMinPx, MatchBandTitleMaxPx), S, BasePx);
	const FSlateFontInfo SubF = Readable(BodyFont, Tuning.BannerSubPx, S, BasePx);
	const FVector2f TitleSize = Measure(MatchText(Title), TitleF);
	const FVector2f SubSize = Sub.IsEmpty() ? FVector2f(0.f, 0.f) : Measure(MatchText(Sub), SubF);
	const float Pad = Tuning.BannerPadPx * 0.5f * S;
	const float High = TitleSize.Y + (Sub.IsEmpty() ? 0.f : SubSize.Y + 4.f * S) + 2.f * Pad;
	const float Wide = FMath::Max(FMath::Max(TitleSize.X, SubSize.X) + 420.f * S, 760.f * S);
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.85f * Alpha);
	const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
	Gradient(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f, Top), FVector2f(Wide, High), true, {{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top), Wide * 0.8f, FMath::Max(1.f, S), WithAlpha(Color, 0.75f * Alpha));
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top + High), Wide * 0.8f, FMath::Max(1.f, S), WithAlpha(Color, 0.75f * Alpha));
	TextCenteredScaled(Out, Layer + 2, Geo, Cx, Top + Pad, MatchText(Title), TitleF, WithAlpha(Color, Alpha), Scale, 3.f * S);
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Pad + TitleSize.Y + 4.f * S, MatchText(Sub), SubF, WithAlpha(Palette::Ivory, 0.9f * Alpha));
	}
}

int32 UBSMatchHudWidget::PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, float Above) const
{
	// Une seule annonce à la fois, la plus importante (FBSRunHudNewsQueue) ; en plein combat elle tient sur une ligne
	const bool bFight = D.GetAliveEnemies() > 0 || (Boss.IsValid() && !bBarClosed);
	return Reading.PaintNews(Out, Layer, Geo, FMath::Max(Above + 12.f * S, bFight ? 0.f : (Tuning.BannerTopPx + 30.f) * S), bFight, HudScale, HudAlpha(), bReduceMotion);
}

int32 UBSMatchHudWidget::PaintGains(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const double Now = GetWorld()->GetTimeSeconds();
	const FSlateFontInfo F = Readable(BodyFont, 20.f, S, BasePx);
	float Y = Geo.GetLocalSize().Y + (Tuning.VitalsTopPx - 130.f) * S; // au-dessus du repère des offres
	int32 Shown = 0;
	for (int32 i = D.GetToasts().Num() - 1; i >= 0 && Shown < 4; --i)
	{
		const FBSMatchToast& T = D.GetToasts()[i];
		if (T.bBig || Now - T.At >= MatchSmallToastS)
		{
			continue;
		}
		const float A = MatchToastAlpha(Now - T.At, MatchSmallToastS) * HudAlpha();
		const FText Title = MatchText(T.Title);
		const float X = Tuning.VitalsLeftPx * S;
		Text(Out, Layer, Geo, FVector2f(X, Y), Title, F, WithAlpha(T.Color, A));
		if (!T.Sub.IsEmpty())
		{
			Text(Out, Layer, Geo, FVector2f(X + Measure(Title, F).X + 14.f * S, Y), MatchText(T.Sub), F, WithAlpha(Palette::Ivory, 0.85f * A));
		}
		Y -= Row(30.f) * S;
		++Shown;
	}
	return Layer + 1;
}

int32 UBSMatchHudWidget::PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Px, const ABSMatchDirector& D,
	const FBSMerchantStall& Stall) const
{
	using namespace BSHudPaint;
	// Étal : une ligne par article, à droite, pour garder le héros et l'arène dégagés
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	// Texte agrandi : tout l'étal grandit d'un bloc, jusqu'à remplir la hauteur de l'écran
	const float Bulk = 98.f + static_cast<float>(Stall.Entries.Num()) * 208.f;
	const float S = Px * FMath::Clamp(FMath::Min(BSComfort::Get().TextScale, Screen.Y / Px * 0.86f / FMath::Max(Bulk, 1.f)), 1.f, 1.5f);
	const float W = 420.f * S;
	const float Gap = 12.f * S;
	const float H = 196.f * S;
	const float X = Screen.X - W - 40.f * S;
	const float HeadH = 98.f * S;
	const float Total = HeadH + static_cast<float>(Stall.Entries.Num()) * (H + Gap);
	float Y = FMath::Clamp(Screen.Y * 0.8f - Total, 72.f * S, FMath::Max(Screen.Y * 0.2f, 72.f * S));
	const FSlateFontInfo HeadF = ReadableFixed(TitleFont, 30.f, S, BasePx);
	const FSlateFontInfo LineF = ReadableFixed(BodyFont, 18.f, S, BasePx);
	const FSlateFontInfo KeyF = ReadableFixed(NumberFont, 20.f, S, BasePx);
	int32 Level = 0;
	int32 Gold = 0;
	float XpShare = 0.f;
	D.GetProgress(Level, Gold, XpShare);
	Gradient(Out, Layer, Geo, FVector2f(X - 40.f * S, Y - 10.f * S), FVector2f(W + 80.f * S, HeadH), true,
		{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.15f, WithAlpha(Palette::Ink, 0.7f * A)}, {0.85f, WithAlpha(Palette::Ink, 0.7f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
	Text(Out, Layer + 2, Geo, FVector2f(X, Y - 6.f * S), MatchText(TEXT("Marchand Louche")), HeadF, WithAlpha(Palette::Ivory, A));
	const FBSMerchantEntry* Front = Stall.Entries.FindByPredicate([](const FBSMerchantEntry& E) { return !E.bSold; });
	const FString Patter = Front ? FString(TEXT("« ")) + Front->Pitch + TEXT(" »") : FString(TEXT("« Plus rien à vendre. »"));
	WrappedCentered(Out, Layer + 2, Geo, X + W * 0.5f, Y + 34.f * S, W, Patter, LineF, WithAlpha(Palette::TextDim, A), 1.1f, 2);
	Y += HeadH;
	const ABSMatchPlayerController* Buyer = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	for (int32 i = 0; i < Stall.Entries.Num(); ++i)
	{
		const FBSMerchantEntry& E = Stall.Entries[i];
		const int32 Short = E.Price - Gold;
		const bool bCan = !E.bSold && Short <= 0;
		const float Dim = E.bSold ? 0.4f : 1.f;
		const FLinearColor Tone = WithAlpha(MatchRarityColor(E.Item.Rarity), Dim * A);
		Box(Out, Layer, Geo, FVector2f(X, Y), FVector2f(W, H), WithAlpha(Palette::Ink, 0.86f * A));
		Box(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(4.f * S, H), Tone);
		Frame(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(W, H), FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.3f * A));
		const float Mid = X + W * 0.5f;
		const float Room = W - 28.f * S;
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 8.f * S, Room, E.Item.Name, ReadableFixed(TitleFont, 25.f, S, BasePx), Tone, 1.1f, 1);
		// Rareté et remise en mots : jamais la couleur seule
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 39.f * S, Room, BSMerchantWords::RarityAndDiscount(E.Item.Rarity, E.Discount), LineF, Tone, 1.1f, 1);
		// Ce que l'objet fait, puis son prix caché, annoncé avant l'achat ; violet de la Faille, le rouge reste aux coups
		const bool bCursed = !E.Curse.IsEmpty();
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 64.f * S, Room, E.Item.Description, LineF, WithAlpha(Palette::Ivory, 0.9f * Dim * A), 1.1f, bCursed ? 2 : 3);
		if (bCursed) { WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 114.f * S, Room, FString(TEXT("Maudit : ")) + E.Curse, LineF, WithAlpha(MatchCurse, Dim * A), 1.1f, 1); }
		FString Price = TEXT("Vendu");
		if (!E.bSold)
		{
			Price = FString::FromInt(E.Price) + TEXT(" or");
			if (!bCan) { Price += FString(TEXT("  ·  il manque ")) + FString::FromInt(Short); }
		}
		Text(Out, Layer + 2, Geo, FVector2f(X + 16.f * S, Y + H - 34.f * S), MatchText(Price), KeyF, WithAlpha(bCan ? Palette::Gold : Palette::TextDim, Dim * A));
		if (bCan)
		{
			const FString KeyName = Buyer != nullptr ? Buyer->KeyOfBuy(i) : FString();
			const float KeyH = 32.f * S;
			BSHudPaint::Key(Out, Layer + 2, Geo, X + W - 14.f * S - KeyWidth(Out, Geo, KeyName, KeyH), Y + H - 22.f * S, KeyName, KeyH, A);
		}
		Y += H + Gap;
	}
	return Layer + 8;
}

int32 UBSMatchHudWidget::PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const FSlateFontInfo F = Readable(BodyFont, 22.f, S, BasePx);
	if (const FBSMerchantStall* Stall = D.GetHudStall())
	{
		return PaintStall(Geo, Out, Layer, S, D, *Stall);
	}
	const FString Prompt = D.GetPrompt();
	if (Prompt.IsEmpty())
	{
		return Layer;
	}
	const float Y = Screen.Y * 0.64f;
	if (!D.DoesPromptAct())
	{
		// Rien à presser : l'information seule, sans touche
		TextCentered(Out, Layer, Geo, Cx, Y, MatchText(Prompt), F, WithAlpha(Palette::TextDim, A), 2.f * S);
		return Layer + 1;
	}
	return BSHudPaint::Prompt(Out, Layer, Geo, Cx, Y, KeyLabel(TEXT("interact")), Prompt, F, S, A);
}

int32 UBSMatchHudWidget::PaintEnd(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const float A = BSHudMath::EaseOut(FMath::Clamp((EndAge - MatchEndDelayS) / 0.7f, 0.f, 1.f));
	if (A <= 0.f)
	{
		return Layer;
	}
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const FBSMatchState& State = D.GetRun().GetState();
	const bool bWon = D.IsVictory();
	const FLinearColor Tone = bWon ? Palette::Gold : Danger(Palette::HpLow);
	Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), Screen, false, {{0.f, WithAlpha(Palette::Ink, 0.55f * A)}, {0.5f, WithAlpha(Palette::Ink, 0.9f * A)}, {1.f, WithAlpha(Palette::Ink, 0.65f * A)}});
	float Y = Screen.Y * 0.07f;
	const FText Word = MatchText(bWon ? TEXT("VICTOIRE") : TEXT("DÉFAITE"));
	const FSlateFontInfo WordF = Readable(TitleFont, 96.f, S, BasePx);
	const FVector2f Title = Measure(Word, WordF);
	TextCenteredScaled(Out, Layer + 1, Geo, Cx, Y, Word, WordF, WithAlpha(Tone, A), bReduceMotion ? 1.f : FMath::Lerp(1.35f, 1.f, A), 4.f * S);
	Y += Title.Y;
	if (!bWon)
	{
		Y += TextCentered(Out, Layer + 1, Geo, Cx, Y, MatchText(BSMatchPlay::ReasonText(State.GetReason())), Readable(BodyFont, 26.f, S, BasePx), WithAlpha(Palette::Ivory, A)).Y;
	}
	Y += 22.f * S;
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Y), 720.f * S * A, FMath::Max(1.5f * S, 1.f), WithAlpha(Tone, 0.8f * A));
	Y += 34.f * S;

	struct FRow { FString Name; FString Value; };
	const TArray<FRow> Rows = {
		{TEXT("Temps"), BSMatchPlay::ClockText(State.Clock())},
		{TEXT("Vague atteinte"), FString::Printf(TEXT("%d / %d"), D.GetRun().GetFlow().GetWave(), D.GetRun().GetFlow().GetFinalWave())},
		{TEXT("Boss vaincus"), FString::FromInt(State.GetRunStats().BossesKilled)},
		{TEXT("Éliminations"), FString::FromInt(State.GetKills())},
		{TEXT("Meilleure série"), FString::FromInt(State.GetRunStats().MaxStreak)},
		{TEXT("Dégâts infligés"), FString::FromInt(State.GetDamageDealt())},
	};
	const FSlateFontInfo NameF = Readable(BodyFont, 26.f, S, BasePx);
	const FSlateFontInfo ValueF = Readable(NumberFont, 28.f, S, BasePx);
	const float HalfW = 270.f * S;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		// Les lignes arrivent l'une après l'autre
		const float In = BSHudMath::EaseOut(FMath::Clamp((EndAge - MatchEndDelayS - 0.35f - 0.12f * i) / 0.35f, 0.f, 1.f));
		const FText Value = MatchText(Rows[i].Value);
		Text(Out, Layer + 1, Geo, FVector2f(Cx - HalfW - (bReduceMotion ? 0.f : 18.f * S * (1.f - In)), Y), MatchText(Rows[i].Name), NameF, WithAlpha(Palette::TextDim, In));
		Text(Out, Layer + 1, Geo, FVector2f(Cx + HalfW - Measure(Value, ValueF).X, Y), Value, ValueF, WithAlpha(Palette::Ivory, In));
		Y += Row(46.f) * S;
	}
	return PaintChoice(Geo, Out, Layer + 1, S, Y + 30.f * S, A);
}

int32 UBSMatchHudWidget::PaintStagger(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top) const
{
	using namespace BSHudPaint;
	// Déséquilibre du boss : ivoire qui monte, blanc pendant l'étourdissement, la fenêtre où frapper
	const float A = HudAlpha();
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const float W = Tuning.StaggerWidthPx * S;
	const float H = FMath::Max(Tuning.StaggerHeightPx * S, 3.f);
	const bool bStun = BossBar.IsStunned();
	Box(Out, Layer, Geo, FVector2f(Cx - W * 0.5f, Top), FVector2f(W, H), WithAlpha(Palette::BossBack, 0.9f * A));
	Box(Out, Layer + 1, Geo, FVector2f(Cx - W * 0.5f, Top), FVector2f(W * BossBar.StaggerRatio(), H), WithAlpha(bStun ? FLinearColor::White : Palette::BossTrail, A));
	Frame(Out, Layer + 2, Geo, FVector2f(Cx - W * 0.5f, Top), FVector2f(W, H), FMath::Max(1.f, S), WithAlpha(Palette::BossFrame, 0.7f * A));
	if (bStun)
	{
		TextCentered(Out, Layer + 3, Geo, Cx, Top + H + 4.f * S, MatchText(TEXT("ÉTOURDI")), Readable(TitleFont, 22.f, S, BasePx), WithAlpha(FLinearColor::White, A), 2.f * S);
	}
	return Layer + 4;
}

int32 UBSMatchHudWidget::PaintHurt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	constexpr float LifeS = 0.9f;
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (HurtAge >= LifeS || !Pawn)
	{
		return Layer;
	}
	const FVector To = HurtFrom - Pawn->GetActorLocation();
	if (To.Size2D() < 1.0)
	{
		return Layer;
	}
	// Arc rouge du côté du coup, relatif au regard : 0 = devant, à droite dans le sens des aiguilles
	const float Turn = FMath::DegreesToRadians(FRotator::NormalizeAxis(To.Rotation().Yaw - PC->GetControlRotation().Yaw));
	const FVector2f Mid = FVector2f(Geo.GetLocalSize()) * 0.5f;
	const float A = FMath::Square(1.f - HurtAge / LifeS) * HudAlpha();
	TArray<FVector2f> Arc;
	constexpr int32 Parts = 14;
	for (int32 i = 0; i <= Parts; ++i)
	{
		const float At = Turn + FMath::DegreesToRadians(FMath::Lerp(-24.f, 24.f, static_cast<float>(i) / static_cast<float>(Parts)));
		Arc.Add(Mid + FVector2f(FMath::Sin(At), -FMath::Cos(At)) * 210.f * S);
	}
	Lines(Out, Layer, Geo, Arc, 9.f * S, WithAlpha(Palette::Ink, 0.5f * A));
	Lines(Out, Layer + 1, Geo, Arc, 5.f * S, WithAlpha(Danger(Palette::HpLow), A));
	return Layer + 2;
}

int32 UBSMatchHudWidget::PaintDown(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	if (!D.IsHeroDown())
	{
		return Layer;
	}
	const FBSMatchState& State = D.GetRun().GetState();
	const bool bSolo = State.IsSolo();
	const float Revive = bSolo ? 0.f : State.ReviveRatio(1);
	const float Top = Geo.GetLocalSize().Y * 0.42f;
	Band(Geo, Out, Layer, S, Top, TEXT("K.O."), BSMatchPlay::DownText(State.SecondsToRespawn(1), bSolo, State.RespawnsLeft(), D.TeamSize() - 1, Revive),
		Revive > 0.f ? Palette::HpHigh : Danger(Palette::HpLow), HudAlpha(), 1.f);
	BSHudGuides::PaintLesson(Geo, Out, Layer + 3, Top + (Revive > 0.f ? 200.f : 164.f) * S, BSBestiaryLines::Fell(D.GetStriker()), GuideStyle(S));
	if (Revive > 0.f)
	{
		// Relève en cours : la jauge se lit plus vite que le chiffre (même dessin que chez un invité)
		const float W = 360.f * S;
		const FVector2f At(Geo.GetLocalSize().X * 0.5f - W * 0.5f, Top + 176.f * S);
		Box(Out, Layer + 3, Geo, At, FVector2f(W, 8.f * S), WithAlpha(Palette::Ink, 0.85f * HudAlpha()));
		Box(Out, Layer + 4, Geo, At, FVector2f(W * FMath::Clamp(Revive, 0.f, 1.f), 8.f * S), WithAlpha(Palette::HpHigh, HudAlpha()));
		return Layer + 5;
	}
	return Layer + 3;
}

int32 UBSMatchHudWidget::PaintChoice(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, float A) const
{
	using namespace BSHudPaint;
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return Layer;
	}
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const FSlateFontInfo LabelF = Readable(BodyFont, 20.f, S, BasePx);
	const FSlateFontInfo HeroF = Readable(TitleFont, 52.f, S, BasePx);
	const FSlateFontInfo BossF = Readable(TitleFont, 34.f, S, BasePx);
	float Y = Top;
	const auto Entry = [&](const TCHAR* Label, const FString& Name, const FSlateFontInfo& Font, bool bUpright)
	{
		TextCentered(Out, Layer, Geo, Cx, Y, MatchText(Label), LabelF, WithAlpha(Palette::TextDim, A));
		Y += Row(28.f) * S;
		const FVector2f Size = TextCentered(Out, Layer, Geo, Cx, Y, MatchText(Name), Font, WithAlpha(Palette::Ivory, A), 2.f * S);
		const float Mid = Y + Size.Y * 0.55f;
		const float Arm = 9.f * S;
		for (const float Side : {-1.f, 1.f})
		{
			// Chevrons : gauche et droite pour le héros, haut et bas pour le boss
			const float X = Cx + Side * 260.f * S;
			const TArray<FVector2f> Tip = bUpright
				? TArray<FVector2f>{FVector2f(X - Arm, Mid - Side * Arm * 0.5f), FVector2f(X, Mid + Side * Arm * 0.5f), FVector2f(X + Arm, Mid - Side * Arm * 0.5f)}
				: TArray<FVector2f>{FVector2f(X - Side * Arm * 0.5f, Mid - Arm), FVector2f(X + Side * Arm * 0.5f, Mid), FVector2f(X - Side * Arm * 0.5f, Mid + Arm)};
			Lines(Out, Layer, Geo, Tip, 2.5f * S, WithAlpha(Palette::Steel, A));
		}
		Y += Size.Y + 14.f * S;
	};
	if (!PC->IsHalted())
	{
		Entry(TEXT("Héros"), BSMatchPlay::HeroName(PC->GetChosenHero()), HeroF, false);
		Entry(TEXT("Boss final"), BSMatchPlay::BossLabel(PC->GetChosenBoss()), BossF, true);
		if (!PC->GetChosenArena().IsEmpty())
		{
			BSHudPaint::KeyLine(Out, Layer, Geo, Cx, Y, {{OnPad() ? TEXT("LB") : TEXT("Tab"), TEXT("Arène")}}, LabelF, S, A);
			Y += Row(36.f) * S;
			Y += TextCentered(Out, Layer, Geo, Cx, Y, MatchText(BSMatchPlay::ArenaName(PC->GetChosenArena())), BossF, WithAlpha(Palette::Ivory, A), 2.f * S).Y + 10.f * S;
		}
	}
	const bool bPad = OnPad();
	const auto Pick = [bPad](const TCHAR* Pad, const TCHAR* Board) { return FString(bPad ? Pad : Board); };
	const FString Go = Pick(TEXT("Start"), TEXT("Entrée"));
	const FString Leave = Pick(TEXT("Vue"), TEXT("Retour arrière"));
	TArray<BSHudPaint::FKeyWord> Keys;
	if (PC->GetPendingConfirm() == ABSMatchPlayerController::EConfirm::Quit) { Keys = {{Leave, TEXT("encore une fois pour quitter le jeu")}}; }
	else if (PC->GetPendingConfirm() == ABSMatchPlayerController::EConfirm::NewGame) { Keys = {{Pick(TEXT("Croix ↑"), TEXT("Entrée")), TEXT("encore une fois pour abandonner cette partie")}}; }
	else if (PC->IsAtStart()) { Keys = {{Go, TEXT("jouer")}, {Leave, TEXT("quitter")}}; }
	else if (PC->IsHalted()) { Keys = {{Pick(TEXT("Start"), TEXT("Échap")), TEXT("reprendre")}, {Pick(TEXT("Croix ↑"), TEXT("Entrée")), TEXT("nouvelle partie")}, {Leave, TEXT("quitter")}}; }
	else { Keys = {{Go, TEXT("rejouer")}, {Leave, TEXT("quitter")}}; }
	const float Pulse = bReduceMotion ? 1.f : 0.75f + 0.25f * FMath::Sin(Clock * 3.f);
	return BSHudPaint::KeyLine(Out, Layer, Geo, Cx, Y + 14.f * S, Keys, Readable(NumberFont, 22.f, S, BasePx), S, A * Pulse);
}

int32 UBSMatchHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace BSHudPaint;
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const ABSMatchDirector* D = Director();
	BasePx = Scale1080(AllottedGeometry);
	const float S = BasePx;
	BSKeyGlyph::SetPadShown(OnPad());
	if (bMenuOver)
	{
		return Layer;
	}
	if (D && !D->GetFailure().IsEmpty())
	{
		TextCentered(OutDrawElements, Layer, AllottedGeometry, AllottedGeometry.GetLocalSize().X * 0.5f, 200.f * S,
			MatchText(FString(TEXT("La partie n'a pas pu démarrer : ")) + D->GetFailure()), Readable(BodyFont, 24.f, S, BasePx), Danger(Palette::HpLow));
		if (ABSMatchGameMode::MenusInCharge(this))
		{
			return KeyLine(OutDrawElements, Layer, AllottedGeometry, AllottedGeometry.GetLocalSize().X * 0.5f, 260.f * S,
				{{OnPad() ? TEXT("Start") : TEXT("Échap"), TEXT("menu")}}, Readable(NumberFont, 22.f, S, BasePx), S, 1.f);
		}
		return PaintChoice(AllottedGeometry, OutDrawElements, Layer + 1, S, 300.f * S, 1.f);
	}
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	if (PC && (PC->IsAtStart() || PC->IsHalted()))
	{
		const FVector2f Screen(AllottedGeometry.GetLocalSize());
		Gradient(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.f, 0.f), Screen, true,
			{{0.f, WithAlpha(Palette::Ink, 0.45f)}, {0.35f, WithAlpha(Palette::Ink, 0.86f)}, {0.65f, WithAlpha(Palette::Ink, 0.86f)}, {1.f, WithAlpha(Palette::Ink, 0.45f)}});
		const FVector2f Title = TextCentered(OutDrawElements, Layer + 1, AllottedGeometry, Screen.X * 0.5f, Screen.Y * 0.2f,
			MatchText(PC->IsAtStart() ? TEXT("BEST SLAYER") : TEXT("PAUSE")), Readable(TitleFont, 84.f, S, BasePx), Palette::Ivory, 4.f * S);
		const float Rule = Screen.Y * 0.2f + Title.Y + 18.f * S;
		FadedRule(OutDrawElements, Layer + 1, AllottedGeometry, FVector2f(Screen.X * 0.5f, Rule), 640.f * S, FMath::Max(1.5f * S, 1.f), WithAlpha(Palette::Steel, 0.8f));
		return PaintChoice(AllottedGeometry, OutDrawElements, Layer + 1, S, Rule + 40.f * S, 1.f);
	}
	if (!D || !D->IsRunning())
	{
		return Layer;
	}
	const bool bStagedEnd = D->IsOver() && ABSMatchGameMode::MenusInCharge(this);
	if (ShownK <= 0.001f && (bStagedEnd || !D->IsOver()))
	{
		return PaintBossShow(AllottedGeometry, OutDrawElements, Layer, S); // éclat du coup de grâce seul : l'écran de fin du jeu prend la suite
	}
	if (D->IsOver() && !bStagedEnd)
	{
		// Bandes noires pendant le dernier coup, puis le bilan
		const FVector2f Screen(AllottedGeometry.GetLocalSize());
		const float Bar = Screen.Y * 0.1f * BSHudMath::EaseOut(FMath::Clamp(EndAge / 0.5f, 0.f, 1.f));
		Box(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(Screen.X, Bar), Palette::Ink);
		Box(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.f, Screen.Y - Bar), FVector2f(Screen.X, Bar), Palette::Ink);
		return PaintEnd(AllottedGeometry, OutDrawElements, Layer + 1, S, *D);
	}
	Layer = PaintEdges(AllottedGeometry, OutDrawElements, Layer);
	const float Px = S * HudScale;
	Layer = PaintBossShow(AllottedGeometry, OutDrawElements, Layer, S);
	Layer = PaintAim(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintThreats(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintGuides(AllottedGeometry, OutDrawElements, Layer, Px, *D);
	Layer = PaintVitals(AllottedGeometry, OutDrawElements, Layer);
	Layer = PaintSlots(AllottedGeometry, OutDrawElements, Layer);
	float TopEnd = 0.f;
	Layer = PaintTop(AllottedGeometry, OutDrawElements, Layer, Px, *D, TopEnd);
	Layer = PaintBanner(AllottedGeometry, OutDrawElements, Layer, Px, *D, TopEnd);
	Layer = PaintGains(AllottedGeometry, OutDrawElements, Layer, Px, *D);
	Layer = PaintHurt(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = Reading.PaintCaptions(OutDrawElements, Layer, AllottedGeometry, GetOwningPlayer(), GaugeLayout(), HudScale, HudAlpha());
	Layer = PaintDown(AllottedGeometry, OutDrawElements, Layer, Px, *D);
	return PaintPrompt(AllottedGeometry, OutDrawElements, Layer, Px, *D);
}
