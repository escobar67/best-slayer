#include "Net/BSNetTomb.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Match/BSMatchShapes.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "Vfx/BSVfxTypes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetTombImpl
{
	const FVector SlabCm(20.0, 74.0, 170.0);
	const FVector CrystalCm(26.0, 26.0, 44.0);
	constexpr double CrystalLowCm = 55.0;
	constexpr double CrystalRiseCm = 170.0;
	constexpr double VeinCm = 140.0;
	constexpr float RestCandelas = 6.f;
	constexpr float FullCandelas = 34.f;
	/** L'hôte annonce la relève par paliers : la montée les relie. */
	constexpr float FollowPerS = 1.5f;
	/** Faisceau : au-dessus d'une mêlée, assez fin pour ne rien cacher. */
	constexpr double BeamHighCm = 700.0;
	constexpr double BeamHalfCm[2] = {17.0, 4.0};
	constexpr float BeamEnergy[2] = {0.5f, 1.6f};
	constexpr int32 BeamSteps = 8;
}

ABSNetTomb::ABSNetTomb()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	RootComponent = Base;
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Base);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(BSNetTombImpl::RestCandelas);
	Lamp->SetAttenuationRadius(600.f);
	Lamp->SetCastShadows(false);
}

ABSNetTomb* ABSNetTomb::Plant(UWorld& InWorld, const FVector& Feet, const FLinearColor& Tint)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ABSNetTomb* Tomb = InWorld.SpawnActor<ABSNetTomb>(ABSNetTomb::StaticClass(), FTransform(Feet), Params);
	if (!Tomb)
	{
		return nullptr;
	}
	using BSMatchShapes::EForm;
	// La pierre elle-même tire vers la couleur du joueur : on sait qui est tombé avant de lire son nom
	const FLinearColor Stone = FMath::Lerp(FLinearColor(0.055f, 0.06f, 0.07f), Tint, 0.22f);
	Tomb->Hue = Tint;
	Tomb->bStill = BSMenuDataLoader::LoadSettings().bReduceMotion;
	// Lame de pierre un peu de travers, pointe taillée, socle brisé : une silhouette debout, lisible de loin
	BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(0.0, 0.0, 80.0), BSNetTombImpl::SlabCm, FRotator(4.f, 0.f, 3.f), Stone);
	BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(-10.0, 6.0, 168.0), FVector(18.0, 52.0, 52.0), FRotator(4.f, 0.f, 48.f), Stone);
	BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(4.0, -30.0, 12.0), FVector(58.0, 46.0, 26.0), FRotator(6.f, 24.f, -5.f), Stone);
	BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(-6.0, 34.0, 9.0), FVector(52.0, 40.0, 20.0), FRotator(-5.f, -31.f, 7.f), Stone);
	for (const double Edge : {-36.0, 36.0})
	{
		BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(11.0, Edge, 82.0), FVector(3.0, 3.0, 150.0), FRotator(4.f, 0.f, 3.f), Tint, 4.f);
	}
	Tomb->Vein = BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(12.0, 0.0, 20.0), FVector(3.0, 7.0, 1.0), FRotator(4.f, 0.f, 3.f), Tint, 6.f);
	Tomb->Crystal = BSMatchShapes::Add(*Tomb, Tomb->Base, EForm::Cube, FVector(30.0, 0.0, BSNetTombImpl::CrystalLowCm), BSNetTombImpl::CrystalCm, FRotator(45.f, 0.f, 45.f), Tint, 5.f);
	Tomb->Lamp->SetLightColor(Tint);
	return Tomb;
}

void ABSNetTomb::SetProgress(float Share, bool bHelped)
{
	Wanted = FMath::Clamp(Share, 0.f, 1.f);
	bHelping = bHelped;
}

