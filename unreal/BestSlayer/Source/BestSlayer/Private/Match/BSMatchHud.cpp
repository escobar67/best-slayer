#include "Match/BSMatchHud.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/HitResult.h"
#include "Engine/Texture2D.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Styling/SlateBrush.h"
#include "Vfx/BSVfxWorld.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSBossBase.h"
#include "Components/SlateWrapperTypes.h"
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
#include "../UI/BSHudPaint.h"

namespace
{
	/** Durées d'affichage des messages de la partie (s). */
	constexpr double MatchSmallToastS = 2.8;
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

	/** Image du HUD forgé, lue sur le disque comme par le HUD de combat ; nulle si elle manque. */
	TSharedPtr<FSlateBrush> MatchBrush(const FString& File, TArray<TObjectPtr<UTexture2D>>& Kept)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."), TEXT("ui"), TEXT("v3")) / File);
		UTexture2D* Image = !File.IsEmpty() && FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
		if (!Image)
		{
			return nullptr;
		}
		Kept.Add(Image);
		TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Image);
		Brush->ImageSize = FVector2D(128.0, 128.0);
		Brush->DrawAs = ESlateBrushDrawType::Image;
		return Brush;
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
		MatchHud->Setup(GetOfferScreen());
		MatchHud->AddToViewport(10);
	}
}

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

void UBSMatchHudWidget::Setup(UBSOfferScreenWidget* InOffer)
{
	Offer = InOffer;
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
}

void UBSMatchHudWidget::SetShown(bool bShow)
{
	if (bShow && !bShown) { ReadOptions(); } // un menu se ferme : ses réglages ont pu changer
	bShown = bShow;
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
	IconTextures.Reset();
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors);
	const auto Icon = [this, &Json](const FString& Key)
	{
		return MatchBrush(FPaths::GetCleanFilename(Json.TextOr(TEXT("forged_hud.icons.") + Key, FString())), IconTextures);
	};
	CellBack = MatchBrush(TEXT("slot.png"), IconTextures);
	CellRim = MatchBrush(TEXT("bezel.png"), IconTextures);
	SlotIcons[0] = Icon(TEXT("dash"));
	SlotIcons[1] = Icon(Hero + TEXT(".skill"));
	SlotIcons[2] = Icon(Hero + TEXT(".ult"));
}

void UBSMatchHudWidget::ReadOptions()
{
	const FBSMenuSettings Options = BSMenuDataLoader::LoadSettings();
	HudScale = BSHudMath::ClampSetting(Options.HudScale, Tuning.HudScaleMin, Tuning.HudScaleMax);
	HudOpacity = BSHudMath::ClampSetting(Options.HudOpacity, Tuning.HudOpacityMin, Tuning.HudOpacityMax);
	ColorMode = static_cast<EBSColorblindMode>(FMath::Clamp(Options.Colorblind, 0, 3));
	bReduceMotion = Options.bReduceMotion;
	bPhotosensitive = Options.bPhotosensitive;
	Health.SetReduceMotion(bReduceMotion);
	if (ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer()))
	{
		PC->SetLookOptions(Options.MouseSensitivity, Options.PadSensitivity, Options.bInvertY);
		if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(PC->GetPawn())) { Rig->SetReduceMotion(bReduceMotion); }
		if (UBSHeroLensComponent* Lens = PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UBSHeroLensComponent>() : nullptr)
		{
			Lens->Shots = static_cast<EBSHeroShotChoice>(FMath::Clamp(Options.Cinematic, 0, 2));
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
	const FVector To = From + PC->PlayerCameraManager->GetCameraRotation().Vector() * Aim.TargetRangeM * 100.f;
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
	const bool bShow = Aim.bOn && Rig && !D.IsOver() && !D.IsHeroDown() && !D.GetStall();
	AimShown = FMath::FInterpConstantTo(AimShown, bShow ? 1.f : 0.f, Dt, 1.f / FMath::Max(Aim.FadeS, 0.01f));
	if (!Rig)
	{
		return;
	}
	// Écart tenu un instant à chaque attaque, puis retour
	AimSpread = 1.f - FMath::Clamp((Rig->SinceAttack() - Aim.SpreadHoldS) / FMath::Max(Aim.SpreadBackS, 0.01f), 0.f, 1.f);
	AimTarget = FMath::FInterpConstantTo(AimTarget, bShow && IsFoeAimed(*Rig) ? 1.f : 0.f, Dt, 1.f / FMath::Max(Aim.TargetFadeS, 0.01f));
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
	Show.Bands = FMath::FInterpConstantTo(Show.Bands, bIntro ? 1.f : 0.f, LiveDt, 1.f / FMath::Max(Show.BandS, 0.05f));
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
	const APlayerController* PC = GetOwningPlayer();
	OutWay = FVector2D(0.0, 0.0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Local = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation());
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	OutWay = BSMatchPlay::EdgeWay(Local, TanHalf, Aspect, Safe);
	if (OutWay.SizeSquared() > 0.5)
	{
		return true;
	}
	if (OutSpot)
	{
		const float Deep = static_cast<float>(FMath::Max(Local.X, 1.0)) * TanHalf;
		*OutSpot = FVector2f(0.5f + 0.5f * static_cast<float>(Local.Y) / Deep, 0.5f - 0.5f * static_cast<float>(Local.Z) * Aspect / Deep);
	}
	return false;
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

void UBSMatchHudWidget::FeedSlot(int32 Index, const TCHAR* Name, const TCHAR* Key, const TCHAR* Pad, float ReadyShare, bool bGauge, float Dt)
{
	FSlot& Cell = Slots[Index];
	Cell.bShown = ReadyShare >= 0.f;
	Cell.Name = Name;
	Cell.Key = OnPad() ? Pad : Key;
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
		FeedSlot(0, TEXT("Dash"), TEXT("MAJ"), TEXT("RB"), Ready(Rig->GetDashCooldown()), false, GameDt);
		FeedSlot(1, Rig->CanRecallBlade() ? TEXT("Rappeler la lame") : TEXT("Compétence"), TEXT("CLIC D"), TEXT("LT"), Ready(Rig->GetSkillCooldown()), false, GameDt);
		FeedSlot(2, TEXT("Ultime"), TEXT("E"), TEXT("Y"), Rig->GetUltimate(), true, GameDt);
	}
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
	if (A <= 0.01f)
	{
		return Layer;
	}
	const FVector2f Mid = FVector2f(Geo.GetLocalSize()) * 0.5f;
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
	return Layer + 2;
}

