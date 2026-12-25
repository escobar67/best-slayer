#include "Net/BSNetGuestHud.h"

#include "../UI/BSHudGuides.h"
#include "../UI/BSHudPaint.h"
#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "BestSlayer.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/SlateWrapperTypes.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSBestiaryLines.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchPlayerController.h"
#include "Match/BSMatchRules.h"
#include "Misc/Paths.h"
#include "Net/BSNetGuestGameMode.h"
#include "Net/BSNetGuestRunWidget.h"
#include "Net/BSNetGuestWorld.h"
#include "Net/BSNetReplicaActors.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetSubsystem.h"
#include "Presentation/BSBossStage.h"
#include "Rendering/DrawElements.h"
#include "UI/BSCombatHudWidget.h"
#include "UI/BSHudDataLoader.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Hud/BSMerchantScreen.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuWidget.h"
#include "Vfx/BSVfxWorld.h"

// Dessins repris de BSMatchHud.cpp, dont les méthodes sont privées et liées au directeur de partie (absent ici). À fondre
// en un seul dessin quand Match/ acceptera une vue en entrée : toute retouche visuelle d'un côté se reporte de l'autre.

namespace BSNetGuestHudImpl
{
	constexpr float BandTitleMinPx = 66.f;
	constexpr float BandTitleMaxPx = 80.f;

	float ToastAlpha(double Age, double Life)
	{
		return static_cast<float>(FMath::Clamp(Age / 0.2, 0.0, 1.0) * FMath::Clamp((Life - Age) / 0.5, 0.0, 1.0));
	}

	FBSMenuColor Tint(const FLinearColor& C)
	{
		const FColor S = C.ToFColorSRGB();
		return FBSMenuColor{static_cast<float>(S.R) / 255.f, static_cast<float>(S.G) / 255.f, static_cast<float>(S.B) / 255.f, 1.f};
	}

	FText Say(const FString& Words) { return FText::FromString(Words); }

	EBSHudPhase PhaseOf(const FBSNetGuestBoard& Now)
	{
		if (Now.bEnded) { return Now.bWon ? EBSHudPhase::Victory : EBSHudPhase::Defeat; }
		switch (Now.Phase)
		{
		case EBSMatchPhase::Prep: return EBSHudPhase::Prep;
		case EBSMatchPhase::Wave: return EBSHudPhase::Wave;
		case EBSMatchPhase::Boss: return EBSHudPhase::Boss;
		default: return EBSHudPhase::Break;
		}
	}

	/** Violet de la Faille, malédictions de l'étal : le rouge reste aux coups. */
	const FLinearColor Curse = FLinearColor(FColor(190, 140, 255));

	FLinearColor RarityColor(EBSRarity Rarity)
	{
		switch (Rarity)
		{
		case EBSRarity::Rare: return FLinearColor(FColor(61, 123, 255));
		case EBSRarity::SuperRare: return FLinearColor(FColor(163, 91, 255));
		case EBSRarity::Epique: return FLinearColor(FColor(255, 63, 164));
		case EBSRarity::Legendaire: return FLinearColor(FColor(255, 201, 60));
		case EBSRarity::Unique: return FLinearColor(FColor(244, 238, 255));
		default: return BSHudPaint::Palette::Ivory;
		}
	}

	/** Refus de l'hôte, en clair ; vide : rien à dire au joueur. */
	FString RefusalText(const FString& Code)
	{
		if (Code == TEXT("maxed")) { return FString(TEXT("Tu en as déjà le maximum : choisis une autre carte")); }
		if (Code == TEXT("no_rerolls")) { return FString(TEXT("Plus de relance")); }
		if (Code == TEXT("stale")) { return FString(TEXT("Les cartes viennent de changer : choisis de nouveau")); }
		if (Code == TEXT("stale_stall")) { return FString(TEXT("L'étal vient de changer")); }
		if (Code == TEXT("match_over") || Code == TEXT("no_hero") || Code == TEXT("unknown_offer")) { return FString(); }
		if (Code == TEXT("host_only")) { return FString(TEXT("Réservé à l'hôte pour l'instant")); }
		return BSMatchPlay::RefusalText(Code); // marchand, autel et portail : les mots de la partie seule
	}
}

// --- AHUD ----------------------------------------------------------------------------------------------------------------

ABSNetGuestHud::ABSNetGuestHud()
{
	bPauseDuringOffer = false;
}

void ABSNetGuestHud::BeginPlay()
{
	Super::BeginPlay();
	if (UBSCombatHudWidget* Old = GetCombatHud()) { Old->RemoveFromParent(); }
	APlayerController* PC = GetOwningPlayerController();
	Fight = PC ? CreateWidget<UBSNetGuestHudWidget>(PC, UBSNetGuestHudWidget::StaticClass()) : nullptr;
	if (!Fight) { return; }
	Pictures = UBSMenuSubsystem::PicturesFor(*this);
	Fight->Setup(GetOfferScreen(), Pictures);
	Fight->AddToViewport(10);
	Run = CreateWidget<UBSNetGuestRunWidget>(PC, UBSNetGuestRunWidget::StaticClass());
	if (Run)
	{
		Run->Setup(Fight, GetOfferScreen(), Pictures);
		Run->AddToViewport(11);
	}
}

void ABSNetGuestHud::ReadTop(bool& bOutBanner, float& OutScale) const
{
	bOutBanner = Fight && Fight->IsAnnouncing();
	OutScale = Fight ? Fight->GetHudScale() : 1.f;
}

float ABSNetGuestHud::ReadAlpha() const { return Fight ? Fight->RunAlpha() : 1.f; }

void ABSNetGuestHud::SetCombatHudVisible(bool bShow)
{
	if (Fight) { Fight->SetShown(bShow); }
}

// --- État ----------------------------------------------------------------------------------------------------------------

void UBSNetGuestHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	TitleFont = BSHudPaint::GameFont(TEXT("Cormorant-SemiBold.ttf"), 40.f, TEXT("Bold"));
	BodyFont = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), 20.f);
	NumberFont = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 20.f, TEXT("Bold"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FBSNetGuestWorld* UBSNetGuestHudWidget::Guest() const
{
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	FBSNetGuestWorld* World = Net ? Net->GetGuestWorld() : nullptr;
	return World && World->IsAttached() ? World : nullptr;
}

void UBSNetGuestHudWidget::Setup(UBSOfferScreenWidget* InOffer, UBSMenuTextures* InPictures)
{
	Offer = InOffer;
	Pictures = InPictures;
	TArray<FString> Errors;
	const FString DataDir = UBSGameDataSubsystem::ResolveDataDirectory();
	FBSHudDataLoader::Load(DataDir, Tuning, Errors); // erreurs déjà au journal (ABSCombatHud)
	FBSHudDataLoader::LoadPalette(DataDir, DangerPalette, Errors);
	Health.Configure(Tuning);
	Wave.Configure(Tuning);
	BossBar.Configure(Tuning);
	Fade.Configure(Tuning);
	ReadSight();
	ReadEntry();
	ReadOptions();
	Reading.Start(*this);
}

void UBSNetGuestHudWidget::SetShown(bool bShow)
{
	if (bShow && !bShown) { ReadOptions(); }
	bShown = bShow;
}

float UBSNetGuestHudWidget::RunAlpha() const
{
	const FBSNetGuestWorld* World = Guest();
	return bMenuOver || !World || !World->GetBoard().bRunning || World->GetBoard().bEnded ? 0.f : HudAlpha();
}

FBSRunHudGaugeLayout UBSNetGuestHudWidget::GaugeLayout() const
{
	FBSRunHudGaugeLayout L;
	L.Left = Tuning.VitalsLeftPx;
	L.BarTop = IBSMenuCanvas::Height + Tuning.VitalsTopPx;
	L.BarW = Tuning.VitalsWidthPx * 0.72f;
	L.bReduceMotion = bReduceMotion;
	L.bPhotosensitive = bPhotosensitive;
	return L;
}

void UBSNetGuestHudWidget::ReadSight()
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors))
	{
		return; // déjà signalé par ABSCombatHud
	}
	const auto Num = [&Json](const TCHAR* Key, float& Value) { Value = Json.NumberOr(FString(TEXT("aim_cursor.")) + Key, Value); };
	Sight.bOn = Json.BoolOr(TEXT("aim_cursor.enabled"), true);
	const TArray<float> Rgb = Json.Numbers(TEXT("aim_cursor.color"));
	if (Rgb.Num() >= 3) { Sight.Color = FLinearColor(Rgb[0], Rgb[1], Rgb[2]); }
	Num(TEXT("size"), Sight.Size);
	Num(TEXT("fade_s"), Sight.FadeS);
	Num(TEXT("crosshair.alpha"), Sight.Alpha);
	Num(TEXT("crosshair.dot_px"), Sight.Dot);
	Num(TEXT("crosshair.tick_px"), Sight.Tick);
	Num(TEXT("crosshair.gap_px"), Sight.Gap);
	Num(TEXT("crosshair.width_px"), Sight.Width);
	Num(TEXT("crosshair.outline_px"), Sight.Outline);
	Num(TEXT("crosshair.outline_alpha"), Sight.OutlineAlpha);
	Num(TEXT("crosshair.spread_px"), Sight.Spread);
	Num(TEXT("crosshair.spread_hold_s"), Sight.SpreadHoldS);
	Num(TEXT("crosshair.spread_back_s"), Sight.SpreadBackS);
	Num(TEXT("crosshair.target_px"), Sight.Target);
	Num(TEXT("crosshair.target_width_px"), Sight.TargetWidth);
	Num(TEXT("crosshair.target_alpha"), Sight.TargetAlpha);
	Num(TEXT("crosshair.target_margin_m"), Sight.TargetMarginM);
	Num(TEXT("crosshair.target_range_m"), Sight.TargetRangeM);
	Num(TEXT("crosshair.target_fade_s"), Sight.TargetFadeS);
}

void UBSNetGuestHudWidget::ReadEntry()
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), BossJson, Errors);
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Json, Errors))
	{
		return; // déjà signalé par le volant du héros
	}
	const auto Num = [&Json](const TCHAR* Key, float& Value) { Value = Json.NumberOr(FString(TEXT("boss_show.")) + Key, Value); };
	Num(TEXT("card_seconds"), Entry.CardS);
	Num(TEXT("letterbox_px"), Entry.BandPx);
	Num(TEXT("letterbox_in_s"), Entry.BandS);
	Num(TEXT("name_font_px"), Entry.NamePx);
	Num(TEXT("epithet_font_px"), Entry.EpithetPx);
	Num(TEXT("intro.shake"), Entry.Shake);
	Num(TEXT("phase.shake"), Entry.PhaseShake);
	Num(TEXT("death.shake"), Entry.DeathShake);
	Num(TEXT("intro.flash_alpha"), Entry.IntroFlash);
	Num(TEXT("phase.flash_alpha"), Entry.PhaseFlash);
	Num(TEXT("death.flash_alpha"), Entry.DeathFlash);
}

void UBSNetGuestHudWidget::ReadIcons(const FString& Hero)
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
	CellIcons[0] = Icon(TEXT("dash"));
	CellIcons[1] = Icon(Hero + TEXT(".skill"));
	CellIcons[2] = Icon(Hero + TEXT(".ult"));
	for (int32 I = 0; I < CellCount; ++I) { Reading.Focus.SetIcon(I, CellIcons[I]); }
}

void UBSNetGuestHudWidget::ReadOptions()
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
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (UBSMatchHeroRig* Held = Pawn ? UBSMatchHeroRig::Of(Pawn) : nullptr)
	{
		Held->SetReduceMotion(bReduceMotion);
		Held->SetAimAssist(Options.bAimAssist);
	}
	if (UBSHeroViewComponent* Eye = Pawn ? Pawn->FindComponentByClass<UBSHeroViewComponent>() : nullptr) { Eye->bAimAssist = Options.bAimAssist; }
	if (UBSHeroLensComponent* Lens = Pawn ? Pawn->FindComponentByClass<UBSHeroLensComponent>() : nullptr)
	{
		Lens->Shots = static_cast<EBSHeroShotChoice>(BSMenuOptions::CinematicOf(Options));
	}
	ABSVfxWorld::SetPhotosensitive(this, bPhotosensitive);
}

void UBSNetGuestHudWidget::WatchMenus()
{
	// Les menus ne connaissent que le HUD de combat, retiré de l'écran ici : sa visibilité dit si un écran est ouvert
	const ABSCombatHud* Hud = GetOwningPlayer() ? Cast<ABSCombatHud>(GetOwningPlayer()->GetHUD()) : nullptr;
	const UBSCombatHudWidget* Asked = Hud ? Hud->GetCombatHud() : nullptr;
	const bool bOver = Asked && Asked->GetVisibility() == ESlateVisibility::Collapsed;
	if (bMenuOver && !bOver) { ReadOptions(); }
	bMenuOver = bOver;
}

FLinearColor UBSNetGuestHudWidget::Danger(const FLinearColor& C) const
{
	return BSHudPaint::AdaptDanger(C, DangerPalette, ColorMode);
}

bool UBSNetGuestHudWidget::IsFoeAimed(const UBSMatchHeroRig& Rig) const
{
	const APlayerController* PC = GetOwningPlayer();
	const AActor* Hero = Rig.GetOwner();
	if (!PC || !PC->PlayerCameraManager || !Hero)
	{
		return false;
	}
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const FVector To = From + UBSHeroViewComponent::AimAxis(*PC) * Sight.TargetRangeM * 100.f;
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
	const ABSEnemyBase* Small = Cast<ABSEnemyBase>(Hit.GetActor());
	const ABSBossBase* Big = Cast<ABSBossBase>(Hit.GetActor());
	if (!(Small && !Small->IsDead()) && !(Big && !Big->IsDead()))
	{
		return false;
	}
	return FVector::Dist(Hero->GetActorLocation(), Hit.ImpactPoint) <= (Rig.GetReachM() + Sight.TargetMarginM) * 100.f;
}

void UBSNetGuestHudWidget::WatchSight(const FBSNetGuestWorld& World, bool bDown, float Dt)
{
	const UBSMatchHeroRig* Held = World.GetRig();
	const bool bAim = Sight.bOn && UBSSettingsSubsystem::Current().bAimCursor && Held && !World.GetBoard().bEnded && !World.GetBoard().Shop.bOpen && !bDown;
	SightShown = FMath::FInterpConstantTo(SightShown, bAim ? 1.f : 0.f, Dt, 1.f / FMath::Max(Sight.FadeS, 0.01f));
	if (!Held) { return; }
	SightSpread = 1.f - FMath::Clamp((Held->SinceAttack() - Sight.SpreadHoldS) / FMath::Max(Sight.SpreadBackS, 0.01f), 0.f, 1.f);
	SightTarget = FMath::FInterpConstantTo(SightTarget, bAim && !FBSHudReading::LockOf(GetOwningPlayer(), FVector2f(GetCachedGeometry().GetLocalSize())).bOn && IsFoeAimed(*Held) ? 1.f : 0.f, Dt, 1.f / FMath::Max(Sight.TargetFadeS, 0.01f));
}

