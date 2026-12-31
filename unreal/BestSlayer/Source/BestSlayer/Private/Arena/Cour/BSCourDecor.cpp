#include "Arena/Cour/BSCourDecor.h"

#include "BSCourPieces.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace BSCourWeldImpl
{
	struct FCourKey
	{
		int32 V[12];
		bool operator==(const FCourKey& O) const { return std::memcmp(V, O.V, sizeof(V)) == 0; }
	};

	struct FCourKeyHash
	{
		size_t operator()(const FCourKey& K) const
		{
			uint64 H = 1469598103934665603ull;
			for (const int32 X : K.V)
			{
				H = (H ^ static_cast<uint32>(X)) * 1099511628211ull;
			}
			return static_cast<size_t>(H ^ (H >> 29));
		}
	};

	int32 CourQuant(double V, double Steps) { return static_cast<int32>(std::lround(V * Steps)); }
}

void FBSCourSection::Weld()
{
	using namespace BSCourWeldImpl;
	const int32 Before = Vertices.Num();
	std::unordered_map<FCourKey, int32, FCourKeyHash> Seen;
	Seen.reserve(static_cast<size_t>(Before));
	FBSCourSection Out;
	Out.Triangles.Reserve(Triangles.Num());
	for (const int32 Index : Triangles)
	{
		const FVector& P = Vertices[Index];
		const FVector& N = Normals[Index];
		const FLinearColor& C = Colors[Index];
		const FVector2D& U = UV1[Index];
		const FCourKey Key{{CourQuant(P.X, 50.0), CourQuant(P.Y, 50.0), CourQuant(P.Z, 50.0), CourQuant(N.X, 500.0), CourQuant(N.Y, 500.0), CourQuant(N.Z, 500.0),
			CourQuant(C.R, 500.0), CourQuant(C.G, 500.0), CourQuant(C.B, 5000.0), CourQuant(C.A, 5000.0), CourQuant(U.X, 10.0), CourQuant(U.Y, 10.0)}};
		const auto Found = Seen.try_emplace(Key, Out.Vertices.Num());
		if (Found.second)
		{
			Out.Vertices.Add(P);
			Out.Normals.Add(N);
			Out.Tangents.Add(Tangents[Index]);
			Out.UV1.Add(U);
			Out.Colors.Add(C);
		}
		Out.Triangles.Add(Found.first->second);
	}
	*this = std::move(Out);
}

int32 FBSCourBlock::TriangleCount() const
{
	int32 Total = 0;
	for (const FBSCourSection& S : Sections)
	{
		Total += S.Triangles.Num() / 3;
	}
	return Total;
}

int32 FBSCourDecor::TriangleCount() const
{
	int32 Total = 0;
	for (const FBSCourBlock& B : Blocks)
	{
		Total += B.TriangleCount();
	}
	return Total;
}

int32 FBSCourDecor::VertexCount() const
{
	int32 Total = 0;
	for (const FBSCourBlock& B : Blocks)
	{
		for (const FBSCourSection& S : B.Sections)
		{
			Total += S.Vertices.Num();
		}
	}
	return Total;
}

const FBSCourBlock* FBSCourDecor::Find(const TCHAR* Name) const
{
	for (const FBSCourBlock& B : Blocks)
	{
		if (B.Name == Name)
		{
			return &B;
		}
	}
	return nullptr;
}

const TCHAR* FBSCourDecor::MaterialName(EBSCourMat Mat)
{
	switch (Mat)
	{
	case EBSCourMat::Sol: return TEXT("Sol");
	case EBSCourMat::Pale: return TEXT("Pale");
	case EBSCourMat::Milieu: return TEXT("Milieu");
	case EBSCourMat::Sombre: return TEXT("Sombre");
	case EBSCourMat::Lointain: return TEXT("Lointain");
	case EBSCourMat::Drap: return TEXT("Drap");
	case EBSCourMat::Bronze: return TEXT("Bronze");
	case EBSCourMat::Fer: return TEXT("Fer");
	case EBSCourMat::Cire: return TEXT("Cire");
	case EBSCourMat::Braise: return TEXT("Braise");
	case EBSCourMat::Fenetre: return TEXT("Fenetre");
	case EBSCourMat::Dalle: return TEXT("Dalle");
	case EBSCourMat::Incrustation: return TEXT("Incrustation");
	case EBSCourMat::Maconnerie: return TEXT("Maconnerie");
	case EBSCourMat::Basalte: return TEXT("Basalte");
	case EBSCourMat::PaleMobile: return TEXT("PaleMobile");
	case EBSCourMat::BronzeMobile: return TEXT("BronzeMobile");
	case EBSCourMat::Bougie: return TEXT("Bougie");
	case EBSCourMat::Flamme: return TEXT("Flamme");
	case EBSCourMat::Poussiere: return TEXT("Poussiere");
	case EBSCourMat::Escarbille: return TEXT("Escarbille");
	case EBSCourMat::Brume: return TEXT("Brume");
	case EBSCourMat::Ciel: return TEXT("Ciel");
	case EBSCourMat::Lune: return TEXT("Lune");
	case EBSCourMat::Fut: return TEXT("Fut");
	default: return TEXT("Pale");
	}
}

