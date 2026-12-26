#include "Enemies/Elites/BSEliteEcho.h"

#include "Audio/BSAudioSubsystem.h"
#include "Combat/BSEnemyHit.h"
#include "Components/SceneComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Engine/World.h"
#include "Enemies/BSEnemyBase.h"
#include "GameFramework/Pawn.h"
#include "Net/BSNetFixedZone.h"
#include "PvP/BSHeroRoster.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace BSEliteEchoImpl
{
	constexpr float StepS = 1.f / 60.f;
	constexpr int32 MaxSteps = 8;

	/** Violet de la Faille, traduit pour les daltoniens comme tout danger. */
	FLinearColor Violet() { return BSVfxDanger::Seen(FLinearColor::FromSRGBColor(FColor(139, 61, 255))); }
	FVector Feet(const AActor& Who) { return Who.GetActorLocation() - FVector(0.0, 0.0, Who.GetSimpleCollisionHalfHeight()); }
	FName Key(const AActor& Of) { return FName(*FString::Printf(TEXT("EliteEcho_%u"), Of.GetUniqueID())); }
}

ABSEliteEcho::ABSEliteEcho()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ABSEliteEcho* ABSEliteEcho::Leave(UWorld* World, const FBSEliteEchoSpec& Spec, AActor* SourceElite)
{
	const FTransform Xf(Spec.Zone.Middle());
	ABSEliteEcho* Cut = World ? World->SpawnActorDeferred<ABSEliteEcho>(ABSEliteEcho::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (Cut)
	{
		Cut->Echo = Spec;
		Cut->SourceActor = SourceElite;
		Cut->SourceId = BSEnemyWorld::IdOf(SourceElite);
		Cut->FinishSpawning(Xf);
	}
	return Cut;
}

void ABSEliteEcho::BeginPlay()
{
	Super::BeginPlay();
	const FVector Middle = Echo.Zone.Middle();
	Ground.Open(Middle, Echo.Zone.ReachCm(), [WeakThis = TWeakObjectPtr<const ABSEliteEcho>(this)](const FVector& At, float& OutZ)
	{
		const UWorld* World = WeakThis.IsValid() ? WeakThis->GetWorld() : nullptr;
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEliteEchoFloor), false);
		if (!World || !World->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, BSEnemyFx::FloorProbeUpCm), At - FVector(0.0, 0.0, BSEnemyFx::FloorProbeDownCm),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params) || Hit.bStartPenetrating)
		{
			return false;
		}
		OutZ = static_cast<float>(Hit.ImpactPoint.Z);
		return true;
	});
	UBSAudioSubsystem::Cue(this, TEXT("elite.echo_warn"), Middle);
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		bShown = true;
		Vfx->SetOverlay(BSEliteEchoImpl::Key(*this), [WeakThis = TWeakObjectPtr<ABSEliteEcho>(this), EnergyRef = Vfx->GetEnergyRef()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
		{
			if (const ABSEliteEcho* Cut = WeakThis.Get())
			{
				const BSEnemyFx::FView View{Camera, Cut->Seconds, EnergyRef};
				BSEnemyFx::AttackZone(Glow, Cut->Echo.Zone, Cut->Ground, Cut->Seconds / FMath::Max(Cut->Echo.WarnS, 0.05f), EBSLateKind::None, View, BSEliteEchoImpl::Violet());
			}
		});
	}
}

void ABSEliteEcho::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Hide();
	Super::EndPlay(EndPlayReason);
}

void ABSEliteEcho::Hide()
{
	ABSVfxWorld* Vfx = bShown ? ABSVfxWorld::Find(this) : nullptr;
	bShown = false;
	if (Vfx)
	{
		Vfx->SetOverlay(BSEliteEchoImpl::Key(*this), nullptr);
	}
}

void ABSEliteEcho::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Accumulated = FMath::Min(Accumulated + DeltaSeconds, BSEliteEchoImpl::StepS * BSEliteEchoImpl::MaxSteps);
	while (!bStruck && Accumulated >= BSEliteEchoImpl::StepS)
	{
		Accumulated -= BSEliteEchoImpl::StepS;
		StepEcho(BSEliteEchoImpl::StepS);
	}
}

void ABSEliteEcho::StepEcho(float Dt)
{
	Seconds += Dt;
	if (!bStruck && BSEnemyRules::Reached(Seconds, Echo.WarnS))
	{
		bStruck = true;
		Strike();
	}
}

void ABSEliteEcho::Strike()
{
	Hide();
	const FVector Middle = Echo.Zone.Middle();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(Middle, 0.9f, [this](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::ZoneBurst(Sim, Cfg, {Echo.Zone}, Ground, EBSLateKind::None, BSEliteEchoImpl::Violet()); });
	}
	UBSAudioSubsystem::Cue(this, TEXT("elite.echo"), Middle);
	SetLifeSpan(0.05f);
	if (Echo.Damage <= 0.f)
	{
		return;
	}
	TArray<TWeakObjectPtr<APawn>> Caught;
	BSHeroRoster::ForEach(*this, [this, &Caught](APawn& Pawn)
	{
		if (Echo.Zone.Contains(BSEliteEchoImpl::Feet(Pawn))) { Caught.Add(&Pawn); }
	});
	const FBSNetFixedZone Fixed([Zone = Echo.Zone](const AActor& Who) { return Zone.Contains(BSEliteEchoImpl::Feet(Who)); });
	for (const TWeakObjectPtr<APawn>& Pawn : Caught)
	{
		IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Pawn.Get());
		if (!Hero)
		{
			continue;
		}
		// Il chasse sur le côté : on ressort de la fente, on n'est pas traîné le long
		const FVector Side(-Echo.Zone.Dir.Y, Echo.Zone.Dir.X, 0.0);
		const double Across = FVector::DotProduct(Pawn->GetActorLocation() - Echo.Zone.Origin, Side);
		FBSEnemyHitPacket Packet;
		Packet.Damage = Echo.Damage;
		Packet.Knockback = BSUnits::Meters(Echo.KnockbackMS);
		Packet.From = Pawn->GetActorLocation() - Side * (Across < 0.0 ? -100.0 : 100.0);
		Packet.DamageType = Echo.DamageType;
		Packet.bArea = true;
		Packet.Tag = TEXT("hazard");
		Packet.Source = SourceActor;
		Packet.SourceId = SourceId;
		Hero->ReceiveEnemyHit(Packet);
	}
}