void UBSNetGuestHudWidget::Shake(float Trauma) const
{
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(Trauma); }
	const FBSNetGuestWorld* World = Guest();
	if (UBSMatchHeroRig* Held = World ? World->GetRig() : nullptr) { Held->RumbleBy(Trauma); }
}

void UBSNetGuestHudWidget::WatchBoss(const FBSNetGuestWorld& World, float Dt)
{
	ABSBossBase* Now = World.GetBoss();
	if (Now != Foe.Get())
	{
		if (ABSBossBase* Before = Foe.Get())
		{
			Before->OnStaggerChanged.RemoveDynamic(this, &UBSNetGuestHudWidget::HandleStagger);
			Before->OnStaggered.RemoveDynamic(this, &UBSNetGuestHudWidget::HandleStaggered);
		}
		Foe = Now;
		BossBar.Stop();
		SeenPhase = 1;
		BossDeadAge = 0.f;
		bBarClosed = false;
		if (Now)
		{
			const FBSBossData Data = Now->GetBossData();
			BossName = Data.Name;
			BossEpithet = Data.Epithet;
			Now->OnStaggerChanged.AddUniqueDynamic(this, &UBSNetGuestHudWidget::HandleStagger);
			Now->OnStaggered.AddUniqueDynamic(this, &UBSNetGuestHudWidget::HandleStaggered);
			const float Intro = Now->IntroTimeOverride >= 0.f ? Now->IntroTimeOverride : Data.IntroTime;
			Entry.bStaged = UBSBossStage::RevealOf(Now, -1.f) >= 0.f;
			Entry.RevealS = UBSBossStage::RevealOf(Now, Intro * FMath::Clamp(Tuning.BossRevealShare, 0.f, 1.f));
			Entry.Age = 0.f;
			Entry.Accent = FLinearColor(FColor::FromHex(BossJson.TextOr(Now->BossId.ToString() + TEXT(".model.telegraph"), TEXT("#E0331F"))));
			// Second boss, ou retour en cours de combat : ni carte-titre ni éclair
			const bool bMet = Now->GetBossState() != EBSBossState::Intro;
			Entry.bRevealed = bMet;
			if (bMet)
			{
				Entry.CardAge = 1000.f;
				Entry.FlashAge = 1000.f;
				SeenPhase = Now->GetBossPhase();
			}
			BossBar.Start(Data.PhaseThresholds, bMet ? 0.f : Intro, bMet ? 0.f : Entry.RevealS);
			if (const FBSNetReplicaBoss* Copy = FBSNetReplicaBoss::Of(Now)) { HandleStagger(Copy->GetStaggerShare(), 1.f); }
		}
	}
	const bool bIntro = Now && Now->GetBossState() == EBSBossState::Intro;
	Entry.Bands = FMath::FInterpConstantTo(Entry.Bands, bIntro && UBSBossStage::HoldsView(GetWorld()) ? 1.f : 0.f, Dt, 1.f / FMath::Max(Entry.BandS, 0.05f));
	Entry.CardAge += Dt;
	Entry.FlashAge += Dt;
	const auto Flash = [this](float Alpha, float Trauma)
	{
		Entry.FlashAge = 0.f;
		Entry.FlashAlpha = Alpha;
		Shake(Trauma);
	};
	if (Now && !Entry.bRevealed)
	{
		Entry.Age += Dt;
		if (Entry.Age >= Entry.RevealS || !bIntro)
		{
			Entry.bRevealed = true;
			Entry.CardAge = 0.f;
			Flash(Entry.IntroFlash, Entry.bStaged ? 0.f : Entry.Shake); // mise en scène : secousse déjà jouée par elle
		}
	}
	if (!Now || bBarClosed) { return; }
	if (Now->IsDead() && BossDeadAge <= 0.f) { Flash(Entry.DeathFlash, Entry.DeathShake); }
	BossDeadAge = Now->IsDead() ? BossDeadAge + Dt : 0.f;
	if (BossDeadAge > 1.5f)
	{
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
			Flash(Entry.PhaseFlash, Entry.PhaseShake);
		}
	}
}

void UBSNetGuestHudWidget::WatchThreats(const FBSNetGuestWorld& World, bool bDown)
{
	Threats.Reset();
	const APlayerController* PC = GetOwningPlayer();
	const AActor* Hero = World.GetRig() ? World.GetRig()->GetOwner() : nullptr;
	if (!Hero || !PC || !PC->PlayerCameraManager || World.GetBoard().bEnded || bDown) { return; }
	const FVector2D Size(GetCachedGeometry().GetLocalSize());
	const float Aspect = Size.Y > 1.0 ? static_cast<float>(Size.X / Size.Y) : 16.f / 9.f;
	const FVector Here = Hero->GetActorLocation();
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Facing = PC->PlayerCameraManager->GetCameraRotation();
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	const auto Watch = [&](const FVector& At, FBSMatchThreat::EKind Kind)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.DistM = static_cast<float>(FVector::Dist(Here, At)) / 100.f;
		if (T.DistM > BSMatchPlay::ThreatFarM) { return; }
		T.Way = BSMatchPlay::EdgeWay(Facing.UnrotateVector(At - Eye), TanHalf, Aspect, 0.95f);
		if (T.Way.SizeSquared() > 0.5) { Threats.Add(T); }
	};
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead()) { Watch(It->GetActorLocation(), FBSMatchThreat::EKind::Boss); }
	}
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead()) { Watch(It->GetActorLocation(), It->IsWindingUp() ? FBSMatchThreat::EKind::Windup : FBSMatchThreat::EKind::Foe); }
	}
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (!It->IsReflected() && FVector::DotProduct(It->GetDirection(), Here - At) > 0.0) { Watch(At, FBSMatchThreat::EKind::Shot); }
	}
	constexpr int32 MaxArrows = 4;
	BSMatchPlay::PickThreats(Threats, MaxArrows);
}

void UBSNetGuestHudWidget::HandleStagger(float Value, float Maximum) { BossBar.SetStagger(Value, Maximum); }
void UBSNetGuestHudWidget::HandleStaggered() { BossBar.SetStunned(); }

void UBSNetGuestHudWidget::Feed(int32 Index, const TCHAR* Name, const TCHAR* ActionId, float ReadyShare, bool bGauge, float Dt)
{
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	const UBSSettingsSubsystem* Keys = UBSSettingsSubsystem::Get();
	FCell& Cell = Cells[Index];
	Cell.bShown = ReadyShare >= 0.f;
	Cell.Name = Name;
	Cell.Key = Keys != nullptr ? Keys->KeyLabel(ActionId, PC && PC->IsOnGamepad()) : FString();
	Cell.bGauge = bGauge;
	const float Now = FMath::Clamp(ReadyShare, 0.f, 1.f);
	Cell.SinceReady = Now >= 1.f && Cell.Ready < 1.f ? 0.f : Cell.SinceReady + Dt;
	Cell.Ready = Now;
	if (!bGauge) { Cell.Clock.Update(1.f - Now, Dt); }
}

void UBSNetGuestHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Clock += InDeltaTime;
	WatchMenus();
	Fade.Update(Offer.IsValid() && Offer->IsOfferOpen(), InDeltaTime);
	const FBSNetGuestWorld* World = Guest();
	if (!World || !World->GetBoard().bRunning) { return; }
	const FBSNetGuestBoard& Now = World->GetBoard();
	WatchBoss(*World, InDeltaTime);
	constexpr float ShownFadeS = 0.25f;
	ShownK = FMath::FInterpConstantTo(ShownK, bShown && !Now.bEnded ? 1.f : 0.f, InDeltaTime, 1.f / ShownFadeS);
	Wave.Update(BSNetGuestHudImpl::PhaseOf(Now), Now.Wave, Now.FinalWave, Now.Countdown, InDeltaTime);
	if (!bOptionsPushed)
	{
		bOptionsPushed = true; // héros, caméra et effets sont posés après ce HUD
		ReadOptions();
	}
	const UBSMatchHeroRig* Held = World->GetRig();
	const bool bDown = Held && Held->IsDead();
	SkillsK = FMath::FInterpConstantTo(SkillsK, bDown ? 0.f : 1.f, InDeltaTime, 1.f / FMath::Max(bDown ? Tuning.KoFadeOutS : Tuning.KoFadeInS, 0.01f));
	WatchSight(*World, bDown, InDeltaTime);
	WatchThreats(*World, bDown);
	WatchReading(*World, bDown, InDeltaTime);
	if (!Held) { return; }
	if (IconHero != Held->HeroId.ToString()) { ReadIcons(Held->HeroId.ToString()); }
	Health.Update(Held->GetHealth(), Held->GetMaxHealth(), InDeltaTime);
	const auto Ready = [](float Cooldown) { return Cooldown < 0.f ? -1.f : 1.f - Cooldown; };
	Feed(0, TEXT("Dash"), TEXT("dash"), Ready(Held->GetDashCooldown()), false, InDeltaTime);
	Feed(1, Held->CanRecallBlade() ? TEXT("Rappeler la lame") : TEXT("Compétence"), TEXT("skill"), Ready(Held->GetSkillCooldown()), false, InDeltaTime);
	Feed(2, TEXT("Ultime"), TEXT("ultimate"), Held->GetUltimate(), true, InDeltaTime);
	if (!Held->GetSkillAgain(Again, AgainS, AgainShare)) { Again.Reset(); }
	if (!Held->GetCrescents(Crescents.Total, Crescents.Ready, Crescents.Next)) { Crescents.Total = 0; }
}

void UBSNetGuestHudWidget::WatchReading(const FBSNetGuestWorld& World, bool bDown, float Dt)
{
	const FBSNetGuestBoard& Now = World.GetBoard();
	Reading.Hear(Wave.Banner());
	for (const FBSNetToast& T : Now.Toasts)
	{
		if (T.Serial <= HeardToast) { continue; }
		HeardToast = T.Serial;
		if (!T.bSmall) { Reading.Say(T.Title, T.Sub, T.Color, T.LifeS, T.Kind, Foe.IsValid() && !bBarClosed); }
	}
	FBSHudReading::FNow Live;
	const UBSMatchHeroRig* Held = World.GetRig();
	Live.Hero = Held && !bDown ? Held->GetOwner() : nullptr;
	bool bBack = false;
	for (int32 I = 0; I < CellCount; ++I)
	{
		Live.Ready[I] = Cells[I].bShown ? Cells[I].Ready : -1.f;
		bBack = bBack || (I < 2 && Cells[I].bShown && Cells[I].Ready < 1.f);
	}
	Live.bBusy = Now.Alive > 0 || (Foe.IsValid() && !bBarClosed) || Health.Band() != EBSHpBand::High || Now.HurtAgeS < 1.f || bBack
		|| (Now.Countdown > 0.f && Now.Countdown <= 5.f) || Now.Shop.bOpen || !Now.Shop.Prompt.IsEmpty() || Reading.News.IsShowing() || bDown;
	Live.bHush = Entry.Bands > 0.f || Entry.CardAge < Entry.CardS || bDown || Now.bEnded;
	Live.bDown = bDown;
	for (const ABSBossBase* Big : World.GetBosses()) { Live.See(*Big); } // le second boss compte autant que celui de la barre
	Reading.Update(Live, Dt);
}

// --- Dessin --------------------------------------------------------------------------------------------------------------

int32 UBSNetGuestHudWidget::PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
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

int32 UBSNetGuestHudWidget::PaintSight(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const float A = SightShown * Sight.Alpha * HudAlpha();
	const float Around = HudAlpha() * SkillsK; // rythme et recharges se lisent là, viseur affiché ou non
	if (A <= 0.01f && Around <= 0.01f)
	{
		return Layer;
	}
	FVector2f Mid = FVector2f(Geo.GetLocalSize()) * 0.5f;
	Mid.Y *= 1.f + UBSHeroViewComponent::AimScreenDrop(GetOwningPlayer());
	const float K = S * Sight.Size;
	const float Rim = Sight.Outline * K;
	const float Wide = FMath::Max(Sight.Width * K, 1.f);
	const FLinearColor Light = WithAlpha(Sight.Color, A);
	const FLinearColor Dark(0.f, 0.f, 0.f, A * Sight.OutlineAlpha);
	const auto Bar = [&](const FVector2f& Center, const FVector2f& Size)
	{
		Box(Out, Layer, Geo, Center - Size * 0.5f - FVector2f(Rim, Rim), Size + FVector2f(2.f * Rim, 2.f * Rim), Dark);
		Box(Out, Layer + 1, Geo, Center - Size * 0.5f, Size, Light);
	};
	const float Dot = FMath::Max(2.f * Sight.Dot * K, 2.f);
	Bar(Mid, FVector2f(Dot, Dot));
	const float Long = Sight.Tick * K;
	const float Out4 = (Sight.Gap + Sight.Spread * SightSpread) * K + Long * 0.5f;
	for (const float Side : {-1.f, 1.f})
	{
		Bar(Mid + FVector2f(Side * Out4, 0.f), FVector2f(Long, Wide));
		Bar(Mid + FVector2f(0.f, Side * Out4), FVector2f(Wide, Long));
	}
	if (SightTarget > 0.01f)
	{
		// Ennemi visé et à portée : quatre coins
		const float R = Sight.Target * K;
		const float Leg = R * 0.45f;
		const float Thick = FMath::Max(Sight.TargetWidth * K, 1.f);
		for (const float X : {-1.f, 1.f})
		{
			for (const float Y : {-1.f, 1.f})
			{
				const FVector2f Tip = Mid + FVector2f(X * R, Y * R);
				const TArray<FVector2f> Corner = {Tip - FVector2f(0.f, Y * Leg), Tip, Tip - FVector2f(X * Leg, 0.f)};
				Lines(Out, Layer, Geo, Corner, Thick + 2.f * Rim, WithAlpha(Dark, SightTarget * Sight.TargetAlpha));
				Lines(Out, Layer + 1, Geo, Corner, Thick, WithAlpha(Light, SightTarget * Sight.TargetAlpha));
			}
		}
	}
	return Reading.PaintFocus(Out, Layer + 2, Geo, Pictures, GetOwningPlayer(), Mid, HudScale, Around, bReduceMotion, bPhotosensitive);
}

