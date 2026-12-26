// Sol brisé (BestSlayer.Sol.*) : la pierre montrée est la zone qui blesse, sa montée se lit, et aucune zone n'est oubliée.
#include <cstdio>
#include "BSTestMacros.h"
#include "Vfx/BSAaaZone.h"
#include "Vfx/BSBrokenGround.h"

namespace BSBrokenGroundTestKit
{
	struct FCase
	{
		const char* Name;
		FBSGroundShape Shape;
	};
	TArray<FCase> AllShapes()
	{
		using EKind = FBSGroundShape::EKind;
		TArray<FCase> Out;
		const FVector Skew = BSVfxMath::Yaw(FVector(1, 0, 0), 27.f);
		Out.Add({"petit disque", {EKind::Sector, FVector(812, -345, 0), FVector(1, 0, 0), 90.f, 90.f, 0.f, 180.f}});
		Out.Add({"grand disque", {EKind::Sector, FVector(-420, 133, 0), FVector(1, 0, 0), 620.f, 620.f, 0.f, 180.f}});
		Out.Add({"cône", {EKind::Sector, FVector(55, 20, 0), Skew, 300.f, 300.f, 0.f, 45.f}});
		Out.Add({"cône ouvert à 220°", {EKind::Sector, FVector(55, 20, 0), Skew, 300.f, 300.f, 0.f, 110.f}});
		Out.Add({"fauche", {EKind::Sector, FVector(-90, 60, 0), Skew, 420.f, 420.f, 150.f, 60.f}});
		Out.Add({"anneau", {EKind::Sector, FVector(10, 10, 0), FVector(1, 0, 0), 600.f, 600.f, 400.f, 180.f}});
		Out.Add({"ligne", {EKind::Rect, FVector(300, -70, 0), Skew, 900.f, 45.f, 0.f, 180.f}});
		Out.Add({"rectangle", {EKind::Rect, FVector(300, -70, 0), Skew, 400.f, 220.f, 0.f, 180.f}});
		return Out;
	}
	bool Inside(const BSBrokenGround::FPiece& Piece, const FVector2D& P)
	{
		bool bIn = false;
		for (int32 I = 0, J = Piece.Num - 1; I < Piece.Num; J = I++)
		{
			const FVector2D &A = Piece.P[I], &B = Piece.P[J];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X) { bIn = !bIn; }
		}
		return bIn;
	}
	struct FShot
	{
		FBSVfxMesh Glow, Rock;
		FShot(const FBSGroundShape& Shape, const FBSGroundLook& Look, const FVector& Camera = FVector(-300, 0, 330))
		{
			Glow.Stone = &Rock;
			BSBrokenGround::Build(Shape, Look, nullptr, Camera, 4.f, Glow);
		}
		float Top() const
		{
			float Z = 0.f;
			for (const FVector& V : Rock.Vertices) { Z = FMath::Max(Z, static_cast<float>(V.Z)); }
			return Z;
		}
	};
	FBSGroundLook LookAt(float K)
	{
		FBSGroundLook L;
		L.Progress = K;
		L.TimeS = 0.4f;
		return L;
	}
}
using namespace BSBrokenGroundTestKit;

BS_TEST(FBSGroundExactTest, "BestSlayer.Sol.Formes.LaPierreEstLaZoneQuiBlesse")
{
	for (const FCase& C : AllShapes())
	{
		TArray<BSBrokenGround::FPiece> Pieces;
		BSBrokenGround::Pieces(C.Shape, Pieces);
		const float Over = BSBrokenGround::OverOf(C.Shape), Reach = FMath::Max(C.Shape.Along, C.Shape.Across);
		int32 Hurt = 0, Bare = 0;
		for (float X = -Reach; X <= Reach; X += Reach / 60.3f)
		{
			for (float Y = -Reach; Y <= Reach; Y += Reach / 60.7f)
			{
				const FVector P = C.Shape.Center + FVector(X, Y, 0);
				if (C.Shape.Gap(P) > 0.f) { continue; }
				++Hurt;
				bool bStone = false;
				for (const BSBrokenGround::FPiece& Piece : Pieces) { bStone = bStone || Inside(Piece, FVector2D(P.X, P.Y)); }
				Bare += bStone ? 0 : 1;
			}
		}
		float Worst = 0.f;
		for (const float K : {0.f, 0.5f, 1.f})
		{
			for (const FVector& V : FShot(C.Shape, LookAt(K)).Rock.Vertices) { Worst = FMath::Max(Worst, C.Shape.Gap(V)); }
		}
		std::printf("  mesure : %s, %d dalles, %d points qui blessent dont %d sans dalle, débord %.1f cm (permis %.1f)\n", C.Name, Pieces.Num(), Hurt, Bare, Worst, Over);
		BS_TRUE("des points à vérifier", Hurt > 100);
		BS_TRUE("aucun point qui blesse hors des dalles", Bare <= Hurt / 1000); // un point posé pile sur un joint
		BS_TRUE("la pierre ne ment pas au-delà du débord permis", Worst <= Over + 0.1f);
	}
	BS_PASS;
}

