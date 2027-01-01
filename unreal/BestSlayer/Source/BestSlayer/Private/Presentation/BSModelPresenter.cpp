#include "Presentation/BSModelPresenter.h"

#include "Animation/AnimSequence.h"
#include "Animation/BSAnimationData.h"
#include "Audio/BSAudioSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSBossLogic.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/BSHeroCharacter.h"
#include "Hero/Control/BSHeroDress.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Presentation/BSBladePresenter.h"
#include "Presentation/BSCharacterRimActor.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSClipRules.h"
#include "Presentation/BSPresentationData.h"
#include "Presentation/BSRosterPresenter.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

static_assert(static_cast<int32>(EBSEnemyPhase::Dead) == BSClipRules::EnemyDead, "BSClipRules::EEnemyPhase doit suivre EBSEnemyPhase");
static_assert(static_cast<int32>(EBSBossState::Dead) == BSClipRules::BossDead, "BSClipRules::EBossState doit suivre EBSBossState");
static_assert(static_cast<int32>(EBSBossState::Reposition) == BSClipRules::BossReposition, "BSClipRules::EBossState doit suivre EBSBossState");

namespace
{
	TAutoConsoleVariable<int32> CVarBSAnimators(TEXT("bs.Anim.Animators"),
		1,
		TEXT("1 (défaut) : les personnages qui apparaissent ensuite choisissent leurs clips par les animateurs portés de Godot (Animation/). 0 : règles simples de la scène."),
		ECVF_Default);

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
	MeshBaseLocation = FVector(0.f, 0.f, -HalfHeight);
	MeshBaseRotation = FRotator(0.f, P.MeshYawDeg, 0.f);
	SkMesh->SetRelativeLocationAndRotation(MeshBaseLocation, MeshBaseRotation);
	SkMesh->SetRelativeScale3D(FVector(Scale));
	SkMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Les zones de danger marquent le sol, jamais les personnages (la cape et l'ombre du héros viraient au rouge)
	SkMesh->SetReceivesDecals(false);
	// Canal 1 : contre-lumière réservée aux personnages (ABSGameMode, presentation.json > character_fill)
	// Canal 2 : lumière de face en plus des corps sombres (ABSCharacterRim)
	const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Character);
	SkMesh->SetLightingChannels(true, true, (Foe || Cast<ABSBossBase>(Character)) && ABSCharacterRim::IsDark(Foe ? Foe->EnemyId.ToString() : ModelId.ToString()));
	SkMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	// Tout corps de héros a sa cape ou sa robe vivante, joué ici ou reçu du réseau
	if (Model->ScaleFrom == TEXT("hero_stature")) { BSHeroDress::Dress(*SkMesh, ModelId); }
	else { SkMesh->SetAnimInstanceClass(UBSClipAnimInstance::StaticClass()); }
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
	Loops = BSPresentation::LoadClipLoops(Model->ClipsSidecar);
	PackImpacts = BSPresentation::LoadClipImpacts(Model->PackSidecar);
	PackLoops = BSPresentation::LoadClipLoops(Model->PackSidecar);
	PackSlashes = Model->PackSlashes;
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
	const FString& Real = Alias ? *Alias : Name;
	// Les règles demandent des clips que beaucoup de modèles n'ont pas : les chercher au disque fige l'image à chaque apparition
	const auto Fetch = [](const FString& Path) -> UAnimSequence*
	{
		if (Path.IsEmpty()) { return nullptr; }
		const UObject* const InMemory = FindObject<UAnimSequence>(nullptr, *Path);
		return InMemory || FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path))
			? LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	};
	UAnimSequence* Sequence = Fetch(Model->PackObjectPath(Real));
	if (Sequence) { PackClips.Add(Name); }
	else { Sequence = Fetch(Model->ClipObjectPath(Real)); }
	if (!Sequence)
	{
		MissingClips.Add(Name);
		return nullptr;
	}
	Clips.Add(Name, Sequence);
	return Sequence;
}

FBSAnimClip UBSModelPresenter::ResolveClip(const FString& Asset)
{
	FBSAnimClip Found;
	if (const UAnimSequence* Sequence = Clip(Asset))
	{
		Found.Clip = Asset;
		Found.Length = Sequence->GetPlayLength();
		const bool bPack = PackClips.Contains(Asset);
		Found.Impact = (bPack ? PackImpacts : Impacts).FindRef(Asset);
		Found.bLoop = (bPack ? PackLoops : Loops).Contains(Asset);
	}
	return Found;
}

void UBSModelPresenter::SetBodyLift(float LiftCm)
{
	BodyLiftCm = LiftCm;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (USkeletalMeshComponent* SkMesh = Character ? Character->GetMesh() : nullptr)
	{
		SkMesh->SetRelativeLocation(MeshBaseLocation + CorpseOffsetCm + StagedOffsetCm + FVector(0.f, 0.f, LiftCm));
	}
}

void UBSModelPresenter::SetStagedOffset(const FVector& WorldCm)
{
	const AActor* Body = GetOwner();
	bStagedDrop = false;
	if (!Body || (WorldCm.IsNearlyZero() && StagedOffsetCm.IsNearlyZero())) { return; }
	StagedOffsetCm = Body->GetActorRotation().UnrotateVector(WorldCm);
	SetBodyLift(BodyLiftCm);
}

bool UBSModelPresenter::ShowsKitProps() const
{
	return (Roster && Roster->ShowsProps()) || (BladeProps && BladeProps->ShowsProps());
}

bool UBSModelPresenter::WeaponLine(FVector& OutGuard, FVector& OutTip) const
{
	const FBSModelEntry* Model = FBSPresentationData::Get().FindModel(ModelId);
	const ACharacter* Body = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	if (!Model || Model->WeaponBone.IsEmpty() || !Mesh)
	{
		return false;
	}
	for (int32 I = 0; I < Mesh->GetNumBones(); ++I)
	{
		const FName Bone = Mesh->GetBoneName(I);
		if (Bone.ToString().EndsWith(Model->WeaponBone))
		{
			const FTransform Hand = Mesh->GetBoneTransform(I);
			const double PerMeter = 100.0 * Mesh->GetComponentScale().Z;
			OutGuard = Hand.GetLocation() + Hand.TransformVectorNoScale(Model->WeaponGuardM * PerMeter);
			OutTip = Hand.GetLocation() + Hand.TransformVectorNoScale(Model->WeaponTipM * PerMeter);
			return true;
		}
	}
	return false;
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
	Instance->Body().Named(Name, PackClips.Contains(Name));
	Playing = Name;
	return true;
}

void UBSModelPresenter::SetStagedClip(const FString& Name, float DurationS, const FString& Key, bool bLoop)
{
	if (Name.IsEmpty() || Key == StagedKey)
	{
		return;
	}
	const float Length = ClipLength(Name);
	const float Rate = DurationS > 0.f && Length > 0.f ? Length / DurationS : 1.f;
	if (Play(Name, bLoop, Rate, 0.f, true))
	{
		StagedKey = Key;
	}
}

void UBSModelPresenter::ClearStagedClip()
{
	if (!StagedKey.IsEmpty() && BossAnimator)
	{
		BossAnimator->OnStagingEnded();
	}
	StagedKey.Reset();
}

