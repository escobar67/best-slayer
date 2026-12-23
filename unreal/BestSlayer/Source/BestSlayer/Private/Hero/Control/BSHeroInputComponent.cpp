#include "Hero/Control/BSHeroInputComponent.h"

#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

namespace
{
	constexpr float HeroInputStepS = 1.f / 60.f;
	/** Pas rattrapés au plus après un gel de l'image. */
	constexpr int32 HeroInputMaxSteps = 4;
}

UBSHeroInputComponent::UBSHeroInputComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBSHeroInputComponent::BeginPlay()
{
	Super::BeginPlay();
	Kit.Bind(GetOwner());
	FollowController();
	// Commandes posées avant que le kit joue son image
	TArray<UActorComponent*> Others;
	GetOwner()->GetComponents(Others);
	for (UActorComponent* Other : Others)
	{
		if (Other != this && Kit.IsKit(Other)) { Other->AddTickPrerequisiteComponent(this); }
	}
}

void UBSHeroInputComponent::FollowController()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AController* Current = Pawn ? Pawn->GetController() : nullptr;
	if (Current == Followed.Get())
	{
		return;
	}
	if (AController* Old = Followed.Get()) { RemoveTickPrerequisiteActor(Old); }
	if (Current) { AddTickPrerequisiteActor(Current); }
	Followed = Current;
}

void UBSHeroInputComponent::UseBot(int32 Slot)
{
	BotSlot = Slot;
	Bot.Configure(Slot);
	Source = EBSHeroInputSource::Bot;
}

void UBSHeroInputComponent::Submit(const FBSHeroInputFrame& Frame)
{
	Queue.Add(Frame);
	while (Queue.Num() > MaxQueued)
	{
		// Un appui d'une trame sautée n'est jamais perdu : il passe à la suivante
		const uint32 Kept = Queue[0].Buttons;
		const uint32 KeptHeld = Queue[0].Held;
		Queue.RemoveAt(0);
		Queue[0].Buttons |= Kept;
		Queue[0].Held |= KeptHeld;
	}
}

void UBSHeroInputComponent::DriveKit(const FBSHeroInputFrame& Frame)
{
	if (IsHeldBack && IsHeldBack()) { Kit.Release(); }
	else { Kit.Apply(Frame); }
}

void UBSHeroInputComponent::ApplyFrame(const FBSHeroInputFrame& Frame)
{
	MissedTicks = 0;
	LastFrame = Frame;
	TickIndex = Frame.Tick;
	DriveKit(Frame);
	OnFrame.Broadcast(Frame);
}

void UBSHeroInputComponent::ApplyMissing()
{
	++MissedTicks;
	DriveKit(FBSHeroInputFrame::Repeat(LastFrame));
}

FBSHeroInputFrame UBSHeroInputComponent::BotFrame()
{
	FBSHeroInputFrame Frame = Bot.Next();
	FBSHeroInputFrame Other = Frame;
	if (FindDowned && FBSHeroBotScript::ReviveFrame(GetOwner()->GetActorLocation(), FindDowned(), BotSlot, Other))
	{
		Other.Tick = Frame.Tick;
		return Other;
	}
	if (PilotFrame && PilotFrame(Frame.Tick, Other)) { return Other; }
	return Frame;
}

void UBSHeroInputComponent::StepLocal(int32 Steps)
{
	if (!Buffer.IsFed())
	{
		return; // personne ne remplit le tampon : le contrôleur parle encore lui-même au volant
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const float ViewYaw = Pawn ? static_cast<float>(Pawn->GetControlRotation().Yaw) : 0.f;
	FBSHeroInputFrame Frame = Buffer.Build(TickIndex, ViewYaw);
	float AimYaw = 0.f;
	float AimPitch = 0.f;
	if (SolveAim && SolveAim(AimYaw, AimPitch)) { Frame.SetAim(AimYaw, AimPitch); }
	else if (Pawn) { Frame.SetAim(ViewYaw, static_cast<float>(Pawn->GetControlRotation().GetNormalized().Pitch)); }
	DriveKit(Frame);
	for (const FBSHeroInputFrame& One : FrameClock.Emit(Frame, Steps)) { OnFrame.Broadcast(One); }
	TickIndex = FrameClock.GetTick();
}

void UBSHeroInputComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Source == EBSHeroInputSource::None || !Kit.IsBound())
	{
		return;
	}
	FollowController();
	Clock += DeltaTime;
	int32 Steps = FMath::FloorToInt(Clock / HeroInputStepS);
	Clock -= static_cast<float>(Steps) * HeroInputStepS;
	Steps = FMath::Min(Steps, HeroInputMaxSteps);
	if (Source == EBSHeroInputSource::Local)
	{
		// Chaque image, sans attendre le pas : un appui ne prend aucun retard de plus que celui du kit
		StepLocal(Steps);
		return;
	}
	for (int32 I = 0; I < Steps; ++I)
	{
		if (Source == EBSHeroInputSource::Bot)
		{
			ApplyFrame(BotFrame());
		}
		else if (Queue.Num() > 0)
		{
			const FBSHeroInputFrame Next = Queue[0];
			Queue.RemoveAt(0);
			ApplyFrame(Next);
		}
		else
		{
			ApplyMissing();
		}
	}
}