int32 UBSNetGuestHudWidget::PaintThreats(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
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

int32 UBSNetGuestHudWidget::PaintEntry(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FVector2f Screen(Geo.GetLocalSize());
	if (Entry.Bands > 0.001f)
	{
		const float Tall = Entry.BandPx * S * (bReduceMotion ? 1.f : BSHudMath::EaseOut(Entry.Bands));
		const FLinearColor Black(0.f, 0.f, 0.f, 0.92f * (bReduceMotion ? Entry.Bands : 1.f));
		Box(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Screen.X, Tall), Black);
		Box(Out, Layer, Geo, FVector2f(0.f, Screen.Y - Tall), FVector2f(Screen.X, Tall), Black);
	}
	constexpr float FlashS = 0.45f;
	const float Flash = Entry.FlashAlpha * FMath::Square(FMath::Clamp(1.f - Entry.FlashAge / FlashS, 0.f, 1.f)) * (bPhotosensitive ? 0.2f : 1.f);
	if (Flash > 0.005f)
	{
		Box(Out, Layer + 1, Geo, FVector2f(0.f, 0.f), Screen, WithAlpha(FMath::Lerp(Entry.Accent, FLinearColor::White, 0.55f), Flash));
	}
	if (Entry.CardAge < Entry.CardS && Foe.IsValid() && !Foe->IsDead())
	{
		// Épithète, nom, filet à la couleur du boss ; sous la barre de vie, pour garder le boss visible
		const float A = ToastAlpha(Entry.CardAge, Entry.CardS) * HudOpacity * Fade.Alpha() * ShownK;
		const float In = BSHudMath::EaseOut(FMath::Clamp(Entry.CardAge / 0.35f, 0.f, 1.f));
		const float Cx = Screen.X * 0.5f;
		const FSlateFontInfo SmallF = Readable(BodyFont, Entry.EpithetPx, S, BasePx);
		const FSlateFontInfo BigF = Readable(TitleFont, Entry.NamePx, S, BasePx);
		const FVector2f Small = Measure(Say(BossEpithet), SmallF);
		const FVector2f Big = Measure(Say(BossName), BigF);
		const float Top = Tuning.BannerBossTopPx * S;
		const float Wide = FMath::Max(Big.X, Small.X) + 420.f * S;
		const FLinearColor Ink = WithAlpha(Palette::Ink, 0.72f * A);
		const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
		Gradient(Out, Layer + 2, Geo, FVector2f(Cx - Wide * 0.5f, Top - 12.f * S), FVector2f(Wide, Small.Y + Big.Y + 34.f * S), true, {{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
		TextCentered(Out, Layer + 3, Geo, Cx, Top, Say(BossEpithet), SmallF, WithAlpha(Palette::Copper, A), 2.f * S);
		TextCenteredScaled(Out, Layer + 3, Geo, Cx, Top + Small.Y, Say(BossName), BigF, WithAlpha(Palette::Ivory, A), bReduceMotion ? 1.f : FMath::Lerp(1.18f, 1.f, In), 4.f * S);
		FadedRule(Out, Layer + 3, Geo, FVector2f(Cx, Top + Small.Y + Big.Y + 10.f * S), (bReduceMotion ? 1.f : In) * Wide * 0.8f, FMath::Max(2.f * S, 1.f), WithAlpha(Entry.Accent, A));
	}
	return Layer + 5;
}

void UBSNetGuestHudWidget::Ribbon(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FString& Title,
	const FString& Sub, const FLinearColor& Color, float Alpha, float Scale) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const FSlateFontInfo TitleF = Readable(TitleFont, FMath::Clamp(Tuning.BannerTitlePx, BandTitleMinPx, BandTitleMaxPx), S, BasePx);
	const FSlateFontInfo SubF = Readable(BodyFont, Tuning.BannerSubPx, S, BasePx);
	const FVector2f TitleSize = Measure(Say(Title), TitleF);
	const FVector2f SubSize = Sub.IsEmpty() ? FVector2f(0.f, 0.f) : Measure(Say(Sub), SubF);
	const float Pad = Tuning.BannerPadPx * 0.5f * S;
	const float High = TitleSize.Y + (Sub.IsEmpty() ? 0.f : SubSize.Y + 4.f * S) + 2.f * Pad;
	const float Wide = FMath::Max(FMath::Max(TitleSize.X, SubSize.X) + 420.f * S, 760.f * S);
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.85f * Alpha);
	const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
	Gradient(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f, Top), FVector2f(Wide, High), true, {{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top), Wide * 0.8f, FMath::Max(1.f, S), WithAlpha(Color, 0.75f * Alpha));
	FadedRule(Out, Layer + 1, Geo, FVector2f(Cx, Top + High), Wide * 0.8f, FMath::Max(1.f, S), WithAlpha(Color, 0.75f * Alpha));
	TextCenteredScaled(Out, Layer + 2, Geo, Cx, Top + Pad, Say(Title), TitleF, WithAlpha(Color, Alpha), Scale, 3.f * S);
	if (!Sub.IsEmpty())
	{
		TextCentered(Out, Layer + 2, Geo, Cx, Top + Pad + TitleSize.Y + 4.f * S, Say(Sub), SubF, WithAlpha(Palette::Ivory, 0.9f * Alpha));
	}
}

int32 UBSNetGuestHudWidget::PaintStagger(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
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
		TextCentered(Out, Layer + 3, Geo, Cx, Top + H + 4.f * S, Say(TEXT("ÉTOURDI")), Readable(TitleFont, 22.f, S, BasePx), WithAlpha(FLinearColor::White, A), 2.f * S);
	}
	return Layer + 4;
}

int32 UBSNetGuestHudWidget::PaintHurt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	constexpr float LifeS = 0.9f;
	const FBSNetGuestBoard& Hit = World.GetBoard();
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Hit.HurtAgeS >= LifeS || !Pawn)
	{
		return Layer;
	}
	const FVector To = Hit.HurtFrom - Pawn->GetActorLocation();
	if (To.Size2D() < 1.0)
	{
		return Layer;
	}
	// Arc rouge du côté du coup, relatif au regard : 0 = devant, à droite dans le sens des aiguilles
	const float Turn = FMath::DegreesToRadians(FRotator::NormalizeAxis(To.Rotation().Yaw - PC->GetControlRotation().Yaw));
	const FVector2f Mid = FVector2f(Geo.GetLocalSize()) * 0.5f;
	const float A = FMath::Square(1.f - Hit.HurtAgeS / LifeS) * HudAlpha();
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

int32 UBSNetGuestHudWidget::PaintGauges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, bool bDown) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	FBSRunHudVitals V = FBSRunHudVitals::From(Health, Tint(Palette::HpMid), Tint(Danger(Palette::HpLow)));
	V.Heat = Reading.Beat().Heat;
	V.HeatMax = Reading.Beat().HeatMax;
	TArray<FBSRunHudSlot> Row;
	for (int32 I = 0; I < CellCount; ++I)
	{
		const FCell& Cell = Cells[I];
		FBSRunHudSlot One;
		One.Icon = CellIcons[I];
		One.Name = Cell.Name;
		One.Key = Cell.Key;
		One.bShown = Cell.bShown;
		One.bGauge = Cell.bGauge;
		One.Ready = Cell.Ready;
		One.Seconds = !Cell.bGauge && Cell.Clock.Left() > Tuning.AbilitySecondsMin ? Cell.Clock.Left() : -1.f;
		One.Flash = BSHudMath::FlashAlpha(Cell.SinceReady, Tuning.ReadyFlash);
		if (I == 1 && !bDown)
		{
			One.Again = Again;
			One.AgainS = AgainS;
			One.AgainShare = AgainShare;
		}
		Row.Add(One);
	}
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, Pictures);
	const FBSComfort Comfort = BSComfort::Get();
	const float A = HudAlpha() * CalmAlpha();
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, Reading.Gauges, [&](IBSMenuCanvas& C)
	{
		BSRunHudGauges::PaintVitals(C, GaugeLayout(), V, A, HudScale);
		if (SkillsK <= 0.005f) { return; } // à terre, rien ne cache le corps
		BSRunHudGauges::PaintSlots(C, GaugeLayout(), Row, Crescents, A * FMath::Sin(SkillsK * UE_HALF_PI), HudScale);
	});
	return Canvas.LastLayer();
}

