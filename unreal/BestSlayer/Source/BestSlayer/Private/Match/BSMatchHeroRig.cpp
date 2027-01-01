#include "Match/BSMatchHeroRig.h"
#include "Core/BSLangue.h"

#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossAdaptive.h"
#include "Bosses/BSBossBase.h"
#include "Camera/CameraComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineGlobals.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroArmComponent.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Hero/Common/BSHeroReflexLink.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Items/BSHeroItemsComponent.h"
#include "Match/BSBuildFormComponent.h"
#include "Match/BSMatchLoot.h"
#include "Match/BSMatchPlayerController.h"
#include "Net/BSNetForeseen.h"
#include "Presentation/BSBossStage.h"
#include "Vfx/BSAaaWorld.h"
#include "Presentation/BSPresentationData.h"
#include "Progression/BSItemCatalog.h"
#include "Waves/BSMatchFeed.h"

namespace
{
	/** Plan du héros à terre (s). */
	constexpr float MatchDownShotS = 2.6f;
	/** Ultime de Sévère : bras levés et flammes tiennent dans l'image, on voit qui brûle (cm de recul, tenue après le lâcher en s). */
	constexpr float MatchCrownArmCm = 150.f;
	constexpr float MatchCrownHoldS = 0.9f;
}

UBSMatchHeroRig::UBSMatchHeroRig()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Après le kit (secousse et coup de caméra de l'image) et le mouvement
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UBSMatchHeroRig* UBSMatchHeroRig::Build(ACharacter& Hero, FName InHeroId, bool bWithCamera)
{
	UBSMatchHeroRig* Rig = Hero.CreateDefaultSubobject<UBSMatchHeroRig>(TEXT("MatchRig"));
	Rig->HeroId = InHeroId;
	Rig->bOwnsCamera = bWithCamera;
	if (bWithCamera)
	{
		USpringArmComponent* NewArm = Hero.CreateDefaultSubobject<UBSHeroArmComponent>(TEXT("CameraArm"));
		NewArm->SetupAttachment(Hero.GetRootComponent());
		NewArm->bUsePawnControlRotation = true;
		NewArm->bDoCollisionTest = true;
		NewArm->bEnableCameraLag = false;
		NewArm->ProbeChannel = ECC_Camera;
		UCameraComponent* NewEye = Hero.CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
		NewEye->SetupAttachment(NewArm, USpringArmComponent::SocketName);
		NewEye->bUsePawnControlRotation = false;
		Hero.bUseControllerRotationYaw = false;
		Hero.bUseControllerRotationPitch = false;
		Hero.bUseControllerRotationRoll = false;
	}
	return Rig;
}

UBSMatchHeroRig* UBSMatchHeroRig::Of(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UBSMatchHeroRig>() : nullptr;
}

void UBSMatchHeroRig::BeginPlay()
{
	Super::BeginPlay();
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	Body = Hero;
	if (!Hero)
	{
		return;
	}
	Severe = Hero->FindComponentByClass<UBSSevereKitComponent>();
	Demain9 = Hero->FindComponentByClass<UBSDemain9KitComponent>();
	Breche = Hero->FindComponentByClass<UBSBrecheComponent>();
	Fantassin = Hero->FindComponentByClass<UBSHeroCombatComponent>();
	if (UBSSevereKitComponent* K = Severe.Get()) 
	{
		K->OnHeroReflex.AddUObject(this, &UBSMatchHeroRig::HandleReflex);
		K->OnRosterHitBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleRosterHit);
		K->OnHitFeedbackBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHitFeedback);
		K->OnSevereEventBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleSevereEvent);
		K->OnHeroHurtBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHurt);
	}
	if (UBSDemain9KitComponent* K = Demain9.Get()) 
	{
		K->OnHeroReflex.AddUObject(this, &UBSMatchHeroRig::HandleReflex);
		K->OnDemain9HitBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleDemain9Hit);
		K->OnHitFeedbackBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHitFeedback);
		K->OnDemain9EventBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleDemain9Event);
		K->OnHeroHurtBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHurt);
	}
	if (UBSBrecheComponent* K = Breche.Get()) 
	{
		K->OnHeroReflex.AddUObject(this, &UBSMatchHeroRig::HandleReflex);
		K->OnHitLanded.AddUObject(this, &UBSMatchHeroRig::HandleBrecheHit);
		K->OnHitFeedbackBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHitFeedback);
		K->OnBrecheEvent.AddUObject(this, &UBSMatchHeroRig::HandleBrecheEvent);
		K->OnHeroHurtBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleBrecheHurt);
	}
	if (UBSHeroCombatComponent* K = Fantassin.Get()) 
	{
		K->OnHeroReflex.AddUObject(this, &UBSMatchHeroRig::HandleReflex);
		K->OnHitLanded.AddUObject(this, &UBSMatchHeroRig::HandleFantassinHit);
		K->OnCombatEvent.AddUObject(this, &UBSMatchHeroRig::HandleFantassinEvent);
		K->OnHitFeedbackBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHitFeedback);
		K->OnFantassinEvent.AddUObject(this, &UBSMatchHeroRig::HandleFantassinKit);
		K->OnHeroHurtBP.AddUniqueDynamic(this, &UBSMatchHeroRig::HandleHurt);
	}

	const UGameInstance* Game = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr)
	{
		CameraData = Data->GetData().Camera;
	}
	TArray<FString> Errors;
	bHaptics = BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), FeedbackJson, Errors) && Haptics.Load(FeedbackJson, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Vibrations : %s"), *Error); }
	Eye = Hero->FindComponentByClass<UCameraComponent>();
	if (!bOwnsCamera)
	{
		return;
	}
	Arm = Hero->FindComponentByClass<USpringArmComponent>();
	if (USpringArmComponent* A = Arm.Get())
	{
		const float HalfHeight = Hero->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		A->SetRelativeLocation(FVector(0.f, 0.f, CameraData.PivotHeight * 100.f - HalfHeight));
		A->TargetArmLength = CameraData.Distance * 100.f;
		A->SocketOffset = FVector(0.f, CameraData.ShoulderOffset * 100.f, 0.f);
		A->ProbeSize = FMath::Max(CameraData.ProbeRadius * 100.f, 5.f);
	}
	// Le pion est possédé avant BeginPlay : caméra dans son dos, au tangage des données
	if (AController* C = Hero->GetController())
	{
		C->SetControlRotation(FRotator(CameraData.PitchDeg, Hero->GetActorRotation().Yaw, 0.f));
	}
}

void UBSMatchHeroRig::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBSBrecheComponent* K = Breche.Get()) { K->OnHitLanded.RemoveAll(this); K->OnBrecheEvent.RemoveAll(this); }
	if (UBSHeroCombatComponent* K = Fantassin.Get()) { K->OnHitLanded.RemoveAll(this); K->OnCombatEvent.RemoveAll(this); }
	Super::EndPlay(EndPlayReason);
}