void UBSModelPresenter::BeginPlay()
{
	Super::BeginPlay();
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat)
	{
		CombatHandle = Hero->Combat->OnCombatEvent.AddUObject(this, &UBSModelPresenter::HandleCombatEvent);
		KitHandle = Hero->Combat->OnFantassinEvent.AddUObject(this, &UBSModelPresenter::HandleFantassinEvent);
	}
	if (!bHasModel)
	{
		SetComponentTickEnabled(false);
		return;
	}
	SeatBody();
	if (UBSRosterPresenter::Drives(GetOwner()))
	{
		Roster = NewObject<UBSRosterPresenter>(this);
		Roster->Start(*this);
		return;
	}
	if (const ABSHeroCharacter* BladeHero = Cast<ABSHeroCharacter>(GetOwner()); BladeHero && BladeHero->Combat)
	{
		BladeProps = NewObject<UBSBladePresenter>(this);
		BladeProps->Start(*this);
	}
	const bool bAnimators = bUseAnimators || CVarBSAnimators.GetValueOnGameThread() > 0;
	if (bAnimators && CreateAnimators() && HeroAnimator)
	{
		if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat)
		{
			Hero->Combat->OnHeroHurtBP.AddDynamic(this, &UBSModelPresenter::HandleHeroHurt);
			Hero->Combat->OnHitLandedBP.AddDynamic(this, &UBSModelPresenter::HandleHitLanded);
		}
	}
	else if (!bAnimators && Cast<ABSBossBase>(GetOwner()))
	{
		// Animateurs éteints : l'animateur du boss tourne quand même pour ses sons (attaques, pas, mort). Il lit la durée
		// des clips importés : sans eux, pas de sons d'animation (signalé en Verbose, le modèle garde ses règles simples).
		bBossSoundOnly = true;
		bBossSoundOnly = CreateAnimators();
	}
}

void UBSModelPresenter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Roster)
	{
		Roster->Stop();
		Roster = nullptr;
	}
	if (BladeProps)
	{
		BladeProps->Stop();
		BladeProps = nullptr;
	}
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat && CombatHandle.IsValid())
	{
		Hero->Combat->OnCombatEvent.Remove(CombatHandle);
		Hero->Combat->OnFantassinEvent.Remove(KitHandle);
	}
	if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()); Hero && Hero->Combat)
	{
		Hero->Combat->OnHeroHurtBP.RemoveDynamic(this, &UBSModelPresenter::HandleHeroHurt);
		Hero->Combat->OnHitLandedBP.RemoveDynamic(this, &UBSModelPresenter::HandleHitLanded);
	}
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner()))
	{
		Enemy->OnPhaseChanged.RemoveDynamic(this, &UBSModelPresenter::HandleEnemyPhase);
	}
	Super::EndPlay(EndPlayReason);
}

void UBSModelPresenter::TintOverlay()
{
	const int32 Mode = static_cast<int32>(BSVfxDanger::Mode());
	if (Mode == OverlayMode)
	{
		return;
	}
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner());
	const UBSGameDataSubsystem* Data = PresenterGameData(this);
	const FLinearColor* Raw = nullptr;
	const UMaterialInterface* Parent = nullptr;
	if (Data && Enemy)
	{
		Raw = Data->GetData().Feedback.TelegraphColors.Find(Enemy->EnemyId);
		Parent = Enemy->TelegraphOverlay;
	}
	else if (Data && Boss)
	{
		const FBSBossData* Found = Data->FindBoss(Boss->BossId);
		Raw = Found ? &Found->TelegraphColor : nullptr;
		Parent = Boss->TelegraphOverlay;
	}
	if (!Raw || !Parent)
	{
		OverlayMode = Mode; // héros, ou corps sans annonce : rien à teinter
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UMaterialInstanceDynamic* Worn = Character ? Cast<UMaterialInstanceDynamic>(Character->GetMesh()->GetOverlayMaterial()) : nullptr;
	if (Worn && Worn->Parent.Get() == Parent) // le liseré d'un coup peut occuper la place : on réessaie à l'image suivante
	{
		Worn->SetVectorParameterValue(TEXT("Color"), BSVfxDanger::Seen(*Raw));
		OverlayMode = Mode;
	}
}

void UBSModelPresenter::SeatBody()
{
	UBSClipAnimInstance* Instance = Anim();
	LivingSetup = FBSBodySetup::Find(ModelId, GetWorld());
	if (!Instance || !LivingSetup.IsValid())
	{
		return;
	}
	const bool bFoe = Cast<ABSEnemyBase>(GetOwner()) || Cast<ABSBossBase>(GetOwner());
	UAnimSequence* const Gait = Clip(LivingSetup->Config.GaitClip);
	if (PackClips.Contains(LivingSetup->Config.GaitClip) && LivingSetup->GaitFile.Rows.Num() > 0)
	{
		// La course du pack mène l'allure ; celle de Data/gaits ne sert qu'à défaut
		const TSharedRef<FBSBodySetup> Own = MakeShared<FBSBodySetup>(*LivingSetup);
		Own->GaitFile = FBSBodyGaitFile();
		LivingSetup = Own;
	}
	Instance->Body().Configure(LivingSetup, Gait, FTransform(MeshBaseRotation, MeshBaseLocation), !bFoe);
}

bool UBSModelPresenter::StrikeBody(const FVector& PushWorld, bool bHeavy)
{
	UBSClipAnimInstance* Instance = Anim();
	if (!Instance || !Instance->Body().IsActive())
	{
		return false;
	}
	Instance->Body().Strike(PushWorld, bHeavy);
	return true;
}

void UBSModelPresenter::LightLimb()
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner());
	// L'avancée vraie, pas la surbrillance : celle d'un boss est pleine dès le quart de la préparation. Un coup enchaîné
	// (pilon après le grappin) s'annonce hors de la préparation et change de membre avec l'attaque en cours.
	const float Climb = Enemy ? Enemy->GetTelegraphAmount() : Boss ? Boss->GetGlowProgress() : 0.f;
	if (!LivingSetup.IsValid() || LivingSetup->Glow.Moves.Num() == 0 || Climb <= 0.f)
	{
		return; // rien d'annoncé : la surcouche est éteinte
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* SkMesh = Character->GetMesh();
	UMaterialInstanceDynamic* Worn = Cast<UMaterialInstanceDynamic>(SkMesh->GetOverlayMaterial());
	if (!Worn || Worn->Parent.Get() != (Enemy ? Enemy->TelegraphOverlay : Boss->TelegraphOverlay).Get())
	{
		return; // le liseré d'un coup occupe la place
	}
	const FString Move = Boss ? Boss->GetGlowAttack().ToString() : Enemy->IsLateAttacking() ? FString(TEXT("late")) : FString();
	const TArray<FBSStrikeLimb>* Limbs = LivingSetup->Glow.Find(Move);
	if (!bGlowKnown || Move != GlowMove)
	{
		bGlowKnown = true;
		GlowMove = Move;
		GlowBones.Reset();
		FBSPoseSkeleton Names; // même recherche que le corps vivant : avec ou sans « mixamorig_ »
		for (int32 I = 0; I < SkMesh->GetNumBones(); ++I) { Names.Names.Add(SkMesh->GetBoneName(I).ToString()); }
		for (int32 I = 0; Limbs && I < Limbs->Num(); ++I)
		{
			const int32 From = Names.Find((*Limbs)[I].From);
			const int32 To = Names.Find((*Limbs)[I].To);
			GlowBones.Add(From >= 0 && To >= 0 ? SkMesh->GetBoneName(From) : NAME_None);
			GlowBones.Add(From >= 0 && To >= 0 ? SkMesh->GetBoneName(To) : NAME_None);
		}
	}
	Worn->SetScalarParameterValue(TEXT("Climb"), Climb);
	static const FName Starts[FBSStrikeGlow::MaxLimbs] = {TEXT("LimbA1"), TEXT("LimbA2")};
	static const FName Ends[FBSStrikeGlow::MaxLimbs] = {TEXT("LimbB1"), TEXT("LimbB2")};
	for (int32 I = 0; I < FBSStrikeGlow::MaxLimbs; ++I)
	{
		FLinearColor A(0.f, 0.f, 0.f, 0.f);
		FLinearColor B(0.f, 0.f, 0.f, 0.f);
		if (Limbs && I < Limbs->Num() && GlowBones.IsValidIndex(I * 2) && !GlowBones[I * 2].IsNone())
		{
			// Repère du modèle : c'est aussi celui du nœud « monde → local » du matériau
			const FBSStrikeLimb& Limb = (*Limbs)[I];
			const FTransform Root = SkMesh->GetSocketTransform(GlowBones[I * 2], RTS_Component);
			const FTransform Tip = SkMesh->GetSocketTransform(GlowBones[I * 2 + 1], RTS_Component);
			const FVector From = Root.GetLocation() + Root.TransformVectorNoScale(Limb.A);
			const FVector To = Tip.GetLocation() + Tip.TransformVectorNoScale(Limb.B);
			A = FLinearColor(From.X, From.Y, From.Z, Limb.RadiusCm);
			B = FLinearColor(To.X, To.Y, To.Z, 0.f);
		}
		Worn->SetVectorParameterValue(Starts[I], A);
		Worn->SetVectorParameterValue(Ends[I], B);
	}
}

