#include "Match/BSMatchMarker.h"

#include "BSMatchShapes.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

namespace
{
	using MatchForm = BSMatchShapes::EForm;
	const FLinearColor MatchRift = FLinearColor(FColor(164, 92, 255));  // #a45cff, la Faille
	const FLinearColor MatchGold = FLinearColor(FColor(255, 201, 60));  // #ffc93c, les récompenses
	const FLinearColor MatchCold = FLinearColor(FColor(158, 198, 206)); // acier froid du HUD
	const FLinearColor MatchStone(0.03f, 0.032f, 0.038f);
}

ABSMatchMarker::ABSMatchMarker()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	SetRootComponent(Base);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Base);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetAttenuationRadius(520.f);
	Light->SetCastShadows(false);
}

ABSMatchMarker* ABSMatchMarker::Drop(UWorld& World, EBSMatchMark InKind, const FVector& Feet, float YawDeg, float InLife, bool bRift)
{
	const FTransform Xf(FRotator(0.f, YawDeg, 0.f), Feet);
	ABSMatchMarker* Mark = World.SpawnActorDeferred<ABSMatchMarker>(ABSMatchMarker::StaticClass(), Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Mark)
	{
		return nullptr;
	}
	Mark->Kind = InKind;
	Mark->Life = InLife;
	Mark->FinishSpawning(Xf);
	Mark->Color = bRift ? MatchRift : MatchCold;
	Mark->Build();
	return Mark;
}

UStaticMeshComponent* ABSMatchMarker::Put(int32 Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& InColor, float Glow)
{
	UStaticMeshComponent* Mesh = BSMatchShapes::Add(*this, Base, static_cast<MatchForm>(Form), At, Size, Turn, InColor, Glow);
	if (Glow > 0.f)
	{
		Glowing.Add(Mesh);
	}
	return Mesh;
}

void ABSMatchMarker::Build()
{
	const auto Form = [](MatchForm F) { return static_cast<int32>(F); };
	switch (Kind)
	{
	case EBSMatchMark::Rift:
		Color = MatchRift;
		// Fente dressée et penchée, encadrée d'éclats de pierre arrachés
		Put(Form(MatchForm::Sphere), FVector(0, 0, 190), FVector(26, 96, 330), FRotator(0, 0, 7), Color, 9.f);
		Put(Form(MatchForm::Sphere), FVector(2, 0, 190), FVector(28, 40, 270), FRotator(0, 0, 7), FLinearColor(0.92f, 0.84f, 1.f), 22.f);
		for (int32 i = 0; i < 6; ++i)
		{
			const float Side = i % 2 == 0 ? 1.f : -1.f;
			const float High = 50.f + 62.f * static_cast<float>(i / 2);
			Put(Form(MatchForm::Cone), FVector(-10.f, Side * (92.f + 9.f * i), High), FVector(38, 38, 96), FRotator(0, 0, Side * (150.f - 22.f * i)), MatchStone, 0.f);
		}
		Light->SetRelativeLocation(FVector(60, 0, 190));
		break;
	case EBSMatchMark::Chest:
		Color = MatchGold;
		Put(Form(MatchForm::Cube), FVector(0, 0, 30), FVector(58, 88, 52), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(-4, 0, 62), FVector(56, 90, 14), FRotator(9, 0, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(2, 0, 56), FVector(56, 82, 4), FRotator::ZeroRotator, Color, 16.f);
		Put(Form(MatchForm::Cube), FVector(31, 0, 42), FVector(4, 14, 18), FRotator::ZeroRotator, Color, 10.f);
		Light->SetRelativeLocation(FVector(20, 0, 90));
		break;
	case EBSMatchMark::Spawn:
		// Acier froid ; violet pour une vague de Faille seulement (couleur posée par Drop)
		// Trois éclats inégaux : hauteur réglée par Tick selon le temps qui reste
		Put(Form(MatchForm::Cone), FVector(0, 0, 0), FVector(26, 26, 150), FRotator(4, 0, -5), Color, 9.f);
		Put(Form(MatchForm::Cone), FVector(24, 26, 0), FVector(17, 17, 92), FRotator(-9, 0, 11), Color, 7.f);
		Put(Form(MatchForm::Cone), FVector(-22, -24, 0), FVector(15, 15, 70), FRotator(10, 0, -14), Color, 7.f);
		Light->SetRelativeLocation(FVector(0, 0, 70));
		break;
	case EBSMatchMark::Gate:
		Color = MatchCold;
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cube), FVector(0, 170 * Side, 150), FVector(46, 46, 300), FRotator::ZeroRotator, MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(24, 170 * Side, 150), FVector(5, 12, 250), FRotator::ZeroRotator, Color, 6.f);
		}
		Light->SetRelativeLocation(FVector(110, 0, 170));
		break;
	default:
		Color = MatchCold;
		// Obélisque sombre veiné de lumière, et son trait vers le ciel : visible par-dessus la mêlée
		Put(Form(MatchForm::Cube), FVector(0, 0, 14), FVector(104, 104, 28), FRotator(0, 45, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 120), FVector(46, 46, 190), FRotator(0, 0, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Cone), FVector(0, 0, 236), FVector(60, 60, 44), FRotator(0, 45, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 124), FVector(49, 5, 150), FRotator::ZeroRotator, Color, 12.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 124), FVector(5, 49, 150), FRotator::ZeroRotator, Color, 12.f);
		Put(Form(MatchForm::Cylinder), FVector(0, 0, 900), FVector(7, 7, 1280), FRotator::ZeroRotator, Color, 3.f);
		Light->SetRelativeLocation(FVector(0, 0, 200));
		break;
	}
	Light->SetLightColor(Color);
	Tick(0.f);
}