template <typename TFn>
void UBSMatchHeroRig::WithKit(TFn&& Fn) const
{
	if (UBSSevereKitComponent* S = Severe.Get()) { Fn(*S); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { Fn(*D); }
	else if (UBSBrecheComponent* B = Breche.Get()) { Fn(*B); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { Fn(*F); }
}

// --- Entrées --------------------------------------------------------------------------------------------------------

void UBSMatchHeroRig::PressAttack()
{
	if (IsDeaf()) { return; }
	Commands.Pressed |= FBSMatchCommands::Attack;
	WithKit([](auto& K) { K.PressAttack(); });
}

void UBSMatchHeroRig::PressDash()
{
	if (IsDeaf()) { return; }
	Commands.Pressed |= FBSMatchCommands::Dash;
	WithKit([](auto& K) { K.PressDash(); });
}

void UBSMatchHeroRig::PressJump()
{
	if (IsDeaf()) { return; }
	Commands.Pressed |= FBSMatchCommands::Jump;
	WithKit([](auto& K) { K.PressJump(); });
}

void UBSMatchHeroRig::SetAttackHeld(bool bHeld)
{
	const bool bOn = bHeld && !IsDeaf();
	Commands.bAttackHeld = bOn;
	if (UBSSevereKitComponent* S = Severe.Get()) { S->SetAttackHeld(bOn); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { D->SetAttackHeld(bOn); }
	if (UBSBrecheComponent* B = Breche.Get()) { B->SetAttackHeld(bOn); }
	if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->SetAttackHeld(bOn); }
}

void UBSMatchHeroRig::PressSkill()
{
	if (IsDeaf()) { return; }
	Commands.Pressed |= FBSMatchCommands::Skill;
	if (UBSSevereKitComponent* S = Severe.Get()) { S->PressSkill(); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { D->PressSkill(); }
	if (UBSBrecheComponent* B = Breche.Get()) { B->PressSkill(); }
	if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->PressSkill(); }
}

void UBSMatchHeroRig::PressUltimate()
{
	if (IsDeaf()) { return; }
	Commands.Pressed |= FBSMatchCommands::Ultimate;
	if (UBSSevereKitComponent* S = Severe.Get()) { S->PressUltimate(); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { D->PressUltimate(); }
	if (UBSBrecheComponent* B = Breche.Get()) { B->PressUltimate(); }
	if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->PressUltimate(); }
}

void UBSMatchHeroRig::SetMove(const FVector& WorldDir)
{
	const FVector Dir = IsDeaf() ? FVector::ZeroVector : WorldDir;
	HeldMove = Dir;
	WithKit([&Dir](auto& K) { K.SetMoveInput(Dir); });
}

void UBSMatchHeroRig::SetAim(float YawDeg, float PitchDeg)
{
	if (!bInputLocked)
	{
		LookYaw = YawDeg;
		Commands.AimYaw = YawDeg;
		Commands.AimPitch = PitchDeg;
		WithKit([YawDeg, PitchDeg](auto& K) { K.SetAimYaw(YawDeg); K.SetAimPitch(PitchDeg); });
	}
}

void UBSMatchHeroRig::SetAimAssist(bool bOn)
{
	WithKit([bOn](auto& K) { K.bMeleeAimAssist = bOn; });
}

void UBSMatchHeroRig::AbandonCharge()
{
	Commands.Pressed |= FBSMatchCommands::Abandon;
	WithKit([](auto& K) { K.AbandonCharge(); });
}

FBSMatchCommands UBSMatchHeroRig::TakeCommands()
{
	FBSMatchCommands Out = Commands;
	Out.Move = HeldMove;
	Commands.Pressed = 0;
	return Out;
}

void UBSMatchHeroRig::ReleaseAttack(const AActor* Actor)
{
	if (UBSMatchHeroRig* Rig = Of(Actor))
	{
		Rig->AbandonCharge();
		Rig->SetAttackHeld(false);
	}
	else if (UBSHeroCombatComponent* Combat = Actor ? Actor->FindComponentByClass<UBSHeroCombatComponent>() : nullptr)
	{
		Combat->AbandonCharge();
		Combat->SetAttackHeld(false);
	}
}

void UBSMatchHeroRig::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
	if (bLocked)
	{
		SetMove(FVector::ZeroVector);
		SetAttackHeld(false);
		Commands.Pressed = FBSMatchCommands::Abandon;
		WithKit([](auto& K) { K.StandDown(); });
	}
}

void UBSMatchHeroRig::HoldForGesture(float Seconds)
{
	constexpr float LostWordS = 0.5f;
	const bool bWas = IsHeldByGesture();
	GestureS = Seconds > 0.f ? Seconds + LostWordS : 0.f;
	if (IsHeldByGesture() && !bWas && !bInputLocked)
	{
		SetMove(FVector::ZeroVector);
		SetAttackHeld(false);
		Commands.Pressed = FBSMatchCommands::Abandon;
		WithKit([](auto& K) { K.StandDown(); });
	}
}

// --- Lecture --------------------------------------------------------------------------------------------------------

bool UBSMatchHeroRig::IsReady() const
{
	bool bOut = false;
	WithKit([&bOut](const auto& K) { bOut = K.IsConfigured(); });
	return bOut;
}

bool UBSMatchHeroRig::IsDead() const
{
	bool bOut = false;
	WithKit([&bOut](const auto& K) { bOut = K.IsConfigured() && K.IsDead(); });
	return bOut;
}

float UBSMatchHeroRig::GetHealth() const
{
	float Out = 0.f;
	WithKit([&Out](const auto& K) { Out = K.GetHealth(); });
	return Out;
}

float UBSMatchHeroRig::GetMaxHealth() const
{
	float Out = 0.f;
	WithKit([&Out](const auto& K) { Out = K.GetMaxHealth(); });
	return Out;
}

float UBSMatchHeroRig::GetDashCooldown() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().GetBody().GetDash().CooldownRatio(); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->GetDashCooldownRatio(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetDashCooldownRatio(); }
	if (const UBSHeroCombatComponent* F = Fantassin.Get()) { return F->GetDashCooldownRatio(); }
	return -1.f;
}

float UBSMatchHeroRig::GetSkillCooldown() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetSkillCooldownRatio(); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->GetSkillCooldownRatio(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetSkillCooldownRatio(); }
	if (const UBSHeroCombatComponent* F = Fantassin.Get()) { return F->GetSkillCooldownRatio(); }
	return -1.f;
}

bool UBSMatchHeroRig::CanRecallBlade() const
{
	const UBSHeroCombatComponent* F = Fantassin.Get();
	if (!F || !F->CanRecallBlade()) { return false; }
	// Une lame qui revient déjà ne se rappelle plus : la case s'éteint avec elle
	for (const FBSBlade& B : F->GetKit().GetBlades())
	{
		if (!B.bFromUlt && !B.bReturning) { return true; }
	}
	return false;
}

float UBSMatchHeroRig::GetUltimate() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetUltimateRatio(); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->GetUltimateRatio(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetUltimateRatio(); }
	if (const UBSHeroCombatComponent* F = Fantassin.Get()) { return F->GetUltimateRatio(); }
	return -1.f;
}

bool UBSMatchHeroRig::GetSkillAgain(FString& OutWord, float& OutSeconds, float& OutShare) const
{
	if (const UBSDemain9KitComponent* D = Demain9.Get(); D && D->HasSkillRecast())
	{
		OutWord = BS_TR("Retour");
		OutShare = FMath::Max(D->GetKit().AnchorRatio(), 0.f);
		OutSeconds = D->GetKit().RecastSeconds();
		return true;
	}
	if (const UBSBrecheComponent* B = Breche.Get(); B && B->IsGuarding())
	{
		OutWord = BS_TR("Lancer les remparts");
		OutSeconds = B->GetKit().GuardLeftSeconds();
		OutShare = FMath::Clamp(OutSeconds / FMath::Max(B->GetKit().GetConfig().GuardTime, 0.01f), 0.f, 1.f);
		return true;
	}
	if (CanRecallBlade())
	{
		// Pas de compte à rebours : le rappel reste possible tant que la lame est dehors
		OutWord = BS_TR("Rappeler la lame");
		OutSeconds = 0.f;
		OutShare = -1.f;
		return true;
	}
	return false;
}