void UBSModelPresenter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bStagedDrop)
	{
		StagedOffsetCm = FMath::VInterpTo(StagedOffsetCm, FVector::ZeroVector, DeltaTime, 14.f);
		if (StagedOffsetCm.Size() < 1.0) { StagedOffsetCm = FVector::ZeroVector; bStagedDrop = false; }
		SetBodyLift(BodyLiftCm);
	}
	TintOverlay();
	if (!Anim())
	{
		return;
	}
	if (const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(GetOwner()))
	{
		Anim()->Body().SetLookTarget(Foe->GetLookTarget());
		const EBSEnemyPhase Now = Foe->GetPhase();
		FBSFoeMood Mood;
		Mood.bFlinch = Foe->IsFlinching();
		Mood.bBroken = Foe->IsPoiseBroken();
		// Chez l'invité, la poussée est mêlée à la vitesse reçue : pendant un sursaut, il ne marche pas
		Mood.bWalks = !Mood.bFlinch && Now != EBSEnemyPhase::Stunned && Now != EBSEnemyPhase::Dead;
		Mood.LostPlates = Foe->GetLostPlates();
		Mood.bLate = Foe->IsLateAttacking();
		Mood.bWindup = Now == EBSEnemyPhase::Windup;
		Mood.bActive = Now == EBSEnemyPhase::Active;
		Mood.Telegraph = Foe->GetTelegraphAmount();
		Anim()->Body().SetMood(Mood, Foe->GetWalkVelocity());
	}
	else if (const ABSBossBase* Chief = Cast<ABSBossBase>(GetOwner()))
	{
		Anim()->Body().SetLookTarget(Chief->GetLookTarget());
		// État, pas et auteur de l'exécution viennent de l'hôte (FollowState, FollowExecution) : l'invité voit la même chute
		const AActor* Striker = Chief->GetExecutioner();
		const FBSFoeMood Mood = FBSFoeMood::OfBoss(Chief->GetBossState() == EBSBossState::Stunned, Chief->GetExecutionStep() == EBSExecutionStep::Struck,
			Striker ? (Chief->GetActorLocation() - Striker->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector);
		Anim()->Body().SetMood(Mood, Chief->GetVelocity());
	}
	LightLimb();
	if (Roster)
	{
		if (StagedKey.IsEmpty())
		{
			Roster->Advance(DeltaTime);
		}
		else
		{
			Roster->TickProps(); // fin de partie : la mise en scène tient le corps, l'arme suit
		}
	}
	else if (ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner()))
	{
		if (BladeProps)
		{
			BladeProps->Advance();
		}
		if (!StagedKey.IsEmpty())
		{
			return; // fin de partie : la mise en scène tient le modèle
		}
		if (HeroAnimator)
		{
			TickHeroAnimator(Hero, DeltaTime);
		}
		else
		{
			TickHero(Hero, DeltaTime);
		}
	}
	else if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner()))
	{
		if (EnemyAnimator)
		{
			TickEnemyAnimator(Enemy, DeltaTime);
		}
		else
		{
			TickEnemy(Enemy, DeltaTime);
		}
		TickCorpse(Enemy, DeltaTime);
	}
	else if (ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner()))
	{
		if (!StagedKey.IsEmpty() && Boss->GetBossState() == EBSBossState::Intro)
		{
			return; // une mise en scène tient le modèle
		}
		if (BossAnimator)
		{
			TickBossAnimator(Boss, DeltaTime);
		}
		if (!BossAnimator || bBossSoundOnly)
		{
			TickBoss(Boss, DeltaTime);
		}
	}
}

// --- Héros (hero_animator.gd) --------------------------------------------------------------------------------------

