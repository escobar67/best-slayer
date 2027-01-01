// Compte ce que la carte graphique reçoit pour une image de vague : triangles et appels de dessin du décor et des ennemis, avant et
// après la découpe du décor de la Cour (BSDecorCells), et par niveau de qualité. Lancé par mesure_image.sh. Ne mesure pas des millisecondes.
//
// Même règle qu'Unreal : un composant dont la boîte touche le champ de la caméra est envoyé en entier ; pour une page d'ombre, un
// composant dont la boîte touche la page est redessiné en entier. L'occultation (un mur qui cache un autre) n'est pas comptée.
// Les appels sont ceux d'UNE passe : la profondeur et la couleur en font chacune autant. Une page d'ombre que rien ne change reste en
// mémoire : la baisse par page n'est pas une baisse par image.
#include "Arena/BSArenaLayout.h"
#include "Arena/BSDecorCells.h"
#include "Arena/Cour/BSCourDecor.h"
#include "Arena/Cour/BSCourTestData.h"
#include "Arena/Radome/BSRadomeDecor.h"
#include "BSRadomeJsonFixture.h"
#include "Core/BSQualityTiers.h"
#include "Presentation/BSFarCrowd.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

namespace
{
	/** hero_controller.json > camera ; presentation.json > camera. */
	constexpr double ArmCm = 390.0, PivotCm = 160.0, ShoulderCm = 110.0, PitchDeg = -10.0, VerticalFovDeg = 70.0, Wide = 16.0 / 9.0;
	constexpr double Pi = 3.14159265358979;
	/** Triangles d'un ennemi à chaque niveau : LOD0 compté dans les GLB, LOD1 et LOD2 de tools/models.json > lod_triangles. */
	constexpr int FoeTriangles[3] = {19800, 5000, 1800};
	constexpr int Foes = 60;
	/** Côté d'une page d'ombre étudiée, cm. */
	constexpr double PageCm = 400.0;

