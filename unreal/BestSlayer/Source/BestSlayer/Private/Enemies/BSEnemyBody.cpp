#include "Enemies/BSEnemyBody.h"

#include "Animation/BSAnimTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "HAL/IConsoleManager.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Presentation/BSModelPresenter.h"

namespace
{
	/** Au-delà, l'écart lu n'est pas la pose de l'animateur mais un reste d'arrêt sur image (cm). */
	constexpr double EnemyBodyMaxPose = 30.0;
	constexpr float EnemyBodyBlend = 0.12f;
}

UBSEnemyBody::UBSEnemyBody()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UBSEnemyBody::BeginPlay()
{
	Super::BeginPlay();
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	if (!Enemy || !Enemy->GetMesh())
	{
		SetComponentTickEnabled(false);
		return;
	}
	BaseZ = Enemy->GetMesh()->GetRelativeLocation().Z;
	if (UBSModelPresenter* Presenter = Enemy->FindComponentByClass<UBSModelPresenter>())
	{
		AddTickPrerequisiteComponent(Presenter);
		// Les règles simples (sans animateurs) rejouent leur clip à chaque image : on ne leur dispute pas
		const IConsoleVariable* Animators = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Anim.Animators"));
		bAnimators = Presenter->bUseAnimators || (Animators && Animators->GetInt() > 0);
	}
}

void UBSEnemyBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}
	// Réécrite à chaque image : un arrêt sur image rend au maillage la hauteur du moment du coup, il ne doit pas y rester
	const double Lift = Enemy->StepBodyLift(DeltaTime);
	FVector At = Mesh->GetRelativeLocation();
	const double Pose = bAnimators && FMath::Abs(At.Z - BaseZ) <= EnemyBodyMaxPose ? At.Z - BaseZ : 0.0;
	if (At.Z != BaseZ + Pose + Lift)
	{
		At.Z = BaseZ + Pose + Lift;
		Mesh->SetRelativeLocation(At);
	}

	UBSModelPresenter* Presenter = bAnimators && !Enemy->IsDead() ? Enemy->FindComponentByClass<UBSModelPresenter>() : nullptr;
	const UBSClipAnimInstance* Clips = Presenter ? Presenter->Anim() : nullptr;
	if (!Clips)
	{
		return;
	}
	FBSClipCommand Command;
	Command.Clip = Enemy->WantedBodyClip(Presenter->GetPlayingClip(), Clips->IsCurrentFinished(), Command.bLoop);
	if (!Command.Clip.IsEmpty())
	{
		Command.Blend = EnemyBodyBlend;
		Presenter->ApplyClipCommand(Command);
	}
}