int32 UBSMatchHudWidget::PaintGuides(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const APlayerController* PC = GetOwningPlayer();
	const float A = 0.9f * HudAlpha();
	if (!PC || !PC->PlayerCameraManager || D.GetStall() || A <= 0.01f)
	{
		return Layer;
	}
	const FVector2f Screen(Geo.GetLocalSize());
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const float Aspect = Screen.X / FMath::Max(Screen.Y, 1.f);
	const FSlateFontInfo F = Readable(NumberFont, 18.f, S, BasePx);
	const FSlateFontInfo TitleF = Readable(TitleFont, 26.f, S, BasePx);
	constexpr float Safe = 0.86f;
	for (const FBSMatchGuide& G : D.GetGuides())
	{
		FVector2D Way;
		if (!AimAt(G.At, Aspect, Safe, Way))
		{
			// À l'écran : son nom au-dessus de lui, jamais caché par le décor
			FVector2f Spot;
			FVector2D Unused;
			if (!G.Title.IsEmpty() && !AimAt(G.At + FVector(0.f, 0.f, 250.f), Aspect, 1.f, Unused, &Spot))
			{
				TextCentered(Out, Layer + 1, Geo, Spot.X * Screen.X, FMath::Max(Spot.Y * Screen.Y, 285.f * S), MatchText(G.Title), TitleF, WithAlpha(G.Color, A), 2.f * S);
			}
			continue;
		}
		const FVector2f Dir(static_cast<float>(Way.X), static_cast<float>(Way.Y));
		const FVector2f Side(-Dir.Y, Dir.X);
		// Sur un cadre qui laisse libres la vie, les capacités et la ligne de vague
		const float Reach = FMath::Min(Screen.X * 0.42f / FMath::Max(FMath::Abs(Dir.X), 0.001f), Screen.Y * 0.3f / FMath::Max(FMath::Abs(Dir.Y), 0.001f));
		const FVector2f At = Screen * 0.5f + Dir * Reach;
		const float Beat = bReduceMotion ? 0.f : 3.f * FMath::Sin(Clock * 4.f);
		const FVector2f Tip = At + Dir * (17.f + Beat) * S;
		const FVector2f Tail = At - Dir * (7.f - Beat) * S;
		const TArray<FVector2f> Head = {Tip, Tail + Side * 15.f * S, At + Dir * Beat * S, Tail - Side * 15.f * S};
		// Pointe creuse : deux moitiés convexes, liseré d'encre dessous
		TArray<FVector2f> Rim = Head;
		Rim.Add(Head[0]);
		Lines(Out, Layer, Geo, Rim, 5.f * S, WithAlpha(Palette::Ink, 0.75f * A));
		const FLinearColor Tone = WithAlpha(G.Color, A);
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[1], Head[2]}, {Tone, Tone, Tone});
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[2], Head[3]}, {Tone, Tone, Tone});
		const APawn* Pawn = PC->GetPawn();
		const FText Far = MatchText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(static_cast<float>(FVector::Dist2D(Pawn ? Pawn->GetActorLocation() : From, G.At)) / 100.f)));
		const FVector2f Size = Measure(Far, F);
		const FVector2f Spot = At - Dir * (30.f * S + FMath::Abs(Dir.X) * Size.X * 0.5f);
		TextCentered(Out, Layer + 1, Geo, Spot.X, Spot.Y - Size.Y * 0.5f, Far, F, WithAlpha(Palette::Ivory, A));
	}
	return Layer + 2;
}

