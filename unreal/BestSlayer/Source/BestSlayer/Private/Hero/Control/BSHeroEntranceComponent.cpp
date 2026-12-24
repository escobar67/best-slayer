#include "Hero/Control/BSHeroEntranceComponent.h"

#include "Animation/AnimSequence.h"
#include "Arena/BSArenaStage.h"
#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroPoseAnimInstance.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/Paths.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	/** Pas de la simulation : le verrou d'arrivée compte en pas, pour finir au même instant sur toutes les machines. */
	constexpr float HeroShowStepS = 1.f / 60.f;
	/** Fondu de la dernière pose vers les clips du jeu. */
	constexpr float HeroShowReleaseS = 0.18f;
	/** Vitesse (cm/s) à partir de laquelle le joueur a repris la main. */
	constexpr double HeroShowMovingCmS = 60.0;
	/** Corps sous le sol (m) : la silhouette à travers le décor montrerait un fantôme. */
	constexpr double HeroShowBuriedM = -0.05;
	/** Le corps s'éloigne de sa capsule (chute, glissade) : ses limites d'affichage suivent. */
	constexpr float HeroShowBoundsScale = 6.f;

	/** Arène posée dans le niveau ; vide au hub et dans les cartes d'essai. */
	FString HeroArenaId(UWorld* World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			FBSArenaStage Stage;
			if (BSArenaStage::Describe(*It, Stage)) { return Stage.MapId; }
		}
		return FString();
	}

	/** Étoffe et vent, valeurs d'Unreal seulement (Data/etoffes.json) ; fichier ou héros absent : rien ne change. */
	void LoadHeroCloth(const FString& Hero, const USkeletalMeshComponent& Mesh, FBSHeroPoseSetup& Out)
	{
		FBSFlatJson File;
		TArray<FString> Errors;
		const FString Path = FPaths::ProjectDir() / TEXT("Data/etoffes.json");
		if (!FPaths::FileExists(Path)) { return; }
		if (!BSFlatJsonLoader::LoadFile(Path, File, Errors))
		{
			for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("%s"), *Error); }
			return;
		}
		Out.Cloth.Load(File, Hero);
		Out.Wind.Load(File, HeroArenaId(Mesh.GetWorld()));
		int32 Lost = 0;
		for (const FString& Bone : Out.Cloth.BoneNames())
		{
			if (Mesh.GetBoneIndex(FName(*Bone)) == INDEX_NONE) { ++Lost; }
		}
		if (Out.Cloth.bEnabled && Lost > 0)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Étoffe de %s : %d os absents du modèle, elle reste raide. Relancer prepare-models.ps1 puis import_models.py."), *Hero, Lost);
		}
	}

	/** Clip du modèle, tel quel ou issu de la banque ou du kit ; les données disent « idle » pour l'attente du modèle. */
	UAnimSequence* FindHeroShowClip(const FBSModelEntry& Model, const FString& Name)
	{
		TArray<FString> Wanted = {Name, TEXT("banque__") + Name, TEXT("kit__") + Name};
		if (const FString* Alias = Model.ClipAlias.Find(Name)) { Wanted.Insert(*Alias, 0); }
		if (Name == TEXT("idle"))
		{
			if (const FString* Idle = Model.Roster.Clips.Find(Name)) { Wanted.Add(*Idle); }
			Wanted.Add(FBSPresentationData::Get().Hero.Idle);
		}
		for (const FString& One : Wanted)
		{
			if (UAnimSequence* Found = LoadObject<UAnimSequence>(nullptr, *Model.ClipObjectPath(One), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				return Found;
			}
		}
		return nullptr;
	}
}

UBSHeroEntranceComponent::UBSHeroEntranceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBSHeroEntranceComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Hero = GetOwner();
	Kit.Bind(Hero);
	ResolveHeroId();
	// Après le kit : une mort ou une réapparition se voit dans l'image même où elle arrive
	TArray<UActorComponent*> Others;
	Hero->GetComponents(Others);
	for (UActorComponent* Other : Others)
	{
		if (Kit.IsKit(Other)) { AddTickPrerequisiteComponent(Other); }
	}

	FBSFlatJson HeroJson;
	FBSFlatJson Feedback;
	TArray<FString> Errors;
	const bool bRead = BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *HeroId.ToString()), HeroJson, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Mise en scène : %s"), *Error); }
	if (!bRead)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Lean.Load(Feedback);
	if (Config.Load(HeroJson)) { Show.Setup(Config, Feedback); }
	SeatAnimation(HeroJson);
}

FName UBSHeroEntranceComponent::ResolveHeroId()
{
	const AActor* Hero = GetOwner();
	const UBSMatchHeroRig* Rig = Hero ? Hero->FindComponentByClass<UBSMatchHeroRig>() : nullptr;
	if (HeroId.IsNone() && Rig) { HeroId = Rig->HeroId; }
	const UBSModelPresenter* Model = Hero ? Hero->FindComponentByClass<UBSModelPresenter>() : nullptr;
	if (HeroId.IsNone() && Model) { HeroId = Model->ModelId; }
	return HeroId;
}

