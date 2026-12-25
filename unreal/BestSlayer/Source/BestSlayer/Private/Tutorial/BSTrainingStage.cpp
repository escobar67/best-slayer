#include "Tutorial/BSTrainingStage.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Tutorial/BSTrainingController.h"
#include "UI/BSHudDataLoader.h"
#include "UI/BSHudReading.h"

namespace BSTrainingStageDetail
{
	/** Remontée d'une jauge vide (s). */
	constexpr float RefillS = 1.6f;

	template <typename TKit>
	static void Fill(TKit* Kit, float Dt)
	{
		if (Kit != nullptr && Kit->GetUltimateRatio() < 1.f)
		{
			FBSUltimateGauge& Gauge = Kit->MutableKit().GetGauge();
			Gauge.SetCharge(FMath::Min(Gauge.Ratio() + Dt / RefillS, 1.f) * Gauge.MaxCharge);
		}
	}
}

ABSTrainingStage::ABSTrainingStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

bool ABSTrainingStage::Begin(ABSTrainingController& InPlayer)
{
	if (!InPlayer.Attach(this))
	{
		return false;
	}
	Player = &InPlayer;
	FBSFlatJson Hud;
	TArray<FString> Errors;
	FBSHudDataLoader::LoadPalette(UBSGameDataSubsystem::ResolveDataDirectory(), Palette, Errors); // absente : teintes du jeu
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors))
	{
		Aim.Read(Hud);
		SpreadHoldS = Hud.NumberOr(TEXT("aim_cursor.crosshair.spread_hold_s"), SpreadHoldS);
		SpreadBackS = Hud.NumberOr(TEXT("aim_cursor.crosshair.spread_back_s"), SpreadBackS);
	}
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Entraînement : %s"), *Error);
	}
	return true;
}

void ABSTrainingStage::WriteSounds(IBSTrainingOverlay& View)
{
	FBSFlatJson Hud;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors)) { View.Captions.Load(Hud); }
	UBSAudioSubsystem* Audio = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio == nullptr) { return; }
	Audio->OnCueHeard.AddWeakLambda(this, [&View](const FString& CueName, const FVector& At, bool bPlace, const FString& Who)
	{
		if (View.bCaptions) { View.Captions.Hear(CueName, At, bPlace, Who); }
	});
}

ACharacter* ABSTrainingStage::Hero() const
{
	return Player.IsValid() ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
}

UBSMatchHeroRig* ABSTrainingStage::HeroRig() const { return UBSMatchHeroRig::Of(Hero()); }

FVector ABSTrainingStage::HeroFeet() const
{
	const ACharacter* Body = Hero();
	return Body != nullptr ? Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : GetActorLocation();
}

void ABSTrainingStage::ReadHero(IBSTrainingOverlay& View) const
{
	const ABSTrainingController* PC = Player.Get();
	const UBSMatchHeroRig* R = HeroRig();
	if (PC == nullptr || R == nullptr)
	{
		return;
	}
	View.Env.bPad = PC->IsOnGamepad();
	View.Env.bReduceMotion = PC->GetSettings().bReduceMotion;
	View.Env.bPhotosensitive = PC->GetSettings().bPhotosensitive;
	View.Opacity = PC->GetSettings().HudOpacity;
	View.Scale = PC->GetSettings().HudScale;
	View.Aim = Aim;
	View.Aim.bOn = Aim.bOn && UBSSettingsSubsystem::Current().bAimCursor;
	View.Aim.Size *= View.Scale;
	View.Aim.Drop = UBSHeroViewComponent::AimScreenDrop(PC);
	FBSTrainingHero& Out = View.Hero;
	if (Out.Id.IsEmpty())
	{
		Out.Id = R->HeroId.ToString();
		if (const FBSMenuHero* Known = PC->GetCatalog().Hero(Out.Id))
		{
			Out.Name = Known->Name;
			Out.Color = Known->Color;
		}
	}
	Out.Level = GetHeroLevel();
	Out.Health = R->GetHealth();
	Out.MaxHealth = R->GetMaxHealth();
	Out.Dash = R->GetDashCooldown();
	Out.Skill = R->GetSkillCooldown();
	Out.Ultimate = R->GetUltimate();
	Out.Beat = FBSHudReading::BeatOf(*R->GetOwner());
	Out.Lock = FBSHudReading::LockOf(PC);
	if (!R->GetSkillAgain(Out.Again, Out.AgainS, Out.AgainShare)) { Out.Again.Reset(); }
	if (!R->GetCrescents(Out.Crescents.Total, Out.Crescents.Ready, Out.Crescents.Next)) { Out.Crescents.Total = 0; }
	View.bCaptions = PC->GetSettings().bCaptions;
	View.Ear = R->GetOwner()->GetActorLocation();
	View.EarYaw = static_cast<float>(PC->GetControlRotation().Yaw);
	Out.Spread = 1.f - FMath::Clamp((R->SinceAttack() - SpreadHoldS) / FMath::Max(SpreadBackS, 0.01f), 0.f, 1.f);
}

void ABSTrainingStage::RefillUltimate(float Dt) const
{
	const ACharacter* Body = Hero();
	if (Body == nullptr)
	{
		return;
	}
	BSTrainingStageDetail::Fill(Body->FindComponentByClass<UBSHeroCombatComponent>(), Dt);
	BSTrainingStageDetail::Fill(Body->FindComponentByClass<UBSSevereKitComponent>(), Dt);
	BSTrainingStageDetail::Fill(Body->FindComponentByClass<UBSDemain9KitComponent>(), Dt);
	BSTrainingStageDetail::Fill(Body->FindComponentByClass<UBSBrecheComponent>(), Dt);
}

FBSMenuColor ABSTrainingStage::Adapted(const FBSMenuColor& Color) const
{
	const int32 Mode = Player.IsValid() ? FMath::Clamp(Player->GetSettings().Colorblind, 0, 3) : 0;
	const FBSRgb Seen = Palette.Adapt(FBSRgb{Color.R, Color.G, Color.B}, static_cast<EBSColorblindMode>(Mode));
	return FBSMenuColor{Seen.R, Seen.G, Seen.B, Color.A};
}

void ABSTrainingStage::PlayCue(const TCHAR* CueName) const
{
	UBSAudioSubsystem::Cue(this, FString(CueName), FVector::ZeroVector, FString(), false, false);
}

void ABSTrainingStage::PlayAt(const TCHAR* EventId, const FVector& At) const
{
	if (UBSAudioSubsystem* Audio = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		Audio->PlayEvent(FString(EventId), At, true);
	}
}

void ABSTrainingStage::PlayCueAt(const TCHAR* CueName, const FVector& At, const FString& Who) const
{
	UBSAudioSubsystem::Cue(this, FString(CueName), At, Who);
}