int32 UBSMatchHudWidget::PaintThreats(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const float Shown = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const FLinearColor Shot = FLinearColor(FColor(155, 255, 60)); // vert acide des tirs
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

int32 UBSMatchHudWidget::PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const FVector2f Pos(Tuning.VitalsLeftPx * S, Screen.Y + Tuning.VitalsTopPx * S);
	const FVector2f Size(Tuning.VitalsWidthPx * 0.72f * S, 26.f * S);
	const FLinearColor Fill = Health.Band() == EBSHpBand::High ? Palette::HpHigh : (Health.Band() == EBSHpBand::Mid ? Palette::HpMid : Danger(Palette::HpLow));
	Box(Out, Layer, Geo, Pos - FVector2f(3.f * S, 3.f * S), Size + FVector2f(6.f * S, 6.f * S), WithAlpha(Palette::Ink, 0.78f * A));
	if (Health.HasTrail())
	{
		Box(Out, Layer + 1, Geo, Pos, FVector2f(Size.X * Health.TrailRatio(), Size.Y), WithAlpha(Palette::Trail, A));
	}
	const FVector2f Now(Size.X * Health.Ratio(), Size.Y);
	Gradient(Out, Layer + 2, Geo, Pos, Now, false, {{0.f, WithAlpha(FMath::Lerp(Fill, FLinearColor::White, 0.28f), A)}, {0.45f, WithAlpha(Fill, A)}, {1.f, WithAlpha(FMath::Lerp(Fill, Palette::Ink, 0.45f), A)}});
	if (Health.HealFlash() > 0.f || Health.HitFlash() > 0.f)
	{
		Box(Out, Layer + 3, Geo, Pos, Now, FLinearColor(1.f, 1.f, 1.f, 0.5f * FMath::Max(Health.HealFlash(), Health.HitFlash()) * A));
	}
	Frame(Out, Layer + 3, Geo, Pos - FVector2f(3.f * S, 3.f * S), Size + FVector2f(6.f * S, 6.f * S), FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.45f * A));
	const FText Shown = MatchText(FString::Printf(TEXT("%d / %d"), Health.ShownCurrent(), Health.ShownMax()));
	const FSlateFontInfo F = Readable(NumberFont, 20.f, S, BasePx);
	Text(Out, Layer + 4, Geo, FVector2f(Pos.X + 10.f * S, Pos.Y + (Size.Y - Measure(Shown, F).Y) * 0.5f), Shown, F, WithAlpha(Palette::Ivory, A));

	int32 Level = 0;
	int32 Gold = 0;
	float XpShare = 0.f;
	const ABSMatchDirector* Match = Director();
	if (Match && Match->GetProgress(Level, Gold, XpShare))
	{
		// Niveau à gauche, or à droite, et l'XP en trait fin sous la vie
		const FSlateFontInfo Small = Readable(BodyFont, 18.f, S, BasePx);
		const FText Rank = MatchText(FString::Printf(TEXT("Niveau %d"), Level));
		const FText Purse = MatchText(FString::Printf(TEXT("%d or"), Gold));
		Text(Out, Layer + 4, Geo, FVector2f(Pos.X, Pos.Y + Size.Y + 14.f * S), Rank, Small, WithAlpha(Palette::Ivory, 0.9f * A));
		Text(Out, Layer + 4, Geo, FVector2f(Pos.X + Size.X - Measure(Purse, Small).X, Pos.Y + Size.Y + 14.f * S), Purse, Small, WithAlpha(Palette::Gold, A));
		Box(Out, Layer, Geo, FVector2f(Pos.X, Pos.Y + Size.Y + 7.f * S), FVector2f(Size.X, 4.f * S), WithAlpha(Palette::Ink, 0.78f * A));
		Box(Out, Layer + 1, Geo, FVector2f(Pos.X, Pos.Y + Size.Y + 7.f * S), FVector2f(Size.X * XpShare, 4.f * S), WithAlpha(Palette::Steel, A));
	}

	// Vies de réserve : traits droits au-dessus de la barre, pleins tant qu'il en reste
	const ABSMatchDirector* D = Director();
	const FBSMatchState* State = D && D->IsRunning() ? &D->GetRun().GetState() : nullptr;
	if (State && State->GetConfig().SoloRespawns > 0)
	{
		const FSlateFontInfo L = Readable(BodyFont, 18.f, S, BasePx);
		const FText Label = MatchText(TEXT("Vies"));
		const FVector2f At(Pos.X, Pos.Y - 36.f * S);
		Text(Out, Layer + 4, Geo, At, Label, L, WithAlpha(Palette::TextDim, A));
		float X = At.X + Measure(Label, L).X + 18.f * S;
		for (int32 i = 0; i < State->GetConfig().SoloRespawns; ++i)
		{
			const bool bLeft = i < State->RespawnsLeft();
			const FVector2f Tick(X, At.Y + 4.f * S);
			const FVector2f Tall(7.f * S, 19.f * S);
			Box(Out, Layer + 3, Geo, Tick - FVector2f(2.f * S, 2.f * S), Tall + FVector2f(4.f * S, 4.f * S), WithAlpha(Palette::Ink, 0.78f * A));
			if (bLeft) { Box(Out, Layer + 4, Geo, Tick, Tall, WithAlpha(Palette::Ivory, A)); }
			else { Frame(Out, Layer + 4, Geo, Tick, Tall, FMath::Max(1.f, S), WithAlpha(Palette::TextDim, A)); }
			X += 16.f * S;
		}
	}
	return Layer + 5;
}