void UBSModelPresenter::HandleCombatEvent(const FBSCombatEventData& Event)
{
	if (HeroAnimator)
	{
		HandleCombatEventAnimator(Event);
		return;
	}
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
		const float Impact = (PackClips.Contains(Name) ? PackImpacts : Impacts).FindRef(Name);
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
		bSoundDeathPlayed = false;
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

void UBSModelPresenter::TickCorpse(ABSEnemyBase* Enemy, float Dt)
{
	const int32 Phase = static_cast<int32>(Enemy->GetPhase());
	USkeletalMeshComponent* Body = Enemy->GetMesh();
	if (Enemy->HasLeft())
	{
		// Il cède l'arène, vivant : sa matière se défait en route, sans chute, ni souffle, ni cendre
		const float K = Enemy->GetExit().Undone(Enemy->GetExitTime());
		CorpseParts.Follow(*Enemy, *Body, CorpseSkin, K, Enemy->GetExit().Size(Enemy->GetExitTime())); // lanterne du Soigneur
		if (K <= 0.f || CorpseEnd < -1.5f) { return; }
		if (!CorpseSkin.IsWorn())
		{
			CorpseSkin.Measure(*Body);
			if (!CorpseSkin.Wear(*Body, FBSDissolveSkin::SharedLook(), FBSDissolveSkin::SharedLook().TintOf(Enemy->EnemyId.ToString())))
			{
				CorpseEnd = -2.f; // matériau absent : il reste entier jusqu'au bout de sa sortie
				return;
			}
		}
		CorpseSkin.Set(*Body, K);
		return;
	}
	if (Phase != BSClipRules::EnemyDead)
	{
		LastLivePhase = Phase;
		return;
	}
	const FBSDissolveLook& Look = FBSDissolveSkin::SharedLook();
	if (CorpseAge < 0.f)
	{
		CorpseAge = 0.f;
		if (!Look.bEnabled || !FBSEnemyAnimator::LeavesCorpse(Enemy->EnemyId.ToString(), LastLivePhase))
		{
			return;
		}
		// Chute réelle : allure propre du clip et geste ralenti de l'agonie (enemy_animator.gd > _die)
		const float Fall = bCorpseStaged ? ClipLength(TEXT("death")) / FMath::Max(DeathRate, 0.05f) + CorpseStage.ExtraFallS() : ClipLength(TEXT("death"));
		CorpseSkin.Measure(*Body);
		CorpseStart = Look.StartAt(Fall);
		CorpseEnd = Look.EndAt(Fall);
		// Le jeu l'a déjà retiré des règles et des collisions : seul le corps reste, le temps de se défaire
		Enemy->SetLifeSpan(CorpseEnd + 0.05f);
	}
	if (CorpseEnd < 0.f)
	{
		return;
	}
	CorpseAge += Dt;
	if (CorpseAge < CorpseStart)
	{
		return;
	}
	if (!CorpseSkin.IsWorn())
	{
		const FLinearColor Tint = Look.TintOf(Enemy->EnemyId.ToString());
		if (!CorpseSkin.Wear(*Body, Look, Tint))
		{
			CorpseEnd = -1.f; // matériau absent : le corps reste entier jusqu'à son retrait
			return;
		}
		for (USceneComponent* Child : Body->GetAttachChildren())
		{
			UMeshComponent* Carried = Cast<UMeshComponent>(Child);
			if (Carried && Carried->ComponentHasTag(UBSEliteComponent::TrophyTag))
			{
				CorpseSkin.WearAlso(*Carried, Look, Tint);
			}
		}
	}
	const float K = (CorpseAge - CorpseStart) / FMath::Max(CorpseEnd - CorpseStart, 0.05f);
	CorpseBreath.Tick(*Enemy, *Body, Look, Look.TintOf(Enemy->EnemyId.ToString()), K, &CorpseSkin);
	SetBodyLift(-100.f * Look.SinkM * FMath::Clamp(K, 0.f, 1.f));
	CorpseSkin.Set(*Body, K);
	CorpseParts.Follow(*Enemy, *Body, CorpseSkin, K);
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
	if (bClipsHeld)
	{
		LastHealth = Health;
		Lock = 0.f;
		return;
	}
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
		Rate = FMath::Clamp(Speed / FMath::Max(E ? E->Speed : 3.f, 0.1f), 0.6f, FMath::Max(1.6f, Enemy->GetStrideMax()));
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

// --- Animateurs portés de Godot (Animation/) ------------------------------------------------------------------------

namespace
{
	/** Réglages déjà lus, par type (une vague entière n'ouvre pas les JSON à chaque apparition). */
	TMap<FName, FBSEnemyAnimConfig>& PresenterEnemyConfigCache()
	{
		static TMap<FName, FBSEnemyAnimConfig> Cache;
		return Cache;
	}

	TMap<FName, FBSBossAnimConfig>& PresenterBossConfigCache()
	{
		static TMap<FName, FBSBossAnimConfig> Cache;
		return Cache;
	}

	/** Armement et durée (s) d'un coup du combo, d'après les phases du combat (hero_animator.gd > _kit_synced). */
	void PresenterSwingTiming(const UBSHeroCombatComponent& Combat, bool bFinisher, float& OutWindupS, float& OutTotalS)
	{
		const FBSCombatConfig& Config = Combat.GetCombat().GetConfig();
		// Phases du coup réellement lancé : mises à l'échelle de la vitesse d'attaque (FBSHeroCombat, ScaledPhases)
		const TArray<int32> Phases = BSCombatMath::ScaledPhases(
			(bFinisher && Config.FinisherPhases.Num() >= 3) ? Config.FinisherPhases : Config.Phases, Config.AttackSpeed);
		const float TickS = 1.f / static_cast<float>(BSBossRules::TicksPerSecond);
		OutWindupS = Phases.Num() >= 1 ? Phases[0] * TickS : 3.f * TickS;
		OutTotalS = Phases.Num() >= 3 ? (Phases[0] + Phases[1] + Phases[2]) * TickS : 14.f * TickS;
	}
}

bool UBSModelPresenter::CreateAnimators()
{
	const BSAnimationData::FClipResolver Resolver = [this](const FString& Asset) { return ResolveClip(Asset); };
	// Réglages relus à chaque nouvelle partie (JSON modifiés entre deux lancements dans l'éditeur)
	static TWeakObjectPtr<const UWorld> CachedWorld;
	if (CachedWorld.Get() != GetWorld())
	{
		CachedWorld = GetWorld();
		PresenterEnemyConfigCache().Reset();
		PresenterBossConfigCache().Reset();
	}
	const FString AnimPath = BSAnimationData::DefaultPath();
	const FString DataDir = UBSGameDataSubsystem::ResolveDataDirectory();
	TArray<FString> Errors;
	bool bOk = false;
	if (Cast<ABSHeroCharacter>(GetOwner()))
	{
		FBSHeroAnimConfig Config;
		bOk = BSAnimationData::LoadHero(AnimPath, DataDir, ModelId, Resolver, Config, Errors);
		if (bOk)
		{
			// Graine propre à l'instance : deux héros du même modèle n'ont pas les mêmes postures de repos
			HeroAnimator = MakeUnique<FBSHeroAnimator>(Config, static_cast<int64>(GetOwner()->GetUniqueID()));
			if (UBSClipAnimInstance* Instance = Anim())
			{
				Instance->SetFlinchBones(BSAnimationData::LoadHeroFlinchBones(AnimPath, ModelId));
			}
		}
	}
	else if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner()))
	{
		FBSEnemyAnimConfig Config;
		if (const FBSEnemyAnimConfig* Cached = PresenterEnemyConfigCache().Find(Enemy->EnemyId))
		{
			Config = *Cached;
			bOk = true;
		}
		else
		{
			bOk = BSAnimationData::LoadEnemy(AnimPath, DataDir, Enemy->EnemyId, Resolver, Config, Errors);
			if (bOk)
			{
				PresenterEnemyConfigCache().Add(Enemy->EnemyId, Config);
			}
		}
		if (bOk)
		{
			EnemyAnimator = MakeUnique<FBSEnemyAnimator>(Config, static_cast<int64>(Enemy->GetUniqueID()), Enemy->GetHealth());
			EnemyAnimator->OnSpawn();
			BodyCfg = Config.Body;
			bBodyFx = true;
			BodyId = Enemy->LookId != 0 ? static_cast<int64>(Enemy->LookId) : static_cast<int64>(Enemy->GetUniqueID());
			DeathRate = BSCrowdVariety::RateMult(Config.Variety, BodyId, FString("death"));
			// Les Élites sont des classes à part : leur composant existe dès l'apparition (promu à son BeginPlay). Les copies de
			// l'invité en portent toutes un : il dit lui-même s'il restera ordinaire
			const UBSEliteComponent* Elite = Enemy->FindComponentByClass<UBSEliteComponent>();
			bEliteBody = Elite && !Elite->bStaysPlain;
			ApplyLook(Enemy);
			PhaseQueue.Add(static_cast<int32>(Enemy->GetPhase()));
			Enemy->OnPhaseChanged.AddDynamic(this, &UBSModelPresenter::HandleEnemyPhase);
		}
	}
	else if (const ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner()))
	{
		TArray<FName> Attacks;
		const UBSGameDataSubsystem* Data = PresenterGameData(this);
		if (const FBSBossData* B = Data ? Data->FindBoss(Boss->BossId) : nullptr)
		{
			B->Attacks.GetKeys(Attacks);
		}
		FBSBossAnimConfig Config;
		if (const FBSBossAnimConfig* Cached = PresenterBossConfigCache().Find(Boss->BossId))
		{
			Config = *Cached;
			bOk = true;
		}
		else
		{
			bOk = BSAnimationData::LoadBoss(AnimPath, DataDir, Boss->BossId, Attacks, Resolver, Config, Errors);
			if (bOk)
			{
				PresenterBossConfigCache().Add(Boss->BossId, Config);
			}
		}
		if (bOk)
		{
			BossAnimator = MakeUnique<FBSBossAnimator>(Config, Boss->GetHealth());
			BossAnimator->OnSpawn();
		}
	}
	for (const FString& Error : Errors)
	{
		if (bBossSoundOnly)
		{
			UE_LOG(LogBestSlayer, Verbose, TEXT("%s : animateur (sons) : %s"), *GetNameSafe(GetOwner()), *Error);
		}
		else
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("%s : animateur : %s"), *GetNameSafe(GetOwner()), *Error);
		}
	}
	if (!bOk && bBossSoundOnly)
	{
		UE_LOG(LogBestSlayer, Verbose, TEXT("%s : animateur indisponible, pas de sons d'animation du boss"), *GetNameSafe(GetOwner()));
	}
	else if (!bOk)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : animateur indisponible, règles simples de la scène"), *GetNameSafe(GetOwner()));
	}
	return bOk;
}