	double Dot(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	FVector Cross(const FVector& A, const FVector& B) { return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
	FVector Unit(const FVector& A) { return A / std::sqrt(Dot(A, A)); }

	/** Composant : sa boîte dans le monde et ce qu'il coûte. */
	struct FPiece { FVector Min, Max; long Triangles = 0; int Draws = 0; bool bShadow = false; };

	struct FCamera
	{
		FVector Eye, Normals[5];   // quatre côtés et le plan proche, vers l'intérieur
		FCamera(const FVector& Hero, double YawDeg)
		{
			const double Y = YawDeg * Pi / 180.0, P = PitchDeg * Pi / 180.0;
			const FVector F(std::cos(P) * std::cos(Y), std::cos(P) * std::sin(Y), std::sin(P)), R(-std::sin(Y), std::cos(Y), 0.0), U = Cross(F, R);
			Eye = Hero + FVector(0, 0, PivotCm) - F * ArmCm + R * ShoulderCm;
			const double V = std::tan(VerticalFovDeg * Pi / 360.0), H = V * Wide;
			Normals[0] = Unit(F * H + R); Normals[1] = Unit(F * H - R); Normals[2] = Unit(F * V + U); Normals[3] = Unit(F * V - U); Normals[4] = F;
		}
		bool Sees(const FVector& Min, const FVector& Max) const
		{
			for (const FVector& N : Normals)
			{
				const FVector Far(N.X > 0 ? Max.X : Min.X, N.Y > 0 ? Max.Y : Min.Y, N.Z > 0 ? Max.Z : Min.Z);
				if (Dot(N, Far - Eye) < 0.0) { return false; }
			}
			return true;
		}
	};

	struct FTotal { double Triangles = 0, Draws = 0, Worst = 0, Page = 0, WorstPage = 0, PageDraws = 0; int Pieces = 0; };

	FPiece Boxed(const TArray<FVector>& V, const TArray<int32>& T, FPiece P)
	{
		for (int32 I = 0; I < T.Num(); ++I)
		{
			const FVector& A = V[T[I]];
			if (P.Triangles == 0 && I == 0) { P.Min = A; P.Max = A; }
			P.Min = FVector(std::min(P.Min.X, A.X), std::min(P.Min.Y, A.Y), std::min(P.Min.Z, A.Z));
			P.Max = FVector(std::max(P.Max.X, A.X), std::max(P.Max.Y, A.Y), std::max(P.Max.Z, A.Z));
		}
		P.Triangles += T.Num() / 3; ++P.Draws;
		return P;
	}

	FTotal Measure(const std::vector<FPiece>& Pieces, double HalfCm, const FVector& Light)
	{
		FTotal Out;
		Out.Pieces = static_cast<int>(Pieces.size());
		int Views = 0, Pages = 0;
		for (int X = -2; X <= 2; ++X) for (int Y = -2; Y <= 2; ++Y) for (int A = 0; A < 16; ++A)
		{
			const FCamera Camera(FVector(X * HalfCm * 0.35, Y * HalfCm * 0.35, 0.0), A * 22.5);
			double Seen = 0;
			for (const FPiece& P : Pieces) { if (Camera.Sees(P.Min, P.Max)) { Seen += static_cast<double>(P.Triangles); Out.Draws += P.Draws; } }
			Out.Triangles += Seen; Out.Worst = std::max(Out.Worst, Seen); ++Views;
		}
		const FVector R = Unit(Cross(FVector(0, 0, 1), Light)), U = Cross(Light, R);
		for (double X = -HalfCm; X <= HalfCm; X += PageCm) for (double Y = -HalfCm; Y <= HalfCm; Y += PageCm)
		{
			const FVector At(X, Y, 0.0);
			const double Pr = Dot(At, R), Pu = Dot(At, U);
			double Sent = 0;
			for (const FPiece& P : Pieces)
			{
				if (!P.bShadow) { continue; }
				const FVector C = (P.Min + P.Max) * 0.5, E = (P.Max - P.Min) * 0.5;
				const double Er = std::fabs(R.X) * E.X + std::fabs(R.Y) * E.Y + std::fabs(R.Z) * E.Z, Eu = std::fabs(U.X) * E.X + std::fabs(U.Y) * E.Y + std::fabs(U.Z) * E.Z;
				if (std::fabs(Dot(C, R) - Pr) <= Er + PageCm * 0.5 && std::fabs(Dot(C, U) - Pu) <= Eu + PageCm * 0.5) { Sent += static_cast<double>(P.Triangles); Out.PageDraws += P.Draws; }
			}
			Out.Page += Sent; Out.WorstPage = std::max(Out.WorstPage, Sent); ++Pages;
		}
		Out.Triangles /= Views; Out.Draws /= Views; Out.Page /= Pages; Out.PageDraws /= Pages;
		return Out;
	}

	void AddCells(std::vector<FPiece>& Out, const TArray<FBSDecorSource>& Sources, const FBSDecorCellRule& Rule, bool bShadow)
	{
		for (const FBSDecorCell& Cell : BSDecorCells::Split(Sources, Rule))
		{
			FPiece P; P.Min = Cell.Min; P.Max = Cell.Max; P.Triangles = Cell.TriangleCount(); P.Draws = Cell.Parts.Num(); P.bShadow = bShadow;
			Out.push_back(P);
		}
	}

	void Say(const char* Name, const FTotal& A, const FTotal& B)
	{
		std::printf("%-12s avant : %4d composants, image %7.0f triangles (pire %7.0f), %4.0f appels ; page d'ombre %7.0f (pire %7.0f), %3.0f appels\n", Name, A.Pieces, A.Triangles, A.Worst, A.Draws, A.Page, A.WorstPage, A.PageDraws);
		std::printf("%-12s après : %4d composants, image %7.0f triangles (pire %7.0f), %4.0f appels ; page d'ombre %7.0f (pire %7.0f), %3.0f appels\n", "", B.Pieces, B.Triangles, B.Worst, B.Draws, B.Page, B.WorstPage, B.PageDraws);
	}

	/** Tirage fixe : deux lancements donnent les mêmes nombres. */
	double Dice() { static unsigned State = 20261231u; State = State * 1664525u + 1013904223u; return static_cast<double>(State >> 8) / 16777216.0; }

	void Crowd(const FBSFarCrowd& Base, const FBSQualityTiers& Tiers)
	{
		// 60 ennemis entre 2 et 26 m du héros, serrés vers lui comme en vague
		std::vector<FVector> At;
		for (int I = 0; I < Foes; ++I) { const double D = 200.0 + 2400.0 * Dice(), A = 2 * Pi * Dice(); At.push_back(FVector(D * std::cos(A), D * std::sin(A), 0.0)); }
		const float Fov = static_cast<float>(2.0 * std::atan(std::tan(VerticalFovDeg * Pi / 360.0) * Wide) * 180.0 / Pi);
		for (int Level = 3; Level >= 0; --Level)
		{
			FBSFarCrowd Far = Base;
			Far.Reach = FBSQualityTiers::At(Tiers.FoeReach, Level);
			double Image = 0, All = 0;
			for (int A = 0; A < 16; ++A)
			{
				const FCamera Camera(FVector(0, 0, 0), A * 22.5);
				for (const FVector& P : At)
				{
					const int T = FoeTriangles[Far.LevelOf(FBSFarCrowd::SeenM(std::sqrt(Dot(Camera.Eye - P - FVector(0, 0, 90), Camera.Eye - P - FVector(0, 0, 90))), Fov), 0, 3)];
					All += T;
					if (Camera.Sees(P - FVector(75, 75, 0), P + FVector(75, 75, 200))) { Image += T; }
				}
			}
			std::printf("60 ennemis   qualité %d : image %7.0f triangles, tous %7.0f ; particules de coup %3.0f %%\n", Level, Image / 16, All / 16, 100.0 * FBSQualityTiers::At(Tiers.FxDensity, Level));
		}
	}
}

int main(int Argc, char** Argv)
{
	FBSDecorCellRule Rule;
	if (Argc > 1) { Rule.MaxTriangles = std::atoi(Argv[1]); }
	if (Argc > 2) { Rule.MinSizeCm = std::atof(Argv[2]); }
	for (const EBSCourPlace Place : {EBSCourPlace::Nuit, EBSCourPlace::Jour, EBSCourPlace::Observatoire})
	{
		bool bOk = false;
		FBSCourLayout L = BSCourTestData::Read(Place, bOk);
		if (!bOk) { return 3; }
		L.Generate(FBSCourLayout::ReliefSeedOf(7));
		L.ClearBossWay();
		const auto D = std::make_unique<FBSCourDecor>();
		FBSCourDecor::Build(L, *D);
		std::vector<FPiece> Before, After, Classic;   // Classic : ce qui reste dessiné à l'ancienne une fois les maillages Nanite fabriqués
		for (const FBSCourBlock& B : D->Blocks)
		{
			FPiece Old[3], Whole[3];
			TArray<FBSDecorSource> ToCut[2];
			std::vector<TArray<FVector>> Places(static_cast<size_t>(EBSCourMat::Count));   // sommets dans le monde : l'astrolabe est posé de biais
			for (int32 M = 0; M < static_cast<int32>(EBSCourMat::Count); ++M)
			{
				const EBSCourMat Mat = static_cast<EBSCourMat>(M);
				const FBSCourSection& S = B.Sections[M];
				if (S.IsEmpty()) { continue; }
				TArray<FVector>& Posed = Places[static_cast<size_t>(M)];
				for (const FVector& V : S.Vertices) { Posed.Add(B.AxisX * V.X + B.AxisY * V.Y + B.AxisZ * V.Z + B.Origin); }
				const int Kind = Mat == EBSCourMat::Ciel ? 2 : (B.bCastShadow && FBSCourDecor::CastsShadow(Mat) ? 0 : 1);
				Old[Kind] = Boxed(Posed, S.Triangles, Old[Kind]);
				if (FBSCourDecor::CanCut(Mat)) { ToCut[Kind].Add({&Posed, &S.Triangles, M}); }
				else { Whole[Kind] = Boxed(Posed, S.Triangles, Whole[Kind]); }
			}
			for (int Kind = 0; Kind < 3; ++Kind)
			{
				Old[Kind].bShadow = Whole[Kind].bShadow = Kind == 0;
				if (Old[Kind].Triangles) { Before.push_back(Old[Kind]); }
				if (Whole[Kind].Triangles) { After.push_back(Whole[Kind]); Classic.push_back(Whole[Kind]); }
				if (Kind < 2) { AddCells(After, ToCut[Kind], Rule, Kind == 0); }
				if (Kind < 2 && (B.Name == "Relief" || B.bShadowOnly)) { AddCells(Classic, ToCut[Kind], Rule, Kind == 0); }
			}
		}
		const FVector Light = Unit(BSArenaSpace::GodotLightDirectionToUnreal(L.Look.StarRotationDeg));
		Say(Place == EBSCourPlace::Nuit ? "Cour nuit" : (Place == EBSCourPlace::Jour ? "Cour jour" : "Observatoire"), Measure(Before, L.InnerHalf() * 100.0, Light), Measure(After, L.InnerHalf() * 100.0, Light));
		const FTotal C = Measure(Classic, L.InnerHalf() * 100.0, Light);
		std::printf("%-12s Nanite : reste à l'ancienne %7.0f triangles (pire %7.0f), %4.0f appels ; page d'ombre %7.0f (pire %7.0f), %3.0f appels\n", "", C.Triangles, C.Worst, C.Draws, C.Page, C.WorstPage, C.PageDraws);
	}
	{
		FBSFlatJson Arena, Maps, Grade;
		BSRadomeJsonFixture::LoadArena(Arena); BSRadomeJsonFixture::LoadMaps(Maps); BSRadomeJsonFixture::LoadGrade(Grade);
		FBSRadomeLayout L;
		TArray<FString> Errors;
		if (!FBSRadomeLayout::Parse(Arena, Maps, Grade, L, Errors)) { return 3; }
		const auto D = std::make_unique<FBSRadomeDecor>();
		FBSRadomeDecor::Build(L, FBSRadomeModules(), *D);
		FPiece Old[3];
		TArray<FBSDecorSource> ToCut[2];
		for (int32 M = 0; M < static_cast<int32>(EBSRadomeMat::Count); ++M)
		{
			const EBSRadomeMat Mat = static_cast<EBSRadomeMat>(M);
			const FBSRadomeSection& S = D->Sections[M];
			if (S.IsEmpty()) { continue; }
			const int Kind = Mat == EBSRadomeMat::Sky ? 2 : (FBSRadomeDecor::CastsShadow(Mat) ? 0 : 1);
			Old[Kind] = Boxed(S.Vertices, S.Triangles, Old[Kind]);
			if (Kind < 2) { ToCut[Kind].Add({&S.Vertices, &S.Triangles, M}); }
		}
		Old[0].bShadow = true;
		std::vector<FPiece> Before(Old, Old + 3), After(1, Old[2]);
		AddCells(After, ToCut[0], Rule, true); AddCells(After, ToCut[1], Rule, false);
		const FVector Light = Unit(BSArenaSpace::GodotLightDirectionToUnreal(L.Look.SunRotationDeg));
		Say("Radôme (*)", Measure(Before, L.PlayRadius * 100.0, Light), Measure(After, L.PlayRadius * 100.0, Light));
		std::printf("(*) Radôme laissé entier dans le jeu : trop peu à gagner. Modules importés non comptés (%d poses en instances groupées)\n", D->Placements.Num());
	}
	FBSFlatJson FarJson, TierJson;
	BSRadomeJsonFixture::LoadFar(FarJson); BSRadomeJsonFixture::LoadTiers(TierJson);
	FBSFarCrowd Far; Far.Load(FarJson);
	FBSQualityTiers Tiers; Tiers.Load(TierJson);
	Crowd(Far, Tiers);
	return 0;
}