int32 UBSMatchHudWidget::PaintSlots(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const ABSMatchDirector* Match = Director();
	const float A = HudAlpha() * (Match && Match->IsHeroDown() ? 0.35f : 1.f);
	const FVector2f Screen(Geo.GetLocalSize());
	const float Px = Tuning.AbilityPx * S;
	float X = Screen.X - Tuning.AbilityRightPx * S - Px;
	const float Y = Screen.Y - Tuning.AbilityBottomPx * S - Px - 30.f * S;
	const FSlateFontInfo NameF = Readable(BodyFont, 18.f, S, BasePx);
	const FSlateFontInfo KeyF = Readable(NumberFont, 20.f, S, BasePx);
	for (int32 i = SlotCount - 1; i >= 0; --i)
	{
		const FSlot& Cell = Slots[i];
		if (!Cell.bShown)
		{
			continue;
		}
		const bool bReady = Cell.Ready >= 1.f;
		const FLinearColor Tone = Cell.bGauge ? Palette::Ivory : Palette::Steel;
		const FVector2f Pos(X, Y);
		const FVector2f Size(Px, Px);
		const float Mid = X + Px * 0.5f;
		const auto Picture = [&](const TSharedPtr<FSlateBrush>& Brush, int32 Over, float Inset, const FLinearColor& Tint)
		{
			FSlateDrawElement::MakeBox(Out, Layer + Over, Geo.ToPaintGeometry(Size - FVector2f(2.f * Inset, 2.f * Inset), FSlateLayoutTransform(1.f, Pos + FVector2f(Inset, Inset))),
				Brush.Get(), ESlateDrawEffect::None, WithAlpha(Tint, A));
		};
		// Même case de fer que le HUD forgé du jeu : icône, voile qui descend avec la recharge, biseau
		if (CellBack.IsValid()) { Picture(CellBack, 0, 0.f, FLinearColor::White); }
		else { Box(Out, Layer, Geo, Pos, Size, WithAlpha(Palette::Ink, 0.82f * A)); }
		const bool bIcon = SlotIcons[i].IsValid();
		if (bIcon) { Picture(SlotIcons[i], 1, Px * 0.16f, bReady ? FLinearColor::White : FLinearColor(0.55f, 0.57f, 0.6f, 1.f)); }
		if (!bReady)
		{
			const float VeilH = Px * (1.f - Cell.Ready);
			const float Edge = FMath::Max(2.f * S, 1.f);
			Box(Out, Layer + 2, Geo, Pos, FVector2f(Px, VeilH), FLinearColor(0.f, 0.f, 0.f, 0.55f * A));
			Box(Out, Layer + 3, Geo, FVector2f(X, Y + FMath::Max(VeilH - Edge, 0.f)), FVector2f(Px, Edge), WithAlpha(Tone, 0.85f * A));
		}
		if (CellRim.IsValid()) { Picture(CellRim, 4, -0.06f * Px, FLinearColor::White); }
		else { Frame(Out, Layer + 4, Geo, Pos, Size, FMath::Max(1.5f * S, 1.f), WithAlpha(bReady ? Tone : Palette::TextDim, 0.8f * A)); }
		if (bReady) { Box(Out, Layer + 5, Geo, FVector2f(X, Y - 3.f * S), FVector2f(Px, FMath::Max(3.f * S, 2.f)), WithAlpha(Tone, A)); }
		const float Flash = BSHudMath::FlashAlpha(Cell.SinceReady, Tuning.ReadyFlash);
		if (Flash > 0.f)
		{
			Box(Out, Layer + 5, Geo, Pos, Size, FLinearColor(1.f, 1.f, 1.f, 0.4f * Flash * A));
			const float Grow = bReduceMotion ? 0.f : 10.f * S * (1.f - Flash);
			Frame(Out, Layer + 5, Geo, Pos - FVector2f(Grow, Grow), Size + FVector2f(2.f * Grow, 2.f * Grow), 2.f * S, WithAlpha(Tone, Flash * A));
		}
		// Au centre : secondes de recharge ou charge de l'ultime ; le nom si l'icône manque
		FString Inside;
		if (!bReady && Cell.bGauge) { Inside = FString::FromInt(FMath::FloorToInt(Cell.Ready * 100.f)) + TEXT(" %"); }
		else if (!bReady && Cell.Clock.Left() > Tuning.AbilitySecondsMin) { Inside = FString::FromInt(FMath::CeilToInt(Cell.Clock.Left())); }
		if (!Inside.IsEmpty())
		{
			const FText Shown = MatchText(Inside);
			const FSlateFontInfo SecF = Readable(NumberFont, Cell.bGauge ? Tuning.AbilitySecondsPx : Tuning.AbilitySecondsPx * 1.3f, S, BasePx);
			TextCentered(Out, Layer + 5, Geo, Mid, Y + (Px - Measure(Shown, SecF).Y) * 0.5f, Shown, SecF, WithAlpha(Palette::Ivory, A), 2.f * S);
		}
		else if (!bIcon)
		{
			const FText Name = MatchText(Cell.Name);
			TextCentered(Out, Layer + 5, Geo, Mid, Y + (Px - Measure(Name, NameF).Y) * 0.5f, Name, NameF, WithAlpha(bReady ? Palette::Ivory : Palette::TextDim, A));
		}
		TextCentered(Out, Layer + 5, Geo, Mid, Y + Px + 6.f * S, MatchText(Cell.Key), KeyF, WithAlpha(bReady ? Palette::Ivory : Palette::TextDim, 0.95f * A));
		X -= Px + 26.f * S;
	}
	return Layer + 6;
}