void UBSModelPresenter::ApplyClipCommand(const FBSClipCommand& Command)
{
	UBSClipAnimInstance* Instance = Anim();
	UAnimSequence* Sequence = Clip(Command.Clip);
	// Deuxième attaque : un clip de fond, le geste vient de la tenue (animation.json > postures)
	const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(GetOwner());
	UAnimSequence* Under = nullptr;
	if (Instance && Foe && Foe->IsLateAttacking() && LivingSetup.IsValid() && Instance->Body().IsActive())
	{
		const bool bWinding = Command.Clip == TEXT("attack_windup");
		const FString& Late = bWinding ? LivingSetup->Config.LateWindupClip : LivingSetup->Config.LateStrikeClip;
		Under = !Late.IsEmpty() && (bWinding || Command.Clip == TEXT("attack")) ? Clip(Late) : nullptr;
	}
	if (!Instance || !Sequence)
	{
		return;
	}
	if (Under) { Instance->PlayClip(Under, true, Command.Blend, 1.f, 0.f, false); }
	else { Instance->PlayClip(Sequence, Command.bLoop, Command.Blend, Command.Rate, Command.Start, Command.bRestart); }
	Instance->Body().Named(Command.Clip, Under != nullptr || PackClips.Contains(Command.Clip));
	const FBSModelEntry* Entry = FBSPresentationData::Get().FindModel(ModelId);
	Instance->SetMirrorArms(Entry && !Command.Clip.IsEmpty() && Command.Clip == Entry->Roster.MirrorArmsClip);
	Playing = Command.Clip;
	// Un coup reçu fige le corps dans la même image, souvent juste après cet ordre : sans cette mise à jour, l'arrêt montrerait
	// la pose d'avant le coup. La foule, elle, n'est calculée d'avance que si elle est déjà figée.
	USkeletalMeshComponent* Body = Instance->GetSkelMeshComponent();
	const bool bHero = !Foe && !Cast<ABSBossBase>(GetOwner());
	if (Body && (Body->bPauseAnims || bHero) && Command.Blend <= 0.f)
	{
		if (bHero) { Instance->Body().Cut(); }
		Body->TickAnimation(0.f, false);
		Body->RefreshBoneTransforms(nullptr);
	}
}

void UBSModelPresenter::HandleFantassinEvent(const FBSFantassinEventData& Event)
{
	if (!HeroAnimator)
	{
		return; // règles simples : aucun geste de compétence
	}
	if (Event.Type == EBSFantassinEvent::BladeThrow || Event.Type == EBSFantassinEvent::SpinThrow)
	{
		HeroAnimator->OnSkill();
	}
	else if (Event.Type == EBSFantassinEvent::UltWindup)
	{
		HeroAnimator->OnUltimate();
	}
	else if (Event.Type == EBSFantassinEvent::BladeRecall)
	{
		HeroAnimator->OnRecall();
	}
	else if (Event.Type == EBSFantassinEvent::BladeCatch || Event.Type == EBSFantassinEvent::UltCaught)
	{
		HeroAnimator->OnCatch(GetOwner()->GetActorForwardVector() * -1.0);
	}
	else if (Event.Type == EBSFantassinEvent::UltCancel)
	{
		HeroAnimator->OnAttackCancelled(); // la pose tenue se relâche
	}
	else
	{
		return;
	}
	FlushHeroAnimator();
}

void UBSModelPresenter::HandleCombatEventAnimator(const FBSCombatEventData& Event)
{
	const ABSHeroCharacter* Hero = Cast<ABSHeroCharacter>(GetOwner());
	if (!Hero || !Hero->Combat)
	{
		return;
	}
	switch (Event.Type)
	{
	case EBSCombatEvent::SwingStart:
	{
		float WindupS = 0.f;
		float TotalS = 0.f;
		PresenterSwingTiming(*Hero->Combat, Event.bFinisher, WindupS, TotalS);
		HeroAnimator->OnSwing(Event.Step, Event.bMoulinet, WindupS, TotalS);
		break;
	}
	case EBSCombatEvent::DashStart:
		HeroAnimator->OnDash();
		break;
	case EBSCombatEvent::LungeStart:
	{
		// Percée : tenue jusqu'à sa fin côté jeu (LungeEnd), impact du clip au premier tick actif
		float WindupS = 0.f;
		float TotalS = 0.f;
		PresenterSwingTiming(*Hero->Combat, false, WindupS, TotalS);
		if (Event.bCharge)
		{
			HeroAnimator->OnChargeRelease(WindupS, TotalS);
		}
		else
		{
			HeroAnimator->OnDashAttack(WindupS, BSAnimMath::Forever);
		}
		break;
	}
	case EBSCombatEvent::LungeEnd:
		HeroAnimator->OnDashAttackEnd();
		break;
	case EBSCombatEvent::ChargeStart:
		HeroAnimator->OnChargeStart();
		break;
	case EBSCombatEvent::ChargeCancel:
		HeroAnimator->OnChargeCancel();
		break;
	case EBSCombatEvent::RisingSlash:
	{
		float WindupS = 0.f;
		float TotalS = 0.f;
		PresenterSwingTiming(*Hero->Combat, false, WindupS, TotalS);
		HeroAnimator->OnRising(WindupS, TotalS);
		break;
	}
	case EBSCombatEvent::PlungeStart:
		HeroAnimator->OnPlungeStart();
		break;
	case EBSCombatEvent::PlungeLand:
		HeroAnimator->OnPlungeLand();
		break;
	case EBSCombatEvent::Jump:
		HeroAnimator->OnJump();
		break;
	case EBSCombatEvent::AttackCancelled:
		HeroAnimator->OnAttackCancelled();
		break;
	default:
		break;
	}
	FlushHeroAnimator();
}

bool UBSModelPresenter::PackSlash(const FString& Key, float& OutSide, float& OutTiltDeg) const
{
	const FVector2D* const Cut = PackClips.IsEmpty() ? nullptr : PackSlashes.Find(Key);
	if (!Cut) { return false; }
	OutSide = static_cast<float>(Cut->X);
	OutTiltDeg = static_cast<float>(Cut->Y);
	return true;
}

void UBSModelPresenter::FlushHeroAnimator()
{
	for (const FBSClipCommand& Command : HeroAnimator->ConsumeCommands())
	{
		ApplyClipCommand(Command);
	}
	for (const FBSHeroAnimCue& Cue : HeroAnimator->ConsumeCues())
	{
		if (Cue.bSpinModel)
		{
			if (const ACharacter* Character = Cast<ACharacter>(GetOwner()); SpinElapsed >= 0.f && Character && Character->GetMesh())
			{
				// Tour relancé pendant un tour : on repart du lacet de base
				Character->GetMesh()->SetRelativeRotation(MeshBaseRotation);
			}
			SpinWait = Cue.SpinDelayS;
			SpinTurn = FMath::Max(Cue.SpinTurnS, 0.01f);
			SpinElapsed = 0.f;
		}
	}
}