void ABSMatchMarker::Tint(const FLinearColor& InColor, float Glow)
{
	for (UStaticMeshComponent* Mesh : Glowing)
	{
		BSMatchShapes::Paint(Mesh, InColor, Glow);
	}
}

void ABSMatchMarker::SetOpen(bool bInOpen, bool bRift)
{
	bOpen = bInOpen;
	Color = bRift ? MatchRift : MatchCold;
	Light->SetLightColor(Color);
}

void ABSMatchMarker::Leave(float FadeS)
{
	if (FadeLeft < 0.f)
	{
		FadeTime = FMath::Max(FadeS, 0.01f);
		FadeLeft = FadeTime;
	}
}

void ABSMatchMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	float Fade = 1.f;
	if (FadeLeft >= 0.f)
	{
		FadeLeft -= DeltaSeconds;
		if (FadeLeft <= 0.f)
		{
			Destroy();
			return;
		}
		Fade = FadeLeft / FadeTime;
	}
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 2.6f);
	const float Rise = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.45f, 0.f, 1.f), 3.f);
	float Candela = 0.f;
	switch (Kind)
	{
	case EBSMatchMark::Spawn:
	{
		// Montée continue jusqu'à la sortie, puis ils se dissipent en grandissant
		const float K = Life > 0.f ? FMath::Clamp(Age / Life, 0.f, 1.f) : 1.f;
		SetActorScale3D(FVector(FMath::Lerp(1.35f, 1.f, Fade), FMath::Lerp(1.35f, 1.f, Fade), FMath::Max((0.12f + 0.88f * K) * Fade, 0.01f)));
		Tint(Color, (4.f + 16.f * K * K) * Fade);
		Candela = (2.f + 12.f * K) * Fade;
		break;
	}
	case EBSMatchMark::Gate:
		Opening = FMath::FInterpTo(Opening, bOpen ? 1.f : 0.f, DeltaSeconds, 5.f);
		SetActorScale3D(FVector(1.f, 1.f, FMath::Max(Rise * Fade, 0.01f)));
		Tint(Color, (2.f + 3.f * Pulse + 14.f * Opening) * Fade);
		Candela = (4.f + 24.f * Opening) * Fade;
		break;
	case EBSMatchMark::Rift:
		SetActorScale3D(FVector(1.f, FMath::Max(Rise * Fade * (0.92f + 0.08f * Pulse), 0.01f), FMath::Max(Rise, 0.01f)));
		Candela = (24.f + 14.f * Pulse) * Fade;
		break;
	default:
		SetActorScale3D(FVector(FMath::Max(Rise * Fade, 0.01f)));
		Candela = (8.f + 6.f * Pulse) * Fade;
		break;
	}
	Light->SetIntensity(Candela);
}