int32 UBSMatchHudWidget::PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, float& OutBottom) const
{
	using namespace BSHudPaint;
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const FBSMatchState& State = D.GetRun().GetState();

	// Temps de partie et série, en haut à droite
	const FSlateFontInfo ClockF = Readable(NumberFont, 24.f, S, BasePx);
	const FText Time = MatchText(BSMatchPlay::ClockText(State.Clock()));
	const float Right = Screen.X - 40.f * S;
	Text(Out, Layer, Geo, FVector2f(Right - Measure(Time, ClockF).X, 28.f * S), Time, ClockF, WithAlpha(Palette::Ivory, 0.9f * A));
	if (State.GetStreak() >= 5 && !D.GetStall()) // l'étal prend la place de la série
	{
		// Ivoire : l'or reste aux récompenses. Dessous, le bonus et le temps qui reste pour la prolonger
		const FText Streak = MatchText(FString::Printf(TEXT("Série %d"), State.GetStreak()));
		const FSlateFontInfo StreakF = Readable(TitleFont, 28.f, S, BasePx);
		Text(Out, Layer, Geo, FVector2f(Right - Measure(Streak, StreakF).X, 60.f * S), Streak, StreakF, WithAlpha(Palette::Ivory, A));
		const float Wide = 130.f * S;
		Box(Out, Layer, Geo, FVector2f(Right - Wide, 100.f * S), FVector2f(Wide, 4.f * S), WithAlpha(Palette::Ink, 0.78f * A));
		Box(Out, Layer + 1, Geo, FVector2f(Right - Wide * State.StreakLeft(), 100.f * S), FVector2f(Wide * State.StreakLeft(), 4.f * S), WithAlpha(Palette::Ivory, A));
		const int32 Bonus = FMath::RoundToInt(BSMatchRules::StreakDamageBonus(State.GetStreak()) * 100.f);
		if (Bonus > 0)
		{
			const FText More = MatchText(FString::Printf(TEXT("+%d %% de dégâts"), Bonus));
			const FSlateFontInfo MoreF = Readable(BodyFont, 18.f, S, BasePx);
			Text(Out, Layer, Geo, FVector2f(Right - Measure(More, MoreF).X, 108.f * S), More, MoreF, WithAlpha(Palette::Steel, A));
		}
	}

	if (BossBar.IsRevealed() && Boss.IsValid())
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
		return Boss->IsDead() ? Layer + 7 : PaintStagger(Geo, Out, Layer + 7, S, Y0 + H + 10.f * S);
	}

	FString Line;
	const FBSWaveLine& L = Wave.Line();
	const FString Seconds = L.Seconds >= 0 ? FString::Printf(TEXT(" dans %d s"), L.Seconds) : FString();
	switch (L.Kind)
	{
	case EBSWaveLineKind::Prepare: Line = L.Seconds >= 0 ? FString::Printf(TEXT("Prépare-toi : %d"), L.Seconds) : FString(TEXT("Prépare-toi")); break;
	case EBSWaveLineKind::Wave: Line = FString::Printf(TEXT("Vague %d / %d"), L.Wave, L.Total); break;
	case EBSWaveLineKind::BreakNext:
	case EBSWaveLineKind::BreakFinal: Line = (D.GetRun().GetFlow().IsBossNext() ? TEXT("Boss") : TEXT("Vague suivante")) + Seconds; break;
	default: return Layer;
	}
	const FSlateFontInfo LineF = Readable(TitleFont, 30.f, S, BasePx);
	const FVector2f LineSize = TextCentered(Out, Layer, Geo, Cx, 24.f * S, MatchText(Line), LineF,
		WithAlpha(FMath::Lerp(Palette::Ivory, FLinearColor::White, Wave.LineFlash()), A), 2.f * S);
	FadedRule(Out, Layer, Geo, FVector2f(Cx, 24.f * S + LineSize.Y + 4.f * S), 260.f * S, FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.6f * A));
	float Under = 24.f * S + LineSize.Y + 10.f * S;
	bool bUrgent = false;
	const FString Event = D.GetEventLine(bUrgent);
	if (L.Kind == EBSWaveLineKind::Wave)
	{
		const FText Left = MatchText(FString::FromInt(D.GetAliveEnemies()) + FString(D.GetAliveEnemies() > 1 ? TEXT(" ennemis") : TEXT(" ennemi")));
		TextCentered(Out, Layer, Geo, Cx, Under, Left, Readable(BodyFont, 18.f, S, BasePx), WithAlpha(Palette::TextDim, A));
		Under += 28.f * S;
	}
	if (!Event.IsEmpty())
	{
		// Dix dernières secondes en blanc qui bat, sauf mouvements réduits
		const float Beat = bUrgent && !bReduceMotion ? 0.65f + 0.35f * FMath::Abs(FMath::Sin(Clock * PI)) : 1.f;
		TextCentered(Out, Layer, Geo, Cx, Under, MatchText(Event), Readable(BodyFont, 21.f, S, BasePx),
			WithAlpha(bUrgent ? FLinearColor::White : Palette::Steel, Beat * A), 2.f * S);
		Under += 32.f * S;
	}
	OutBottom = Under;
	float Share = 0.f;
	bool bNear = false;
	if (D.GetEscort(Share, bNear))
	{
		// Trajet du convoi : la jauge monte tant que le joueur reste près, sinon le HUD le rappelle
		const float Wide = 260.f * S;
		const FLinearColor Tone = bNear ? Palette::Gold : Palette::TextDim;
		Box(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f - 2.f * S, Under - 2.f * S), FVector2f(Wide + 4.f * S, 10.f * S), WithAlpha(Palette::Ink, 0.78f * A));
		Box(Out, Layer + 1, Geo, FVector2f(Cx - Wide * 0.5f, Under), FVector2f(Wide * Share, 6.f * S), WithAlpha(Tone, A));
		OutBottom = Under + 42.f * S;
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
	const FSlateFontInfo TitleF = Readable(TitleFont, Tuning.BannerTitlePx, S, BasePx);
	const FSlateFontInfo SubF = Readable(BodyFont, Tuning.BannerSubPx, S, BasePx);
	const FVector2f TitleSize = Measure(MatchText(Title), TitleF);
	const FVector2f SubSize = Sub.IsEmpty() ? FVector2f(0.f, 0.f) : Measure(MatchText(Sub), SubF);
	const float Pad = Tuning.BannerPadPx * 0.5f * S;
	const float High = TitleSize.Y + (Sub.IsEmpty() ? 0.f : SubSize.Y + 4.f * S) + 2.f * Pad;
	const float Wide = FMath::Max(FMath::Max(TitleSize.X, SubSize.X) + 420.f * S, 760.f * S);
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.72f * Alpha);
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
	using namespace BSHudPaint;
	const float A = HudAlpha();
	const float Top = FMath::Max((Boss.IsValid() && !bBarClosed ? Tuning.BannerBossTopPx : Tuning.BannerTopPx + 30.f) * S, Above + 14.f * S);
	const FBSBannerState B = Wave.Banner();
	// Une seule bannière à la fois : celle de la vague ou du boss d'abord, l'annonce d'événement dessous
	float Next = Top;
	if (B.Kind != EBSBannerKind::None && B.Alpha > 0.001f)
	{
		FString Title;
		FString Sub;
		FLinearColor Color = Palette::Ivory;
		switch (B.Kind)
		{
		case EBSBannerKind::WaveStart: Title = FString::Printf(TEXT("VAGUE %d"), B.Wave); break;
		case EBSBannerKind::LastWave:
			Title = FString::Printf(TEXT("VAGUE %d"), B.Wave);
			Sub = TEXT("Dernière vague avant le boss !");
			break;
		case EBSBannerKind::BossIncoming: return Layer; // sa carte-titre arrive avec lui (PaintBossShow)
		case EBSBannerKind::BossPhase:
			Title = FString::Printf(TEXT("PHASE %s"), FBSBossBarModel::Roman(B.Wave));
			Sub = BossName;
			Color = Palette::Copper;
			break;
		default: return Layer; // la fin de partie a son écran
		}
		Band(Geo, Out, Layer, S, Top, Title, Sub, Color, B.Alpha * A, bReduceMotion ? 1.f : B.Scale);
		Next = Top + 128.f * S;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = D.GetToasts().Num() - 1; i >= 0; --i)
	{
		const FBSMatchToast& T = D.GetToasts()[i];
		if (T.bBig && Now >= T.At && Now - T.At < T.LifeS)
		{
			Band(Geo, Out, Layer + 3, S, Next, T.Title, T.Sub, T.Color, MatchToastAlpha(Now - T.At, T.LifeS) * A, 1.f);
			break;
		}
	}
	return Layer + 6;
}