void UBSModelPresenter::HandleHeroHurt(const FBSHeroHurtInfo& HurtInfo)
{
	if (HurtInfo.bLanded && !HurtInfo.bEvaded && HurtInfo.Source)
	{
		// L'attaquant se fige un instant quand son coup touche (enemy_animator.gd > _on_damage_taken)
		if (UBSModelPresenter* Attacker = HurtInfo.Source->FindComponentByClass<UBSModelPresenter>())
		{
			Attacker->NotifyDealtHit();
		}
	}
	// Esquive, brûlure continue et coup encaissé sous super-armure : le geste en cours reste à l'écran
	if (!HeroAnimator || HurtInfo.bDied || HurtInfo.bEvaded || HurtInfo.bSoft || HurtInfo.bKeptAttack || !HurtInfo.bLanded)
	{
		return;
	}
	// Sens : de l'attaquant vers le héros ; inconnu = coup de face.
	// Recul ≥ heavy_knockback : garde brisée (hit_heavy).
	const FVector PushWorld = HurtInfo.Source ? GetOwner()->GetActorLocation() - HurtInfo.Source->GetActorLocation() : FVector::ZeroVector;
	HeroAnimator->OnHurt(PushWorld, HurtInfo.Knockback);
	StrikeBody(PushWorld, HurtInfo.Knockback >= HeroAnimator->GetConfig().HeavyKnockback);
	FlushHeroAnimator();
}

void UBSModelPresenter::HandleHitLanded(const FBSHitLandedInfo& HitInfo)
{
	if (UBSModelPresenter* Struck = HitInfo.Target ? HitInfo.Target->FindComponentByClass<UBSModelPresenter>() : nullptr)
	{
		Struck->NotifyStruck(HitInfo.Direction, HitInfo.bCrit || HitInfo.bEmpowered, HitInfo.bArea,
			BSHeroTags::Name(static_cast<EBSHitTag>(HitInfo.Kind)));
	}
}

void UBSModelPresenter::HandleEnemyPhase(ABSEnemyBase* PhaseOwner, EBSEnemyPhase EnteredPhase)
{
	// Lue au Tick : la durée de la préparation n'est posée par l'ennemi qu'après ce signal
	PhaseQueue.Add(static_cast<int32>(EnteredPhase));
}

void UBSModelPresenter::NotifyDealtHit()
{
	if (EnemyAnimator)
	{
		EnemyAnimator->OnDealtHit();
	}
}

void UBSModelPresenter::NotifyStruck(const FVector& PushWorld, bool bHeavy, bool bArea, const FString& Tag)
{
	StruckPushWorld = PushWorld;
	bStruckHeavy = bHeavy; // enemy_base.gd > last_hit_heavy (la mort) : crit ou renforcé seulement
	// Coup lourd ou final (fin d'enchaînement, plongeon, ultime) : la colonne part plus loin. Les boss encaissent aussi
	StrikeBody(PushWorld, bHeavy || (LivingSetup.IsValid() && LivingSetup->HeavyTags.Contains(Tag)));
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	if (!bBodyFx || !Enemy || Enemy->IsDead())
	{
		return;
	}
	// feedback_service.gd > _hit_react et _hit_recoil : le modèle seul bascule et recule dans le sens du coup
	const FVector Local(FVector::DotProduct(PushWorld, Enemy->GetActorRightVector()), 0.0,
		-FVector::DotProduct(PushWorld, Enemy->GetActorForwardVector()));
	HitBody.Kick(BodyCfg.Hit, Local, BodyCfg.Hit.IsHeavy(bHeavy, Tag), bArea, bEliteBody || Enemy->IsElite());
}

void UBSModelPresenter::ApplyLook(ABSEnemyBase* Enemy)
{
	if (bEliteBody)
	{
		return; // l'Élite garde la matière de son type : il se signale par sa taille et son liseré
	}
	const FBSEnemyLook Look = BSEnemyBodyFx::Look(BodyCfg.Looks, BodyId);
	USkeletalMeshComponent* SkMesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (Look.IsNeutral() || !SkMesh)
	{
		return;
	}
	// Carrure et taille du modèle seul, pieds au sol (Godot : x et z larges, y haut ; Unreal : Z haut)
	SkMesh->SetRelativeScale3D(SkMesh->GetRelativeScale3D() * FVector(Look.Scale.X, Look.Scale.Z, Look.Scale.Y));
	const FLinearColor Tint = Look.LinearTint();
	if (Tint.Equals(FLinearColor::White, 1e-4f) && FMath::IsNearlyZero(Look.RoughnessAdd))
	{
		return;
	}
	for (int32 Slot = 0; Slot < SkMesh->GetNumMaterials(); ++Slot)
	{
		if (!SkMesh->GetMaterial(Slot))
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Mid = SkMesh->CreateDynamicMaterialInstance(Slot))
		{
			// Multiplie la teinte du modèle (painted_look) : couleurs de rôle des effets et télégraphes inchangées
			const FLinearColor Base = Mid->K2_GetVectorParameterValue(TEXT("Tint"));
			Mid->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Base.R * Tint.R, Base.G * Tint.G, Base.B * Tint.B, Base.A));
			Mid->SetScalarParameterValue(TEXT("RoughnessAdd"), Look.RoughnessAdd);
		}
	}
}

void UBSModelPresenter::StageCorpse(ABSEnemyBase* Enemy)
{
	bCorpseStaged = true;
	CorpseClock = 0.f;
	// Bascule et recul du dernier coup : repris puis fondus (Godot les coupe net, un saut visible en combo)
	const FVector2D Lean = HitBody.GetLean();
	CorpseFromPitch = (EnemyAnimator ? EnemyAnimator->GetPose().Pitch : 0.f) + static_cast<float>(Lean.X);
	CorpseFromRoll = static_cast<float>(Lean.Y);
	CorpseFromOff = HitBody.GetOffset() / FMath::Max(static_cast<double>(Enemy->GetActorScale3D().Z), 0.01);
	HitBody = FBSHitBody();
	// Repère Godot à plat : x = droite de l'arène Unreal (Y), z = arrière (−X)
	const FVector Fwd = Enemy->GetActorForwardVector();
	const FVector2D Push(StruckPushWorld.Y, -StruckPushWorld.X);
	const FVector2D Facing(Fwd.Y, -Fwd.X);
	CorpseStage = FBSCorpseStage::Make(BodyCfg.Death, BodyId, Push, Facing, bStruckHeavy, static_cast<float>(Enemy->GetActorScale3D().Z));
}

void UBSModelPresenter::TickHeroAnimator(ABSHeroCharacter* Hero, float Dt)
{
	UBSHeroCombatComponent* Combat = Hero->Combat;
	if (!Combat)
	{
		return;
	}
	if (Combat->IsDead())
	{
		if (!bDeathPlayed)
		{
			HeroAnimator->OnDeath();
			bDeathPlayed = true;
		}
	}
	else if (bDeathPlayed)
	{
		// Réapparition (ResetCombat) : la locomotion reprend
		HeroAnimator->OnRespawn();
		bDeathPlayed = false;
		bSoundDeathPlayed = false;
	}
	const UCharacterMovementComponent* Move = Hero->GetCharacterMovement();
	UBSClipAnimInstance* Instance = Anim();
	FBSHeroAnimInput In;
	In.Dt = Dt;
	In.GroundSpeedMS = HorizontalSpeedMS(Hero);
	In.VerticalSpeedMS = static_cast<float>(Hero->GetVelocity().Z) / 100.f;
	In.bOnFloor = !(Move && Move->IsFalling());
	In.bClipFinished = Instance && Instance->IsCurrentFinished();
	In.ClipTime = Instance ? Instance->GetCurrentTime() : 0.f;
	In.bFrozen = Combat->IsHitstopFrozen();
	FlushHeroAnimator();
	FBSClipCommand Command;
	if (HeroAnimator->Tick(In, Command))
	{
		ApplyClipCommand(Command);
	}
	// Tick remplit aussi la file (départ et arrêt de course, réception) : jouée dans la même image
	FlushHeroAnimator();
	TickModelSpin(In.bFrozen ? 0.f : Dt);

	// Coup reçu : le buste penche à l'opposé de l'attaquant, par-dessus le clip (hero_flinch.gd)
	FVector Axis = FVector::ZeroVector;
	float Angle = 0.f;
	const FBSHeroAnimConfig& Config = HeroAnimator->GetConfig();
	const USkeletalMeshComponent* SkMesh = Hero->GetMesh();
	if (Instance && SkMesh)
	{
		// Corps vivant : la même secousse passe par StrikeBody
		const bool bLean = !Instance->Body().IsActive() && HeroAnimator->GetFlinch().AxisAngle(Hero->GetActorForwardVector(), FVector::UpVector, Config.FlinchDeg,
			FMath::Max(Config.FlinchRiseS, 0.001f), FMath::Max(Config.FlinchDecayS, 0.001f), Config.SideShare, Axis, Angle);
		Instance->SetFlinch(bLean ? SkMesh->GetComponentTransform().InverseTransformVectorNoScale(Axis) : FVector::ZeroVector, bLean ? Angle : 0.f);
	}
}

