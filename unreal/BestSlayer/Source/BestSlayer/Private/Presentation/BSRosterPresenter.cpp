#include "Presentation/BSRosterPresenter.h"

#include "Animation/AnimSequence.h"
#include "Animation/BSAnimationData.h"
#include "BestSlayer.h"
#include "Bosses/BSBossLogic.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSAaaWorld.h"

namespace
{
	/** Remparts et éclats regardent −Z (glTF), à l'inverse des personnages (+Z, lacet mesh_yaw_deg) : lacet pour regarder +X. */
	constexpr float RosterPropYawDeg = 90.f;

	/** Clé de presentation.json (ClipKey de Sévère) → pièce ; Count si inconnue. */
	EBSRosterAnim RosterAnimOfKey(const FString& Key)
	{
		for (int32 I = 0; I < static_cast<int32>(EBSRosterAnim::Count); ++I)
		{
			if (Key == ANSI_TO_TCHAR(BSRosterAnim::Key(static_cast<EBSRosterAnim>(I))))
			{
				return static_cast<EBSRosterAnim>(I);
			}
		}
		return EBSRosterAnim::Count;
	}
}

bool UBSRosterPresenter::Drives(const AActor* Actor)
{
	return Actor && (Actor->FindComponentByClass<UBSSevereKitComponent>() || Actor->FindComponentByClass<UBSDemain9KitComponent>()
		|| Actor->FindComponentByClass<UBSBrecheComponent>());
}

void UBSRosterPresenter::Start(UBSModelPresenter& InPresenter)
{
	Presenter = &InPresenter;
	const AActor* Body = InPresenter.GetOwner();
	const FBSModelEntry* Model = FBSPresentationData::Get().FindModel(InPresenter.ModelId);
	if (!Body || !Model)
	{
		return;
	}
	FBSRosterAnimConfig Config;
	TArray<FString> Errors;
	const BSAnimationData::FClipResolver Resolver = [&InPresenter](const FString& Asset) { return InPresenter.ResolveClip(Asset); };
	BSAnimationData::LoadRoster(Model->Roster, UBSGameDataSubsystem::ResolveDataDirectory(), InPresenter.ModelId, Resolver, Config, Lift, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("%s : animateur : %s"), *GetNameSafe(Body), *Error);
	}
	// Le clip du pack a son propre calage : il ne vaut que si ce clip est bien là
	const FString* Release = Model->Roster.Clips.Find(TEXT("charge_release"));
	const FString PackRelease = Release && Model->PackReleaseLeadS >= 0.f ? Model->PackObjectPath(*Release) : FString();
	if (!PackRelease.IsEmpty() && LoadObject<UAnimSequence>(nullptr, *PackRelease, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Config.ReleaseLeadS = Model->PackReleaseLeadS;
		if (Model->PackReleaseBlendS >= 0.f) { Config.ReleaseBlendS = Model->PackReleaseBlendS; }
	}
	Animator = MakeUnique<FBSRosterAnimator>(Config);
	if (UBSClipAnimInstance* Instance = InPresenter.Anim())
	{
		// Même squelette que le Fantassin : mêmes os penchés par un coup
		Instance->SetFlinchBones(BSAnimationData::LoadHeroFlinchBones(BSAnimationData::DefaultPath(), TEXT("fantassin")));
	}

	Severe = Body->FindComponentByClass<UBSSevereKitComponent>();
	Demain9 = Body->FindComponentByClass<UBSDemain9KitComponent>();
	Breche = Body->FindComponentByClass<UBSBrecheComponent>();
	if (UBSSevereKitComponent* S = Severe.Get())
	{
		S->OnSevereEventBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleSevere);
		S->OnHeroHurtBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleHurt);
		S->OnRosterHitBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleSevereHit);
	}
	if (UBSDemain9KitComponent* D = Demain9.Get())
	{
		D->OnDemain9EventBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleDemain9);
		D->OnHeroHurtBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleHurt);
		D->OnDemain9HitBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleDemain9Hit);
	}
	if (UBSBrecheComponent* B = Breche.Get())
	{
		B->OnBrecheEvent.AddUObject(this, &UBSRosterPresenter::HandleBreche);
		B->OnHitLanded.AddUObject(this, &UBSRosterPresenter::HandleBrecheHit);
		B->OnHeroHurtBP.AddUniqueDynamic(this, &UBSRosterPresenter::HandleBrecheHurt);
	}
	LoadProps(InPresenter.ModelId);
}