int32 UBSNetGuestHudWidget::PaintBossBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float& OutBottom) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	// Se remplit sous les yeux du joueur, pendant que le reste du HUD est encore effacé
	const float BarA = Fade.Alpha() * HudOpacity * ShownK;
	const FSlateFontInfo NameF = Readable(TitleFont, 30.f, S, BasePx);
	const FVector2f NameSize = TextCentered(Out, Layer, Geo, Cx, 6.f * S, Say(BossName), NameF, WithAlpha(FLinearColor(FColor(255, 217, 153)), BarA), 2.f * S);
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
	OutBottom = Y0 + H + (BossBar.IsStunned() ? 58.f : 34.f) * S;
	BossGuardLabel(Out, Layer + 7, Geo, X0, Y0, W, H, S, BossBar, Readable(TitleFont, 15.f, S, BasePx), BarA);
	return Foe->IsDead() ? Layer + 9 : PaintStagger(Geo, Out, Layer + 9, S, Y0 + H + 10.f * S);
}

BSHudGuides::FStyle UBSNetGuestHudWidget::GuideStyle(float S) const
{
	return BSHudGuides::FStyle{TitleFont, BodyFont, NumberFont, BasePx, S, HudAlpha(), Clock, bReduceMotion};
}

int32 UBSNetGuestHudWidget::PaintGuides(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const
{
	const FBSNetGuestBoard& Now = World.GetBoard();
	const UBSMatchHeroRig* Held = World.GetRig();
	if (Now.Shop.bOpen || Now.bEnded || !Held || Held->IsDead()) { return Layer; }
	TArray<FBSMatchGuide> Guides;
	const FVector Here = Held->GetOwner()->GetActorLocation();
	const ABSMatchMarker* Chest = nullptr;
	for (TActorIterator<ABSMatchMarker> It(GetWorld()); It; ++It)
	{
		if (It->IsLeaving()) { continue; }
		if (It->GetKind() == EBSMatchMark::Chest)
		{
			// Un seul coffre à la fois, le plus proche
			if (!Chest || FVector::DistSquared2D(It->GetActorLocation(), Here) < FVector::DistSquared2D(Chest->GetActorLocation(), Here)) { Chest = *It; }
			continue;
		}
		if (It->GetKind() != EBSMatchMark::Gate) { continue; }
		bool bRift = false;
		FBSMatchGuide Guide;
		Guide.At = It->GetActorLocation() + FVector(0.0, 0.0, 200.0); // milieu de l'arche
		Guide.bGate = true;
		Guide.bAnnounced = !It->IsOpen(bRift);
		Guide.Color = bRift ? ABSMatchDirector::GuideColor(EBSMatchEventType::Breach) : ABSMatchDirector::GuideColor(EBSMatchEventType::Altar);
		Guides.Add(Guide);
	}
	if (Chest)
	{
		FBSMatchGuide Guide;
		Guide.At = Chest->GetActorLocation() + FVector(0.0, 0.0, 140.0);
		Guide.Color = ABSMatchDirector::GuideColor(EBSMatchEventType::Merchant);
		Guides.Add(Guide);
	}
	for (const FBSNetPlace& P : Now.Places)
	{
		if (!P.bSpot || (Chest && P.Seconds >= 0.f)) { continue; } // Faille Instable ouverte : ses coffres prennent la flèche
		FBSMatchGuide Guide;
		Guide.At = BSNetSpace::ToCm(P.At);
		Guide.Title = P.Title;
		Guide.Color = P.Color;
		Guides.Add(Guide);
	}
	return BSHudGuides::Paint(Geo, Out, Layer, GetOwningPlayer(), Guides, GuideStyle(S));
}

int32 UBSNetGuestHudWidget::PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World, float& OutBottom) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FBSNetGuestBoard& Now = World.GetBoard();
	float A = HudAlpha() * Reading.Aside();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const float Right = Screen.X - 40.f * S;
	const FSlateFontInfo ClockF = Readable(NumberFont, 24.f, S, BasePx);
	const FString Remain = BSMatchPlay::WaveLeftText(Now.WaveLeft);
	const bool bBossUp = BossBar.IsRevealed() && Foe.IsValid();
	// La barre d'un boss prend la place de la ligne de vague : ce que la vague dit encore passe devant l'horloge
	FString Clocked = BSMatchPlay::ClockText(Now.PlayedS);
	if (bBossUp && !Remain.IsEmpty()) { Clocked = Remain + TEXT("   ·   ") + Clocked; }
	if (bBossUp && !Now.Special.IsEmpty()) { Clocked = Now.Special + TEXT("   ·   ") + Clocked; }
	const FText Time = Say(Clocked);
	Text(Out, Layer, Geo, FVector2f(Right - Measure(Time, ClockF).X, 28.f * S), Time, ClockF, WithAlpha(Palette::Ivory, 0.9f * A));
	if (!Now.Shop.bOpen) { BSHudGuides::PaintStreak(Geo, Out, Layer, Now.Streak, Now.StreakS / BSMatchRules::StreakGap, GuideStyle(S)); } // l'étal prend la place de la série
	if (bBossUp) { return PaintBossBar(Geo, Out, Layer, S, OutBottom); }

	const FBSWaveLine& L = Wave.Line();
	const FString Seconds = L.Seconds >= 0 ? FString::Printf(TEXT(" dans %d s"), L.Seconds) : FString();
	FString Line;
	switch (L.Kind)
	{
	case EBSWaveLineKind::Prepare: Line = L.Seconds >= 0 ? FString::Printf(TEXT("Prépare-toi : %d"), L.Seconds) : FString(TEXT("Prépare-toi")); break;
	case EBSWaveLineKind::Wave: Line = BSMatchPlay::WaveText(L.Wave, L.Total, Now.Special); break;
	case EBSWaveLineKind::BreakNext:
	case EBSWaveLineKind::BreakFinal: Line = FString(Now.bBossNext || L.Kind == EBSWaveLineKind::BreakFinal ? TEXT("Boss") : TEXT("Vague suivante")) + Seconds; break;
	default: return Layer;
	}
	const FBSNetPlace* Timed = Now.Places.FindByPredicate([](const FBSNetPlace& P) { return P.Seconds >= 0.f; });
	A = HudAlpha() * Reading.Goal(L.Seconds > 0 || Timed || Now.Escort >= 0);
	const FSlateFontInfo LineF = Readable(TitleFont, 30.f, S, BasePx);
	const FVector2f LineSize = TextCentered(Out, Layer, Geo, Cx, 24.f * S, Say(Line), LineF, WithAlpha(FMath::Lerp(Palette::Ivory, FLinearColor::White, Wave.LineFlash()), A), 2.f * S);
	FadedRule(Out, Layer, Geo, FVector2f(Cx, 24.f * S + LineSize.Y + 4.f * S), 260.f * S, FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.6f * A));
	const float Under = 24.f * S + LineSize.Y + 10.f * S;
	OutBottom = Under;
	if (L.Kind == EBSWaveLineKind::Wave)
	{
		FString Counts = FString::FromInt(Now.Alive) + FString(Now.Alive > 1 ? TEXT(" ennemis") : TEXT(" ennemi"));
		if (!Remain.IsEmpty()) { Counts += FString(TEXT("  ·  ")) + Remain; }
		TextCentered(Out, Layer, Geo, Cx, Under, Say(Counts), Readable(BodyFont, 18.f, S, BasePx), WithAlpha(Palette::TextDim, A));
		OutBottom = Under + Row(28.f) * S;
	}
	if (L.Kind == EBSWaveLineKind::BreakNext) { OutBottom += BSHudGuides::PaintComing(Geo, Out, Layer, OutBottom, Now.Special, A, GuideStyle(S)); }
	if (Timed)
	{
		OutBottom += BSHudGuides::PaintEvent(Geo, Out, Layer, OutBottom, BSMatchPlay::EventLine(Timed->Title, Timed->Seconds), Timed->Seconds <= BSMatchPlay::EventUrgentS, GuideStyle(S));
	}
	if (Now.Escort >= 0) { OutBottom = PaintEscort(Geo, Out, Layer, S, OutBottom, World); }
	return Layer + 2;
}