void UBSModelPresenter::TickModelSpin(float Dt)
{
	// Dt nul pendant le gel sur coup : le tour reprend où il s'est figé
	if (SpinElapsed < 0.f || Dt <= 0.f)
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* SkMesh = Character ? Character->GetMesh() : nullptr;
	if (!SkMesh)
	{
		SpinElapsed = -1.f;
		return;
	}
	if (SpinWait > 0.f)
	{
		SpinWait -= Dt;
		return;
	}
	SpinElapsed += Dt;
	const float T = FMath::Clamp(SpinElapsed / SpinTurn, 0.f, 1.f);
	// Tour complet, détente à la fin (Tween TRANS_QUAD, EASE_OUT) ; sens de rotation.y − TAU de Godot = lacet + d'Unreal
	const float Eased = 1.f - (1.f - T) * (1.f - T);
	FRotator Rotation = MeshBaseRotation;
	Rotation.Yaw += 360.f * Eased;
	SkMesh->SetRelativeRotation(T >= 1.f ? MeshBaseRotation : Rotation);
	if (T >= 1.f)
	{
		SpinElapsed = -1.f;
	}
}

void UBSModelPresenter::TickEnemyAnimator(ABSEnemyBase* Enemy, float Dt)
{
	const int32 Phase = static_cast<int32>(Enemy->GetPhase());
	for (const int32 Entered : PhaseQueue)
	{
		if (Entered == BSClipRules::EnemyDead)
		{
			// Le Pétard qui explose ne laisse pas de dépouille : pas de clip de mort
			EnemyAnimator->OnDeath(FBSEnemyAnimator::LeavesCorpse(Enemy->EnemyId.ToString(), EnemyAnimator->GetLastLivePhase()));
		}
		else
		{
			EnemyAnimator->OnPhaseChanged(Entered, Enemy->GetWindupDuration());
		}
		AnimPhaseClock = 0.f;
	}
	PhaseQueue.Reset();
	AnimPhaseClock += Dt;

	const UBSGameDataSubsystem* Data = PresenterGameData(this);
	const FBSEnemyData* E = Data ? Data->FindEnemy(Enemy->EnemyId) : nullptr;
	const UBSClipAnimInstance* Instance = Anim();
	FBSEnemyAnimInput In;
	In.Dt = Dt;
	In.Phase = Phase;
	In.PhaseTime = AnimPhaseClock;
	In.WindupTime = Enemy->GetWindupDuration();
	In.RecoverTime = E ? E->Recover : 0.6f;
	In.GroundSpeedMS = HorizontalSpeedMS(Enemy);
	In.MoveSpeedMS = E ? E->Speed : 3.f;
	In.MoveRateRun = Enemy->GetStrideMax();
	In.Health = Enemy->GetHealth();
	// Sens du coup dans le repère Godot du modèle (+X droite, −Z devant)
	In.LastHitPushLocal = FVector(FVector::DotProduct(StruckPushWorld, Enemy->GetActorRightVector()), 0.0,
		-FVector::DotProduct(StruckPushWorld, Enemy->GetActorForwardVector()));
	In.bLastHitHeavy = bStruckHeavy;
	In.bClipFinished = Instance && Instance->IsCurrentFinished();
	const bool bSilent = bClipsHeld && Phase != BSClipRules::EnemyDead;
	auto Apply = [this, bSilent](const FBSClipCommand& Command)
	{
		if (!bSilent)
		{
			ApplyClipCommand(Command);
		}
	};
	for (const FBSClipCommand& Command : EnemyAnimator->ConsumeCommands())
	{
		Apply(Command);
	}
	FBSClipCommand Command;
	if (EnemyAnimator->Tick(In, Command))
	{
		Apply(Command);
	}
	for (const FBSClipCommand& Queued : EnemyAnimator->ConsumeCommands())
	{
		Apply(Queued);
	}

	// Pose ajoutée au modèle (repère Godot du modèle, rad et m) → repère du maillage d'Unreal (degrés, cm), pivot aux pieds
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* SkMesh = Character ? Character->GetMesh() : nullptr;
	if (!SkMesh)
	{
		return;
	}
	const FBSEnemyPose& Pose = EnemyAnimator->GetPose();
	float Pitch = Pose.Pitch;
	float Yaw = Pose.Yaw;
	float Roll = Pose.Roll;
	FVector Off = Pose.Offset;
	CorpseOffsetCm = FVector::ZeroVector;
	const bool bCorpse = Phase == BSClipRules::EnemyDead && bBodyFx
		&& FBSEnemyAnimator::LeavesCorpse(Enemy->EnemyId.ToString(), EnemyAnimator->GetLastLivePhase());
	if (bCorpse)
	{
		// enemy_animator.gd > _stage_death : face au coup, glissade, bascule, soulèvement ou agonie
		if (!bCorpseStaged)
		{
			StageCorpse(Enemy);
		}
		const FBSCorpseFrame F = CorpseStage.At(CorpseClock);
		const bool bWasHolding = CorpseStage.At(FMath::Max(CorpseClock - Dt, 0.f)).ClipRate < 1.f;
		CorpseClock += Dt;
		// Ajout Unreal : la dépouille tourne vers le coup en TurnInS au lieu d'y sauter (jusqu'à 180°)
		const float TurnK = BodyCfg.Death.TurnInS > 0.f ? BSEnemyBodyFx::CubicOut(FMath::Clamp(CorpseClock / BodyCfg.Death.TurnInS, 0.f, 1.f)) : 1.f;
		const float SettleK = BodyCfg.Death.SettleS > 0.f ? 1.f - FMath::Clamp(CorpseClock / BodyCfg.Death.SettleS, 0.f, 1.f) : 0.f;
		Yaw += F.Yaw * TurnK;
		Pitch = FMath::Lerp(CorpseFromPitch, CorpseStage.GetTip(), F.TipK);
		Roll += CorpseFromRoll * SettleK;
		Off += FVector(F.Shake.X, 0.0, F.Shake.Y) + CorpseFromOff * SettleK;
		// Glissade et soulèvement (monde) dans le repère de l'acteur, sans son échelle (le maillage la porte déjà)
		const FVector SlideWorld(-F.Slide.Y * 100.0, F.Slide.X * 100.0, F.Lift * 100.0);
		const FVector Scale = Enemy->GetActorScale3D();
		CorpseOffsetCm = Enemy->GetActorRotation().UnrotateVector(SlideWorld) / FVector(FMath::Max(Scale.X, 0.01), FMath::Max(Scale.Y, 0.01), FMath::Max(Scale.Z, 0.01));
		if (UBSClipAnimInstance* DeathClip = Anim(); DeathClip && (F.ClipRate < 1.f || bWasHolding))
		{
			DeathClip->SetRate(DeathRate * F.ClipRate); // agonie : geste ralenti, puis la chute reprend à son allure
		}
	}
	else if (bBodyFx && Phase != BSClipRules::EnemyDead)
	{
		HitBody.Tick(Dt);
		// Le corps vivant encaisse par la colonne, pieds au sol : il ne reste qu'une part de la bascule en bloc
		const bool bSpine = Instance && Instance->Body().IsActive();
		const FVector2D Lean = HitBody.GetLean() * (bSpine ? static_cast<double>(LivingSetup->Config.HitRigid) : 1.0);
		Pitch += static_cast<float>(Lean.X);
		Roll += static_cast<float>(Lean.Y);
		// Recul en mètres du monde (Godot : global_basis.inverse()) : l'échelle de l'Élite ne doit pas le grandir
		Off += HitBody.GetOffset() / FMath::Max(static_cast<double>(Enemy->GetActorScale3D().Z), 0.01);
	}
	const FRotator Added(FMath::RadiansToDegrees(Pitch), -FMath::RadiansToDegrees(Yaw), -FMath::RadiansToDegrees(Roll));
	const FVector Offset(-Off.Z * 100.0, Off.X * 100.0, Off.Y * 100.0);
	const FQuat Rotation = Added.Quaternion() * MeshBaseRotation.Quaternion();
	SkMesh->SetRelativeLocationAndRotation(MeshBaseLocation + CorpseOffsetCm + Offset, Rotation);
}

