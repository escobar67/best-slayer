#include "Hero/Control/BSHeroLockComponent.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/UserWidget.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSInputBinder.h"
#include "Core/BSSettingsSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSPresentationData.h"
#include "UI/Hud/BSLockMarkWidget.h"
#include "UI/Menus/BSMenuHubActor.h"

namespace
{
	constexpr int32 LockMarkZ = 8; // sous le HUD (10) et les cartes (20)
	constexpr double LockCm = 100.0;

	float LockHalfCm(const AActor& Foe)
	{
		const UCapsuleComponent* Body = Foe.FindComponentByClass<UCapsuleComponent>();
		return Body ? Body->GetScaledCapsuleHalfHeight() : 90.f;
	}

	/** Haut du corps visé, borné : un boss géant se vise au milieu, un petit à hauteur de poitrine. */
	FVector LockPoint(const AActor& Foe)
	{
		const double Half = static_cast<double>(LockHalfCm(Foe));
		return Foe.GetActorLocation() + FVector(0.0, 0.0, FMath::Min(Half * 0.15, 20.0));
	}

	int32 LockIdOf(const AActor& Foe) { return static_cast<int32>(Foe.GetUniqueID()) + 1; }

	bool LockDead(const AActor& Foe)
	{
		if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(&Foe)) { return Enemy->IsDead(); }
		if (const ABSBossBase* Boss = Cast<ABSBossBase>(&Foe)) { return Boss->IsDead(); }
		const UBSMatchHeroRig* Rival = UBSMatchHeroRig::Of(&Foe);
		return Rival && Rival->IsDead();
	}
}

void UBSHeroLockComponent::BeginPlay()
{
	Super::BeginPlay();
	Arm = GetOwner()->FindComponentByClass<USpringArmComponent>();
	Kit.Bind(GetOwner());
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), Json, Errors)) { Config.Load(Json, Errors); }
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Verrouillage de cible : %s"), *Error); }
}

void UBSHeroLockComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Mark) { Mark->RemoveFromParent(); }
	Mark = nullptr;
	Super::EndPlay(EndPlayReason);
}

void UBSHeroLockComponent::Release()
{
	Lock.Release();
	Held = nullptr;
	Mouse = FVector2D::ZeroVector;
}

bool UBSHeroLockComponent::TakeLook(float YawDeg, float PitchDeg)
{
	if (!Lock.IsTurning()) { return false; }
	// Cible tenue, le geste ne tourne plus la caméra : il désigne un côté, même quand l'axe horizontal est inversé
	const float Side = UBSSettingsSubsystem::Current().bInvertX ? -YawDeg : YawDeg;
	Mouse += FVector2D(static_cast<double>(Side), static_cast<double>(PitchDeg));
	return Lock.IsOn();
}

TArray<AActor*> UBSHeroLockComponent::Reachable() const
{
	TArray<AActor*> Out;
	const double Reach = static_cast<double>(Config.KeepM) * LockCm;
	if (const UBSHeroViewComponent* Look = GetOwner()->FindComponentByClass<UBSHeroViewComponent>())
	{
		for (ACharacter* Foe : Look->FoeBodies(Reach, true, true)) { Out.Add(Foe); }
	}
	// Les mannequins de l'entraînement : c'est là qu'on apprend à fixer
	for (TActorIterator<ABSMenuHubDummy> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), GetOwner()->GetActorLocation()) <= Reach) { Out.Add(*It); }
	}
	return Out;
}

void UBSHeroLockComponent::Gather(const FVector& Eye, bool bAll)
{
	Foes.Reset();
	const UWorld* World = GetWorld();
	if (!World) { return; }
	TArray<AActor*> Bodies;
	if (bAll) { Bodies = Reachable(); }
	else if (AActor* Mine = Held.Get()) { Bodies.Add(Mine); }
	const FCollisionQueryParams Query(FName(TEXT("BSHeroLock")), false, GetOwner());
	for (AActor* Foe : Bodies)
	{
		const ABSBossBase* Boss = Cast<ABSBossBase>(Foe);
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Foe);
		if (LockDead(*Foe) || (Boss && Boss->GetBossState() == EBSBossState::Intro)) { continue; }
		FBSLockFoe One;
		One.Id = LockIdOf(*Foe);
		One.At = LockPoint(*Foe);
		One.HeightM = LockHalfCm(*Foe) * 2.f / 100.f;
		One.bBig = Boss != nullptr || (Enemy && Enemy->IsElite());
		One.bRival = !Boss && !Enemy && Cast<ACharacter>(Foe) != nullptr;
		One.bSeen = !World->LineTraceTestByObjectType(Eye, One.At, FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		Foes.Add(One);
	}
}

