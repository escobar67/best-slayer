#include "Progression/BSGroundPickup.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace BSGroundPickupDetail
{
	constexpr float SpinDegPerS = 171.887f; // 3 rad/s
	constexpr float PopS = 0.28f;
	constexpr float HopCm = 55.f;
	constexpr float GrowPulseS = 0.2f;
	constexpr float BobFadeS = 0.1f;
	constexpr float VanishS = 0.3f;

	/** Triangles d'une même teinte. */
	struct FFacets
	{
		TArray<FVector> Points;
		TArray<int32> Indices;
		TArray<FVector> Normals;

		/** Facette tournée vers l'extérieur (forme convexe centrée à l'origine). */
		void Tri(const FVector& A, const FVector& B, const FVector& C)
		{
			FVector N = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
			const bool bOutward = FVector::DotProduct(N, A + B + C) >= 0.0;
			if (!bOutward) { N = -N; }
			const int32 First = Points.Num();
			Points.Append({A, B, C});
			Normals.Append({N, N, N});
			// Même sens que FBSArenaMeshBuilder (validé sur capture)
			if (bOutward) { Indices.Append({First, First + 2, First + 1}); }
			else { Indices.Append({First, First + 1, First + 2}); }
		}
	};

	struct FTwoTones { FFacets Bright; FFacets Dark; };

	void BuildGem(FTwoTones& Out)
	{
		const FVector Top(0.0, 0.0, 1.3);
		const FVector Ring[4] = {FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0)};
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector& A = Ring[i];
			const FVector& B = Ring[(i + 1) % 4];
			(i % 2 == 0 ? Out.Bright : Out.Dark).Tri(Top, A, B);
			(i % 2 == 0 ? Out.Dark : Out.Bright).Tri(-Top, A, B);
		}
	}

	void BuildCoin(FTwoTones& Out)
	{
		constexpr double Half = 0.225;
		for (int32 i = 0; i < 8; ++i)
		{
			const double A0 = UE_DOUBLE_PI * 0.25 * static_cast<double>(i);
			const double A1 = UE_DOUBLE_PI * 0.25 * static_cast<double>(i + 1);
			const FVector P0(0.0, FMath::Cos(A0), FMath::Sin(A0));
			const FVector P1(0.0, FMath::Cos(A1), FMath::Sin(A1));
			const FVector Side(Half, 0.0, 0.0);
			Out.Bright.Tri(Side, P0 + Side, P1 + Side);
			Out.Bright.Tri(-Side, P0 - Side, P1 - Side);
			Out.Dark.Tri(P0 - Side, P0 + Side, P1 + Side);
			Out.Dark.Tri(P0 - Side, P1 + Side, P1 - Side);
		}
	}

	void BuildShard(FTwoTones& Out)
	{
		// Arête 1,4 × la taille, une diagonale à la verticale
		const FQuat OnCorner = FQuat::FindBetweenNormals(FVector(1.0, 1.0, 1.0).GetSafeNormal(), FVector::UpVector);
		constexpr double H = 0.7;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (const double Sign : {-1.0, 1.0})
			{
				FVector N = FVector::ZeroVector;
				FVector U = FVector::ZeroVector;
				FVector V = FVector::ZeroVector;
				N[Axis] = Sign * H;
				U[(Axis + 1) % 3] = H;
				V[(Axis + 2) % 3] = H;
				const FVector A = OnCorner.RotateVector(N - U - V);
				const FVector B = OnCorner.RotateVector(N + U - V);
				const FVector C = OnCorner.RotateVector(N + U + V);
				const FVector D = OnCorner.RotateVector(N - U + V);
				// Chaque face coupée en deux teintes : l'éclat reste lisible sous tous les angles
				Out.Bright.Tri(A, B, C);
				Out.Dark.Tri(A, C, D);
			}
		}
	}

	void Commit(UProceduralMeshComponent* Target, int32 Section, const FFacets& F, UMaterialInterface* Material)
	{
		Target->CreateMeshSection(Section, F.Points, F.Indices, F.Normals, TArray<FVector2D>(), TArray<FColor>(),
			TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		if (Material) { Target->SetMaterial(Section, Material); }
	}
}

