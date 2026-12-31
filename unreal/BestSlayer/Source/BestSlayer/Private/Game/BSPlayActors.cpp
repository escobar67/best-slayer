#include "Game/BSPlayActors.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSDangerZoneDecals.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UBSModelPresenter* MakePresenter(ACharacter* Owner, FName Id)
	{
		UBSModelPresenter* Model = Owner->CreateDefaultSubobject<UBSModelPresenter>(TEXT("Model"));
		Model->ModelId = Id;
		BSPresentation::ApplyBody(Owner->GetCapsuleComponent(), Id);
		return Model;
	}

	const TCHAR* OrbMaterialPath = TEXT("/Game/BestSlayer/Materials/Play/M_OrbAcid.M_OrbAcid");
	/** Force du liquide et de son noyau : au-delà, la boule vire au disque blanc. */
	constexpr float OrbBodyGlow = 1.5f;
	constexpr float OrbCoreGlow = 2.6f;
}

ABSPlayFaucheur::ABSPlayFaucheur() { Model = MakePresenter(this, TEXT("faucheur")); }
ABSPlayTireur::ABSPlayTireur()
{
	Model = MakePresenter(this, TEXT("tireur"));
	ProjectileClass = ABSPlayOrb::StaticClass();
}
ABSPlayTank::ABSPlayTank() { Model = MakePresenter(this, TEXT("tank")); }
ABSPlayPetard::ABSPlayPetard() { Model = MakePresenter(this, TEXT("petard")); }
ABSPlayFissureur::ABSPlayFissureur() { Model = MakePresenter(this, TEXT("fissureur")); }
ABSPlaySoigneur::ABSPlaySoigneur() { Model = MakePresenter(this, TEXT("soigneur")); }
ABSPlayVolant::ABSPlayVolant() { Model = MakePresenter(this, TEXT("volant")); }
ABSPlayArpenteur::ABSPlayArpenteur() { Model = MakePresenter(this, TEXT("arpenteur")); }
ABSPlayBourdon::ABSPlayBourdon() { Model = MakePresenter(this, TEXT("bourdon")); }
ABSPlayGlaneur::ABSPlayGlaneur() { Model = MakePresenter(this, TEXT("glaneur")); }

ABSPlayContremaitre::ABSPlayContremaitre()
{
	Model = MakePresenter(this, TEXT("contremaitre"));
	ZoneDecals = CreateDefaultSubobject<UBSDangerZoneDecals>(TEXT("ZoneDecals"));
}

ABSPlayOrb::ABSPlayOrb()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const float Diameter = VisualRadiusCm * 2.f / 100.f;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(false);
	Body->SetRelativeScale3D(FVector(Diameter));

	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	Core->SetupAttachment(Body);
	Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Core->SetCastShadow(false);
	Core->SetRelativeScale3D(FVector(0.42f));
	if (Sphere.Succeeded())
	{
		Body->SetStaticMesh(Sphere.Object);
		Core->SetStaticMesh(Sphere.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(18.f);
	Glow->SetAttenuationRadius(450.f);
	Glow->SetCastShadows(false);
}

void ABSPlayOrb::BeginPlay()
{
	Super::BeginPlay();
	if (const UBSGameDataSubsystem* DataSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr)
	{
		const TMap<FName, FLinearColor>& Colors = DataSubsystem->GetData().Feedback.OrbColors;
		if (const FLinearColor* C = Colors.Find(TEXT("body_color"))) { BodyColor = *C; }
		if (const FLinearColor* C = Colors.Find(TEXT("core_color"))) { CoreColor = *C; }
		if (const FLinearColor* C = Colors.Find(TEXT("reflected_color"))) { ReflectColor = *C; }
		// Une salve de vingt orbes garde ses couleurs, seules les premières éclairent le décor
		int32 Lit = 0;
		for (TActorIterator<ABSPlayOrb> It(GetWorld()); It; ++It)
		{
			Lit += *It != this && It->Glow->IsVisible() ? 1 : 0;
		}
		Glow->SetVisibility(Lit < DataSubsystem->GetData().Feedback.OrbLightsMax);
	}
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, OrbMaterialPath))
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(Material, this);
		CoreMaterial = UMaterialInstanceDynamic::Create(Material, this);
		Body->SetMaterial(0, BodyMaterial);
		Core->SetMaterial(0, CoreMaterial);
		if (BodyMaterial) { BodyMaterial->SetScalarParameterValue(TEXT("Intensity"), OrbBodyGlow); }
		if (CoreMaterial) { CoreMaterial->SetScalarParameterValue(TEXT("Intensity"), OrbCoreGlow); }
	}
	Paint(BodyColor, CoreColor);
}

void ABSPlayOrb::Paint(const FLinearColor& BodyC, const FLinearColor& CoreC)
{
	if (BodyMaterial) { BodyMaterial->SetVectorParameterValue(TEXT("Color"), BodyC); }
	if (CoreMaterial) { CoreMaterial->SetVectorParameterValue(TEXT("Color"), CoreC); }
	Glow->SetLightColor(BodyC);
}

void ABSPlayOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsReflected() && !bShownReflected)
	{
		bShownReflected = true;
		Paint(ReflectColor, FLinearColor::LerpUsingHSV(ReflectColor, FLinearColor::White, 0.5f));
	}
}