bool UBSMatchHeroRig::GetCrescents(int32& OutTotal, int32& OutReady, int32& OutNext) const
{
	const UBSSevereKitComponent* S = Severe.Get();
	if (!S)
	{
		return false;
	}
	const FBSSevereCrescents& Moons = S->GetKit().GetCrescents();
	OutTotal = Moons.Count();
	OutReady = Moons.ReadyCount();
	OutNext = Moons.NextStep();
	return true;
}

float UBSMatchHeroRig::GetReachM() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().GetConfig().Range; }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->GetKit().GetConfig().Range; }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetKit().GetConfig().Range; }
	if (const UBSHeroCombatComponent* F = Fantassin.Get()) { return F->GetCombat().SwordReach(); }
	return 0.f;
}

void UBSMatchHeroRig::NoteAttack() { LastAttackAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0; }

float UBSMatchHeroRig::SinceAttack() const
{
	return GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds() - LastAttackAt) : 100.f;
}

int32 UBSMatchHeroRig::TakeDamageDealt()
{
	const int32 Out = DamageDealt;
	DamageDealt = 0;
	return Out;
}

bool UBSMatchHeroRig::WasStruck() const
{
	constexpr double FreshS = 0.1; // le directeur relève les PV à l'image suivante
	return GetWorld() && GetWorld()->GetTimeSeconds() - StruckAt < FreshS;
}

int32 UBSMatchHeroRig::TakeHealthLost()
{
	const int32 Out = FMath::FloorToInt(HealthLost);
	HealthLost -= static_cast<float>(Out);
	return Out;
}

namespace
{
	bool IsEmpoweredHit(const FBSRosterHitInfo&) { return false; } // Sévère n'en a pas
	bool IsEmpoweredHit(const FBSDemain9HitInfo& Hit) { return Hit.bEmpowered; }
	bool IsEmpoweredHit(const FBSBrecheHitInfo& Hit) { return Hit.bEmpowered; }

	template <typename THit>
	FBSMatchHit MatchHitOf(const THit& Hit)
	{
		FBSMatchHit Out;
		Out.Target = Hit.Target.Get();
		Out.Damage = Hit.FinalDamage;
		Out.bCrit = Hit.bCrit;
		Out.bArea = Hit.bArea;
		Out.bEmpowered = IsEmpoweredHit(Hit);
		Out.Tag = Hit.Tag;
		Out.DamageType = Hit.DamageType;
		Out.Direction = Hit.Direction;
		return Out;
	}
}

void UBSMatchHeroRig::NoteDealt(const FString& Tag, int32 Damage)
{
	if (FBSNetForeseen::IsGuessing()) { return; } // coup deviné par l'invité : compté quand l'hôte le confirme
	DamageDealt += Damage;
	// Le relevé de fin est celui du joueur de ce poste, pas la somme de l'équipe
	UBSMatchFeed* Feed = Body.IsValid() && Body->IsLocallyControlled() ? UBSMatchFeed::Of(this) : nullptr;
	if (Feed) { Feed->NoteDealt(Tag, Damage); }
}

void UBSMatchHeroRig::PlayImpact(const FBSMatchHit& Hit)
{
	AActor* Target = Hit.Target.Get();
	UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Hit.Damage <= 0 || !Target || !Audio)
	{
		return;
	}
	const UBSAudioSubsystem::FAside Low(this, AsideDb);
	// Pas de limite ici : FBSVoiceModel (4 voix par son, doublons proches) garde un grand balayage lisible
	const FVector At = Target->GetActorLocation();
	if (Hit.bCrit) { PlaySound(TEXT("hero.crit"), At); }
	// Couche élémentaire (`audio_service.gd > _on_damage_taken`) : feu, faille… ; rien pour le physique
	Audio->PlayEvent(FBSAudioRules::DamageTypeEvent(Audio->GetConfig(), Hit.DamageType.ToString()), At);
	if (const ABSBossBase* Struck = Cast<ABSBossBase>(Target))
	{
		FBSAudioRules::ImpactLayers(Audio->GetConfig(), EBSImpactTarget::Boss, Struck->BossId.ToString(), false, true, Hit.Damage, ImpactLayers);
	}
	else if (const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Target))
	{
		FBSAudioRules::ImpactLayers(Audio->GetConfig(), EBSImpactTarget::Enemy, Foe->EnemyId.ToString(), false, true, Hit.Damage, ImpactLayers);
	}
	else if (const UBSMatchHeroRig* Rival = UBSMatchHeroRig::Of(Target))
	{
		FBSAudioRules::ImpactLayers(Audio->GetConfig(), EBSImpactTarget::Hero, Rival->HeroId.ToString(), false, true, Hit.Damage, ImpactLayers);
	}
	else
	{
		return;
	}
	const UBSAudioSubsystem::FAside Matter(this, AsideDb, Cast<ABSEnemyBase>(Target) == nullptr);   // un corps d'ennemi appartient à la foule
	for (const FString& Layer : ImpactLayers) { Audio->PlayEvent(Layer, At); }
}

void UBSMatchHeroRig::Rumble(const TCHAR* ShakeKey)
{
	RumbleBy(FeedbackJson.NumberOr(FString(TEXT("shake.")) + ShakeKey, 0.f));
}

void UBSMatchHeroRig::RumbleBy(float Trauma)
{
	ABSMatchPlayerController* PC = Body.IsValid() ? Cast<ABSMatchPlayerController>(Body->GetController()) : nullptr;
	if (!bHaptics || !PC || !PC->IsOnGamepad())
	{
		return;
	}
	const FBSVfxHaptics::FPulse Pulse = Haptics.Request(GetWorld()->GetRealTimeSeconds(), Trauma, static_cast<float>(UBSSettingsSubsystem::Current().Vibration));
	if (!Pulse.IsPlayed())
	{
		return;
	}
	// Moteur lourd à gauche, léger à droite
	if (Pulse.Strong > 0.f) { PC->PlayDynamicForceFeedback(Pulse.Strong, Pulse.DurationS, true, false, false, false); }
	if (Pulse.Weak > 0.f) { PC->PlayDynamicForceFeedback(Pulse.Weak, Pulse.DurationS, false, false, false, true); }
}

void UBSMatchHeroRig::HandleHitFeedback(const FBSHitFeedbackInfo& Feedback)
{
	// La manette vibre de la force de la secousse, une fois par coup et non par cible (`hero_camera.gd > add_shake`)
	RumbleBy(Feedback.Trauma);
}

void UBSMatchHeroRig::SetReduceMotion(bool bOn)
{
	// Un seul réglage par kit, lu aussi par UBSBossStage pour les secousses des boss
	bCalm = bOn;
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const float Shake = static_cast<float>(Mine.ScreenShake) * (bOn ? 0.2f : 1.f);
	WithKit([Shake, &Mine](auto& K) { K.ScreenShakeSetting = Shake; K.bMeleeAimAssist = Mine.bAimAssist; });
}