const TCHAR* FBSCourDecor::PlaceName(EBSCourPlace Place)
{
	switch (Place)
	{
	case EBSCourPlace::Jour: return TEXT("Jour");
	case EBSCourPlace::Observatoire: return TEXT("Obs");
	default: return TEXT("Nuit");
	}
}

bool FBSCourDecor::CanCut(EBSCourMat Mat)
{
	switch (Mat)
	{
	case EBSCourMat::Drap:         // déplacée par sa matière : une boîte serrée la ferait disparaître au bord de l'écran
	case EBSCourMat::Bougie:
	case EBSCourMat::Flamme:
	case EBSCourMat::Poussiere:
	case EBSCourMat::Escarbille:
	case EBSCourMat::Brume:        // transparente : l'ordre de tri changerait
	case EBSCourMat::Ciel:
	case EBSCourMat::PaleMobile:   // pièces qui tournent
	case EBSCourMat::BronzeMobile:
	case EBSCourMat::Lune:
		return false;
	default:
		return true;
	}
}

bool FBSCourDecor::CastsShadow(EBSCourMat Mat)
{
	switch (Mat)
	{
	case EBSCourMat::Sol:
	case EBSCourMat::Drap:   // les étoffes bougent (WPO) : dans l'ombre, elles invalideraient chaque image la carte d'ombre de toute la galerie
	case EBSCourMat::Lointain:
	case EBSCourMat::Fenetre:
	case EBSCourMat::Braise:
	case EBSCourMat::Dalle:
	case EBSCourMat::Incrustation:
	case EBSCourMat::Bougie:
	case EBSCourMat::Flamme:
	case EBSCourMat::Poussiere:
	case EBSCourMat::Escarbille:
	case EBSCourMat::Brume:
	case EBSCourMat::Ciel:
		return false;
	default:
		return true;
	}
}

float FBSCourDecor::BrazierFlicker(float Time, int32 Index)
{
	const double P = Index * 1.7;
	return static_cast<float>(1.0 + 0.09 * std::sin(Time * 9.0 + P) + 0.06 * std::sin(Time * 23.0 + P * 2.3));
}

void FBSCourDecor::Build(const FBSCourLayout& Layout, FBSCourDecor& Out)
{
	Out.Blocks.Reset();
	Out.Lights.Reset();
	if (Layout.IsObservatory())
	{
		BuildObservatory(Layout, Out);
	}
	else
	{
		BuildCourt(Layout, Out);
	}
	for (FBSCourBlock& B : Out.Blocks)
	{
		for (FBSCourSection& S : B.Sections)
		{
			S.Weld();
		}
	}
}

void FBSCourDecor::BuildRelief(const FBSCourLayout& Layout, FBSCourDecor& Out)
{
	Out.Blocks.Reset();
	Out.Lights.Reset();
	if (Layout.IsObservatory())
	{
		return;
	}
	Out.Blocks.AddDefaulted();
	Out.Blocks[0].Name = TEXT("Relief");
	FillRelief(Layout, Out.Blocks[0]);
	for (FBSCourSection& S : Out.Blocks[0].Sections)
	{
		S.Weld();
	}
}

// --- Collisions ---------------------------------------------------------------------------------------------------------

namespace BSCourCollisionImpl
{
	void CourBox(FBSCourCollision& Out, const TCHAR* Name, const FVector& C, const FVector& Size, double RotRad = 0.0)
	{
		FBSCourBox B;
		B.Name = Name;
		B.Center = BSRadomeSpace::ToUnreal(C);
		B.HalfExtent = FVector(Size.Z, Size.X, Size.Y) * 50.0;
		B.YawDeg = static_cast<float>(-RotRad * 180.0 / BSCourMesh::CourPi);
		Out.Boxes.Add(B);
	}

	void CourHull(FBSCourCollision& Out, const TCHAR* Name, const TArray<FVector2D>& Low, double Y0, const TArray<FVector2D>& High, double Y1)
	{
		FBSCourHull H;
		H.Name = Name;
		for (const FVector2D& P : Low)
		{
			H.Points.Add(BSRadomeSpace::ToUnreal(FVector(P.X, Y0, P.Y)));
		}
		for (const FVector2D& P : High)
		{
			H.Points.Add(BSRadomeSpace::ToUnreal(FVector(P.X, Y1, P.Y)));
		}
		Out.Hulls.Add(H);
	}

	TArray<FVector2D> CourRound(const FVector2D& C, double R, int32 Sides)
	{
		TArray<FVector2D> Out;
		for (int32 k = 0; k < Sides; ++k)
		{
			const double A = BSCourMesh::CourTau * k / Sides;
			Out.Add(FVector2D(C.X + std::cos(A) * R, C.Y + std::sin(A) * R));
		}
		return Out;
	}