void UBSRosterPresenter::Stop()
{
	if (UBSSevereKitComponent* S = Severe.Get())
	{
		S->OnSevereEventBP.RemoveDynamic(this, &UBSRosterPresenter::HandleSevere);
		S->OnHeroHurtBP.RemoveDynamic(this, &UBSRosterPresenter::HandleHurt);
		S->OnRosterHitBP.RemoveDynamic(this, &UBSRosterPresenter::HandleSevereHit);
	}
	if (UBSDemain9KitComponent* D = Demain9.Get())
	{
		D->OnDemain9EventBP.RemoveDynamic(this, &UBSRosterPresenter::HandleDemain9);
		D->OnHeroHurtBP.RemoveDynamic(this, &UBSRosterPresenter::HandleHurt);
		D->OnDemain9HitBP.RemoveDynamic(this, &UBSRosterPresenter::HandleDemain9Hit);
	}
	if (UBSBrecheComponent* B = Breche.Get())
	{
		B->OnBrecheEvent.RemoveAll(this);
		B->OnHitLanded.RemoveAll(this);
		B->OnHeroHurtBP.RemoveDynamic(this, &UBSRosterPresenter::HandleBrecheHurt);
	}
	Props.Reset();
	Animator.Reset();
}

// --- État du kit ----------------------------------------------------------------------------------------------------

bool UBSRosterPresenter::IsBodyFrozen() const
{
	return (Severe.IsValid() && Severe->IsHitstopFrozen()) || (Demain9.IsValid() && Demain9->IsHitstopFrozen())
		|| (Breche.IsValid() && Breche->IsHitstopFrozen());
}

bool UBSRosterPresenter::IsBodyDead() const
{
	return (Severe.IsValid() && Severe->IsConfigured() && Severe->IsDead()) || (Demain9.IsValid() && Demain9->IsConfigured() && Demain9->IsDead())
		|| (Breche.IsValid() && Breche->IsConfigured() && Breche->IsDead());
}

bool UBSRosterPresenter::IsBodyCharging() const
{
	return (Severe.IsValid() && Severe->IsCharging()) || (Demain9.IsValid() && Demain9->IsCharging()) || (Breche.IsValid() && Breche->IsCharging());
}

// --- Gestes ---------------------------------------------------------------------------------------------------------

void UBSRosterPresenter::Flush()
{
	UBSModelPresenter* Model = Presenter.Get();
	if (Model && Animator)
	{
		for (const FBSClipCommand& Command : Animator->ConsumeCommands())
		{
			Model->ApplyClipCommand(Command);
		}
	}
}

void UBSRosterPresenter::Swing(int32 Step, bool bPause, const TArray<int32>& Phases)
{
	if (Phases.Num() >= 3)
	{
		const float TickS = 1.f / static_cast<float>(BSBossRules::TicksPerSecond);
		Animator->OnSwing(Step, bPause, Phases[0] * TickS, (Phases[0] + Phases[1] + Phases[2]) * TickS);
	}
}

