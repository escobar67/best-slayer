#include "Enemies/Elites/BSEliteZone.h"

#include "Audio/BSAudioSubsystem.h"
#include "Combat/BSEnemyHit.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemies/BSEnemyBase.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetFixedZone.h"
#include "Presentation/BSPresentationData.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSAaaZoneDecal.h"

namespace
{
	constexpr float EliteZoneStep = 1.f / 60.f;
	/** Pas rattrapés au plus par image. */
	constexpr int32 EliteZoneMaxSteps = 8;
	/** Hauteur du cylindre touché (hit_query.gd > disc : 2,4 m). */
	constexpr float EliteZoneHeightCm = 240.f;

	/** enemy_base.gd : flaque (1 ; 0,5 ; 0,1), foudre (0,35 ; 0,7 ; 1), en sRGB. */
	FLinearColor EliteZoneColor(const FString& DamageType)
	{
		return DamageType == TEXT("foudre") ? FLinearColor::FromSRGBColor(FColor(89, 179, 255)) : FLinearColor::FromSRGBColor(FColor(255, 128, 26));
	}

	/** Le sol sous At : la zone d'un Élite projeté en l'air reste collée au sol. */
	FVector EliteZoneGround(const UWorld* World, const FVector& At, const AActor* Ignored)
	{
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEliteZoneGround), false, Ignored);
		const FVector Reach(0.f, 0.f, 600.f);
		if (World->LineTraceSingleByObjectType(Hit, At, At - Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			// Point dans un mur : le rayon rend son départ, on garde alors la hauteur du sol sous l'Élite
			if (!Hit.bStartPenetrating)
			{
				return Hit.ImpactPoint;
			}
			const FVector From = Ignored ? Ignored->GetActorLocation() : At;
			if (Ignored && World->LineTraceSingleByObjectType(Hit, From, From - Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Params)
				&& !Hit.bStartPenetrating)
			{
				return FVector(At.X, At.Y, Hit.ImpactPoint.Z);
			}
		}
		return At;
	}
}

ABSEliteZone::ABSEliteZone()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("Hazard"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
	Decal->SetupAttachment(Root);
	Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Decal->SetFadeScreenSize(0.f);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
}

ABSEliteZone::FOnAnyZone& ABSEliteZone::OnAnyZone()
{
	static FOnAnyZone Delegate;
	return Delegate;
}

ABSEliteZone* ABSEliteZone::SpawnZone(UWorld* World, const FBSEliteZoneSpec& Spec, const FVector& At, AActor* SourceElite)
{
	if (!World)
	{
		return nullptr;
	}
	const FTransform Xf(EliteZoneGround(World, At, SourceElite));
	ABSEliteZone* Zone = World->SpawnActorDeferred<ABSEliteZone>(ABSEliteZone::StaticClass(), Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Zone)
	{
		Zone->SourceActor = SourceElite;
		Zone->SourceId = BSEnemyWorld::IdOf(SourceElite);
		Zone->ZoneColor = EliteZoneColor(Spec.DamageType);
		Zone->Clock.Begin(Spec);
		Zone->FinishSpawning(Xf);
	}
	return Zone;
}

void ABSEliteZone::BeginPlay()
{
	Super::BeginPlay();
	const float RadiusCm = GetRadiusCm();
	const FString& Path = FBSPresentationData::Get().ZoneMaterial;
	if (UMaterialInterface* Material = Path.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Path))
	{
		ZoneInstance = UMaterialInstanceDynamic::Create(Material, this);
		Decal->SetDecalMaterial(ZoneInstance);
	}
	else
	{
		Decal->SetVisibility(false); // sinon le damier par défaut du moteur
	}
	Glow->SetLightColor(ZoneColor);
	Glow->SetAttenuationRadius(RadiusCm * 2.5f);
	Paint();
	OnAnyZone().Broadcast(this, EBSEliteZoneMoment::Warned);
}

void ABSEliteZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Accumulated += DeltaSeconds;
	int32 Steps = 0;
	while (Accumulated >= EliteZoneStep && Steps < EliteZoneMaxSteps && IsDangerous())
	{
		Accumulated -= EliteZoneStep;
		StepZone(EliteZoneStep);
		++Steps;
	}
	if (Steps == EliteZoneMaxSteps)
	{
		Accumulated = 0.f;
	}
	if (FadeClock >= 0.f)
	{
		FadeClock += DeltaSeconds;
	}
	Paint();
}