float UBSNetGuestHudWidget::PaintEscort(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	// Trajet du convoi : la jauge monte tant qu'un joueur reste près, sinon le HUD le rappelle
	const FBSNetGuestBoard& Now = World.GetBoard();
	const float A = HudAlpha();
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	const float Wide = 260.f * S;
	const FLinearColor Tone = Now.bEscorted ? Palette::Gold : Palette::TextDim;
	Box(Out, Layer, Geo, FVector2f(Cx - Wide * 0.5f - 2.f * S, Top - 2.f * S), FVector2f(Wide + 4.f * S, 10.f * S), WithAlpha(Palette::Ink, 0.78f * A));
	Box(Out, Layer + 1, Geo, FVector2f(Cx - Wide * 0.5f, Top), FVector2f(Wide * static_cast<float>(Now.Escort) / 100.f, 6.f * S), WithAlpha(Tone, A));
	const FString Words = Now.bEscorted ? FString::Printf(TEXT("Escorte : %d %%"), Now.Escort) : FString(TEXT("Convoi arrêté : reste près de lui pour l'escorter"));
	TextCentered(Out, Layer + 1, Geo, Cx, Top + 12.f * S, Say(Words), Readable(BodyFont, 18.f, S, BasePx), WithAlpha(Now.bEscorted ? Palette::Ivory : Palette::TextDim, A), 2.f * S);
	return Top + 12.f * S + Row(30.f) * S;
}

int32 UBSNetGuestHudWidget::PaintBanners(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World, float Above) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FBSNetGuestBoard& Now = World.GetBoard();
	const bool bFight = Now.Alive > 0 || (Foe.IsValid() && !bBarClosed);
	Layer = Reading.PaintNews(Out, Layer, Geo, FMath::Max(Above + 12.f * S, bFight ? 0.f : (Tuning.BannerTopPx + 30.f) * S), bFight, HudScale, HudAlpha(), bReduceMotion);
	constexpr float RefusalS = 2.5f;
	if (const FString Why = RefusalText(Now.Refusal); !Why.IsEmpty() && Now.RefusalAgeS < RefusalS)
	{
		TextCentered(Out, Layer + 3, Geo, Geo.GetLocalSize().X * 0.5f, Geo.GetLocalSize().Y * 0.59f, Say(Why), Readable(BodyFont, 22.f, S, BasePx),
			WithAlpha(Palette::Ivory, ToastAlpha(Now.RefusalAgeS, RefusalS) * HudOpacity), 2.f * S);
	}
	return Layer + 6;
}

int32 UBSNetGuestHudWidget::PaintNotes(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FSlateFontInfo F = Readable(BodyFont, 20.f, S, BasePx);
	const TArray<FBSNetToast>& Toasts = World.GetBoard().Toasts;
	const float X = Tuning.VitalsLeftPx * S;
	float Y = Geo.GetLocalSize().Y + (Tuning.VitalsTopPx - 130.f) * S; // au-dessus du repère des offres
	int32 Lines = 0;
	for (int32 I = Toasts.Num() - 1; I >= 0 && Lines < 4; --I)
	{
		const FBSNetToast& T = Toasts[I];
		if (!T.bSmall) { continue; }
		const float A = ToastAlpha(T.AgeS, T.LifeS) * HudAlpha();
		const FText Title = Say(T.Title);
		Text(Out, Layer, Geo, FVector2f(X, Y), Title, F, WithAlpha(T.Color, A));
		if (!T.Sub.IsEmpty())
		{
			Text(Out, Layer, Geo, FVector2f(X + Measure(Title, F).X + 14.f * S, Y), Say(T.Sub), F, WithAlpha(Palette::Ivory, 0.85f * A));
		}
		Y -= Row(30.f) * S;
		++Lines;
	}
	return Layer + 1;
}

int32 UBSNetGuestHudWidget::PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Px, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	// Même étal que la partie seule : une ligne par article, à droite, pour garder le héros et l'arène dégagés
	const TArray<FBSNetShop::FItem>& Stock = World.GetBoard().Shop.Stock;
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	// Texte agrandi : tout l'étal grandit d'un bloc, jusqu'à remplir la hauteur de l'écran
	const float Bulk = 98.f + static_cast<float>(Stock.Num()) * 208.f;
	const float S = Px * FMath::Clamp(FMath::Min(BSComfort::Get().TextScale, Screen.Y / Px * 0.86f / FMath::Max(Bulk, 1.f)), 1.f, 1.5f);
	const float W = 420.f * S;
	const float Gap = 12.f * S;
	const float H = 196.f * S;
	const float X = Screen.X - W - 40.f * S;
	const float HeadH = 98.f * S;
	const float Total = HeadH + static_cast<float>(Stock.Num()) * (H + Gap);
	float Y = FMath::Clamp(Screen.Y * 0.8f - Total, 72.f * S, FMath::Max(Screen.Y * 0.2f, 72.f * S));
	const FSlateFontInfo LineF = ReadableFixed(BodyFont, 18.f, S, BasePx);
	const FSlateFontInfo KeyF = ReadableFixed(NumberFont, 20.f, S, BasePx);
	Gradient(Out, Layer, Geo, FVector2f(X - 40.f * S, Y - 10.f * S), FVector2f(W + 80.f * S, HeadH), true,
		{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.15f, WithAlpha(Palette::Ink, 0.7f * A)}, {0.85f, WithAlpha(Palette::Ink, 0.7f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
	Text(Out, Layer + 2, Geo, FVector2f(X, Y - 6.f * S), Say(TEXT("Marchand Louche")), ReadableFixed(TitleFont, 30.f, S, BasePx), WithAlpha(Palette::Ivory, A));
	const FBSNetShop::FItem* Front = Stock.FindByPredicate([](const FBSNetShop::FItem& E) { return !E.bSold; });
	const FString Patter = Front ? FString(TEXT("« ")) + Front->Pitch + TEXT(" »") : FString(TEXT("« Plus rien à vendre. »"));
	WrappedCentered(Out, Layer + 2, Geo, X + W * 0.5f, Y + 34.f * S, W, Patter, LineF, WithAlpha(Palette::TextDim, A), 1.1f, 2);
	Y += HeadH;
	const ABSNetGuestController* Buyer = Cast<ABSNetGuestController>(GetOwningPlayer());
	const int32 Gold = World.GetMine().Wallet.Amount(TEXT("gold"));
	for (int32 I = 0; I < Stock.Num(); ++I)
	{
		const FBSNetShop::FItem& E = Stock[I];
		if (!World.GetBoard().ShopItems.IsValidIndex(I)) { break; }
		const FBSItemDef& Item = World.GetBoard().ShopItems[I];
		const int32 Short = E.Price - Gold;
		const bool bCan = !E.bSold && Short <= 0;
		const float Dim = E.bSold ? 0.4f : 1.f;
		const FLinearColor Tone = WithAlpha(RarityColor(BSOfferMath::RarityFromId(Item.Rarity)), Dim * A);
		Box(Out, Layer, Geo, FVector2f(X, Y), FVector2f(W, H), WithAlpha(Palette::Ink, 0.86f * A));
		Box(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(4.f * S, H), Tone);
		Frame(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(W, H), FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.3f * A));
		const float Mid = X + W * 0.5f;
		const float Room = W - 28.f * S;
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 8.f * S, Room, Item.Name, ReadableFixed(TitleFont, 25.f, S, BasePx), Tone, 1.1f, 1);
		// Rareté et remise en mots : jamais la couleur seule
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 39.f * S, Room, BSMerchantWords::RarityAndDiscount(Item.Rarity, E.Discount / 100.0), LineF, Tone, 1.1f, 1);
		const bool bCursed = !E.Curse.IsEmpty();
		WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 64.f * S, Room, Item.Description, LineF, WithAlpha(Palette::Ivory, 0.9f * Dim * A), 1.1f, bCursed ? 2 : 3);
		if (bCursed) { WrappedCentered(Out, Layer + 2, Geo, Mid, Y + 114.f * S, Room, FString(TEXT("Maudit : ")) + E.Curse, LineF, WithAlpha(Curse, Dim * A), 1.1f, 1); }
		FString Price = TEXT("Vendu");
		if (!E.bSold)
		{
			Price = FString::FromInt(E.Price) + TEXT(" or");
			if (!bCan) { Price += FString(TEXT("  ·  il manque ")) + FString::FromInt(Short); }
		}
		Text(Out, Layer + 2, Geo, FVector2f(X + 16.f * S, Y + H - 34.f * S), Say(Price), KeyF, WithAlpha(bCan ? Palette::Gold : Palette::TextDim, Dim * A));
		if (bCan)
		{
			const FString KeyName = Buyer ? Buyer->KeyOfGuestBuy(I) : FString();
			const float KeyH = 32.f * S;
			BSHudPaint::Key(Out, Layer + 2, Geo, X + W - 14.f * S - KeyWidth(Out, Geo, KeyName, KeyH), Y + H - 22.f * S, KeyName, KeyH, A);
		}
		Y += H + Gap;
	}
	return Layer + 8;
}