void UBSMatchHeroRig::HandleBossShake(float Trauma)
{
	const UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>();
	RumbleBy(Stage ? Stage->FeltFromBoss(Trauma) : Trauma);
}

void UBSMatchHeroRig::WatchUltimate()
{
	// Jauge pleine puis vidée : l'ultime vient de partir, quel que soit le kit
	const float Now = GetUltimate();
	if (SeenUltimate >= 0.f && SeenUltimate < 1.f && Now >= 1.f && Body.IsValid() && Body->IsPlayerControlled() && Body->IsLocallyControlled())
	{
		// Pleine : la manette et l'oreille le disent, l'œil reste au combat
		Rumble(TEXT("crit"));
		if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
		{
			// Le grain du héros tout de suite, puis le motif dans le ton de la musique
			Audio->PlayCue(TEXT("hero.ultimate_ready"), FVector::ZeroVector, HeroId.ToString(), false, false);
			Audio->UltimateReady();
		}
	}
	// Celui du Fantassin vibre déjà avec sa secousse, au moment où il part
	if (!Fantassin.IsValid() && SeenUltimate >= 1.f && Now >= 0.f && Now < 0.5f && !IsDead()) { Rumble(TEXT("ultimate")); }
	SeenUltimate = Now;
}

void UBSMatchHeroRig::Land(const FBSMatchHit& Hit)
{
	NoteDealt(Hit.Tag.ToString(), Hit.Damage);
	PlayImpact(Hit);
	OnHit.Broadcast(Hit);
}

void UBSMatchHeroRig::HandleRosterHit(const FBSRosterHitInfo& Hit)
{
	Land(MatchHitOf(Hit));
}

void UBSMatchHeroRig::HandleDemain9Hit(const FBSDemain9HitInfo& Hit)
{
	Land(MatchHitOf(Hit));
}

void UBSMatchHeroRig::HandleBrecheHit(const FBSBrecheHitInfo& Hit)
{
	Land(MatchHitOf(Hit));
}

void UBSMatchHeroRig::HandleFantassinHit(AActor* Struck, const FBSHitPacket& Packet, int32 FinalDamage)
{
	// Ses sons d'impact viennent déjà de UBSAudioSubsystem
	FBSMatchHit Landed;
	Landed.Target = Struck;
	Landed.Damage = FinalDamage;
	Landed.bCrit = Packet.bCrit;
	Landed.bArea = Packet.bArea;
	Landed.bEmpowered = Packet.bEmpowered;
	Landed.Tag = FName(*BSMatchPlay::HitTag(Packet.Tag));
	Landed.DamageType = Packet.DamageType;
	Landed.Direction = Packet.Direction;
	// La matière du coup (foudre, faille, feu) : le seul son que la chaîne du Fantassin ne donne pas (S16)
	UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	if (Audio != nullptr && Struck != nullptr && FinalDamage > 0)
	{
		const UBSAudioSubsystem::FAside Low(this, AsideDb);
		Audio->PlayEvent(FBSAudioRules::DamageTypeEvent(Audio->GetConfig(), Packet.DamageType.ToString()), Struck->GetActorLocation());
	}
	NoteDealt(Landed.Tag.ToString(), FinalDamage);
	OnHit.Broadcast(Landed);
}

void UBSMatchHeroRig::HandleItemHit(const FBSItemHitInfo& Hit)
{
	FBSMatchHit Landed;
	Landed.Target = Hit.Target;
	Landed.Damage = Hit.Damage;
	Landed.bArea = Hit.bArea;
	Landed.Tag = Hit.Tag;
	Landed.DamageType = Hit.DamageType;
	Landed.Direction = Hit.Direction;
	Landed.bItem = true;
	Land(Landed);
}

void UBSMatchHeroRig::PlaySound(FName Event, const FVector& At) const
{
	if (!Event.IsNone())
	{
		const UBSAudioSubsystem::FAside Low(this, AsideDb);
		UBSAudioSubsystem::Cue(this, Event.ToString(), At, HeroId.ToString());
	}
}

void UBSMatchHeroRig::HandleReflex(const FBSHeroReflexEvent& Event)
{
	const FString Cue = BSHeroReflexCue(Event);
	if (Cue.IsEmpty())
	{
		return;
	}
	PlaySound(FName(*Cue), GetOwner()->GetActorLocation());
	if (Event.Kind == EBSHeroReflexKind::HeatLost)
	{
		ABSAaaWorld::CoolWeapon(GetOwner());
		return;
	}
	if (Event.Kind == EBSHeroReflexKind::RushTired || Event.Kind == EBSHeroReflexKind::RushReady)
	{
		ABSAaaWorld::RushBreath(GetOwner(), Event.Kind == EBSHeroReflexKind::RushReady);
		return;
	}
	ABSAaaWorld::Rebound(GetOwner(), Event.Ratio(), Event.Kind == EBSHeroReflexKind::Temper);
}

void UBSMatchHeroRig::NoteDodge()
{
	OnDodge.Broadcast(FBSBossAdaptive::CameraMove(HeldMove, LookYaw));
}

void UBSMatchHeroRig::HandleFantassinEvent(const FBSCombatEventData& Event)
{
	if (Event.Type == EBSCombatEvent::DashStart) { NoteDodge(); }
	// Le coup qui part, pas l'appui : le viseur et les bots adverses réagissent à ce qu'on voit
	if (Event.Type == EBSCombatEvent::SwingStart || Event.Type == EBSCombatEvent::LungeStart || Event.Type == EBSCombatEvent::PlungeStart
		|| Event.Type == EBSCombatEvent::RisingSlash)
	{
		NoteAttack();
	}
}

void UBSMatchHeroRig::HandleFantassinKit(const FBSFantassinEventData& Event)
{
	if (Event.Type == EBSFantassinEvent::BladeThrow || Event.Type == EBSFantassinEvent::SpinThrow || Event.Type == EBSFantassinEvent::UltWindup
		|| Event.Type == EBSFantassinEvent::UltRelease)
	{
		NoteAttack();
	}
}

void UBSMatchHeroRig::HandleSevereEvent(const FBSSevereEventInfo& Info)
{
	if (Info.Kind == EBSSevereEventKind::DashStart) { NoteDodge(); }
	const bool bHeavyMove = Info.Kind == EBSSevereEventKind::Special && (Info.Name == FName(TEXT("charge_release")) || Info.Name == FName(TEXT("plunge")));
	if (bHeavyMove || Info.Kind == EBSSevereEventKind::AirCastTelegraph || Info.Kind == EBSSevereEventKind::SealPlaced
		|| Info.Kind == EBSSevereEventKind::UltimateWindup || Info.Kind == EBSSevereEventKind::UltimateWave)
	{
		NoteAttack();
	}
	if (Info.Kind == EBSSevereEventKind::Sound)
	{
		if (Info.Name.ToString().Contains(TEXT("swing"))) { NoteAttack(); }
		PlaySound(Info.Name, Info.Location);
	}
	else if (Info.Kind == EBSSevereEventKind::ProjectileReflected)
	{
		// Son : joué par l'orbe elle-même, à sa place (ABSEnemyProjectile::ReceiveHeroHit, `projectile.gd:169`)
	}
}

