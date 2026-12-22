#include "BSMatchShapes.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* MatchFormPath(BSMatchShapes::EForm Form)
	{
		switch (Form)
		{
		case BSMatchShapes::EForm::Sphere: return TEXT("/Engine/BasicShapes/Sphere.Sphere");
		case BSMatchShapes::EForm::Cylinder: return TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		case BSMatchShapes::EForm::Cone: return TEXT("/Engine/BasicShapes/Cone.Cone");
		default: return TEXT("/Engine/BasicShapes/Cube.Cube");
		}
	}
	const TCHAR* const MatchMattePath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	const TCHAR* const MatchGlowPath = TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb");
	constexpr float MatchFormCm = 100.f;
}

UStaticMeshComponent* BSMatchShapes::Add(AActor& Actor, USceneComponent* Parent, EForm Form, const FVector& Location,
	const FVector& Size, const FRotator& Rotation, const FLinearColor& Color, float Glow)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(&Actor);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(Glow <= 0.f);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MatchFormPath(Form)));
	Mesh->SetupAttachment(Parent ? Parent : Actor.GetRootComponent());
	Mesh->SetRelativeLocationAndRotation(Location, Rotation);
	Mesh->SetRelativeScale3D(Size / MatchFormCm);
	Mesh->RegisterComponent();
	UMaterialInterface* Material = Glow > 0.f ? LoadObject<UMaterialInterface>(nullptr, MatchGlowPath) : nullptr;
	if (!Material)
	{
		Material = LoadObject<UMaterialInterface>(nullptr, MatchMattePath);
	}
	if (Material)
	{
		Mesh->SetMaterial(0, UMaterialInstanceDynamic::Create(Material, Mesh));
	}
	Paint(Mesh, Color, Glow);
	return Mesh;
}

void BSMatchShapes::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow)
{
	if (UMaterialInstanceDynamic* Mid = Mesh ? Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)) : nullptr)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		if (Glow > 0.f)
		{
			Mid->SetScalarParameterValue(TEXT("Intensity"), Glow);
		}
	}
}

void BSMatchShapes::Resize(UStaticMeshComponent* Mesh, const FVector& Size)
{
	if (Mesh)
	{
		Mesh->SetRelativeScale3D(Size / MatchFormCm);
	}
}
