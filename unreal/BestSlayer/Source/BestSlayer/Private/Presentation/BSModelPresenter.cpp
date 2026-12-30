#include "Presentation/BSModelPresenter.h"

#include "Animation/AnimSequence.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/BSHeroCharacter.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSClipRules.h"
#include "Presentation/BSPresentationData.h"

static_assert(static_cast<int32>(EBSEnemyPhase::Dead) == BSClipRules::EnemyDead, "BSClipRules::EEnemyPhase doit suivre EBSEnemyPhase");
static_assert(static_cast<int32>(EBSBossState::Dead) == BSClipRules::BossDead, "BSClipRules::EBossState doit suivre EBSBossState");
static_assert(static_cast<int32>(EBSBossState::Reposition) == BSClipRules::BossReposition, "BSClipRules::EBossState doit suivre EBSBossState");

namespace
{
	const UBSGameDataSubsystem* PresenterGameData(const UObject* Context)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	}

	float HorizontalSpeedMS(const AActor* Actor)
	{
		return Actor ? static_cast<float>(Actor->GetVelocity().Size2D()) / 100.f : 0.f;
	}
}

UBSModelPresenter::UBSModelPresenter()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Après le gameplay de l'image (état, vitesse) : le clip suit ce qui vient d'arriver
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	bWantsInitializeComponent = true;
}

UBSClipAnimInstance* UBSModelPresenter::Anim() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return (Character && Character->GetMesh()) ? Cast<UBSClipAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
}

void UBSModelPresenter::InitializeComponent()
{
	Super::InitializeComponent();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const FBSPresentationData& P = FBSPresentationData::Get();
	const FBSModelEntry* Model = P.FindModel(ModelId);
	if (!Character || !Character->GetMesh() || !Model)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : modèle « %s » absent de presentation.json"), *GetNameSafe(GetOwner()), *ModelId.ToString());
		return;
	}
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Model->MeshObjectPath());
	if (!Mesh)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : maillage %s non importé (unreal/tools/import_models.py)"), *GetNameSafe(GetOwner()),
			*Model->MeshObjectPath());
		return;
	}

	// Échelle de jeu : une seule source, les JSON du jeu Godot
	float Scale = Model->Scale;
	if (const UBSGameDataSubsystem* Data = PresenterGameData(this))
	{
		if (Model->ScaleFrom == TEXT("hero_stature"))
		{
			if (const FBSHeroData* Hero = Data->FindHero(ModelId))
			{
				Scale = Hero->StatureScale;
			}
		}
		else if (Model->ScaleFrom == TEXT("boss_model"))
		{
			if (const FBSBossData* Boss = Data->FindBoss(ModelId))
			{
				Scale = Boss->ModelScale;
			}
		}
	}

	USkeletalMeshComponent* SkMesh = Character->GetMesh();
	SkMesh->SetSkeletalMeshAsset(Mesh);
	const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 0.f;
	SkMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -HalfHeight), FRotator(0.f, P.MeshYawDeg, 0.f));
	SkMesh->SetRelativeScale3D(FVector(Scale));
	SkMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	SkMesh->SetAnimInstanceClass(UBSClipAnimInstance::StaticClass());
	// Les ennemis loin de la caméra gardent leur pose sans rien calculer en trop
	SkMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	bHasModel = true;

	// Surbrillance du télégraphe (ennemis et boss) : posée avant leur BeginPlay, qui crée l'instance du matériau
	if (!P.TelegraphOverlay.IsEmpty())
	{
		if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Character); Enemy && !Enemy->TelegraphOverlay)
		{
			Enemy->TelegraphOverlay = LoadObject<UMaterialInterface>(nullptr, *P.TelegraphOverlay);
		}
		if (ABSBossBase* Boss = Cast<ABSBossBase>(Character); Boss && !Boss->TelegraphOverlay)
		{
			Boss->TelegraphOverlay = LoadObject<UMaterialInterface>(nullptr, *P.TelegraphOverlay);
		}
	}

	Impacts = BSPresentation::LoadClipImpacts(Model->ClipsSidecar);
	ProbeClips(*Model);
}