void UBSMatchHeroRig::HandleDemain9Event(const FBSDemain9EventInfo& Info)
{
	if (Info.Kind == EBSDemain9EventKind::DashStart) { NoteDodge(); }
	if (Info.Kind == EBSDemain9EventKind::ChargeRelease || Info.Kind == EBSDemain9EventKind::LungeStart || Info.Kind == EBSDemain9EventKind::DiveStart
		|| Info.Kind == EBSDemain9EventKind::Return || Info.Kind == EBSDemain9EventKind::UltimateWindup || Info.Kind == EBSDemain9EventKind::UltimateRelease)
	{
		NoteAttack();
	}
	if (Info.Kind != EBSDemain9EventKind::OrbReflected)   // renvoi : l'orbe joue son son à sa place (S28)
	{
		PlaySound(Info.SoundEvent, GetOwner()->GetActorLocation());
	}
	if (Info.Kind == EBSDemain9EventKind::SwingActive && Info.IsFirstActive() && !Info.bDisc)
	{
		NoteAttack();
		// L'axe du coup, pas celui de la première tranche balayée
		const FVector Axis = Demain9.IsValid() ? Demain9->GetKit().AttackDir() : Info.Direction;
		OnSwing.Broadcast(Axis, Info.ReachCm, Info.HalfAngleDeg * static_cast<float>(FMath::Max(Info.ActiveCount, 1)), Info.Step);
	}
}

void UBSMatchHeroRig::HandleBrecheEvent(const FBSBrecheEventInfo& Info)
{
	if (Info.Kind == EBSBrecheEventKind::RamStart) { NoteDodge(); } // le Bélier est le dash de Brèche
	if (Info.Kind == EBSBrecheEventKind::SkillThrow || Info.Kind == EBSBrecheEventKind::Push || Info.Kind == EBSBrecheEventKind::PlungeStart
		|| Info.Kind == EBSBrecheEventKind::UltWindup || Info.Kind == EBSBrecheEventKind::UltRelease)
	{
		NoteAttack();
	}
	if (Info.Kind == EBSBrecheEventKind::Sound)
	{
		if (Info.Name.ToString().Contains(TEXT("swing"))) { NoteAttack(); }
		PlaySound(Info.Name, Info.From);
	}
}

void UBSMatchHeroRig::NoteHurt(bool bLanded, bool bReadDodge, const AActor* Source, const FVector& From, float Trauma, bool bStaggered)
{
	// Le Fantassin a déjà ses sons (UBSAudioSubsystem écoute son combat)
	const bool bSounds = !Fantassin.IsValid();
	if (bReadDodge && bSounds) { PlaySound(TEXT("hero.read_dodge"), GetOwner()->GetActorLocation()); }
	if (bReadDodge) { ABSAaaWorld::ReadDodge(GetOwner()); }
	if (!bLanded)
	{
		return;
	}
	StruckAt = GetWorld() ? GetWorld()->GetTimeSeconds() : StruckAt;
	bLastStaggered = bStaggered;
	if (bSounds && !bHurtSoundElsewhere)
	{
		// LastHealth date de l'image d'avant : l'écart est la part de vie que ce coup prend
		const float Share = LastHealth >= 0.f && GetMaxHealth() > 0.f ? FMath::Max(LastHealth - GetHealth(), 0.f) / GetMaxHealth() : -1.f;
		SoundHurt(Share);
	}
	RumbleBy(Trauma);
	OnHurt.Broadcast(Source ? Source->GetActorLocation() : From);
	OnStruck.Broadcast(Source ? Source->GetActorLocation() : From);
}

void UBSMatchHeroRig::SoundHurt(float Share) const
{
	const UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	PlaySound(Audio ? FName(FBSAudioRules::HurtCue(Audio->GetConfig(), Share)) : FName(TEXT("hero.hurt")), GetOwner()->GetActorLocation());
}

void UBSMatchHeroRig::TellHurt(const FVector& From, bool bRumble)
{
	StruckAt = GetWorld() ? GetWorld()->GetTimeSeconds() : StruckAt;
	if (bRumble) { RumbleBy(FeedbackJson.NumberOr(TEXT("shake.hurt"), 0.f) * FBSHeroCombat::SuperArmorTraumaFactor); }
	OnHurt.Broadcast(From);
	OnStruck.Broadcast(From);
}

void UBSMatchHeroRig::NoteStriker(const AActor* Source, const FName& SourceId, const FName& Tag)
{
	Striker = BSMatchPlay::StrikerOf(BSEnemyWorld::IdOf(Source), SourceId, Tag);
}

void UBSMatchHeroRig::HandleHurt(const FBSHeroHurtInfo& Hurt)
{
	if (Hurt.Taken > 0) { NoteStriker(Hurt.Source.Get(), Hurt.SourceId, Hurt.Tag); }
	NoteHurt(Hurt.bLanded && !Hurt.bSoft && !Hurt.bEvaded, Hurt.bReadDodge, Hurt.Source.Get(), GetOwner()->GetActorLocation(), Hurt.Trauma, Hurt.bStaggered);
}

void UBSMatchHeroRig::HandleBrecheHurt(const FBSBrecheHurtInfo& Hurt)
{
	if (Hurt.Taken > 0) { NoteStriker(Hurt.Source.Get(), Hurt.SourceId, Hurt.Tag); }
	NoteHurt(Hurt.bLanded && !Hurt.bSoft && !Hurt.bAbsorbed && !Hurt.bEvaded, Hurt.bReadDodge, Hurt.Source.Get(), Hurt.From, Hurt.Trauma, Hurt.bStaggered);
	if (Hurt.bAbsorbed && !Hurt.bSoft && !Hurt.bEvaded) { OnStruck.Broadcast(Hurt.Source.Get() ? Hurt.Source.Get()->GetActorLocation() : Hurt.From); }
}

// --- Partie ---------------------------------------------------------------------------------------------------------

void UBSMatchHeroRig::Respawn(const FVector& Location, float InvulnerabilityS, float HealthRatio)
{
	ACharacter* Hero = Body.Get();
	if (!Hero)
	{
		return;
	}
	if (UBSSevereKitComponent* S = Severe.Get())
	{
		S->RespawnHero(Location, InvulnerabilityS, HealthRatio);
	}
	else
	{
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
		if (UBSDemain9KitComponent* D = Demain9.Get()) { D->RespawnKit(InvulnerabilityS, HealthRatio); }
		else if (UBSBrecheComponent* B = Breche.Get()) { B->ResetBreche(InvulnerabilityS, HealthRatio); }
		else if (UBSHeroCombatComponent* F = Fantassin.Get()) 
		{
			F->ResetCombat(HealthRatio, InvulnerabilityS);
		}
	}
	LastHealth = -1.f;
	// Dans la même image : sinon le corps se montre debout un instant avant sa mise en scène
	if (UBSHeroEntranceComponent* Show = Hero->FindComponentByClass<UBSHeroEntranceComponent>()) { Show->SyncLife(); }
}

// --- Duel entre héros -----------------------------------------------------------------------------------------------

void UBSMatchHeroRig::SetGuardLead(float Seconds)
{
	if (UBSBrecheComponent* B = Breche.Get()) { B->SetGuardLead(Seconds); }
}

