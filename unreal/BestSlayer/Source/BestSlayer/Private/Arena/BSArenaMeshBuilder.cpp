#include "Arena/BSArenaMeshBuilder.h"

namespace
{
	/**
	 * Convention d'Unreal pour une face visible : normale = (B - A) ^ (C - A) dirigée vers l'observateur.
	 * Si les captures montrent les faces retournées, mettre à true (un seul endroit à changer).
	 */
	// Validé sur les captures du 2026-12-21 : à false, sol invisible et îlots vus de l'intérieur (faces retournées).
	constexpr bool bFlipWinding = true;

	/** UV en mètres par projection sur le plan le plus proche de la face, et tangente le long du U. */
	void PlanarUV(const FVector& P, const FVector& N, FVector2D& OutUV, FVector& OutTangent)
	{
		const FVector A = N.GetAbs();
		if (A.Z >= A.X && A.Z >= A.Y)
		{
			OutUV = FVector2D(P.Y, -P.X) / 100.0;
			OutTangent = FVector(0, 1, 0);
		}
		else if (A.X >= A.Y)
		{
			OutUV = FVector2D(P.Y * FMath::Sign(N.X), -P.Z) / 100.0;
			OutTangent = FVector(0, FMath::Sign(N.X), 0);
		}
		else
		{
			OutUV = FVector2D(-P.X * FMath::Sign(N.Y), -P.Z) / 100.0;
			OutTangent = FVector(-FMath::Sign(N.Y), 0, 0);
		}
	}
}

void FBSArenaMeshBuilder::AddTri(const FVector& A, const FVector& B, const FVector& C)
{
	FVector N = FVector::CrossProduct(B - A, C - A);
	if (N.SizeSquared() < UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	N.Normalize();
	const int32 Base = Vertices.Num();
	for (const FVector& P : {A, B, C})
	{
		FVector2D UV;
		FVector T;
		PlanarUV(P, N, UV, T);
		Vertices.Add(P);
		Normals.Add(N);
		UV0.Add(UV);
		Tangents.Add(FProcMeshTangent(T, false));
	}
	if (bFlipWinding)
	{
		Triangles.Append({Base, Base + 2, Base + 1});
	}
	else
	{
		Triangles.Append({Base, Base + 1, Base + 2});
	}
}

void FBSArenaMeshBuilder::AddQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
{
	AddTri(A, B, C);
	AddTri(A, C, D);
}

namespace
{
	/** Quad orienté : remet les sommets dans le bon ordre pour que la face regarde vers Outward. */
	void QuadFacing(FBSArenaMeshBuilder& M, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward)
	{
		if (FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Outward) >= 0.0)
		{
			M.AddQuad(A, B, C, D);
		}
		else
		{
			M.AddQuad(A, D, C, B);
		}
	}

	void TriFacing(FBSArenaMeshBuilder& M, const FVector& A, const FVector& B, const FVector& C, const FVector& Outward)
	{
		if (FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Outward) >= 0.0)
		{
			M.AddTri(A, B, C);
		}
		else
		{
			M.AddTri(A, C, B);
		}
	}
}

void FBSArenaMeshBuilder::AddBox(const FVector& Center, const FVector& HalfExtent, float YawDeg, float RollDeg)
{
	const FTransform Xf(FRotator(0.f, YawDeg, RollDeg), Center);
	auto P = [&](double X, double Y, double Z) { return Xf.TransformPosition(FVector(X, Y, Z) * HalfExtent); };
	auto Dir = [&](double X, double Y, double Z) { return Xf.TransformVectorNoScale(FVector(X, Y, Z)); };
	QuadFacing(*this, P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1), Dir(1, 0, 0));
	QuadFacing(*this, P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), Dir(-1, 0, 0));
	QuadFacing(*this, P(-1, 1, -1), P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), Dir(0, 1, 0));
	QuadFacing(*this, P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), Dir(0, -1, 0));
	QuadFacing(*this, P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), Dir(0, 0, 1));
	QuadFacing(*this, P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), P(1, -1, -1), Dir(0, 0, -1));
}

void FBSArenaMeshBuilder::AddBoxUV(const FVector& Center, const FVector& HalfExtent, float YawDeg,
	TFunctionRef<FVector2D(const FVector&)> MapUV)
{
	const int32 First = Vertices.Num();
	AddBox(Center, HalfExtent, YawDeg);
	const FTransform Xf(FRotator(0.f, YawDeg, 0.f), Center);
	for (int32 v = First; v < Vertices.Num(); ++v)
	{
		const FVector L = Xf.InverseTransformPosition(Vertices[v]) / HalfExtent.ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
		UV0[v] = MapUV((L + FVector::OneVector) * 0.5);
	}
}