void UBSHeroEntranceComponent::SyncLife()
{
	if (!Kit.IsBound() || !Kit.IsReady()) { return; }
	WatchLife();
	HoldBlink(Show.IsPlaying());
	PushPose(0.f);
}

void UBSHeroEntranceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetLocked(false);
	HoldBlink(false);
	Super::EndPlay(EndPlayReason);
}

void UBSHeroEntranceComponent::SeatAnimation(const FBSFlatJson& HeroJson)
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Hero ? Hero->GetMesh() : nullptr;
	const UBSModelPresenter* Presenter = Hero ? Hero->FindComponentByClass<UBSModelPresenter>() : nullptr;
	const FBSModelEntry* Model = Presenter ? FBSPresentationData::Get().FindModel(Presenter->ModelId) : nullptr;
	const UBSClipAnimInstance* Before = Mesh ? Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!Model || !Before)
	{
		return; // héros en formes simples : pas de squelette à mettre en scène
	}
	const TSharedPtr<FBSHeroPoseSetup> Built = MakeShared<FBSHeroPoseSetup>();
	Built->Entrance = Config;
	Built->Cape.Load(HeroJson);
	Built->bCapeArm = Built->Cape.bEnabled;
	LoadHeroCloth(HeroId.ToString(), *Mesh, *Built);
	// Décalage des rafales propre à chaque héros : deux capes voisines ne battent pas ensemble
	Built->GustPhase = static_cast<float>(GetOwner()->GetUniqueID() % 64) * 0.1f;
	TArray<UAnimSequence*> Used;
	for (const FString& Name : Config.ClipNames())
	{
		if (UAnimSequence* Clip = FindHeroShowClip(*Model, Name))
		{
			Built->Clips.Add(Name, Clip);
			Used.Add(Clip);
		}
		else
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Mise en scène de %s : clip « %s » absent du modèle"), *HeroId.ToString(), *Name);
		}
	}
	PoseSetup = Built;

	// Copié avant le remplacement : le lecteur précédent est détruit par SetAnimInstanceClass
	UBSHeroPoseAnimInstance* Kept = NewObject<UBSHeroPoseAnimInstance>(Mesh);
	Kept->TakeOver(*Before);
	Mesh->SetAnimInstanceClass(UBSHeroPoseAnimInstance::StaticClass());
	Body = Cast<UBSHeroPoseAnimInstance>(Mesh->GetAnimInstance());
	if (UBSHeroPoseAnimInstance* Pose = Body.Get())
	{
		Pose->TakeOver(*Kept);
		Pose->Configure(PoseSetup, Used);
		// La pose de cette image est calculée après cette mise en scène
		Mesh->AddTickPrerequisiteComponent(this);
	}
}

bool UBSHeroEntranceComponent::IsLocalHero() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled();
}

bool UBSHeroEntranceComponent::IsActing() const
{
	const AActor* Hero = GetOwner();
	return Hero && (Hero->GetVelocity().Size2D() > HeroShowMovingCmS || Kit.IsAttacking() || Kit.IsDashing());
}

FVector UBSHeroEntranceComponent::GetBodyOffsetM() const
{
	const FVector2D Offset = Show.BodyOffsetM();
	const AActor* Hero = GetOwner();
	const FVector Forward = Hero ? Hero->GetActorForwardVector() : FVector::ForwardVector;
	return FVector::UpVector * Offset.Y - Forward * Offset.X;
}

bool UBSHeroEntranceComponent::ShouldHideXRay() const
{
	return Show.BodyOffsetM().Y < HeroShowBuriedM;
}

bool UBSHeroEntranceComponent::BeginEntrance()
{
	if (!Start(EBSHeroPhase::Arrival))
	{
		return false;
	}
	bSkipAsked = false;
	LockClock = 0.f;
	SetLocked(Show.IsLocked());
	// Le son `hero.arrival` est joué par la partie (BSMatchDirector) : un seul émetteur
	return true;
}

void UBSHeroEntranceComponent::StopSequence()
{
	Show.Stop();
	SetLocked(false);
}

void UBSHeroEntranceComponent::SetLocked(bool bLocked)
{
	if (bLocked == bHolding)
	{
		return;
	}
	bHolding = bLocked;
	Kit.SetLocked(bLocked);
	OnLock.Broadcast(bLocked);
}

bool UBSHeroEntranceComponent::Start(EBSHeroPhase Phase)
{
	if (!Show.Play(Phase, IsCovered && IsCovered()))
	{
		return false;
	}
	const FBSHeroPhaseData* Data = Config.Get(Phase);
	PosePhase = Phase;
	PoseTimeS = 0.f;
	PoseInS = Data ? Data->BlendInS : 0.f;
	PoseSinceS = 0.f;
	PoseWeight = 1.f;
	++PoseSerial;
	OnPhase.Broadcast(Phase);
	return true;
}