int32 UBSNetGuestHudWidget::PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FBSNetShop& Shop = World.GetBoard().Shop;
	const UBSMatchHeroRig* Held = World.GetRig();
	if (World.GetBoard().bEnded || (Held && Held->IsDead())) { return Layer; }
	if (Shop.bOpen) { return PaintStall(Geo, Out, Layer, S, World); }
	if (Shop.Prompt.IsEmpty()) { return Layer; }
	const float A = HudAlpha();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const float Y = Screen.Y * 0.64f;
	const FSlateFontInfo F = Readable(BodyFont, 22.f, S, BasePx);
	const FText Words = Say(Shop.Prompt);
	if (!Shop.bPromptActs)
	{
		TextCentered(Out, Layer, Geo, Cx, Y, Words, F, WithAlpha(Palette::TextDim, A), 2.f * S); // rien à presser : l'information seule
		return Layer + 1;
	}
	const ABSNetGuestController* Player = Cast<ABSNetGuestController>(GetOwningPlayer());
	return BSHudPaint::Prompt(Out, Layer, Geo, Cx, Y, Player ? Player->KeyOfGuestInteract() : FString(), Shop.Prompt, F, S, A);
}

int32 UBSNetGuestHudWidget::PaintDown(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const
{
	using namespace BSHudPaint;
	using namespace BSNetGuestHudImpl;
	const FBSNetMate* Me = World.GetBoard().FindMate(World.GetSetup().MySlot);
	if (!Me || !Me->bDown) { return Layer; }
	const bool bHelped = Me->Revive > 0.f;
	int32 Around = 0;
	for (const FBSNetMate& Mate : World.GetBoard().Mates) { Around += Mate.Slot != Me->Slot && !Mate.bAway ? 1 : 0; }
	const FString Line = BSMatchPlay::DownText(Me->Seconds, false, 0, Around, Me->Revive); // la même phrase que chez l'hôte
	const float Top = Geo.GetLocalSize().Y * 0.42f;
	Ribbon(Geo, Out, Layer, S, Top, TEXT("K.O."), Line, bHelped ? Palette::HpHigh : Danger(Palette::HpLow), HudAlpha(), 1.f);
	BSHudGuides::PaintLesson(Geo, Out, Layer + 3, Top + (bHelped ? 200.f : 164.f) * S, BSBestiaryLines::Fell(Me->Foe), GuideStyle(S));
	if (bHelped)
	{
		// Relève en cours : la jauge se lit plus vite que le chiffre
		const float W = 360.f * S;
		const FVector2f At(Geo.GetLocalSize().X * 0.5f - W * 0.5f, Top + 176.f * S);
		Box(Out, Layer + 3, Geo, At, FVector2f(W, 8.f * S), WithAlpha(Palette::Ink, 0.85f * HudAlpha()));
		Box(Out, Layer + 4, Geo, At, FVector2f(W * FMath::Clamp(Me->Revive, 0.f, 1.f), 8.f * S), WithAlpha(Palette::HpHigh, HudAlpha()));
	}
	return Layer + 5;
}

int32 UBSNetGuestHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	BasePx = BSHudPaint::Scale1080(AllottedGeometry);
	const FBSNetGuestWorld* World = Guest();
	if (bMenuOver || !World || !World->GetBoard().bRunning) { return Layer; }
	if (ShownK <= 0.001f) { return PaintEntry(AllottedGeometry, OutDrawElements, Layer, BasePx); }
	const UBSMatchHeroRig* Held = World->GetRig();
	const float Px = BasePx * HudScale;
	const ABSMatchPlayerController* Hand = Cast<ABSMatchPlayerController>(GetOwningPlayer());
	BSKeyGlyph::SetPadShown(Hand && Hand->IsOnGamepad());
	Layer = PaintEdges(AllottedGeometry, OutDrawElements, Layer);
	Layer = PaintEntry(AllottedGeometry, OutDrawElements, Layer, BasePx);
	Layer = PaintSight(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintGuides(AllottedGeometry, OutDrawElements, Layer, Px, *World);
	Layer = PaintThreats(AllottedGeometry, OutDrawElements, Layer, Px);
	Layer = PaintGauges(AllottedGeometry, OutDrawElements, Layer, Held && Held->IsDead());
	float TopEnd = 0.f;
	Layer = PaintTop(AllottedGeometry, OutDrawElements, Layer, Px, *World, TopEnd);
	Layer = PaintNotes(AllottedGeometry, OutDrawElements, Layer, Px, *World);
	Layer = PaintPrompt(AllottedGeometry, OutDrawElements, Layer, Px, *World);
	Layer = PaintBanners(AllottedGeometry, OutDrawElements, Layer, Px, *World, TopEnd);
	Layer = PaintHurt(AllottedGeometry, OutDrawElements, Layer, Px, *World);
	Layer = Reading.PaintCaptions(OutDrawElements, Layer, AllottedGeometry, GetOwningPlayer(), GaugeLayout(), HudScale, HudAlpha());
	return PaintDown(AllottedGeometry, OutDrawElements, Layer, Px, *World);
}