void ABSNetTomb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	if (!BeamHost.IsValid())
	{
		if (ABSVfxWorld* Host = ABSVfxWorld::Find(this))
		{
			BeamHost = Host;
			TWeakObjectPtr<ABSNetTomb> Self(this);
			Host->SetOverlay(BeamKey(), [Self](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh&)
			{
				if (const ABSNetTomb* Tomb = Self.Get()) { Tomb->DrawBeam(Camera, Glow); }
			});
		}
	}
	Shown = FMath::FInterpConstantTo(Shown, Wanted, DeltaSeconds, BSNetTombImpl::FollowPerS);
	const float Beat = 0.5f + 0.5f * FMath::Sin(Clock * (bHelping ? 7.f : 2.2f));
	const float Power = FMath::Lerp(3.f, 14.f, Shown) * FMath::Lerp(0.75f, 1.15f, Beat);
	if (Crystal)
	{
		Crystal->SetRelativeLocation(FVector(30.0, 0.0, BSNetTombImpl::CrystalLowCm + BSNetTombImpl::CrystalRiseCm * Shown + 5.0 * Beat));
		Crystal->SetRelativeRotation(FRotator(45.f, Clock * (bHelping ? 160.f : 40.f), 45.f));
		BSMatchShapes::Paint(Crystal, Hue, Power);
	}
	if (Vein)
	{
		const double Tall = FMath::Max(BSNetTombImpl::VeinCm * Shown, 1.0);
		BSMatchShapes::Resize(Vein, FVector(3.0, 7.0, Tall));
		Vein->SetRelativeLocation(FVector(12.0, 0.0, 15.0 + Tall * 0.5));
	}
	Lamp->SetRelativeLocation(FVector(60.0, 0.0, BSNetTombImpl::CrystalLowCm + BSNetTombImpl::CrystalRiseCm * Shown));
	Lamp->SetIntensity(FMath::Lerp(BSNetTombImpl::RestCandelas, BSNetTombImpl::FullCandelas, Shown) * FMath::Lerp(0.8f, 1.1f, Beat));
}

FName ABSNetTomb::BeamKey() const
{
	return FName(*FString::Printf(TEXT("Stele%d"), static_cast<int32>(GetUniqueID())));
}

void ABSNetTomb::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ABSVfxWorld* Host = BeamHost.Get()) { Host->SetOverlay(BeamKey(), ABSVfxWorld::FOverlay()); }
	Super::EndPlay(EndPlayReason);
}

void ABSNetTomb::DrawBeam(const FVector& Camera, FBSVfxMesh& Glow) const
{
	using namespace BSNetTombImpl;
	const ABSVfxWorld* Host = BeamHost.Get();
	const FVector Foot = GetActorLocation() + FVector(0.0, 0.0, 150.0);
	const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Foot - Camera).GetSafeNormal();
	const float Beat = bStill ? 1.f : 0.85f + 0.15f * FMath::Sin(Clock * (bHelping ? 7.f : 2.2f));
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		const float Power = BeamEnergy[Layer] * Beat / FMath::Max(Host ? Host->GetEnergyRef() : 1.f, 0.1f);
		const FVector Wide = Side * BeamHalfCm[Layer];
		for (int32 I = 0; I < BeamSteps; ++I)
		{
			// Né de la pointe de la pierre, plein jusqu'à mi-hauteur, perdu en montant
			const auto At = [&](int32 Step) { return Foot + FVector(0.0, 0.0, BeamHighCm * static_cast<double>(Step) / BeamSteps); };
			const auto Lit = [&](int32 Step)
			{
				const float T = static_cast<float>(Step) / static_cast<float>(BeamSteps);
				return FLinearColor(Hue.R, Hue.G, Hue.B, FMath::Clamp(Power * FMath::Min(0.2f + 4.f * T, 1.f) * FMath::Min(2.f * (1.f - T), 1.f), 0.f, 1.f));
			};
			const FLinearColor Low = Lit(I), High = Lit(I + 1);
			const double V0 = 10.0 * (5 + Layer) + static_cast<double>(FMath::Fmod((bStill ? 0.f : Clock * 0.2f) + 0.1f * static_cast<float>(I), 0.89f)), V1 = V0 + 0.1;
			Glow.Quad(At(I) - Wide, At(I) + Wide, At(I + 1) + Wide, At(I + 1) - Wide, Low, Low, High, High,
				FVector2D(-1.0, V0), FVector2D(1.0, V0), FVector2D(1.0, V1), FVector2D(-1.0, V1));
		}
	}
}