void ABSEliteZone::StepZone(float Dt)
{
	if (!IsDangerous())
	{
		return;
	}
	const double Hurt = Clock.Step(static_cast<double>(Dt));
	if (!bStruck && !Clock.IsWarning())
	{
		bStruck = true;
		if (GetSpec().IsBurst())
		{
			UBSAudioSubsystem::Cue(this, TEXT("explosion"), GetActorLocation());
		}
		if (OnAnyZone().IsBound() && GetSpec().IsBurst())
		{
			Decal->SetVisibility(false); // l'explosion en volume prend le relais ; une flaque qui blesse garde sa limite au sol
		}
		OnAnyZone().Broadcast(this, EBSEliteZoneMoment::Struck);
	}
	if (Hurt > 0.0)
	{
		HurtHeroes(Hurt);
	}
	if (Clock.IsDone())
	{
		Finish();
	}
}

void ABSEliteZone::HurtHeroes(double Amount)
{
	const float RadiusCm = GetRadiusCm();
	const FVector Center = GetActorLocation();
	const FVector HalfExtent(RadiusCm, RadiusCm, EliteZoneHeightCm * 0.5f);
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEliteZoneHurt), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center + FVector(0.f, 0.f, HalfExtent.Z), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(HalfExtent), Params);

	FBSEnemyHitPacket Packet;
	Packet.Damage = static_cast<float>(Amount);
	Packet.Knockback = GetSpec().IsBurst() ? BSUnits::Meters(static_cast<float>(GetSpec().Knockback)) : 0.f;
	Packet.From = Center;
	Packet.DamageType = FName(*GetSpec().DamageType);
	Packet.bArea = true;
	Packet.bSoft = !GetSpec().IsBurst();
	Packet.Tag = TEXT("hazard");
	Packet.Source = SourceActor;
	Packet.SourceId = SourceId;

	const FBSNetFixedZone Zone(Center, RadiusCm);
	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || Done.Contains(Actor) || Actor->ActorHasTag(TEXT("Enemy")))
		{
			continue;
		}
		Done.Add(Actor);
		// La boîte déborde du disque dans les coins : le bord du corps doit être dans le cylindre
		if (FVector::Dist2D(Actor->GetActorLocation(), Center) > RadiusCm + Actor->GetSimpleCollisionRadius())
		{
			continue;
		}
		if (IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Actor))
		{
			Hero->ReceiveEnemyHit(Packet);
		}
	}
}

void ABSEliteZone::Extinguish()
{
	if (IsDangerous())
	{
		Clock.Stop();
		Finish();
	}
}

void ABSEliteZone::Finish()
{
	FadeClock = 0.f;
	Tags.Remove(TEXT("Hazard")); // les apparitions n'ont plus à l'éviter
	OnAnyZone().Broadcast(this, EBSEliteZoneMoment::Ended);
	SetLifeSpan(FMath::Max(FadeSeconds, 0.05f));
}

void ABSEliteZone::Paint()
{
	const float Fade = FadeClock < 0.f ? 1.f : FMath::Clamp(1.f - FadeClock / FMath::Max(FadeSeconds, 0.05f), 0.f, 1.f);
	const float Progress = static_cast<float>(Clock.Progress());
	if (ZoneInstance)
	{
		FBSAaaZoneMark Mark; // disque
		Mark.Center = GetActorLocation();
		Mark.HalfAcross = Mark.HalfAlong = GetRadiusCm();
		Mark.Color = ZoneColor;
		// Éteinte avant de frapper, elle se retire par plaques sans éclat ; après l'explosion, elle se consume
		Mark.Release = 1.f - Fade;
		Mark.Flash = bStruck && !GetSpec().IsBurst() ? 0.f : Mark.Flash;
		Mark.bPersistent = bStruck;
		Mark.Progress = Progress;
		Mark.Seed = static_cast<int32>(GetUniqueID() % 1000);
		BSAaaZoneDecal::Apply(*Decal, ZoneInstance, Mark, FBSPresentationData::Get().DecalDepthM * 50.f, GetWorld()->GetTimeSeconds());
		// ABSAaaWorld joue seul la fin de la zone (éclat du coup ou retrait) : le décalque d'ici se tait alors
		if (FadeClock >= 0.f && ABSAaaWorld::Find(this))
		{
			Decal->SetVisibility(false);
		}
		else if (FadeClock < 0.f && !(bStruck && GetSpec().IsBurst()))
		{
			ABSAaaWorld::FeedZone(this, 0, Mark);
		}
	}
	// Alerte : la lumière monte avec la jauge ; éclat : flash, puis extinction ; flaque : léger vacillement
	float Candelas = GlowCandelas * 0.5f * Progress;
	if (bStruck)
	{
		const float Flicker = 0.85f + 0.15f * FMath::Sin(GetGameTimeSinceCreation() * 17.f);
		Candelas = (GetSpec().IsBurst() ? FlashCandelas : GlowCandelas * Flicker) * Fade * Fade;
	}
	Glow->SetIntensity(Candelas);
}