ABSGroundPickup::ABSGroundPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Eclat"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
}

void ABSGroundPickup::Build(EBSPickupShape Shape, float SizeCm, UMaterialInterface* Body, UMaterialInterface* Glow)
{
	BSGroundPickupDetail::FTwoTones Tones;
	switch (Shape)
	{
	case EBSPickupShape::Gem: BSGroundPickupDetail::BuildGem(Tones); break;
	case EBSPickupShape::Coin: BSGroundPickupDetail::BuildCoin(Tones); break;
	case EBSPickupShape::Shard: BSGroundPickupDetail::BuildShard(Tones); break;
	}
	// Corps opaque complet, puis facettes claires juste au-dessus de sa surface
	BSGroundPickupDetail::FFacets Shell = Tones.Dark;
	const int32 First = Shell.Points.Num();
	Shell.Points.Append(Tones.Bright.Points);
	Shell.Normals.Append(Tones.Bright.Normals);
	for (const int32 Corner : Tones.Bright.Indices) { Shell.Indices.Add(First + Corner); }
	for (FVector& P : Tones.Bright.Points) { P *= 1.03; }
	BSGroundPickupDetail::Commit(Mesh, 0, Shell, Body);
	BSGroundPickupDetail::Commit(Mesh, 1, Tones.Bright, Glow);
	Size = SizeCm;
	BobCm = Shape == EBSPickupShape::Gem ? 15.f : 12.f;
	// Décalage tiré de la position : deux objets voisins ne flottent pas ensemble, sans toucher au hasard de la partie
	const FVector At = GetActorLocation();
	Clock = FMath::Fmod(FMath::Abs(static_cast<float>(At.X * 0.031 + At.Y * 0.013)), UE_TWO_PI);
	Animate(0.f);
}

void ABSGroundPickup::Grow(int32 Amount, float SizeCm)
{
	Value += FMath::Max(Amount, 0);
	Size = SizeCm;
	SinceGrow = 0.f;
}

void ABSGroundPickup::Animate(float Dt)
{
	Clock += Dt;
	Age += Dt;
	SinceGrow += Dt;
	const float In = FMath::Clamp(Age / BSGroundPickupDetail::PopS, 0.f, 1.f);
	// Jaillit de la victime : grandit en dépassant un peu, avec un petit saut
	const float Back = In - 1.f;
	const float Pop = 1.f + 2.7f * Back * Back * Back + 1.7f * Back * Back;
	const float Pulse = FMath::Max(1.f - SinceGrow / BSGroundPickupDetail::GrowPulseS, 0.f);
	const float Hop = BSGroundPickupDetail::HopCm * FMath::Sin(UE_PI * In);
	if (Magnet.bPulled) { BobShare = FMath::Max(BobShare - Dt / BSGroundPickupDetail::BobFadeS, 0.f); }
	const float Bob = BobShare * BobCm * FMath::Sin(Clock * 3.f);
	Mesh->SetRelativeScale3D(FVector(static_cast<double>(FMath::Max(Size * Pop * (1.f + 0.35f * Pulse) * Shrink, 0.01f))));
	Mesh->SetRelativeLocationAndRotation(FVector(0.0, 0.0, static_cast<double>(Hop + Bob)),
		FRotator(0.0, static_cast<double>(Clock * BSGroundPickupDetail::SpinDegPerS), 0.0));
}

bool ABSGroundPickup::Vanish(float Dt)
{
	Shrink = FMath::Max(Shrink - Dt / BSGroundPickupDetail::VanishS, 0.f);
	Animate(Dt);
	return Shrink <= 0.f;
}