void UBSRosterPresenter::HandleSevere(const FBSSevereEventInfo& SevereEvent)
{
	if (!Animator || !Severe.IsValid())
	{
		return;
	}
	if (SevereEvent.Kind == EBSSevereEventKind::Attacked)
	{
		Swing(SevereEvent.Step, false, Severe->GetKit().GetRunner().Phases);
	}
	else if (SevereEvent.Kind == EBSSevereEventKind::Special && SevereEvent.Name == TEXT("charge_cancel"))
	{
		Animator->OnReleased();
	}
	else if (SevereEvent.Kind == EBSSevereEventKind::UltimateCancel)
	{
		Animator->OnReleased(true);
	}
	else if (!SevereEvent.ClipKey.IsNone())
	{
		// Réception et mort sont suivies image par image ; OnMove ignore ces deux pièces
		const EBSRosterAnim Move = RosterAnimOfKey(SevereEvent.ClipKey.ToString());
		Animator->OnMove(Move, Move == EBSRosterAnim::UltWindup && SevereEvent.Seconds > 0.f ? SevereEvent.Seconds : -1.f);
	}
	Flush();
}

void UBSRosterPresenter::HandleDemain9(const FBSDemain9EventInfo& DemainEvent)
{
	if (!Animator || !Demain9.IsValid())
	{
		return;
	}
	switch (DemainEvent.Kind)
	{
	case EBSDemain9EventKind::SwingStart: Swing(DemainEvent.Step, DemainEvent.bPause, Demain9->GetKit().GetRunner().Phases); break;
	case EBSDemain9EventKind::DashStart: Animator->OnMove(EBSRosterAnim::Dash); break;
	case EBSDemain9EventKind::Jump: Animator->OnMove(EBSRosterAnim::Jump); break;
	case EBSDemain9EventKind::LungeStart:
		if (!DemainEvent.bCharge)
		{
			Animator->OnMove(EBSRosterAnim::DashAttack);
		}
		break;
	case EBSDemain9EventKind::ChargeStart: Animator->OnMove(EBSRosterAnim::Charge); break;
	case EBSDemain9EventKind::ChargeRelease: Animator->OnMove(EBSRosterAnim::ChargeRelease); break;
	case EBSDemain9EventKind::DiveStart: Animator->OnMove(EBSRosterAnim::Dive); break;
	case EBSDemain9EventKind::DiveBounce: Animator->OnMove(EBSRosterAnim::DiveBounce); break;
	case EBSDemain9EventKind::DiveLand: Animator->OnMove(EBSRosterAnim::DiveLand); break;
	case EBSDemain9EventKind::AnchorPlaced: Animator->OnMove(EBSRosterAnim::Skill); break;
	case EBSDemain9EventKind::Return: Animator->OnMove(EBSRosterAnim::SkillAlt); break;
	// Tenu un peu plus que prévu : le premier coup le remplace, sans une image d'attente entre les deux
	case EBSDemain9EventKind::UltimateWindup: Animator->OnMove(EBSRosterAnim::UltWindup, Animator->GetConfig().Hold(EBSRosterAnim::UltWindup) + 0.15f); break;
	case EBSDemain9EventKind::UltimateStrike: Animator->OnMove(EBSRosterAnim::UltStep); break;
	case EBSDemain9EventKind::AttackCancelled:
	case EBSDemain9EventKind::ChargeCancel:
	case EBSDemain9EventKind::DiveEnd: Animator->OnReleased(); break;
	case EBSDemain9EventKind::UltimateLand:
		// Elle se repose sur ses appuis : sans ce geste, elle passait du coup à l'attente en une image
		Animator->OnReleased(true);
		Animator->OnMove(EBSRosterAnim::DiveLand);
		break;
	case EBSDemain9EventKind::UltimateCancel: Animator->OnReleased(true); break;
	default: break;
	}
	Flush();
}