void FBSArenaMeshBuilder::AddPrism(const FVector& Base, float RadiusBottom, float RadiusTop, float Height, int32 Sides, float AngleDeg)
{
	Sides = FMath::Max(Sides, 3);
	const FVector Top = Base + FVector(0, 0, Height);
	for (int32 k = 0; k < Sides; ++k)
	{
		const float A0 = FMath::DegreesToRadians(AngleDeg) + 2.f * PI * k / Sides;
		const float A1 = FMath::DegreesToRadians(AngleDeg) + 2.f * PI * (k + 1) / Sides;
		const FVector D0(FMath::Cos(A0), FMath::Sin(A0), 0), D1(FMath::Cos(A1), FMath::Sin(A1), 0);
		const FVector Out = (D0 + D1).GetSafeNormal();
		QuadFacing(*this, Base + D0 * RadiusBottom, Base + D1 * RadiusBottom, Top + D1 * RadiusTop, Top + D0 * RadiusTop, Out);
		TriFacing(*this, Top, Top + D0 * RadiusTop, Top + D1 * RadiusTop, FVector::UpVector);
		TriFacing(*this, Base, Base + D1 * RadiusBottom, Base + D0 * RadiusBottom, FVector::DownVector);
	}
}

void FBSArenaMeshBuilder::AddTube(const FVector& From, const FVector& To, float Radius, int32 Sides)
{
	const FVector Axis = (To - From).GetSafeNormal();
	if (Axis.IsNearlyZero())
	{
		return;
	}
	FVector U, V;
	Axis.FindBestAxisVectors(U, V);
	for (int32 k = 0; k < Sides; ++k)
	{
		const float A0 = 2.f * PI * k / Sides, A1 = 2.f * PI * (k + 1) / Sides;
		const FVector D0 = U * FMath::Cos(A0) + V * FMath::Sin(A0);
		const FVector D1 = U * FMath::Cos(A1) + V * FMath::Sin(A1);
		QuadFacing(*this, From + D0 * Radius, From + D1 * Radius, To + D1 * Radius, To + D0 * Radius, (D0 + D1).GetSafeNormal());
	}
}

void FBSArenaMeshBuilder::AddOgive(TFunctionRef<FVector(const FVector&)> ToWorld, float CenterX, float BaseY, float Span, float ZFront, float ZBack)
{
	const float W = Span * 0.5f;
	const float R = Span * 0.85f;
	const float Key = FMath::Sqrt(R * R - (R - W) * (R - W));
	// Arc gauche : centre (CenterX - W + R, BaseY), de la naissance gauche à la clé ; arc droit symétrique.
	constexpr int32 Steps = 10;
	TArray<FVector2D> Curve;
	const float AKey = FMath::Atan2(Key, W - R);   // angle de la clé vu du centre de l'arc gauche
	for (int32 i = 0; i <= Steps; ++i)
	{
		const float A = FMath::Lerp(PI, AKey, static_cast<float>(i) / Steps);
		Curve.Add(FVector2D(CenterX - W + R + R * FMath::Cos(A), BaseY + R * FMath::Sin(A)));
	}
	for (int32 i = Steps - 1; i >= 0; --i)
	{
		const FVector2D L = Curve[i];
		Curve.Add(FVector2D(2.f * CenterX - L.X, L.Y));
	}
	const float TopY = BaseY + Key;
	auto P = [&](float X, float Y, float Z) { return ToWorld(FVector(X, Y, Z)); };
	// Sens « vers la cour » et « vers l'alcôve » dans le monde, et vers le bas (intrados)
	const FVector ToCourt = (P(CenterX, BaseY, ZFront) - P(CenterX, BaseY, ZBack)).GetSafeNormal();
	for (int32 i = 0; i + 1 < Curve.Num(); ++i)
	{
		const FVector2D A = Curve[i], B = Curve[i + 1];
		// écoinçons : bandes verticales entre la courbe et le haut, faces avant et arrière
		QuadFacing(*this, P(A.X, A.Y, ZFront), P(B.X, B.Y, ZFront), P(B.X, TopY, ZFront), P(A.X, TopY, ZFront), ToCourt);
		QuadFacing(*this, P(A.X, A.Y, ZBack), P(B.X, B.Y, ZBack), P(B.X, TopY, ZBack), P(A.X, TopY, ZBack), -ToCourt);
		// intrados : face qui regarde vers l'intérieur de l'ouverture (vers le centre bas de l'arc)
		const FVector2D Mid = (A + B) * 0.5f;
		const FVector Inward = (P(CenterX, BaseY, ZFront) - P(Mid.X, Mid.Y, ZFront)).GetSafeNormal();
		QuadFacing(*this, P(A.X, A.Y, ZFront), P(A.X, A.Y, ZBack), P(B.X, B.Y, ZBack), P(B.X, B.Y, ZFront), Inward);
	}
}

void FBSArenaMeshBuilder::Commit(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Material) const
{
	if (!Mesh || IsEmpty())
	{
		return;
	}
	Mesh->CreateMeshSection(Section, Vertices, Triangles, Normals, UV0, TArray<FColor>(), Tangents, /*bCreateCollision*/ false);
	if (Material)
	{
		Mesh->SetMaterial(Section, Material);
	}
}