bool UBSMatchHeroRig::DescribeDuel(const FVector& FromCm, FBSHeroDuelState& Out) const
{
	if (!IsReady())
	{
		return false;
	}
	const FVector From = FromCm / 100.0;
	const FVector At = GetOwner()->GetActorLocation() / 100.0;
	if (const UBSSevereKitComponent* S = Severe.Get()) { S->GetKit().DescribeDuel(From, At, Out); }
	else if (const UBSDemain9KitComponent* D = Demain9.Get()) { D->GetKit().DescribeDuel(From, At, Out); }
	else if (const UBSBrecheComponent* B = Breche.Get()) { B->GetKit().DescribeDuel(From, At, Out); }
	else if (const UBSHeroCombatComponent* F = Fantassin.Get())
	{
		F->GetCombat().DescribeDuel(Out);
		F->GetKit().DescribeDuel(Out);
		Out.IncomingMult = GetFantassinTakenMult();
	}
	return true;
}

void UBSMatchHeroRig::SetDuelRules(float MonsterGaugeMult, float DashCooldownFloor, float HealShare)
{
	if (FBSUltimateGauge* Gauge = MutableGauge()) { Gauge->MonsterMult = MonsterGaugeMult; }
	const auto Tune = [DashCooldownFloor, HealShare](auto& Part)
	{
		Part.SetHealMult(HealShare);
		Part.GetDash().CooldownMultFloor = FMath::Max(Part.GetConfig().DashCooldownMultFloor, DashCooldownFloor);
	};
	if (UBSSevereKitComponent* S = Severe.Get()) { Tune(S->MutableKit().GetBody()); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { Tune(D->MutableKit().GetBody()); }
	else if (UBSBrecheComponent* B = Breche.Get()) { Tune(B->MutableKit().GetBody()); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { Tune(F->MutableCombat()); }
}

void UBSMatchHeroRig::SetDuelKit(float TelegraphS, float RustS, bool bBreath, float BreathS)
{
	if (UBSSevereKitComponent* S = Severe.Get()) { S->MutableKit().HoldUltWindup(TelegraphS); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { D->MutableKit().HoldUltWindup(TelegraphS); }
	else if (UBSBrecheComponent* B = Breche.Get()) { B->MutableKit().HoldUltWindup(TelegraphS); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get())
	{
		F->MutableKit().HoldUltWindup(TelegraphS);
		F->MutableKit().HeroMarkS = RustS;
	}
	if (UBSHeroItemsComponent* Items = GetItems()) { Items->SetDuelBreath(bBreath, BreathS); }
}

void UBSMatchHeroRig::RearmBreath()
{
	if (UBSHeroItemsComponent* Items = GetItems()) { Items->RestoreBreath(0, GetDebtsUsed()); } // une dette déjà jouée le reste
}

void UBSMatchHeroRig::DropProtection()
{
	if (UBSSevereKitComponent* S = Severe.Get()) { S->MutableKit().GetBody().ClearIframes(); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { D->MutableKit().GetBody().ClearIframes(); }
	else if (UBSBrecheComponent* B = Breche.Get()) { B->MutableKit().GetBody().ClearIframes(); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->MutableCombat().ClearIframes(); }
}

FBSUltimateGauge* UBSMatchHeroRig::MutableGauge()
{
	if (!IsReady()) { return nullptr; }
	if (UBSSevereKitComponent* S = Severe.Get()) { return &S->MutableKit().GetGauge(); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { return &D->MutableKit().GetGauge(); }
	if (UBSBrecheComponent* B = Breche.Get()) { return &B->MutableKit().GetGauge(); }
	UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? &F->MutableKit().GetGauge() : nullptr;
}

void UBSMatchHeroRig::SeatFantassinStats()
{
	const UBSHeroCombatComponent* F = Fantassin.Get();
	if (!F || FantassinStats.All().Num() > 0 || !F->IsConfigured())
	{
		return;
	}
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), Json, Errors))
	{
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Stats du Fantassin : %s"), *Error); }
	}
	FantassinBase = F->GetCombat().GetConfig();
	FantassinStats.LoadCatalog(Json);
	BSMatchPlay::SeatFantassin(FantassinStats, FantassinBase);
}

void UBSMatchHeroRig::ApplyFantassinStats()
{
	// Une fois par image au plus : retirer puis reposer un bonus de PV max ne doit rien coûter
	UBSHeroCombatComponent* F = Fantassin.Get();
	if (!F || !bFantassinDirty)
	{
		return;
	}
	bFantassinDirty = false;
	const FBSCombatConfig Tuned = BSMatchPlay::TuneFantassin(FantassinBase, FantassinStats);
	F->RetuneConfig(Tuned);
	F->MutableKit().Stats = BSMatchPlay::FantassinKitStats(FantassinStats);
	if (Body.IsValid()) { Body->GetCharacterMovement()->GravityScale = Tuned.GravityMultiplier; }
}

bool UBSMatchHeroRig::AddModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source)
{
	if (UBSSevereKitComponent* S = Severe.Get())
	{
		return S->AddStatModifier(Stat, Layer, Value, Source);
	}
	if (UBSDemain9KitComponent* D = Demain9.Get())
	{
		return D->AddStatModifier(FName(*Stat), static_cast<EBSDemain9StatLayer>(static_cast<uint8>(Layer)), Value, FName(*Source));
	}
	if (UBSBrecheComponent* B = Breche.Get())
	{
		return B->AddStatModifier(Stat, Layer, Value, Source);
	}
	SeatFantassinStats();
	const bool bKnown = FantassinStats.AddModifier(Stat, Layer, Value, Source);
	bFantassinDirty |= bKnown;
	return bKnown;
}

void UBSMatchHeroRig::RemoveModifiers(const FString& Source)
{
	if (UBSSevereKitComponent* S = Severe.Get()) { S->RemoveStatSource(Source); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { D->RemoveAugmentSource(FName(*Source)); }
	if (UBSBrecheComponent* B = Breche.Get()) { B->RemoveStatSource(Source); }
	if (Fantassin.IsValid())
	{
		FantassinStats.RemoveSource(Source);
		bFantassinDirty = true;
	}
}

void UBSMatchHeroRig::SyncStats(const FBSHeroStats& Wanted)
{
	if (!IsReady())
	{
		return;
	}
	TArray<FBSMatchStatMod> Mods = BSMatchPlay::ModsOf(Wanted);
	if (Breche.IsValid())
	{
		// Son kit lit lui-même les objets (TakeItem) : ne pas compter leurs stats deux fois. Un Unique n'est pas dans loot_items.json : ses stats passent par ici
		Mods.RemoveAll([](const FBSMatchStatMod& M) { return M.Source.StartsWith(TEXT("item:")) && !FBSMatchLoot::IsForged(M.Source.RightChop(5)); });
	}
	const FBSMatchStatPlan Plan = BSMatchPlay::PlanStats(Synced, Mods);
	if (Plan.IsEmpty())
	{
		return;
	}
	for (const FString& Source : Plan.Remove)
	{
		RemoveModifiers(Source);
	}
	for (const FBSMatchStatMod& M : Plan.Add)
	{
		if (!AddModifier(M.Stat, M.Layer, M.Value, M.Source))
		{
			UE_LOG(LogBestSlayer, Verbose, TEXT("%s : stat « %s » ignorée par le kit"), *HeroId.ToString(), *M.Stat);
		}
	}
	Synced = Mods;
}

void UBSMatchHeroRig::TakeItem(const FBSItemDef& Item)
{
	UBSBrecheComponent* B = Breche.Get();
	const bool bKitReads = B && !FBSMatchLoot::IsForged(Item.Id);
	if (bKitReads) { B->ApplyLootItem(FName(*Item.Id)); }
	TakeSpecial(Item.Special, Item.Id, bKitReads);
}

void UBSMatchHeroRig::Heal(float Amount)
{
	ACharacter* Hero = Body.Get();
	UBSHeroItemsComponent* Items = Hero && Amount > 0.f && IsReady() && !IsDead() ? UBSHeroItemsComponent::Ensure(*Hero, HeroId) : nullptr;
	if (Items) { Items->HealHero(Amount); }
}

UBSHeroItemsComponent* UBSMatchHeroRig::GetItems() const
{
	return Body.IsValid() ? Body->FindComponentByClass<UBSHeroItemsComponent>() : nullptr;
}

int32 UBSMatchHeroRig::GetBreaths() const
{
	const UBSHeroItemsComponent* Items = GetItems();
	return Items && Items->GetEffects() ? Items->GetEffects()->GetBreaths() : 0;
}

int32 UBSMatchHeroRig::GetDebtsUsed() const
{
	const UBSHeroItemsComponent* Items = GetItems();
	return Items && Items->GetEffects() ? Items->GetEffects()->GetState().DebtsUsed : 0;
}

FBSMatchVitals UBSMatchHeroRig::GetVitals() const
{
	FBSMatchVitals Out;
	Out.Health = GetHealth();
	const auto Read = [&Out](const auto& Kit)
	{
		Out.Ultimate = Kit.GetGauge().Charge;
		Out.SkillCooldown = Kit.GetBody().SkillCooldownLeft();
	};
	if (const UBSSevereKitComponent* S = Severe.Get()) { Read(S->GetKit()); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { Read(D->GetKit()); }
	if (const UBSBrecheComponent* B = Breche.Get())
	{
		Read(B->GetKit());
		Out.GuardArmor = B->GetKit().GuardArmor();
	}
	if (const UBSHeroCombatComponent* F = Fantassin.Get())
	{
		Out.Ultimate = F->GetKit().GetGauge().Charge;
		Out.SkillCooldown = F->GetKit().CooldownLeft();
	}
	const UBSHeroItemsComponent* Items = GetItems();
	if (Items && Items->GetEffects()) 
	{
		Out.BreathKillsLeft = Items->GetEffects()->GetState().BreathKillsLeft;
		Out.DebtsUsed = Items->GetEffects()->GetState().DebtsUsed;
	}
	return Out;
}

void UBSMatchHeroRig::RestoreVitals(const FBSMatchVitals& Kept)
{
	ApplyFantassinStats(); // les PV max d'abord : ils bornent les PV rendus
	const auto Give = [&Kept](auto& Kit)
	{
		Kit.GetBody().RestoreHealth(Kept.Health);
		Kit.GetGauge().SetCharge(Kept.Ultimate);
		if (Kept.SkillCooldown > 0.f) { Kit.GetBody().RestoreSkillCooldown(Kept.SkillCooldown, Kit.SkillCooldownTotal()); }
	};
	if (UBSSevereKitComponent* S = Severe.Get()) { Give(S->MutableKit()); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { Give(D->MutableKit()); }
	if (UBSBrecheComponent* B = Breche.Get())
	{
		B->MutableKit().RestoreGuardArmor(Kept.GuardArmor);
		Give(B->MutableKit());
	}
	if (UBSHeroCombatComponent* F = Fantassin.Get())
	{
		F->MutableCombat().RestoreHealth(Kept.Health);
		F->MutableKit().GetGauge().SetCharge(Kept.Ultimate);
		F->MutableKit().RestoreCooldown(Kept.SkillCooldown);
	}
	if (Kept.BreathKillsLeft > 0 || Kept.DebtsUsed > 0)
	{
		// La forge ne rend ses effets qu'après : le composant doit déjà exister pour retenir ce qui est consommé
		UBSHeroItemsComponent* Items = Body.IsValid() ? UBSHeroItemsComponent::Ensure(*Body.Get(), HeroId) : nullptr;
		if (Items) { Items->RestoreBreath(Kept.BreathKillsLeft, Kept.DebtsUsed); }
	}
	DamageDealt = 0;
	HealthLost = 0.f;
	LastHealth = -1.f;
	SeenUltimate = GetUltimate(); // une jauge rendue pleine ne sonne pas
}

void UBSMatchHeroRig::FollowForge(const TArray<FString>& Gifts)
{
	ACharacter* Hero = Body.Get();
	UBSHeroItemsComponent* Items = Hero && !Gifts.IsEmpty() && IsReady() ? UBSHeroItemsComponent::Ensure(*Hero, HeroId) : nullptr;
	if (!Items)
	{
		return;
	}
	// Compté sur le composant : un corps recréé repart de zéro et reçoit tout
	while (Items->ForgeGiven < Gifts.Num())
	{
		const FString Gift = Gifts[Items->ForgeGiven++];
		TakeSpecial(Gift, FString(TEXT("forge")));
	}
}

void UBSMatchHeroRig::TakeSpecial(const FString& Special, const FString& SourceId, bool bKitKnows)
{
	const FString Form = BSBuildForms::FormOf(SourceId);
	if (Body.IsValid() && !Form.IsEmpty()) { UBSBuildFormComponent::Wear(*Body.Get(), HeroId, Form); } // sur toutes les machines, même sans effet
	if (Special.IsEmpty())
	{
		return;
	}
	if (Special.StartsWith(TEXT("-")))
	{
		// Objet brûlé : seuls des communs et des rares brûlent, dont aucun kit ne lit l'effet
		UBSHeroItemsComponent* Items = Body.IsValid() ? UBSHeroItemsComponent::Ensure(*Body.Get(), HeroId) : nullptr;
		if (Items) { Items->DropSpecial(Special.RightChop(1)); }
		return;
	}
	if (ACharacter* Hero = Body.Get())
	{
		// Créé au premier objet à effet : un héros sans objet n'a rien de plus à calculer
		if (UBSHeroItemsComponent* Items = UBSHeroItemsComponent::Ensure(*Hero, HeroId))
		{
			if (!Items->OnItemHit.IsBoundToObject(this)) { Items->OnItemHit.AddUObject(this, &UBSMatchHeroRig::HandleItemHit); }
			if (bToldDeaths) { Items->FollowToldDeaths(); }
			Items->AddSpecial(Special);
		}
	}
	if (UBSBrecheComponent* B = Breche.Get())
	{
		if (!bKitKnows) { B->MutableKit().SetSpecial(Special, B->MutableKit().SpecialCount(Special) + 1); }
		return;
	}
	int32& Count = Specials.FindOrAdd(Special);
	++Count;
	if (UBSSevereKitComponent* S = Severe.Get()) { S->SetSpecialCount(Special, Count); }
	if (UBSHeroCombatComponent* F = Fantassin.Get())
	{
		if (int32* Owned = F->MutableKit().Specials.Find(Special)) { *Owned = Count; }
	}
	// Source à part : RemoveAugmentSource des stats de l'objet ne doit pas emporter son effet
	if (UBSDemain9KitComponent* D = Demain9.Get())
	{
		D->AddSpecialEffect(FName(*Special), FName(*FString::Printf(TEXT("special:%s:%d"), *SourceId, Count)));
	}
}

// --- Caméra ---------------------------------------------------------------------------------------------------------

FVector UBSMatchHeroRig::CameraFeedback(const FRotator& View) const
{
	FVector Out = FVector::ZeroVector;
	WithKit([&Out, &View](const auto& K) { Out = K.GetCameraFeedback(View); });
	return Out;
}

float UBSMatchHeroRig::DashFovKick() const
{
	float Out = 0.f;
	WithKit([&Out](const auto& K) { Out = K.GetDashFovKick(); });
	return Out;
}

void UBSMatchHeroRig::HideNearCamera()
{
	const float LimitM = FBSPresentationData::Get().HeroHideDistanceM;
	const float DistanceM = FVector::Dist(Eye->GetComponentLocation(), Arm->GetComponentLocation()) / 100.f;
	// Retour un peu plus loin que le départ : pas de scintillement à la limite
	const bool bHide = DistanceM < LimitM * (bHidden ? 1.15f : 1.f);
	if (bHide == bHidden)
	{
		return;
	}
	bHidden = bHide;
	Body->ForEachComponent<UPrimitiveComponent>(false, [bHide](UPrimitiveComponent* C) { C->SetOwnerNoSee(bHide); });
}

void UBSMatchHeroRig::TickCamera(float Dt)
{
	UCameraComponent* Cam = Eye.Get();
	USpringArmComponent* Boom = Arm.Get();
	if (!Cam || !Boom || !Body.IsValid())
	{
		return;
	}
	float CastFovDeg = 0.f;
	float CastArmCm = 0.f;
	if (const UBSDemain9KitComponent* D = Demain9.Get(); D && !D->GetUltimateCamera(CastFovDeg, CastArmCm))
	{
		CastFovDeg = CastArmCm = 0.f;
	}
	const UBSSevereKitComponent* Crowned = Severe.Get();
	CrownHoldS = Crowned && Crowned->IsUltimateWindup() ? MatchCrownHoldS : FMath::Max(CrownHoldS - Dt, 0.f);
	const bool bCrown = CrownHoldS > 0.f && !bCalm && !IsDead() && !bEndShot;
	CrownArmCm = FMath::FInterpTo(CrownArmCm, bCrown ? MatchCrownArmCm : 0.f, Dt, bCrown ? 9.f : 3.5f);
	CastArmCm += CrownArmCm;
	float VerticalDeg = static_cast<float>(UBSSettingsSubsystem::Current().Fov) + DashFovKick() + CastFovDeg;
	BossCamera.Update(*Body, *Boom, VerticalDeg, CameraData, Dt);
	VerticalDeg += BossCamera.FovAddDeg(CameraData);
	const float EndPull = bEndShot && !bCalm ? 1.f + 0.45f * FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(EndShotS / 3.f, 0.f, 1.f), 2.f) : 1.f;
	const float DownPull = 1.f + 0.6f * FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(DownS / MatchDownShotS, 0.f, 1.f), 2.f);
	Boom->TargetArmLength = (BossCamera.ArmLengthCm(CameraData) + CastArmCm) * EndPull * DownPull;
	Boom->SocketOffset.Z = -static_cast<double>(BossCamera.DropCm());
	// Secousse et coup de caméra : cm dans le repère de l'image et roulis ; jamais figés par le gel d'image
	const FVector Feedback = CameraFeedback(Cam->GetComponentRotation());
	Cam->SetRelativeLocationAndRotation(FVector(0.f, Feedback.X, Feedback.Y), FRotator(BossCamera.GetTiltDeg(), 0.f, Feedback.Z));
	UBSHeroViewComponent::NoteAimDrop(*Body, BossCamera.GetAimDropDeg());
	HideNearCamera();

	// Champ vertical des réglages du jeu Godot, converti en horizontal pour cet écran
	float Aspect = 16.f / 9.f;
	if (const APlayerController* PC = Cast<APlayerController>(Body->GetController()))
	{
		if (const ULocalPlayer* Local = PC->GetLocalPlayer(); Local && Local->ViewportClient)
		{
			FVector2D Size;
			Local->ViewportClient->GetViewportSize(Size);
			if (Size.Y > 1.0) { Aspect = static_cast<float>(Size.X / Size.Y); }
		}
	}
	const float Vertical = FMath::DegreesToRadians(VerticalDeg);
	Cam->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(Vertical * 0.5f) * Aspect)));
}