void UBSRosterPresenter::HandleBreche(const FBSBrecheEventInfo& BrecheEvent)
{
	if (!Animator || !Breche.IsValid())
	{
		return;
	}
	switch (BrecheEvent.Kind)
	{
	case EBSBrecheEventKind::SwingStart: Swing(BrecheEvent.Step, false, Breche->GetKit().GetRunner().Phases); PropOpenS = 0.45f; break;
	case EBSBrecheEventKind::GuardOpen: Animator->OnMove(EBSRosterAnim::Skill); break;
	case EBSBrecheEventKind::SkillThrow: Animator->OnMove(EBSRosterAnim::SkillAlt); break;
	case EBSBrecheEventKind::RamStart:
		Animator->OnMove(EBSRosterAnim::Dash);
		if (Breche->GetKit().IsRamArmed())   // Bélier blindé : armé dès le départ
		{
			Animator->OnMove(EBSRosterAnim::DashAttack);
		}
		break;
	case EBSBrecheEventKind::ComboCue:
		if (BrecheEvent.Name == TEXT("ram_armed"))
		{
			Animator->OnMove(EBSRosterAnim::DashAttack);
		}
		break;
	case EBSBrecheEventKind::Wave:
		if (BrecheEvent.Name == TEXT("dash_attack") || BrecheEvent.Name == TEXT("belier_blinde"))
		{
			Animator->OnMove(EBSRosterAnim::DashAttack);   // l'épaule va au bout : la réception de chute coupait le bélier après deux images
		}
		break;
	case EBSBrecheEventKind::ChargeStart: Animator->OnMove(EBSRosterAnim::Charge); break;
	case EBSBrecheEventKind::Push: Animator->OnMove(EBSRosterAnim::ChargeRelease); PropOpenS = 0.5f; break;
	case EBSBrecheEventKind::Leap: Animator->OnMove(EBSRosterAnim::JumpCancel); break;
	case EBSBrecheEventKind::Jump: Animator->OnMove(EBSRosterAnim::Jump); break;
	case EBSBrecheEventKind::PlungeStart: Animator->OnMove(EBSRosterAnim::Plunge); break;
	case EBSBrecheEventKind::PlungeLand: Animator->OnMove(EBSRosterAnim::PlungeLand); PropOpenS = 0.6f; break;
	case EBSBrecheEventKind::UltWindup: Animator->OnMove(EBSRosterAnim::UltWindup, BrecheEvent.DurationS > 0.f ? BrecheEvent.DurationS : -1.f); PropRaiseS = FMath::Max(BrecheEvent.DurationS, 0.5f) + 0.1f; PropSlamS = 0.f; break;
	case EBSBrecheEventKind::UltRelease: Animator->OnMove(EBSRosterAnim::Ultimate); PropRaiseS = 0.f; PropSlamS = 0.5f; PropOpenS = 0.5f; break;
	case EBSBrecheEventKind::ChargeCancel:
	case EBSBrecheEventKind::AttackCancelled:
	case EBSBrecheEventKind::PlungeCancel: Animator->OnReleased(); break;
	case EBSBrecheEventKind::UltCancel: Animator->OnReleased(true); PropRaiseS = PropSlamS = 0.f; break;
	default: break;
	}
	Flush();
}

// --- Coups reçus et donnés --------------------------------------------------------------------------------------------

void UBSRosterPresenter::Hurt(AActor* Attacker, const FVector& PushWorld, float KnockbackMS)
{
	if (UBSModelPresenter* Other = Attacker ? Attacker->FindComponentByClass<UBSModelPresenter>() : nullptr)
	{
		Other->NotifyDealtHit();
	}
	if (Animator)
	{
		Animator->OnHurt(PushWorld, KnockbackMS);
		if (UBSModelPresenter* Model = Presenter.Get()) { Model->StrikeBody(PushWorld, KnockbackMS >= Animator->GetConfig().HeavyKnockback); }
		Flush();
	}
}

void UBSRosterPresenter::HandleHurt(const FBSHeroHurtInfo& HurtInfo)
{
	const UBSModelPresenter* Model = Presenter.Get();
	if (Model && HurtInfo.bLanded && !HurtInfo.bEvaded && !HurtInfo.bSoft && !HurtInfo.bDied && !HurtInfo.bKeptAttack)
	{
		Hurt(HurtInfo.Source, HurtInfo.Source ? Model->GetOwner()->GetActorLocation() - HurtInfo.Source->GetActorLocation() : FVector::ZeroVector,
			HurtInfo.Knockback);
	}
}