void UBSModelPresenter::ProbeClips(const FBSModelEntry& Model)
{
	// Noms que les règles peuvent demander : on ne garde que ceux que le modèle a (ou qu'un alias prête)
	TArray<FString> Names = {TEXT("idle"), TEXT("move"), TEXT("intro"), TEXT("phase"), TEXT("hit"), TEXT("stunned"), TEXT("death"),
		TEXT("recover"), TEXT("windup"), TEXT("attack"), TEXT("attack_windup"), TEXT("shield_up")};
	if (const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner()))
	{
		if (const UBSGameDataSubsystem* Data = PresenterGameData(this))
		{
			if (const FBSBossData* B = Data->FindBoss(Boss->BossId))
			{
				for (const TPair<FName, FBSBossAttackData>& A : B->Attacks)
				{
					Names.Add(TEXT("windup_") + A.Key.ToString());
					Names.Add(TEXT("attack_") + A.Key.ToString());
				}
			}
		}
	}
	for (const FString& Name : Names)
	{
		if (Clip(Name))
		{
			Available.Add(Name);
		}
	}
}

UAnimSequence* UBSModelPresenter::Clip(const FString& Name)
{
	if (Name.IsEmpty() || MissingClips.Contains(Name))
	{
		return nullptr;
	}
	if (const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name))
	{
		return *Found;
	}
	const FBSModelEntry* Model = FBSPresentationData::Get().FindModel(ModelId);
	if (!Model)
	{
		return nullptr;
	}
	const FString* Alias = Model->ClipAlias.Find(Name);
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *Model->ClipObjectPath(Alias ? *Alias : Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Sequence)
	{
		MissingClips.Add(Name);
		return nullptr;
	}
	Clips.Add(Name, Sequence);
	return Sequence;
}

float UBSModelPresenter::ClipLength(const FString& Name)
{
	const UAnimSequence* Sequence = Clip(Name);
	return Sequence ? Sequence->GetPlayLength() : 0.f;
}

bool UBSModelPresenter::Play(const FString& Name, bool bLoop, float Rate, float StartTime, bool bRestart, float BlendS)
{
	UBSClipAnimInstance* Instance = Anim();
	UAnimSequence* Sequence = Clip(Name);
	if (!Instance || !Sequence)
	{
		return false;
	}
	Instance->PlayClip(Sequence, bLoop, BlendS >= 0.f ? BlendS : FBSPresentationData::Get().BlendS, Rate, StartTime, bRestart);
	Playing = Name;
	return true;
}

void UBSModelPresenter::BeginPlay()
{
	Super::BeginPlay();
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat)
	{
		CombatHandle = Hero->Combat->OnCombatEvent.AddUObject(this, &UBSModelPresenter::HandleCombatEvent);
	}
	if (!bHasModel)
	{
		SetComponentTickEnabled(false);
	}
}

void UBSModelPresenter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat && CombatHandle.IsValid())
	{
		Hero->Combat->OnCombatEvent.Remove(CombatHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UBSModelPresenter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Anim())
	{
		return;
	}
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()))
	{
		TickHero(Hero, DeltaTime);
	}
	else if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner()))
	{
		TickEnemy(Enemy, DeltaTime);
	}
	else if (ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner()))
	{
		TickBoss(Boss, DeltaTime);
	}
}

// --- Héros (hero_animator.gd) --------------------------------------------------------------------------------------