void UBSMatchHeroRig::StartEndShot(AActor* Focus)
{
	bEndShot = true;
	EndShotS = 0.f;
	EndShotAt = GetWorld()->GetRealTimeSeconds();
	EndFocus = Focus;
}

void UBSMatchHeroRig::TickDownShot(float Dt)
{
	// Héros à terre : la caméra recule et plonge sur lui, le temps du compte à rebours
	const UBSHeroLensComponent* Lens = Body.IsValid() ? Body->FindComponentByClass<UBSHeroLensComponent>() : nullptr;
	const bool bDown = IsDead() && !bEndShot && !bCalm && !(Lens && Lens->IsShotActive()); // un plan de mort tient déjà l'image
	DownS = bDown ? DownS + Dt : 0.f;
	AController* C = bDown && Body.IsValid() ? Body->GetController() : nullptr;
	if (C && DownS < MatchDownShotS)
	{
		FRotator View = C->GetControlRotation();
		View.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(View.Pitch), -38.f, Dt, 1.6f);
		C->SetControlRotation(View);
	}
}

void UBSMatchHeroRig::TickEndShot()
{
	// Mouvements réduits : le plan de fin reste celui du dernier coup
	AController* C = bEndShot && !bCalm && Body.IsValid() ? Body->GetController() : nullptr;
	if (!C)
	{
		return;
	}
	// Temps réel : le ralenti de la fin ne ralentit pas la caméra
	const double Now = GetWorld()->GetRealTimeSeconds();
	const float Real = FMath::Clamp(static_cast<float>(Now - EndShotAt), 0.f, 0.1f);
	EndShotAt = Now;
	EndShotS += Real;
	FRotator View = C->GetControlRotation();
	const AActor* Focus = EndFocus.Get();
	if (Focus && EndShotS < 1.6f)
	{
		const float Yaw = (Focus->GetActorLocation() - Body->GetActorLocation()).Rotation().Yaw;
		View.Yaw = FMath::RInterpTo(FRotator(0.f, View.Yaw, 0.f), FRotator(0.f, Yaw, 0.f), Real, 3.f).Yaw;
	}
	else
	{
		View.Yaw = FRotator::NormalizeAxis(View.Yaw + 5.f * Real);
	}
	View.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(View.Pitch), -14.f, Real, 1.2f);
	C->SetControlRotation(View);
}

void UBSMatchHeroRig::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	GestureS = FMath::Max(GestureS - DeltaTime, 0.f);
	const float Health = GetHealth();
	const float MaxHealth = GetMaxHealth();
	if (LastHealth >= 0.f && Health < LastHealth)
	{
		// Un pacte qui baisse les PV max ne compte pas comme un coup reçu
		HealthLost += FMath::Max(LastHealth - Health - FMath::Max(LastMaxHealth - MaxHealth, 0.f), 0.f);
	}
	LastHealth = Health;
	LastMaxHealth = MaxHealth;
	ApplyFantassinStats();
	WatchUltimate();
	const FBSHeroReflex* Warm = IsDead() || !GetOwner() ? nullptr : BSHeroReflexLink::Of(*GetOwner());
	ABSAaaWorld::SetWeaponHeat(GetOwner(), Warm ? Warm->HeatRatio() : 0.f);
	TickEndShot();
	TickDownShot(DeltaTime);
	if (bOwnsCamera)
	{
		TickCamera(DeltaTime);
	}
}