void UBSHeroEntranceComponent::WatchLife()
{
	const bool bDead = Kit.IsDead();
	if (bDead == bWasDead)
	{
		return;
	}
	bWasDead = bDead;
	if (bDead)
	{
		// Tombé pendant son arrivée : la mort l'emporte et les commandes ne restent pas retenues
		SetLocked(false);
		bReviveNext = false;
		Start(EBSHeroPhase::Death);
		return;
	}
	const EBSHeroPhase Back = bReviveNext ? EBSHeroPhase::Revive : EBSHeroPhase::Respawn;
	bReviveNext = false;
	if (!Start(Back)) { Show.Stop(); }
}

void UBSHeroEntranceComponent::SendFx()
{
	const TArray<FString> Kinds = Show.TakeFx();
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Kinds.Num() == 0 || !Hero)
	{
		return;
	}
	FBSHeroStageFx Fx;
	const double Half = static_cast<double>(Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Fx.Location = Hero->GetActorLocation() - FVector(0.0, 0.0, Half);
	Fx.Forward = Hero->GetActorForwardVector();
	Fx.Color = FLinearColor(FColor::FromHex(Config.Color));
	Fx.bFull = IsLocalHero() || !Config.bLightenAllies;
	for (const FString& Kind : Kinds)
	{
		Fx.Kind = FName(*Kind);
		OnFx.Broadcast(Fx);
	}
}

void UBSHeroEntranceComponent::HoldBlink(bool bHold)
{
	if (bHold == bBlinkHeld)
	{
		return;
	}
	bBlinkHeld = bHold;
	if (!bHold)
	{
		Kit.SetBlink(bBlinkBefore);
		return;
	}
	bBlinkBefore = Kit.SetBlink(false);
	// Le kit a pu s'arrêter sur une image cachée
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Hero ? Hero->GetMesh() : nullptr;
	if (bBlinkBefore && Mesh && Mesh->bHiddenInGame) { Mesh->SetHiddenInGame(false, true); }
}

void UBSHeroEntranceComponent::PushPose(float Dt)
{
	UBSHeroPoseAnimInstance* Pose = Body.Get();
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Pose || !Hero)
	{
		return;
	}
	const bool bShown = Show.IsPlaying() || Show.IsHoldingDeath();
	PoseSinceS += Dt;
	if (bShown)
	{
		PoseTimeS = Show.GetTimeS();
		PoseWeight = 1.f;
		PoseOffsetM = Show.BodyOffsetM();
	}
	else
	{
		PoseWeight = FMath::Max(PoseWeight - Dt / HeroShowReleaseS, 0.f);
	}
	Lean.Tick(Hero->GetActorLocation() * 0.01, static_cast<float>(Hero->GetActorRotation().Yaw), Kit.IsDead(), Kit.IsAttacking(), Dt);

	FBSHeroPoseStage Stage;
	Stage.Serial = PoseSerial;
	Stage.Phase = PoseWeight > 0.f ? PosePhase : EBSHeroPhase::None;
	Stage.TimeS = PoseTimeS;
	Stage.In = PoseInS > 0.f ? FMath::Clamp(PoseSinceS / PoseInS, 0.f, 1.f) : 1.f;
	Stage.Weight = PoseWeight;
	Stage.OffsetM = PoseOffsetM * static_cast<double>(PoseWeight);
	Stage.LeanDeg = Lean.GetLeanDeg() * static_cast<double>(1.f - PoseWeight);
	Pose->SetStage(Stage);

	if (USkeletalMeshComponent* Mesh = Hero->GetMesh(); Mesh && bWideBounds != (PoseWeight > 0.f))
	{
		bWideBounds = PoseWeight > 0.f;
		Mesh->SetBoundsScale(bWideBounds ? HeroShowBoundsScale : 1.f);
	}
}

void UBSHeroEntranceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Kit.IsBound())
	{
		return;
	}
	if (Kit.IsReady()) { WatchLife(); }
	const bool bWasLocked = Show.IsLocked();
	Show.Tick(DeltaTime, IsCovered && IsCovered(), IsActing());
	LockClock = bWasLocked ? LockClock + DeltaTime : 0.f;
	while (LockClock >= HeroShowStepS)
	{
		LockClock -= HeroShowStepS;
		Show.TickLock(bSkipAsked);
		bSkipAsked = false; // un appui vaut pour son pas : celui du menu ne passe pas l'arrivée
	}
	if (!bWasLocked) { bSkipAsked = false; }
	if (bHolding && !Show.IsLocked()) { SetLocked(false); }
	SendFx();
	HoldBlink(Show.IsPlaying());
	PushPose(DeltaTime);
}