void UBSModelPresenter::HandleCombatEvent(const FBSCombatEventData& Event)
{
	const ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner());
	if (!Hero || !Hero->Combat || bDeathPlayed)
	{
		return;
	}
	const FBSHeroClips& C = FBSPresentationData::Get().Hero;
	switch (Event.Type)
	{
	case EBSCombatEvent::SwingStart:
	{
		// Coup calé sur le jeu (_kit_synced) : l'impact du clip tombe au premier tick actif, geste tenu tout le coup
		const int32 Step = FMath::Clamp(Event.Step, 0, FMath::Max(C.Combo.Num() - 1, 0));
		if (!C.Combo.IsValidIndex(Step))
		{
			return;
		}
		const FBSCombatConfig& Config = Hero->Combat->GetCombat().GetConfig();
		const TArray<int32>& Phases = (Event.bFinisher && Config.FinisherPhases.Num() >= 3) ? Config.FinisherPhases : Config.Phases;
		const float Windup = Phases.Num() >= 1 ? Phases[0] / 60.f : 0.05f;
		const float Total = Phases.Num() >= 3 ? (Phases[0] + Phases[1] + Phases[2]) / 60.f : 0.4f;
		const FString& Name = C.Combo[Step];
		const float Impact = Impacts.FindRef(Name);
		if (Play(Name, false, 1.f, FMath::Max(Impact - Windup, 0.f), true))
		{
			Lock = Total;
		}
		break;
	}
	case EBSCombatEvent::DashStart:
		if (Play(C.Dash, false, 1.f, 0.f, true))
		{
			Lock = C.HoldDash;
		}
		break;
	case EBSCombatEvent::LungeStart:
		if (Play(C.DashAttack, false, 1.f, 0.f, true))
		{
			Lock = TNumericLimits<float>::Max();
		}
		break;
	case EBSCombatEvent::LungeEnd:
		Lock = FMath::Min(Lock, 0.12f);
		break;
	case EBSCombatEvent::PlungeStart:
		if (Play(C.Plunge, false, 1.f, 0.f, true))
		{
			Lock = TNumericLimits<float>::Max();
		}
		break;
	case EBSCombatEvent::PlungeLand:
		if (Play(C.PlungeLand, false, 1.f, 0.f, true, 0.05f))
		{
			Lock = ClipLength(C.PlungeLand);
		}
		break;
	case EBSCombatEvent::Jump:
		if (Play(C.Jump, false, 1.f, 0.f, true, 0.06f))
		{
			Lock = ClipLength(C.Jump);
		}
		break;
	case EBSCombatEvent::AttackCancelled:
		Lock = 0.f;
		break;
	default:
		break;
	}
}

void UBSModelPresenter::TickHero(ABSHeroCharacter* Hero, float Dt)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	const FBSHeroClips& C = P.Hero;
	UBSHeroCombatComponent* Combat = Hero->Combat;
	if (!Combat)
	{
		return;
	}
	if (Combat->IsDead())
	{
		if (!bDeathPlayed)
		{
			bDeathPlayed = Play(C.Death, false, 1.f, 0.f, true, 0.15f);
		}
		return;
	}
	if (bDeathPlayed)
	{
		// Réapparition (ResetCombat) : la locomotion reprend
		bDeathPlayed = false;
		Lock = 0.f;
	}
	const float Health = Combat->GetHealth();
	const bool bBusy = Combat->IsAttacking() || Combat->IsDashing() || Combat->IsLunging() || Combat->IsPlunging();
	if (LastHealth >= 0.f && Health < LastHealth && !bBusy && Play(C.Hit, false, 1.f, 0.f, true, 0.05f))
	{
		Lock = C.HoldHit;
	}
	LastHealth = Health;

	Lock -= Dt;
	const UCharacterMovementComponent* Move = Hero->GetCharacterMovement();
	const bool bFalling = Move && Move->IsFalling();
	if (Lock > 0.f)
	{
		bWasFalling = bFalling;
		return;
	}
	const float Speed = HorizontalSpeedMS(Hero);
	if (bWasFalling && !bFalling && Play(C.Land, false, 1.f, 0.f, true, 0.05f))
	{
		Lock = C.HoldLand;
	}
	else if (bFalling)
	{
		Play(C.Air, true);
	}
	else if (Speed > P.HeroMoveThresholdMS)
	{
		Play(C.Run, true, BSClipRules::RunRate(Speed, P.RunSpeedRefMS));
	}
	else
	{
		Play(C.Idle, true);
	}
	bWasFalling = bFalling;
}

// --- Ennemis (enemy_animator.gd) -----------------------------------------------------------------------------------