void UBSModelPresenter::PoseBossGesture(const ABSBossBase* Boss)
{
	UBSClipAnimInstance* Instance = Anim();
	const TArray<FBSBossTurn>& Turns = BossAnimator->GetTurns();
	const USkeletalMeshComponent* SkMesh = Boss->GetMesh();
	if (!Instance || !SkMesh || (Turns.Num() == 0 && !bGesturePosed))
	{
		return;
	}
	bGesturePosed = Turns.Num() > 0;
	const FTransform Placed = SkMesh->GetComponentTransform();
	FBSBodyGesture Posed;
	Posed.Lift = Placed.InverseTransformVector(FVector(0.0, 0.0, BossAnimator->GetLiftM() * 100.0));
	for (const FBSBossTurn& Turn : Turns)
	{
		// Le nom de l'os, avec ou sans le préfixe du squelette humain (l'import remplace « : » par « _ »)
		FName Bone = Turn.Bone;
		for (const TCHAR* Prefix : {TEXT("mixamorig_"), TEXT("mixamorig:")})
		{
			if (SkMesh->GetBoneIndex(Bone) == INDEX_NONE) { Bone = FName(*(FString(Prefix) + Turn.Bone.ToString())); }
		}
		if (SkMesh->GetBoneIndex(Bone) == INDEX_NONE)
		{
			static TSet<FString> Told; // fil du jeu ; une fois par os et par boss
			const FString Lost = Boss->GetClass()->GetName() + TEXT(" > ") + Turn.Bone.ToString();
			if (!Told.Contains(Lost))
			{
				Told.Add(Lost);
				UE_LOG(LogBestSlayer, Warning, TEXT("boss_gestures.json : os absent du modèle, %s"), *Lost);
			}
			continue;
		}
		// Axes du corps ramenés dans le repère du maillage ; la pose fait le reste, sans image de retard
		const FVector World = Boss->GetActorRightVector() * Turn.Deg.X + Boss->GetActorForwardVector() * Turn.Deg.Y + Boss->GetActorUpVector() * Turn.Deg.Z;
		Posed.Bones.Add(Bone);
		Posed.Turns.Add(Placed.InverseTransformVectorNoScale(World) * FMath::DegreesToRadians(1.0));
		const FVector Pulled = Boss->GetActorRightVector() * Turn.MoveM.X + Boss->GetActorForwardVector() * Turn.MoveM.Y + Boss->GetActorUpVector() * Turn.MoveM.Z;
		Posed.Moves.Add(Placed.InverseTransformVector(Pulled * 100.0));
		Posed.Grows.Add(Turn.Grow);
	}
	Instance->SetGesture(Posed);
	Instance->Body().SetFreeFeet(BossAnimator->GetFreeFeet());
}

void UBSModelPresenter::TickBossAnimator(ABSBossBase* Boss, float Dt)
{
	const int32 State = static_cast<int32>(Boss->GetBossState());
	// Animateur pour le son seul : son propre drapeau, sinon TickBoss ne jouerait plus le clip de mort (S22)
	bool& bDeathSeen = bBossSoundOnly ? bSoundDeathPlayed : bDeathPlayed;
	if (State == BSClipRules::BossDead && !bDeathSeen)
	{
		BossAnimator->OnDeath();
		bDeathSeen = true;
	}
	const UBSGameDataSubsystem* Data = PresenterGameData(this);
	const FBSBossData* B = Data ? Data->FindBoss(Boss->BossId) : nullptr;
	const FName AttackId = Boss->GetCurrentAttack();
	const FBSBossAttackData* Attack = (B && !AttackId.IsNone()) ? B->Attacks.Find(AttackId) : nullptr;
	const UBSClipAnimInstance* Instance = Anim();
	FBSBossAnimInput In;
	In.Dt = Dt;
	In.State = State;
	In.Attack = AttackId.IsNone() ? FString() : AttackId.ToString();
	In.GroundSpeedMS = HorizontalSpeedMS(Boss);
	In.MoveSpeedMS = B ? B->Speed : 3.f;
	In.Health = Boss->GetHealth();
	In.ForcedClip = Boss->ForcedClip.IsNone() ? FString() : Boss->ForcedClip.ToString();
	In.ForcedClipS = Boss->ForcedClipTime;
	// Durée réelle de la préparation : jamais sous le télégraphe minimal des boss (ABSBossBase, R3)
	const float MinTelegraphS = Data ? Data->GetData().BossCommon.MinTelegraph : 0.f;
	In.WindupS = Attack ? BSBossRules::TelegraphTicks(Attack->Windup, MinTelegraphS) / static_cast<float>(BSBossRules::TicksPerSecond) : 0.5f;
	In.bClipFinished = Instance && Instance->IsCurrentFinished();
	// Animateur pour le son seulement : le modèle garde ses règles simples, la fin d'un clip est comptée à la montre
	SoundClipLeftS -= Dt;
	if (bBossSoundOnly)
	{
		In.bClipFinished = !bSoundClipLoop && SoundClipLeftS <= 0.f;
	}
	const auto Apply = [this](const FBSClipCommand& Cmd)
	{
		if (!bBossSoundOnly)
		{
			ApplyClipCommand(Cmd);
		}
		else if (Cmd.bRestart)
		{
			const float Length = ResolveClip(Cmd.Clip).Length;
			bSoundClipLoop = Cmd.bLoop;
			SoundClipLeftS = FMath::Max(Cmd.Rate < 0.f ? Cmd.Start : Length - Cmd.Start, 0.f) / FMath::Max(FMath::Abs(Cmd.Rate), 0.01f);
		}
	};
	for (const FBSClipCommand& Command : BossAnimator->ConsumeCommands())
	{
		Apply(Command);
	}
	FBSClipCommand Command;
	if (BossAnimator->Tick(In, Command))
	{
		Apply(Command);
	}
	for (const FBSClipCommand& Queued : BossAnimator->ConsumeCommands())
	{
		Apply(Queued);
	}
	if (!bBossSoundOnly)
	{
		PoseBossGesture(Boss);
	}
	// Signaux pour le son (bos_<id>_<clip>, pas ; `boss_model.gd > _play`, `_steps`), joués à la position du boss
	for (const FBSBossAnimCue& Cue : BossAnimator->ConsumeCues())
	{
		UBSAudioSubsystem::BossAnimCue(this, Boss->BossId.ToString(), Cue.Clip, Cue.SoundEvent, Cue.bVoice, Boss->GetActorLocation());
	}
}