	/** Sol en grille ; les suites de cases plates ne font qu'un rectangle (`arena_terrain.gd > _build_floor`). */
	void CourFloor(const FBSCourLayout& L, FBSCourCollision& Out)
	{
		const double Half = L.Rules.HalfSize + 1.0, Step = L.Rules.GridStep;
		const int32 N = static_cast<int32>(std::ceil(Half * 2.0 / Step));
		auto H = [&](int32 i, int32 j) { return L.GroundHeight(FVector2D(-Half + i * Step, -Half + j * Step)); };
		auto Quad = [&](double X0, double X1, double Z0, double Z1, double A, double B, double C, double D)
		{
			const int32 First = Out.FloorVertices.Num();
			Out.FloorVertices.Add(BSRadomeSpace::ToUnreal(FVector(X0, A, Z0)));
			Out.FloorVertices.Add(BSRadomeSpace::ToUnreal(FVector(X1, B, Z0)));
			Out.FloorVertices.Add(BSRadomeSpace::ToUnreal(FVector(X1, C, Z1)));
			Out.FloorVertices.Add(BSRadomeSpace::ToUnreal(FVector(X0, D, Z1)));
			// tourné vers le haut dans le repère d'Unreal
			for (const int32 i : {0, 2, 1, 0, 3, 2})
			{
				Out.FloorTriangles.Add(First + i);
			}
		};
		for (int32 j = 0; j < N; ++j)
		{
			int32 Run = -1;
			for (int32 i = 0; i <= N; ++i)
			{
				const bool bFlat = i < N && H(i, j) == 0.0 && H(i + 1, j) == 0.0 && H(i, j + 1) == 0.0 && H(i + 1, j + 1) == 0.0;
				if (bFlat && Run < 0)
				{
					Run = i;
				}
				const double Z0 = -Half + j * Step;
				if (!bFlat && Run >= 0)
				{
					Quad(-Half + Run * Step, -Half + i * Step, Z0, Z0 + Step, 0, 0, 0, 0);
					Run = -1;
				}
				if (!bFlat && i < N)
				{
					Quad(-Half + i * Step, -Half + (i + 1) * Step, Z0, Z0 + Step, H(i, j), H(i + 1, j), H(i + 1, j + 1), H(i, j + 1));
				}
			}
		}
	}
}

void FBSCourCollision::Build(const FBSCourLayout& L, FBSCourCollision& Out)
{
	using namespace BSCourCollisionImpl;
	Out = FBSCourCollision();
	const double Half = L.InnerHalf();
	const double Side = Half * 2.0 + 2.0;
	constexpr double WallH = 8.0;
	for (const double S : {-1.0, 1.0})
	{
		CourBox(Out, S < 0 ? TEXT("MurNord") : TEXT("MurSud"), FVector(0, WallH * 0.5, S * (Half + 0.5)), FVector(Side, WallH, 1.0));
		CourBox(Out, S < 0 ? TEXT("MurOuest") : TEXT("MurEst"), FVector(S * (Half + 0.5), WallH * 0.5, 0), FVector(1.0, WallH, Side));
	}
	if (L.IsObservatory())
	{
		CourBox(Out, TEXT("Sol"), FVector(0, -0.5, 0), FVector(Side, 1.0, Side));
		for (const FVector2D& P : L.ObsPlinths)
		{
			const TArray<FVector2D> Ring = CourRound(P, L.ObsPlinthRadius, 24);
			CourHull(Out, TEXT("Socle"), Ring, 0.0, Ring, L.ObsPlinthHeight);
		}
		return;
	}
	CourFloor(L, Out);
	// filet sous le sol maillé : rien ne tombe dans le vide, même très vite
	CourBox(Out, TEXT("Filet"), FVector(0, -1.5, 0), FVector(Side, 1.0, Side));
	const double Wall = L.Rules.HalfSize + 1.0;
	for (const FBSCourFeature& F : L.Features)
	{
		switch (F.Kind)
		{
		case EBSCourFeature::Dais:
			CourHull(Out, TEXT("Estrade"), F.DaisOutline(F.Run), -0.05, F.DaisOutline(0.0), F.Height);
			break;
		case EBSCourFeature::Terrace:
			CourHull(Out, TEXT("Terrasse"), FBSCourFeature::TerraceOutline(F.Side, F.InnerEdge, Wall, F.HalfLength + F.Run), -0.05,
				FBSCourFeature::TerraceOutline(F.Side, F.InnerEdge + F.Run, Wall, F.HalfLength), F.Height);
			break;
		case EBSCourFeature::Plinth:
			CourBox(Out, TEXT("Socle"), FVector(F.Pos.X, F.Size.Y * 0.5, F.Pos.Y), F.Size, F.Rot);
			break;
		case EBSCourFeature::Stump:
		{
			const TArray<FVector2D> Ring = CourRound(F.Pos, F.Radius, 16);
			CourHull(Out, TEXT("Fut"), Ring, 0.0, Ring, F.Height);
			break;
		}
		default:
			break;   // bassin : porté par le sol maillé
		}
	}
}