void UBSHeroLockComponent::Drive(APlayerController& Player, const FVector2D& Stick, const FBSLookScale& Scale, bool bCanAct, float Dt)
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const USpringArmComponent* Boom = Arm.Get();
	if (!Config.bOn || !Hero || !Boom || !Player.IsLocalController()) { return; }
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const UBSHeroEntranceComponent* Show = Hero->FindComponentByClass<UBSHeroEntranceComponent>();
	const UBSHeroLensComponent* Shots = Hero->FindComponentByClass<UBSHeroLensComponent>();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Hero);
	if (Kit.IsDead() || (Show && Show->IsLocked()) || (Rig && Rig->IsEndShot()))
	{
		Release();
		return;
	}
	// Un plan ou l'arrivée d'un boss tient l'image : la prise attend, sans rien tourner
	if (UBSBossStage::HoldsView(GetWorld()) || (Shots && Shots->IsShotActive()))
	{
		Mouse = FVector2D::ZeroVector;
		return;
	}
	FBSLockHands Hands;
	Hands.bHeld = !bCanAct || UBSInputBinder::IsDown(Player, TEXT("lock_target"));
	if (bCanAct)
	{
		Hands.bPressed = UBSInputBinder::WasJustPressed(Player, TEXT("lock_target"));
		Hands.Step = (UBSInputBinder::WasJustPressed(Player, TEXT("target_next")) ? 1 : 0) - (UBSInputBinder::WasJustPressed(Player, TEXT("target_prev")) ? 1 : 0);
		const float DegS = FMath::RadiansToDegrees(FBSPresentationData::Get().GamepadRadS);
		Hands.Stick = Stick;
		Hands.Mouse = Mouse + FVector2D(0.0, Stick.Y * static_cast<double>(Scale.PadY * DegS * Dt));
	}
	Mouse = FVector2D::ZeroVector;
	if (!Lock.IsTurning() && !Lock.IsWaiting() && !Hands.bPressed) { return; }

	const FRotator Look = Player.GetControlRotation().GetNormalized();
	FBSLockView View;
	View.Pivot = Boom->GetComponentLocation();
	View.YawDeg = static_cast<float>(Look.Yaw);
	View.PitchDeg = static_cast<float>(Look.Pitch);
	View.ShoulderCm = static_cast<float>(Boom->SocketOffset.Y);
	View.FacingDeg = static_cast<float>(Hero->GetActorRotation().Yaw);
	View.bCalm = Mine.bReduceMotion;
	// Depuis la tête du héros, pas depuis l'objectif : un pilier dans son dos ne cache pas sa cible
	const bool bAll = !Lock.IsOn() || Hands.Step != 0 || !Hands.Mouse.IsNearlyZero() || !Stick.IsNearlyZero();
	Gather(View.Pivot, bAll && !(Lock.IsHoming() && !Hands.bPressed));
	const FBSHeroLock::EEvent Event = Lock.Step(Config, Mine.LockMode, Mine.bLockNext, Hands, View, Foes, Dt);
	const FBSLockFoe* Now = Foes.FindByPredicate([this](const FBSLockFoe& One) { return One.Id == Lock.GetTarget(); });
	if (Event == FBSHeroLock::EEvent::Took || Event == FBSHeroLock::EEvent::Switched)
	{
		AgeS = 0.f;
		Held = nullptr;
		for (AActor* Foe : Reachable())
		{
			if (LockIdOf(*Foe) == Lock.GetTarget()) { Held = Foe; }
		}
		SeatMark(Player);
	}
	AgeS += Dt;
	bRival = Now && Now->bRival;
	Announce(Event);
	if (!Lock.IsOn()) { Held = nullptr; }
	if (!Lock.IsTurning()) { return; }
	Player.SetControlRotation(FRotator(static_cast<double>(Lock.GetPitch()), static_cast<double>(Lock.GetYaw()), 0.0));
}

void UBSHeroLockComponent::Announce(FBSHeroLock::EEvent Event)
{
	const FVector At = GetOwner()->GetActorLocation();
	if (Event == FBSHeroLock::EEvent::Took) { UBSAudioSubsystem::Cue(this, FString(TEXT("ui.lock_take")), At); }
	else if (Event == FBSHeroLock::EEvent::Switched) { UBSAudioSubsystem::Cue(this, FString(TEXT("ui.lock_switch")), At); }
}

bool UBSHeroLockComponent::AimPoint(const FVector& From, const FVector& Axis, FVector& OutAt) const
{
	const AActor* Foe = Held.Get();
	if (!Foe || !Lock.IsOn() || bRival || Lock.GetGrip() < 0.95f || !UBSSettingsSubsystem::Current().bAimAssist) { return false; }
	OutAt = LockPoint(*Foe);
	return FBSHeroAimRules::AngleDeg(Axis, OutAt - From) <= Config.AimDeg;
}

bool UBSHeroLockComponent::GetMark(FVector& OutAt, float& OutHalfCm, float& OutAgeS, float& OutGrip) const
{
	const AActor* Foe = Held.Get();
	const APawn* Hero = Cast<APawn>(GetOwner());
	const APlayerController* Player = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (!Foe || !Lock.IsOn() || !Player || Player->GetViewTarget() != Hero || UBSBossStage::HoldsView(GetWorld())) { return false; }
	OutHalfCm = LockHalfCm(*Foe);
	// Sur un géant, la pince monte au torse : au milieu, elle se perdait entre les jambes
	OutAt = LockPoint(*Foe) + FVector(0.0, 0.0, OutHalfCm > 150.f ? static_cast<double>(OutHalfCm) * 0.5 : 0.0);
	OutAgeS = AgeS;
	OutGrip = Lock.GetGrip();
	return true;
}

void UBSHeroLockComponent::SeatMark(APlayerController& Player)
{
	if (Mark || !Player.GetLocalPlayer()) { return; }
	Mark = CreateWidget<UBSLockMarkWidget>(&Player, UBSLockMarkWidget::StaticClass());
	if (!Mark) { return; }
	Mark->Source = this;
	Mark->SetVisibility(ESlateVisibility::HitTestInvisible);
	Mark->AddToViewport(LockMarkZ);
}