BS_TEST(FBSGroundRiseTest, "BestSlayer.Sol.Annonce.LaMonteeSeLit")
{
	for (const FCase& C : AllShapes())
	{
		// Hauteur totale des dalles : elle monte jusqu'au coup, et le bord se voit dès la première image
		float Last = 0.f, First = 0.f, End = 0.f;
		for (const float K : {0.f, 0.5f, 1.f})
		{
			FBSGroundLook L = LookAt(K);
			L.bCalm = true;
			const FShot Shot(C.Shape, L);
			float Sum = 0.f;
			for (const FVector& V : Shot.Rock.Vertices) { Sum += static_cast<float>(V.Z); }
			std::printf("  mesure : %s à %.0f %%, hauteur %.0f\n", C.Name, 100.f * K, Sum);
			BS_TRUE("elle monte sans revenir en arrière", Sum > 1.12f * Last);
			Last = Sum;
			First = K <= 0.f ? Sum : First;
			End = Sum;
		}
		BS_TRUE("visible dès la première image", First > 0.f);
		BS_TRUE("bien plus haute au moment du coup", End > 1.4f * First);
	}
	// Rien ne part du centre : un disque se ferme du bord vers le cœur
	const FBSGroundShape Disc = AllShapes()[1].Shape;
	BS_TRUE("le bord d'abord", BSBrokenGround::RiseAt(Disc, EBSGroundOrder::Inward, Disc.Center + FVector(610, 0, 0)) < 0.05f);
	BS_TRUE("le cœur en dernier", BSBrokenGround::RiseAt(Disc, EBSGroundOrder::Inward, Disc.Center) > 0.95f);
	BS_PASS;
}

BS_TEST(FBSGroundRoundTest, "BestSlayer.Sol.Formes.JamaisUnCercleAuCompas")
{
	// Le bord d'un disque suit les cassures : il s'écarte du cercle, et sa hauteur change d'une dalle à l'autre
	const FBSGroundShape Disc = AllShapes()[1].Shape;
	TArray<BSBrokenGround::FPiece> Pieces;
	BSBrokenGround::Pieces(Disc, Pieces);
	float Far[72] = {};
	for (const BSBrokenGround::FPiece& Piece : Pieces)
	{
		for (int32 I = 0; I < Piece.Num; ++I)
		{
			for (int32 S = 0; S < 20; ++S)
			{
				const FVector2D &A = Piece.P[I], &B = Piece.P[(I + 1) % Piece.Num];
				const double T = S / 20.0, X = A.X + (B.X - A.X) * T - Disc.Center.X, Y = A.Y + (B.Y - A.Y) * T - Disc.Center.Y;
				const int32 Bin = FMath::Clamp(static_cast<int32>((FMath::Atan2(Y, X) / (2.0 * PI) + 0.5) * 72.0), 0, 71);
				Far[Bin] = FMath::Max(Far[Bin], static_cast<float>(FMath::Sqrt(X * X + Y * Y)));
			}
		}
	}
	float Mean = 0.f, Var = 0.f;
	for (const float R : Far) { Mean += R / 72.f; }
	for (const float R : Far) { Var += FMath::Square(R - Mean) / 72.f; }
	std::printf("  mesure : bord d'un disque de 620 cm, écart type %.1f cm autour de %.0f\n", FMath::Sqrt(Var), Mean);
	BS_TRUE("le bord n'est pas un cercle", FMath::Sqrt(Var) > 7.f);
	BS_PASS;
}