void UBSModelPresenter::TickEnemy(ABSEnemyBase* Enemy, float Dt)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	const int32 Phase = static_cast<int32>(Enemy->GetPhase());
	if (Phase == BSClipRules::EnemyDead)
	{
		if (!bDeathPlayed)
		{
			bDeathPlayed = Play(TEXT("death"), false, 1.f, 0.f, true, 0.05f);
		}
		return;
	}
	const float Health = Enemy->GetHealth();
	if (LastHealth >= 0.f && Health < LastHealth && Health > 0.f && BSClipRules::EnemyHitAllowed(Phase) && Play(TEXT("hit"), false, 1.f, 0.f, true, 0.05f))
	{
		Lock = ClipLength(TEXT("hit"));
	}
	LastHealth = Health;
	Lock -= Dt;
	if (Lock > 0.f)
	{
		return;
	}
	const UBSClipAnimInstance* Instance = Anim();
	const FString Current = (Instance && !Instance->IsCurrentFinished()) ? Playing : FString();
	const float Speed = HorizontalSpeedMS(Enemy);
	const FString Want = BSClipRules::EnemyClip(Phase, Speed, P.EnemyMoveThresholdMS, Current);
	const bool bLoop = Want == TEXT("idle") || Want == TEXT("move");
	float Rate = 1.f;
	if (Want == TEXT("move"))
	{
		const UBSGameDataSubsystem* Data = PresenterGameData(this);
		const FBSEnemyData* E = Data ? Data->FindEnemy(Enemy->EnemyId) : nullptr;
		Rate = FMath::Clamp(Speed / FMath::Max(E ? E->Speed : 3.f, 0.1f), 0.6f, 1.6f);
	}
	if (Want != Playing || (Instance && Instance->IsCurrentFinished() && bLoop))
	{
		Play(Want, bLoop, Rate, 0.f, Want != Playing);
	}
	else if (Want == TEXT("move") && Instance)
	{
		Anim()->SetRate(Rate);
	}
}

// --- Boss (boss_model.gd) ------------------------------------------------------------------------------------------

void UBSModelPresenter::TickBoss(ABSBossBase* Boss, float Dt)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	const int32 State = static_cast<int32>(Boss->GetBossState());
	if (State == BSClipRules::BossDead)
	{
		if (!bDeathPlayed)
		{
			bDeathPlayed = Play(TEXT("death"), false, 1.f, 0.f, true, 0.15f);
		}
		return;
	}
	HitCooldown -= Dt;
	const float Health = Boss->GetHealth();
	if (LastHealth >= 0.f && Health < LastHealth && Health > 0.f && BSClipRules::BossHitAllowed(State) && HitCooldown <= 0.f
		&& Play(TEXT("hit"), false, 1.f, 0.f, true, 0.06f))
	{
		Lock = ClipLength(TEXT("hit"));
		HitCooldown = Lock + P.BossHitCooldownS;
	}
	LastHealth = Health;
	Lock -= Dt;
	if (Lock > 0.f && BSClipRules::BossHitAllowed(State))
	{
		return;
	}
	UBSClipAnimInstance* Instance = Anim();
	const float Speed = HorizontalSpeedMS(Boss);
	const bool bDone = !Instance || Instance->IsCurrentFinished();
	const FString Attack = Boss->GetCurrentAttack().ToString();
	const FString Want = BSClipRules::BossClip(State, Attack, Speed, P.BossMoveThresholdMS, Available, Playing, bDone);
	if (Want.IsEmpty())
	{
		return;
	}
	const bool bLoop = Want == TEXT("idle") || Want == TEXT("move");
	if (State == BSClipRules::BossWindup)
	{
		// La pose maximale tombe pile à la fin de la préparation, quelle que soit sa durée
		if (Want != Playing)
		{
			Play(Want, false, 0.f, 0.f, true);
		}
		if (Instance)
		{
			Instance->SetRate(0.f);
			Instance->SetCurrentTime(Boss->GetWindupAmount() * ClipLength(Want));
		}
		return;
	}
	if (Want != Playing)
	{
		Play(Want, bLoop, 1.f, 0.f, true);
	}
	else if (Want == TEXT("move") && Instance)
	{
		const UBSGameDataSubsystem* Data = PresenterGameData(this);
		const FBSBossData* B = Data ? Data->FindBoss(Boss->BossId) : nullptr;
		Instance->SetRate(FMath::Clamp(Speed / FMath::Max(B ? B->Speed : 3.f, 0.1f), 0.6f, 1.6f));
	}
}