void UBSRosterPresenter::HandleBrecheHurt(const FBSBrecheHurtInfo& HurtInfo)
{
	const UBSModelPresenter* Model = Presenter.Get();
	if (Model && HurtInfo.bLanded && !HurtInfo.bEvaded && !HurtInfo.bSoft && !HurtInfo.bDied && !HurtInfo.bAbsorbed)
	{
		Hurt(HurtInfo.Source, Model->GetOwner()->GetActorLocation() - HurtInfo.From, HurtInfo.KnockbackCm / 100.f);
	}
}

void UBSRosterPresenter::Struck(AActor* Target, const FVector& Direction, bool bHeavy, bool bArea, FName Tag) const
{
	if (UBSModelPresenter* Other = Target ? Target->FindComponentByClass<UBSModelPresenter>() : nullptr)
	{
		Other->NotifyStruck(Direction, bHeavy, bArea, Tag.IsNone() ? FString() : Tag.ToString());
	}
}

void UBSRosterPresenter::HandleSevereHit(const FBSRosterHitInfo& HitInfo) { Struck(HitInfo.Target, HitInfo.Direction, HitInfo.bCrit, HitInfo.bArea, HitInfo.Tag); }
void UBSRosterPresenter::HandleDemain9Hit(const FBSDemain9HitInfo& HitInfo) { Struck(HitInfo.Target, HitInfo.Direction, HitInfo.bCrit || HitInfo.bEmpowered, HitInfo.bArea, HitInfo.Tag); }
void UBSRosterPresenter::HandleBrecheHit(const FBSBrecheHitInfo& HitInfo) { Struck(HitInfo.Target, HitInfo.Direction, HitInfo.bCrit || HitInfo.bEmpowered, HitInfo.bArea, HitInfo.Tag); }

// --- Une image --------------------------------------------------------------------------------------------------------

void UBSRosterPresenter::Advance(float Dt)
{
	UBSModelPresenter* Model = Presenter.Get();
	const ACharacter* Body = Model ? Cast<ACharacter>(Model->GetOwner()) : nullptr;
	if (!Body || !Animator)
	{
		return;
	}
	const bool bDead = IsBodyDead();
	if (bDead != bDeathShown)
	{
		bDeathShown = bDead;
		if (bDead)
		{
			Animator->OnDeath();
		}
		else
		{
			Animator->OnRespawn();
		}
	}
	if (Animator->IsHolding(EBSRosterAnim::Charge) && !IsBodyCharging())
	{
		// Charge coupée sans signal (étourdissement, chute) : la pose tenue ne reste pas collée
		Animator->OnReleased();
	}
	UBSClipAnimInstance* Instance = Model->Anim();
	const UCharacterMovementComponent* Move = Body->GetCharacterMovement();
	FBSHeroAnimInput In;
	In.Dt = Dt;
	In.GroundSpeedMS = static_cast<float>(Body->GetVelocity().Size2D()) / 100.f;
	In.VerticalSpeedMS = static_cast<float>(Body->GetVelocity().Z) / 100.f;
	In.bOnFloor = !(Move && Move->IsFalling());
	In.bClipFinished = Instance && Instance->IsCurrentFinished();
	In.ClipTime = Instance ? Instance->GetCurrentTime() : 0.f;
	In.bFrozen = IsBodyFrozen();
	const bool bGuard = Breche.IsValid() && (Breche->IsGuarding() || Breche->IsCharging());
	Flush();
	FBSClipCommand Command;
	if (Animator->Tick(In, bGuard, Command))
	{
		Model->ApplyClipCommand(Command);
	}
	Flush();

	if (!In.bFrozen)   // corps figé par l'arrêt sur image : le kit tient sa place
	{
		if (Severe.IsValid())
		{
			Model->SetBodyLift(Severe->GetHoverHeightCm());
		}
		else if (Demain9.IsValid())
		{
			const FBSDemain9Kit& Kit = Demain9->GetKit();
			Model->SetBodyLift(100.f * Lift.Tick(Dt, Kit.IsUltimateWindup(), Animator->GetConfig().Hold(EBSRosterAnim::UltWindup),
				Kit.IsUltimateTravelling(), bDead));
		}
	}

	const USkeletalMeshComponent* SkMesh = Body->GetMesh();
	if (Instance && SkMesh)
	{
		FVector Axis = FVector::ZeroVector;
		float Angle = 0.f;
		const FBSRosterAnimConfig& Config = Animator->GetConfig();
		const bool bLean = !Instance->Body().IsActive() && Animator->GetFlinch().AxisAngle(Body->GetActorForwardVector(), FVector::UpVector, Config.FlinchDeg,
			FMath::Max(Config.FlinchRiseS, 0.001f), FMath::Max(Config.FlinchDecayS, 0.001f), Config.SideShare, Axis, Angle);
		Instance->SetFlinch(bLean ? SkMesh->GetComponentTransform().InverseTransformVectorNoScale(Axis) : FVector::ZeroVector, bLean ? Angle : 0.f);
	}
	TickProps();
}

