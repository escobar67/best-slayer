#include "Match/BSMatchMarker.h"

#include "BSMatchShapes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	using MatchForm = BSMatchShapes::EForm;
	const FLinearColor MatchRift = FLinearColor(FColor(164, 92, 255));  // #a45cff, la Faille
	const FLinearColor MatchGold = FLinearColor(FColor(255, 201, 60));  // #ffc93c, les récompenses
	const FLinearColor MatchCold = FLinearColor(FColor(158, 198, 206)); // acier froid du HUD
	const FLinearColor MatchStone(0.03f, 0.032f, 0.038f);
	const FLinearColor MatchWood(0.055f, 0.036f, 0.022f);
	const FLinearColor MatchIron(0.045f, 0.043f, 0.042f);
	const FLinearColor MatchCloth(0.10f, 0.052f, 0.028f);
	/** Retour du héros : durée du trait de lumière (s). */
	constexpr float MatchReturnBeamS = 0.9f;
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

void ABSMatchMarker::PutBeam()
{
	Put(static_cast<int32>(MatchForm::Cylinder), FVector(0, 0, 1000), FVector(7, 7, 1200), FRotator::ZeroRotator, Color, 3.f);
}

void ABSMatchMarker::SetTitle(const FString& Words)
{
	if (Words.IsEmpty() || Title)
	{
		return;
	}
	Title = NewObject<UTextRenderComponent>(this, TEXT("Title"));
	Title->SetupAttachment(Base);
	Title->SetUsingAbsoluteScale(true);
	Title->SetUsingAbsoluteRotation(true);
	Title->SetHorizontalAlignment(EHTA_Center);
	Title->SetVerticalAlignment(EVRTA_TextCenter);
	Title->SetWorldSize(40.f);
	if (UMaterialInterface* Unlit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Title->SetTextMaterial(Unlit);
	}
	Title->SetTextRenderColor(Color.ToFColorSRGB());
	Title->SetText(FText::FromString(Words));
	Title->SetCastShadow(false);
	Title->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Title->RegisterComponent();
	Title->SetRelativeLocation(FVector(0.f, 0.f, 350.f));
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
	case EBSMatchMark::Altar:
		Color = MatchCold;
		Put(Form(MatchForm::Cube), FVector(0, 0, 9), FVector(190, 250, 18), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 26), FVector(140, 200, 18), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 68), FVector(62, 110, 72), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 110), FVector(88, 150, 14), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(45, 0, 110), FVector(3, 134, 4), FRotator::ZeroRotator, Color, 12.f);
		for (const float Side : {-1.f, 1.f})
		{
			// Cornes : deux tronçons qui se referment au-dessus de la dalle
			Put(Form(MatchForm::Cube), FVector(-22, 104 * Side, 110), FVector(30, 30, 200), FRotator(0, 0, 6 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cone), FVector(-22, 82 * Side, 262), FVector(30, 30, 130), FRotator(0, 0, -26 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(-5, 104 * Side, 110), FVector(4, 6, 150), FRotator(0, 0, 6 * Side), Color, 9.f);
		}
		FloatZ = 176.f;
		Floating = Put(Form(MatchForm::Cube), FVector(0, 0, FloatZ), FVector(26, 26, 26), FRotator(45, 0, 35), Color, 18.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(50, 0, 180));
		break;
	case EBSMatchMark::Merchant:
	{
		Color = MatchGold;
		Put(Form(MatchForm::Cube), FVector(20, 0, 44), FVector(66, 220, 88), FRotator::ZeroRotator, MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(22, 0, 92), FVector(84, 244, 8), FRotator::ZeroRotator, MatchIron, 0.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cylinder), FVector(-60, 112 * Side, 140), FVector(9, 9, 280), FRotator::ZeroRotator, MatchIron, 0.f);
			Put(Form(MatchForm::Cylinder), FVector(66, 112 * Side, 118), FVector(9, 9, 236), FRotator::ZeroRotator, MatchIron, 0.f);
			// Lanternes pendues sous l'auvent
			Put(Form(MatchForm::Cube), FVector(74, 92 * Side, 208), FVector(16, 16, 24), FRotator::ZeroRotator, Color, 16.f);
		}
		// Auvent en pans inégaux, qui descend vers le client
		for (int32 i = 0; i < 5; ++i)
		{
			Put(Form(MatchForm::Cube), FVector(4, -104.f + 52.f * i, 262.f - (i % 2) * 4.f), FVector(164, 50, 5), FRotator(-17, 0, 0), i % 2 == 0 ? MatchCloth : MatchIron, 0.f);
		}
		Put(Form(MatchForm::Cube), FVector(20, -66, 106), FVector(26, 30, 20), FRotator(0, 18, 0), MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(24, 4, 110), FVector(20, 20, 28), FRotator(0, -24, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Sphere), FVector(20, 68, 108), FVector(26, 26, 26), FRotator::ZeroRotator, MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(-20, 166, 28), FVector(56, 60, 56), FRotator(0, 14, 0), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-26, 162, 74), FVector(40, 42, 36), FRotator(0, -20, 0), MatchWood, 0.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(110, 0, 190));
		break;
	}
	case EBSMatchMark::Convoy:
	{
		Color = MatchGold;
		// Avant vers +X ; une roue avant cassée fait piquer le plateau
		const FRotator Lean(-5, 0, 7);
		Put(Form(MatchForm::Cube), FVector(0, 0, 80), FVector(300, 170, 22), Lean, MatchWood, 0.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cube), FVector(0, 82 * Side, 112 - 10 * Side), FVector(296, 9, 44), Lean, MatchIron, 0.f);
			for (const float End : {-1.f, 1.f})
			{
				const bool bBroken = Side > 0.f && End > 0.f;
				Put(Form(MatchForm::Cylinder), FVector(102 * End, (bBroken ? 134.f : 104.f) * Side, bBroken ? 42.f : 45.f), FVector(90, 90, 16),
					bBroken ? FRotator(0, 24, -62) : FRotator(0, 0, 90), MatchIron, 0.f);
			}
		}
		Put(Form(MatchForm::Cylinder), FVector(204, 22, 58), FVector(12, 12, 130), FRotator(68, 0, 0), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-74, -22, 136), FVector(84, 84, 74), FRotator(-5, 9, 7), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-74, -22, 138), FVector(87, 87, 6), FRotator(-5, 9, 7), Color, 9.f);
		Put(Form(MatchForm::Cube), FVector(24, 24, 118), FVector(72, 66, 54), FRotator(-5, -16, 7), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(24, 24, 120), FVector(75, 69, 5), FRotator(-5, -16, 7), Color, 9.f);
		Put(Form(MatchForm::Cylinder), FVector(-140, 74, 178), FVector(7, 7, 170), FRotator(-5, 0, 7), MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(-131, 86, 264), FVector(18, 18, 28), FRotator::ZeroRotator, Color, 16.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(-100, 60, 240));
		break;
	}
	case EBSMatchMark::Breach:
		Color = MatchRift;
		// Rocher fendu en deux, la lueur dans la cassure : pas encore ouvert, donc plus bas et plus massif que le portail
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cone), FVector(0, 62 * Side, 92), FVector(118, 92, 210), FRotator(0, 0, 13 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cone), FVector(26, 118 * Side, 44), FVector(72, 66, 104), FRotator(-14, 0, 30 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(-34, 96 * Side, 26), FVector(74, 70, 58), FRotator(12, 30 * Side, 10 * Side), MatchStone, 0.f);
		}
		Put(Form(MatchForm::Cube), FVector(0, -5, 40), FVector(16, 13, 84), FRotator(0, 0, 14), Color, 14.f);
		Put(Form(MatchForm::Cube), FVector(0, 4, 106), FVector(16, 10, 72), FRotator(0, 0, -17), Color, 14.f);
		Put(Form(MatchForm::Cube), FVector(0, -3, 168), FVector(14, 7, 66), FRotator(0, 0, 11), Color, 14.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(70, 0, 110));
		break;
	case EBSMatchMark::Return:
		Color = MatchCold;
		Put(Form(MatchForm::Cylinder), FVector(0, 0, 700), FVector(46, 46, 1400), FRotator::ZeroRotator, Color, 14.f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float Turn = 90.f * static_cast<float>(i);
			const FVector Out = FRotator(0.f, Turn, 0.f).Vector() * 74.f;
			Put(Form(MatchForm::Cone), FVector(Out.X, Out.Y, i % 2 == 0 ? 70.f : 118.f), FVector(9, 9, 54), FRotator(0, Turn, 0), Color, 12.f);
		}
		Light->SetRelativeLocation(FVector(0, 0, 150));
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
	case EBSMatchMark::Return:
	{
		// Le trait s'éteint vite ; les éclats tournent jusqu'à la fin de la protection, puis s'écartent
		if (FadeLeft < 0.f && Age >= Life) { Leave(0.35f); }
		const float Beam = FMath::Square(1.f - FMath::Clamp(Age / MatchReturnBeamS, 0.f, 1.f));
		if (Glowing.Num() > 0) { BSMatchShapes::Resize(Glowing[0], FVector(FMath::Max(46.f * Beam, 0.1f), FMath::Max(46.f * Beam, 0.1f), 1400.f)); }
		SetActorScale3D(FVector(FMath::Lerp(1.6f, 1.f, Fade), FMath::Lerp(1.6f, 1.f, Fade), 1.f));
		SetActorRotation(FRotator(0.f, Age * 210.f, 0.f));
		Tint(Color, 14.f * Fade);
		Candela = (6.f + 60.f * Beam) * Fade;
		break;
	}
	case EBSMatchMark::Rift:
		if (Fade < 1.f) { Tint(Color, 14.f * Fade); }
		SetActorScale3D(FVector(1.f, FMath::Max(Rise * Fade * (0.92f + 0.08f * Pulse), 0.01f), FMath::Max(Rise, 0.01f)));
		Candela = (24.f + 14.f * Pulse) * Fade;
		break;
	default:
		if (Fade < 1.f) { Tint(Color, 12.f * Fade); }
		if (Floating)
		{
			Floating->SetRelativeLocationAndRotation(FVector(0.f, 0.f, FloatZ + 7.f * FMath::Sin(Age * 1.7f)), FRotator(45.f, Age * 40.f, 35.f));
		}
		SetActorScale3D(FVector(FMath::Max(Rise * Fade, 0.01f)));
		Candela = (8.f + 6.f * Pulse) * Fade;
		break;
	}
	Light->SetIntensity(Candela);
	const APlayerController* Player = Title && GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (Player && Player->PlayerCameraManager)
	{
		const FRotator View = Player->PlayerCameraManager->GetCameraRotation();
		Title->SetWorldRotation(FRotator(-View.Pitch, View.Yaw + 180.f, 0.f));
	}
	if (Title && Fade < 1.f) { Title->SetWorldSize(40.f * Fade); }
}