BS_TEST(FBSGroundCrowdTest, "BestSlayer.Sol.Foule.LaCentiemeZoneSeVoitEncore")
{
	FBSVfxMesh Glow, Rock;
	Glow.Stone = &Rock;
	int32 At25 = 0;
	for (int32 I = 0; I < 100; ++I)
	{
		FBSAaaZoneMark M;
		M.Center = FVector(700.0 * (I % 10), 700.0 * (I / 10), 0);
		M.HalfAlong = M.HalfAcross = 300.f;
		M.Progress = 0.6f;
		const int32 Before = Rock.Vertices.Num();
		BSAaaZone::Break(M, 0.3f, nullptr, FVector(-300, 0, 330), 4.f, Glow);
		BS_TRUE("chaque zone est dessinée", Rock.Vertices.Num() - Before >= 60);
		if (I == 24) { At25 = Rock.Vertices.Num() - Before; }
	}
	std::printf("  mesure : 25e zone %d sommets, cent zones %d sommets\n", At25, Rock.Vertices.Num());
	BS_TRUE("cent zones restent bornées", Rock.Vertices.Num() < 2 * BSBrokenGround::FullVertices);
	BS_PASS;
}

BS_TEST(FBSGroundCalmTest, "BestSlayer.Sol.Confort.NiTremblementNiEclat")
{
	const FBSGroundShape Disc = AllShapes()[1].Shape;
	FBSGroundLook L = LookAt(0.95f);
	L.bCalm = true;
	const FShot A(Disc, L);
	L.TimeS += 0.033f;
	const FShot B(Disc, L);
	bool bSame = A.Rock.Vertices.Num() == B.Rock.Vertices.Num();
	for (int32 I = 0; bSame && I < A.Rock.Vertices.Num(); ++I) { bSame = FMath::Abs(A.Rock.Vertices[I].Z - B.Rock.Vertices[I].Z) < 0.001; }
	BS_TRUE("photosensible : les dalles ne tremblent pas", bSame);
	L.Progress = 1.f;
	L.Flash = 1.6f;
	const float Before = FShot(Disc, L).Top();
	L.Release = 0.1f;
	BS_TRUE("photosensible : elles se couchent sans sauter", FShot(Disc, L).Top() <= Before + 0.01f);
	L.bCalm = false;
	BS_TRUE("sinon elles sautent au coup", FShot(Disc, L).Top() > Before + 5.f);
	L.Release = 1.f;
	BS_EQ("puis plus rien", FShot(Disc, L).Rock.Vertices.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSGroundDayTest, "BestSlayer.Sol.Jour.SeulesLesDallesLeveesPrennentLaTeinte")
{
	const FBSGroundStone Was = BSBrokenGround::Stone();
	BSBrokenGround::FPiece Piece;
	Piece.Num = 4;
	Piece.P[0] = FVector2D(0, 0); Piece.P[1] = FVector2D(80, 0); Piece.P[2] = FVector2D(80, 80); Piece.P[3] = FVector2D(0, 80);
	Piece.Id = 11;
	const double Z[4] = {0, 0, 0, 0};
	const auto RedOf = [&](float Tint)
	{
		FBSVfxMesh Rock;
		BSBrokenGround::Slab(Piece, Z, FVector2D(1, 0), 20.f, 0.5f, FLinearColor(1.f, 0.05f, 0.03f), Tint, 0, Rock);
		// Dessus : les sommets les plus hauts
		float Red = 0.f, Grey = 0.f;
		for (int32 I = 0; I < Rock.Vertices.Num(); ++I)
		{
			if (Rock.Vertices[I].Z > 12.0 && Rock.Colors[I].A < 0.05f) { Red = FMath::Max(Red, Rock.Colors[I].R); Grey = FMath::Max(Grey, Rock.Colors[I].G); }
		}
		return Red / FMath::Max(Grey, 0.001f);
	};
	BS_TRUE("de nuit le dessus reste de pierre", RedOf(0.f) < 1.6f);
	BS_TRUE("de jour il prend la teinte", RedOf(0.62f) > 2.5f);
	BSBrokenGround::UseStone(Was);
	BS_PASS;
}