// --- Accessoires ------------------------------------------------------------------------------------------------------

void UBSRosterPresenter::LoadProps(FName ModelId)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	const FBSModelEntry* Model = P.FindModel(ModelId);
	const FName* PropId = Model ? Model->Props.Find(Breche.IsValid() ? TEXT("remparts") : TEXT("eclats")) : nullptr;
	const FBSModelEntry* Prop = PropId ? P.FindModel(*PropId) : nullptr;
	if (!Prop || Prop->Parts.Num() < 2)
	{
		return;
	}
	for (const FString& Part : Prop->Parts)
	{
		PropPaths.Add(Prop->PartObjectPath(Part));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		if (!AddProp(PropPaths[I]))
		{
			// Pas encore importé : les formes simples restent
			for (UStaticMeshComponent* Mesh : Props)
			{
				Mesh->DestroyComponent();
			}
			Props.Reset();
			return;
		}
	}
}

UStaticMeshComponent* UBSRosterPresenter::AddProp(const FString& Path)
{
	AActor* Body = Presenter.IsValid() ? Presenter->GetOwner() : nullptr;
	UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
	if (!Body || !Asset)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Accessoire %s non importé (unreal/tools/import_models.py)"), *Path);
		return nullptr;
	}
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Body);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetReceivesDecals(false);
	Mesh->SetLightingChannels(true, true, false);
	Mesh->SetStaticMesh(Asset);
	Mesh->SetupAttachment(Body->GetRootComponent());
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->RegisterComponent();
	Props.Add(Mesh);
	return Mesh;
}

void UBSRosterPresenter::PlaceProp(int32 Index, const FVector& Center, const FRotator& Facing, float Scale)
{
	UStaticMeshComponent* Mesh = Props[Index];
	const UStaticMesh* Asset = Mesh->GetStaticMesh();
	const FQuat Turn = Facing.Quaternion() * FRotator(0.f, RosterPropYawDeg, 0.f).Quaternion();
	// Le milieu de la pièce va au point demandé, que l'import ait gardé ou non la place de la pièce dans le GLB
	const FVector Middle = Asset ? FVector(Asset->GetBounds().Origin) : FVector::ZeroVector;
	Mesh->SetVisibility(true);
	Mesh->SetWorldScale3D(FVector(Scale));
	Mesh->SetWorldLocationAndRotation(Center - Turn.RotateVector(Middle * Scale), Turn.Rotator());
}