int32 UBSMatchHudWidget::PaintGains(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const double Now = GetWorld()->GetTimeSeconds();
	const FSlateFontInfo F = Readable(BodyFont, 20.f, S, BasePx);
	float Y = Geo.GetLocalSize().Y + (Tuning.VitalsTopPx - 84.f) * S;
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
		Y -= 30.f * S;
		++Shown;
	}
	return Layer + 1;
}

int32 UBSMatchHudWidget::PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D,
	const FBSMerchantStall& Stall) const
{
	using namespace BSHudPaint;
	// Étal : une ligne par article, à droite, pour garder le héros et l'arène dégagés
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const float W = 420.f * S;
	const float Gap = 12.f * S;
	const float H = 176.f * S;
	const float X = Screen.X - W - 40.f * S;
	const float HeadH = 98.f * S;
	const float Total = HeadH + static_cast<float>(Stall.Entries.Num()) * (H + Gap);
	float Y = FMath::Clamp(Screen.Y * 0.8f - Total, 72.f * S, FMath::Max(Screen.Y * 0.2f, 72.f * S));
	const FSlateFontInfo HeadF = Readable(TitleFont, 30.f, S, BasePx);
	const FSlateFontInfo LineF = Readable(BodyFont, 18.f, S, BasePx);
	const FSlateFontInfo KeyF = Readable(NumberFont, 20.f, S, BasePx);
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
	static const TCHAR* const PadKeys[] = {TEXT("Croix gauche"), TEXT("Croix haut"), TEXT("Croix droite")};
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
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 8.f * S, Room, E.Item.Name, Readable(TitleFont, 25.f, S, BasePx), Tone, 1.1f, 1);
		// Ce que l'objet fait, puis son prix caché, annoncé avant l'achat ; violet de la Faille, le rouge reste aux coups
		const bool bCursed = !E.Curse.IsEmpty();
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 42.f * S, Room, E.Item.Description, LineF, WithAlpha(Palette::Ivory, 0.9f * Dim * A), 1.1f, bCursed ? 2 : 3);
		if (bCursed) { WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 96.f * S, Room, E.Curse, LineF, WithAlpha(MatchCurse, Dim * A), 1.1f, 1); }
		FString Price = TEXT("Vendu");
		if (!E.bSold)
		{
			Price = FString::FromInt(E.Price) + TEXT(" or");
			if (!bCan) { Price += FString(TEXT("  ·  il manque ")) + FString::FromInt(Short); }
		}
		Text(Out, Layer + 2, Geo, FVector2f(X + 16.f * S, Y + H - 34.f * S), MatchText(Price), KeyF, WithAlpha(bCan ? Palette::Gold : Palette::TextDim, Dim * A));
		if (bCan)
		{
			const FText Key = MatchText(OnPad() && i < 3 ? FString(PadKeys[i]) : FString::FromInt(i + 1));
			Text(Out, Layer + 2, Geo, FVector2f(X + W - 16.f * S - Measure(Key, KeyF).X, Y + H - 34.f * S), Key, KeyF, WithAlpha(Palette::Ivory, A));
		}
		Y += H + Gap;
	}
	return Layer + 3;
}