void UBSRosterPresenter::TickProps()
{
	const ACharacter* Body = Presenter.IsValid() ? Cast<ACharacter>(Presenter->GetOwner()) : nullptr;
	if (!Body || Props.Num() == 0)
	{
		return;
	}
	if (const UBSBrecheComponent* B = Breche.Get())
	{
		const float Stature = ABSAaaWorld::HeroStature(Body); // la pierre des remparts ne s'écrase pas avec le corps
		float Spread = 1.f;
		float Drop = 0.f;
		FVector Carry = FVector::ZeroVector; // le corps quitte sa capsule pendant une séquence : les boucliers tenus le suivent
		if (const UBSHeroEntranceComponent* Show = Body->FindComponentByClass<UBSHeroEntranceComponent>())
		{
			Show->GetWalls(Spread, Drop);
			Carry = Show->GetBodyOffsetM() * 100.0;
		}
		// En course, ils avancent et se penchent avec le buste au lieu de rester derrière lui
		const UBSClipAnimInstance* Lively = Presenter->Anim();
		const FBSBodyDriver* Living = Lively && Lively->Body().IsActive() ? &Lively->Body() : nullptr;
		const double RunCm = Living ? FMath::Clamp(FVector::DotProduct(Living->Input.Velocity, Body->GetActorForwardVector().GetSafeNormal2D()), 0.0, Living->Setup->Config.Gait.RefSpeedMS * 100.0) : 0.0;
		const bool bRuns = Living && Living->Input.bGround && Living->Input.Kind == EBSBodyClip::Loco && Spread >= 1.f;
		const float CarryTo = bRuns ? static_cast<float>(RunCm / FMath::Max(Living->Setup->Config.Gait.RefSpeedMS * 100.0, 1.0)) : 0.f;
		PropCarry = FMath::FInterpTo(PropCarry, CarryTo, Body->GetWorld()->GetDeltaSeconds(), 9.f);
		// Vus de dos, les remparts cachaient les poings : ils s'ouvrent vite sur le coup et reviennent sans hâte
		PropOpenS = FMath::Max(PropOpenS - Body->GetWorld()->GetDeltaSeconds(), 0.f);
		PropOpen = FMath::FInterpTo(PropOpen, PropOpenS > 0.f ? 1.f : 0.f, Body->GetWorld()->GetDeltaSeconds(), PropOpenS > 0.f ? 24.f : 7.f);
		// Ultime : la pierre obéit aux poings. Elle monte avec eux, puis tombe d'un bloc et reste plantée un instant
		const float PropDt = Body->GetWorld()->GetDeltaSeconds();
		PropRaiseS = FMath::Max(PropRaiseS - PropDt, 0.f);
		PropSlamS = FMath::Max(PropSlamS - PropDt, 0.f);
		PropRaise = FMath::FInterpTo(PropRaise, PropRaiseS > 0.f ? 1.f : PropSlamS > 0.f ? -0.35f : 0.f, PropDt, PropSlamS > 0.f ? 45.f : 9.f);
		const double StepCm = 3.0 * FMath::Sin(Body->GetWorld()->GetTimeSeconds() * 2.0 * UE_DOUBLE_PI * 2.7); // en course, deux pas par foulée
		const double Feet = Body->GetActorLocation().Z - Body->GetSimpleCollisionHalfHeight();
		const FVector Ahead = Body->GetActorForwardVector().GetSafeNormal2D();
		const FVector Right(-Ahead.Y, Ahead.X, 0.0);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			float Spin = 0.f;
			bool bFlying = false;
			FVector At = B->GetRempartPose(Side, Spin, bFlying);
			float Roll = 0.f;
			if (!bFlying && (Spread < 1.f || Drop > 0.f))
			{
				// Mises en scène : repliés en coquille devant elle, puis déployés ; à sa mort, couchés de part et d'autre
				const FVector Root(Body->GetActorLocation().X, Body->GetActorLocation().Y, Feet);
				const FVector Out = Right * (FVector::DotProduct(At - Root, Right) < 0.0 ? -1.0 : 1.0);
				FVector Shell = Root + Out * 30.0 + Ahead * 50.0;
				Shell.Z = At.Z;
				At = FMath::Lerp(Shell, At, static_cast<double>(Spread));
				At = FMath::Lerp(At, Root + Out * 105.0 - Ahead * 10.0 + FVector(0.0, 0.0, 32.0), static_cast<double>(Drop));
				const float Hand = FVector::DotProduct(Out, Right) < 0.0 ? -1.f : 1.f;
				Spin += Hand * 27.f * (1.f - Spread);
				Roll = Hand * 77.f * Drop;
			}
			if (!bFlying) { At += Carry; }
			PropHeld[Side] = FMath::FInterpTo(PropHeld[Side], bFlying ? 0.f : 1.f, Body->GetWorld()->GetDeltaSeconds(), 14.f);
			const float Lead = Living ? PropCarry * PropHeld[Side] : 0.f;
			if (Living) { At += Ahead * (Living->Setup->Config.CarryForwardM * 100.0 * Lead); }
			const double Hand = FVector::DotProduct(At - Body->GetActorLocation(), Right) < 0.0 ? -1.0 : 1.0;
			At += (Right * (Hand * 42.0) + FVector(0.0, 0.0, 10.0)) * static_cast<double>(PropOpen * PropHeld[Side] * Spread);
			At.Z += (110.0 * static_cast<double>(PropRaise) + StepCm * static_cast<double>(PropCarry)) * static_cast<double>(PropHeld[Side] * Spread);
			const float Bow = Living ? -Living->Setup->Config.CarryPitchDeg * Lead : 0.f;
			PlaceProp(Side, At, FRotator(Bow, static_cast<float>(Body->GetActorRotation().Yaw) + Spin, Roll), Stature);
		}
		return;
	}
	TArray<FBSSevereCrescentView> Views;
	if (const UBSSevereKitComponent* S = Severe.Get())
	{
		S->GetCrescents(Views);
	}
	while (Props.Num() < Views.Num() && AddProp(PropPaths[Props.Num() % 2]))
	{
	}
	// Pendant une mise en scène, le corps quitte sa capsule : les croissants restent autour de son buste
	const UBSHeroEntranceComponent* Staged = Body->FindComponentByClass<UBSHeroEntranceComponent>();
	const FVector Carried = Staged ? Staged->GetBodyOffsetM() * 100.0 : FVector::ZeroVector;
	// À sa mort ils tombent de part et d'autre d'elle, de plus en plus vite, et restent couchés : jamais posés sur le corps
	const bool bFallen = Severe.IsValid() && Severe->IsDead();
	ShardFall = bFallen ? FMath::Min(ShardFall + Body->GetWorld()->GetDeltaSeconds() / 0.5f, 1.f) : 0.f;
	const FVector ShardAhead = Body->GetActorForwardVector().GetSafeNormal2D();
	const FVector ShardRight(-ShardAhead.Y, ShardAhead.X, 0.0);
	const FVector ShardRoot = Body->GetActorLocation() - FVector(0.0, 0.0, static_cast<double>(Body->GetSimpleCollisionHalfHeight()));
	for (int32 I = 0; I < Props.Num(); ++I)
	{
		if (!Views.IsValidIndex(I))
		{
			Props[I]->SetVisibility(false);
			continue;
		}
		const FBSSevereCrescentView& View = Views[I];
		FVector ShardAt = View.Location + Carried;
		FRotator ShardTurn = View.Heading.IsNearlyZero() ? Body->GetActorRotation() : View.Heading.Rotation();
		if (ShardFall > 0.f)
		{
			const double Hand = I % 2 == 0 ? -1.0 : 1.0;
			const double Row = static_cast<double>(I / 2);
			const double Drop = static_cast<double>(ShardFall * ShardFall);
			ShardAt = FMath::Lerp(ShardAt, ShardRoot + ShardRight * (Hand * (115.0 + 30.0 * Row)) + ShardAhead * (25.0 * Hand - 45.0 * Row) + FVector(0.0, 0.0, 9.0), Drop);
			ShardTurn.Roll += static_cast<float>(Hand * 82.0 * Drop);
		}
		PlaceProp(I, ShardAt, ShardTurn, View.Size);
	}
}