int32 UBSMatchHudWidget::PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const
{
	using namespace BSHudPaint;
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const FSlateFontInfo F = Readable(BodyFont, 22.f, S, BasePx);
	const FSlateFontInfo KeyF = Readable(NumberFont, 20.f, S, BasePx);
	if (const FBSMerchantStall* Stall = D.GetStall())
	{
		return PaintStall(Geo, Out, Layer, S, D, *Stall);
	}
	const FString Prompt = D.GetPrompt();
	if (Prompt.IsEmpty())
	{
		return Layer;
	}
	if (!D.DoesPromptAct())
	{
		// Rien à presser : l'information seule, sans touche
		TextCentered(Out, Layer, Geo, Cx, Screen.Y * 0.68f, MatchText(Prompt), F, WithAlpha(Palette::TextDim, A), 2.f * S);
		return Layer + 1;
	}
	const FText Key = MatchText(OnPad() ? TEXT("X") : TEXT("F"));
	const FText Words = MatchText(Prompt);
	const FVector2f KeySize = Measure(Key, KeyF);
	const FVector2f WordSize = Measure(Words, F);
	const float Cap = FMath::Max(KeySize.X, KeySize.Y) + 14.f * S;
	const float Wide = Cap + 14.f * S + WordSize.X;
	const float X = Cx - Wide * 0.5f;
	const float Y = Screen.Y * 0.68f;
	Gradient(Out, Layer, Geo, FVector2f(X - 90.f * S, Y - 10.f * S), FVector2f(Wide + 180.f * S, Cap + 20.f * S), true,
		{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.25f, WithAlpha(Palette::Ink, 0.75f * A)}, {0.75f, WithAlpha(Palette::Ink, 0.75f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
	Frame(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(Cap, Cap), FMath::Max(1.5f * S, 1.f), WithAlpha(Palette::Ivory, A));
	TextCentered(Out, Layer + 1, Geo, X + Cap * 0.5f, Y + (Cap - KeySize.Y) * 0.5f, Key, KeyF, WithAlpha(Palette::Ivory, A));
	Text(Out, Layer + 1, Geo, FVector2f(X + Cap + 14.f * S, Y + (Cap - WordSize.Y) * 0.5f), Words, F, WithAlpha(Palette::Ivory, A));
	return Layer + 2;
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
		Y += 46.f * S;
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
	else if (const ABSAstrarique* Astral = Cast<ABSAstrarique>(Boss.Get()); Astral && Astral->IsGuardClosed())
	{
		// Fermée, elle n'encaisse presque rien : dire d'attendre qu'elle s'ouvre
		TextCentered(Out, Layer + 3, Geo, Cx, Top + H + 4.f * S, MatchText(TEXT("PROTÉGÉE")), Readable(TitleFont, 22.f, S, BasePx), WithAlpha(Palette::Steel, A), 2.f * S);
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
	const float Left = State.SecondsToRespawn(1);
	const int32 Lives = State.RespawnsLeft();
	const FString Wait = Left >= 0.f ? FString::Printf(TEXT("Retour dans %d s"), FMath::CeilToInt(Left)) : FString();
	const FString Rest = Lives == 0 ? FString(TEXT("Dernière vie")) : FString(TEXT("Encore ")) + FString::FromInt(Lives) + FString(Lives == 1 ? TEXT(" vie") : TEXT(" vies"));
	Band(Geo, Out, Layer, S, Geo.GetLocalSize().Y * 0.42f, TEXT("K.O."), Wait.IsEmpty() ? Rest : Wait + TEXT("  ·  ") + Rest, Danger(Palette::HpLow), HudAlpha(), 1.f);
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
	const auto Row = [&](const TCHAR* Label, const FString& Name, const FSlateFontInfo& Font, bool bUpright)
	{
		TextCentered(Out, Layer, Geo, Cx, Y, MatchText(Label), LabelF, WithAlpha(Palette::TextDim, A));
		Y += 28.f * S;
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
		Row(TEXT("Héros"), BSMatchPlay::HeroName(PC->GetChosenHero()), HeroF, false);
		Row(TEXT("Boss final"), BSMatchPlay::BossLabel(PC->GetChosenBoss()), BossF, true);
		if (!PC->GetChosenArena().IsEmpty())
		{
			TextCentered(Out, Layer, Geo, Cx, Y, MatchText(OnPad() ? TEXT("Arène  (LB)") : TEXT("Arène  (Tab)")), LabelF, WithAlpha(Palette::TextDim, A));
			Y += 28.f * S;
			Y += TextCentered(Out, Layer, Geo, Cx, Y, MatchText(BSMatchPlay::ArenaName(PC->GetChosenArena())), BossF, WithAlpha(Palette::Ivory, A), 2.f * S).Y + 10.f * S;
		}
	}
	const bool bPad = OnPad();
	FString Keys;
	if (PC->IsAtStart()) { Keys = bPad ? TEXT("Start : jouer      Select : quitter") : TEXT("Entrée : jouer      Retour arrière : quitter"); }
	else if (PC->IsHalted()) { Keys = bPad ? TEXT("Start : reprendre      Croix haut : nouvelle partie      Select : quitter") : TEXT("Échap : reprendre      Entrée : nouvelle partie      Retour arrière : quitter"); }
	else { Keys = bPad ? TEXT("Start : rejouer      Select : quitter") : TEXT("Entrée : rejouer      Retour arrière : quitter"); }
	switch (PC->GetPendingConfirm())
	{
	case ABSMatchPlayerController::EConfirm::Quit: Keys = bPad ? TEXT("Encore Select pour quitter le jeu") : TEXT("Encore Retour arrière pour quitter le jeu"); break;
	case ABSMatchPlayerController::EConfirm::NewGame: Keys = bPad ? TEXT("Encore Croix haut pour abandonner cette partie") : TEXT("Encore Entrée pour abandonner cette partie"); break;
	default: break;
	}
	const float Pulse = bReduceMotion ? 1.f : 0.75f + 0.25f * FMath::Sin(Clock * 3.f);
	TextCentered(Out, Layer, Geo, Cx, Y + 14.f * S, MatchText(Keys), Readable(NumberFont, 22.f, S, BasePx), WithAlpha(Palette::Ivory, A * Pulse));
	return Layer + 1;
}

int32 UBSMatchHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace BSHudPaint;
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const ABSMatchDirector* D = Director();
	BasePx = Scale1080(AllottedGeometry);
	const float S = BasePx;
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
			TextCentered(OutDrawElements, Layer, AllottedGeometry, AllottedGeometry.GetLocalSize().X * 0.5f, 260.f * S,
				MatchText(OnPad() ? TEXT("Start : menu") : TEXT("Échap : menu")), Readable(NumberFont, 22.f, S, BasePx), Palette::Ivory);
			return Layer + 1;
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
	Layer = PaintVitals(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintSlots(AllottedGeometry, OutDrawElements, Layer, Px);
	float TopEnd = 0.f;
	Layer = PaintTop(AllottedGeometry, OutDrawElements, Layer, Px, *D, TopEnd);
	Layer = PaintBanner(AllottedGeometry, OutDrawElements, Layer, Px, *D, TopEnd);
	Layer = PaintGains(AllottedGeometry, OutDrawElements, Layer, Px, *D);
	Layer = PaintHurt(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintDown(AllottedGeometry, OutDrawElements, Layer, Px, *D);
	return PaintPrompt(AllottedGeometry, OutDrawElements, Layer, Px, *D);
}
