// Sol brisé (BestSlayer.Sol.*) : la pierre montrée est la zone qui blesse, sa montée se lit, et aucune zone n'est oubliée.
#include <cstdio>
#include "BSTestMacros.h"
#include "Vfx/BSAaaZone.h"
#include "Vfx/BSBrokenGround.h"
#include "Vfx/BSVfxDanger.h"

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
		Out.Add({"corps balayé", {EKind::Lane, FVector(300, -70, 0), Skew, 460.f, 115.f, 0.f, 180.f}});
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
	// Des arêtes droites, longues et inégales, dont aucun coin ne sort de la marge, de 0,6 à 40 m
	for (const float R : {60.f, 190.f, 350.f, 620.f, 1500.f, 4000.f})
	{
		for (int32 Seed = 0; Seed < 12; ++Seed)
		{
			FBSGroundShape Round;
			Round.Along = Round.Across = R;
			Round.Seed = Seed;
			TArray<BSBrokenGround::FPiece> Cut;
			BSBrokenGround::Pieces(Round, Cut);
			float Worst = 0.f;
			for (const BSBrokenGround::FPiece& Piece : Cut) { for (int32 I = 0; I < Piece.Num; ++I) { Worst = FMath::Max(Worst, Round.Gap(FVector(Piece.P[I].X, Piece.P[I].Y, 0.0))); } }
			BS_TRUE("ses coins restent dans la marge", Worst <= BSBrokenGround::OverOf(Round) + 0.1f);
			BS_TRUE("et il en a vraiment", Worst > 0.25f * BSBrokenGround::OverOf(Round));
		}
	}
	// Dès le début de l'annonce, le milieu a déjà ses dalles : on lit une surface, pas une couronne
	FBSGroundLook Start = LookAt(0.f);
	Start.bCalm = true;
	int32 Inner = 0;
	for (const FVector& V : FShot(Disc, Start).Rock.Vertices) { Inner += V.Z > 3.0 && Disc.Depth(V) > 0.4f * Disc.Along ? 1 : 0; }
	std::printf("  mesure : %d sommets levés au milieu dès la première image\n", Inner);
	BS_TRUE("le milieu n'est pas vide", Inner > 400);
	BS_PASS;
}

/** Des zones dessinées image après image avec le partage de la foule, comme ABSVfxWorld. */
struct FGroundField
{
	FBSGroundCrowd Crowd;
	TArray<FBSAaaZoneMark> Marks;
	int32 Total = 0;
	void Add(const FVector& At, float RadiusCm)
	{
		FBSAaaZoneMark M;
		M.Center = At;
		M.HalfAlong = M.HalfAcross = RadiusCm;
		M.Progress = 0.6f;
		Marks.Add(M);
	}
	/** Sommets de chaque zone ; bBackwards : enregistrées dans l'autre sens. */
	TArray<int32> Draw(const FVector& Hero, bool bBackwards = false)
	{
		FBSVfxMesh Glow, Rock;
		Glow.Stone = &Rock;
		Crowd.Open(Hero);
		BSBrokenGround::UseCrowd(&Crowd);
		TArray<int32> Out;
		for (int32 I = 0; I < Marks.Num(); ++I) { Out.Add(0); }
		for (int32 N = 0; N < Marks.Num(); ++N)
		{
			const int32 I = bBackwards ? Marks.Num() - 1 - N : N, Before = Rock.Vertices.Num();
			BSAaaZone::Break(Marks[I], 0.3f, nullptr, Hero + FVector(-420, 0, 330), 4.f, Glow);
			Out[I] = Rock.Vertices.Num() - Before;
		}
		BSBrokenGround::UseCrowd(nullptr);
		Total = Rock.Vertices.Num();
		return Out;
	}
	/** 44 zones de 1,9 m, de 12 à 30 m du héros. */
	void Far44()
	{
		for (int32 I = 0; I < 44; ++I) { Add(BSVfxMath::Yaw(FVector(1, 0, 0), 137.5f * I) * (1200.0 + 42.0 * I), 190.f); }
	}
};

BS_TEST(FBSGroundPriceTest, "BestSlayer.Sol.Foule.LePrixDUneDalle")
{
	// Les prix de FBSGroundCrowd::FSeen::Cost : une dalle bien levée, à chaque détail
	const float Priced[] = {77.f, 53.f, 19.f};
	for (int32 Lod = 0; Lod < 3; ++Lod)
	{
		int32 Vertices = 0, Slabs = 0;
		TArray<BSBrokenGround::FPiece> Pieces;
		BSBrokenGround::Pieces(AllShapes()[1].Shape, Pieces);
		for (const BSBrokenGround::FPiece& Piece : Pieces)
		{
			FBSVfxMesh Rock;
			const double Z[BSBrokenGround::FPiece::Max] = {};
			const FVector Eye(-2000, 300, 330);
			BSBrokenGround::Slab(Piece, Z, FVector2D(1, 0), 16.f, 0.5f, FLinearColor(1.f, 0.f, 0.f), 0.f, Lod, Rock, &Eye);
			Vertices += Rock.Vertices.Num();
			++Slabs;
		}
		const float Mean = static_cast<float>(Vertices) / static_cast<float>(Slabs);
		std::printf("  mesure : détail %d, %.1f sommets par dalle\n", Lod, Mean);
		BS_NEAR("prix juste à un cinquième près", Mean, Priced[Lod], 0.2f * Priced[Lod]);
	}
	BS_PASS;
}

BS_TEST(FBSGroundNearFirstTest, "BestSlayer.Sol.Foule.LaZoneDuHerosGardeSesDalles")
{
	FGroundField Alone;
	Alone.Add(FVector(40, 30, 0), 190.f);
	Alone.Draw(FVector::ZeroVector);
	const int32 Full = Alone.Draw(FVector::ZeroVector)[0];
	FGroundField Field;
	Field.Far44();
	for (int32 I = 0; I < 30; ++I) { Field.Draw(FVector::ZeroVector); }
	Field.Add(FVector(40, 30, 0), 190.f); // enregistrée après toutes les autres
	const int32 First = Field.Draw(FVector::ZeroVector).Last();
	TArray<int32> Seen;
	for (int32 I = 0; I < 120; ++I) { Seen = Field.Draw(FVector::ZeroVector); BS_EQ("elle ne perd jamais une dalle", Seen.Last(), Full); }
	std::printf("  mesure : seule %d sommets, après 44 zones au loin %d puis %d, ensemble %d\n", Full, First, Seen.Last(), Field.Total);
	BS_EQ("dès sa première image, elle a toutes ses dalles", First, Full);
	int32 Least = Full;
	for (const int32 N : Seen) { Least = FMath::Min(Least, N); }
	BS_TRUE("les 44 autres gardent un contour en dalles", Least >= 300);
	BS_TRUE("la foule tient dans son budget", Field.Total < 11 * BSBrokenGround::FullVertices / 10);
	const TArray<int32> Back = Field.Draw(FVector::ZeroVector, true);
	for (int32 I = 0; I < Back.Num(); ++I) { BS_EQ("l'ordre d'enregistrement ne compte pas", Back[I], Seen[I]); }
	BS_PASS;
}

BS_TEST(FBSGroundBirthTest, "BestSlayer.Sol.Foule.SoixanteZonesNeesEnsemble")
{
	FGroundField Alone;
	Alone.Add(FVector(40, 30, 0), 190.f);
	const int32 Full = Alone.Draw(FVector::ZeroVector)[0];
	// Au loin, puis serrées autour du héros ; celle du héros est enregistrée la dernière
	for (const double Apart : {42.0, 6.0})
	{
		FGroundField Field;
		for (int32 I = 0; I < 59; ++I) { Field.Add(BSVfxMath::Yaw(FVector(1, 0, 0), 137.5f * I) * (600.0 + Apart * I), 190.f); }
		Field.Add(FVector(40, 30, 0), 190.f);
		const TArray<int32> First = Field.Draw(FVector::ZeroVector);
		const int32 Birth = Field.Total;
		int32 Least = Full, Most = 0;
		for (const int32 N : First) { Least = FMath::Min(Least, N); }
		for (int32 I = 0; I < 60; ++I) { Field.Draw(FVector::ZeroVector); Most = FMath::Max(Most, Field.Total); }
		std::printf("  mesure : soixante zones nées ensemble %d sommets, puis %d au plus ; la plus légère %d, celle du héros %d\n", Birth, Most, Least, First.Last());
		BS_TRUE("bornées dès la première image", Birth < 3 * BSBrokenGround::FullVertices / 2);
		BS_TRUE("et ensuite", Most < 3 * BSBrokenGround::FullVertices / 2);
		BS_TRUE("chacune a son contour en dalles", Least >= 250);
		BS_EQ("celle du héros a toutes ses dalles", First.Last(), Full);
	}
	BS_PASS;
}

BS_TEST(FBSGroundRankTest, "BestSlayer.Sol.Foule.ChangerDeRangNeClignotePas")
{
	// Le héros court à 7 m/s à travers 44 zones : elles changent de rang sans cesse
	FGroundField Field;
	for (int32 I = 0; I < 44; ++I) { Field.Add(FVector(520.0 * (I % 9) + 90.0 * (I % 2), 560.0 * (I / 9), 0), 190.f); }
	for (int32 I = 0; I < 60; ++I) { Field.Draw(FVector(-200, 900, 0)); }
	TArray<int32> Last = Field.Draw(FVector(-200, 900, 0)), Way;
	for (int32 I = 0; I < 44; ++I) { Way.Add(0); }
	float Worst = 0.f;
	int32 Turns = 0;
	for (int32 I = 1; I <= 400; ++I)
	{
		const TArray<int32> Now = Field.Draw(FVector(-200.0 + 11.7 * I, 900.0 + 60.0 * FMath::Sin(I * 0.05), 0));
		for (int32 Z = 0; Z < 44; ++Z)
		{
			const int32 Step = Now[Z] - Last[Z];
			Worst = FMath::Max(Worst, FMath::Abs(static_cast<float>(Step)) / static_cast<float>(Last[Z]));
			const int32 Dir = Step > 40 ? 1 : Step < -40 ? -1 : 0; // moins : une tranche passée au dos, invisible
			Turns += Dir != 0 && Way[Z] == -Dir ? 1 : 0;
			Way[Z] = Dir != 0 ? Dir : Way[Z];
		}
		Last = Now;
	}
	std::printf("  mesure : au plus %.0f %% d'une zone change en une image, %d retours en arrière sur %d zones-images\n", 100.f * Worst, Turns, 44 * 400);
	BS_TRUE("jamais une zone entière d'un coup", Worst < 0.25f);
	BS_TRUE("pas d'aller-retour", Turns < 44 * 400 / 50);
	BS_PASS;
}

BS_TEST(FBSGroundTierTest, "BestSlayer.Sol.Foule.LeTamponRedescend")
{
	constexpr int32 Floor = 6144;
	FBSVfxTier Tier;
	BS_TRUE("première image", Tier.Fit(500, Floor, 0.016f) && Tier.Size == Floor);
	BS_TRUE("une foule : il grandit aussitôt", Tier.Fit(30000, Floor, 0.016f) && Tier.Size == 49152);
	int32 Made = 0;
	for (int32 I = 0; I < 600; ++I) { Made += Tier.Fit(I % 100 < 50 ? 500 : 30000, Floor, 0.016f) ? 1 : 0; }
	BS_EQ("des vagues rapprochées ne le recréent pas", Made, 0);
	Tier.Fit(30000, Floor, 0.016f);
	float Wait = 0.f;
	while (!Tier.Fit(9000, Floor, 0.016f) && Wait < 10.f) { Wait += 0.016f; }
	BS_TRUE("au calme, il redescend après quelques secondes", Wait > 3.f && Wait < 5.f);
	BS_EQ("à la taille qu'il faut", Tier.Size, 12288);
	BS_FALSE("puis ne bouge plus", Tier.Fit(9000, Floor, 0.016f));
	BS_PASS;
}

BS_TEST(FBSGroundGrowTest, "BestSlayer.Sol.Formes.UneZoneQuiGranditGardeSesDalles")
{
	// De 1 m à 5 m : 3, 28 puis 78 m², au-delà de chaque pas de CellCm
	FBSAaaZoneMark Last;
	TArray<BSBrokenGround::FPiece> Before;
	for (int32 I = 0; I <= 80; ++I)
	{
		FBSAaaZoneMark Now;
		Now.HalfAlong = Now.HalfAcross = 100.f + 5.f * static_cast<float>(I);
		BSAaaZone::KeepSlabs(Now, I > 0 ? &Last : nullptr);
		TArray<BSBrokenGround::FPiece> After;
		BSBrokenGround::Pieces(BSAaaZone::GroundShape(Now), After, Now.SideCm);
		// Une dalle du cœur ne bouge plus jamais : elle garde son tirage et sa place
		for (const BSBrokenGround::FPiece& Old : Before)
		{
			if (Old.HasRim() || Old.Heart().Size() > Last.HalfAlong - 120.0) { continue; }
			const bool bKept = After.ContainsByPredicate([&Old](const BSBrokenGround::FPiece& New) { return New.Id == Old.Id && (New.Heart() - Old.Heart()).Size() < 0.01; });
			BS_TRUE("la dalle est restée", bKept);
		}
		Before = After;
		Last = Now;
	}
	BS_TRUE("elle a vraiment grandi", Before.Num() > 150);
	BS_PASS;
}

BS_TEST(FBSGroundCrowdTest, "BestSlayer.Sol.Foule.LaCentiemeZoneSeVoitEncore")
{
	FGroundField Field;
	for (int32 I = 0; I < 100; ++I) { Field.Add(FVector(700.0 * (I % 10), 700.0 * (I / 10), 0), 300.f); }
	for (int32 I = 0; I < 3; ++I) { Field.Draw(FVector::ZeroVector); }
	const TArray<int32> Seen = Field.Draw(FVector::ZeroVector);
	int32 Least = 1000000;
	for (const int32 N : Seen) { Least = FMath::Min(Least, N); }
	std::printf("  mesure : cent zones %d sommets, la plus légère %d\n", Field.Total, Least);
	BS_TRUE("chaque zone garde un contour en dalles levées", Least >= 300);
	BS_TRUE("cent zones restent bornées", Field.Total < 2 * BSBrokenGround::FullVertices);
	BS_PASS;
}

BS_TEST(FBSGroundTurnTest, "BestSlayer.Sol.Foule.LaPremiereATomberPasseDevant")
{
	// Deux disques qui se croisent : l'un tombe à 0,9 s, l'autre à SecondS. Hauteur moyenne des dalles levées et chaleur la plus vive de chacun
	struct FSeen { float Top[2] = {}, Heat[2] = {}; int32 Shared = 0; };
	const auto Play = [](float SecondS, float UntilS, double Apart)
	{
		FBSGroundCrowd Crowd;
		FSeen Out;
		BSBrokenGround::UseCrowd(&Crowd);
		for (float T = 0.f; T <= UntilS; T += 1.f / 60.f)
		{
			Crowd.Open(FVector(-300, 0, 0));
			Out = FSeen();
			for (int32 I = 0; I < 2; ++I)
			{
				const float Lands = I == 0 ? 0.9f : SecondS;
				if (T >= Lands + BSAaaZone::ReleaseS) { continue; }
				FBSAaaZoneMark M, Other;
				M.Center = FVector(0, I * Apart, 0);
				Other.Center = FVector(0, (1 - I) * Apart, 0);
				M.HalfAlong = M.HalfAcross = Other.HalfAlong = Other.HalfAcross = 260.f;
				M.Progress = FMath::Min(T / Lands, 1.f);
				M.Release = T < Lands ? 0.f : (T - Lands) / BSAaaZone::ReleaseS + 0.001f;
				FBSVfxMesh Glow, Rock;
				Glow.Stone = &Rock;
				BSAaaZone::Break(M, T, nullptr, FVector(-300, 0, 330), 4.f, Glow, true);
				for (int32 V = 0; V < Rock.Vertices.Num(); ++V)
				{
					Out.Top[I] = FMath::Max(Out.Top[I], static_cast<float>(Rock.Vertices[V].Z));
					Out.Heat[I] = FMath::Max(Out.Heat[I], Rock.Colors[V].A);
					Out.Shared += I == 1 && BSAaaZone::GroundShape(Other).Depth(Rock.Vertices[V]) > 60.f ? 1 : 0;
				}
			}
		}
		BSBrokenGround::UseCrowd(nullptr);
		return Out;
	};
	const FSeen Early = Play(1.8f, 0.6f, 300.0), Late = Play(1.8f, 1.5f, 300.0), Same = Play(0.93f, 0.6f, 300.0), Apart = Play(1.8f, 0.6f, 900.0);
	std::printf("  mesure : à 0,6 s, hauteurs %.0f et %.0f cm, chaleurs %.2f et %.2f, %d sommets de la seconde sur le terrain commun ; à 1,5 s, la seconde %.0f cm, %.2f, %d\n",
		Early.Top[0], Early.Top[1], Early.Heat[0], Early.Heat[1], Early.Shared, Late.Top[1], Late.Heat[1], Late.Shared);
	BS_TRUE("la première est nettement plus haute", Early.Top[0] > 1.5f * Early.Top[1]);
	BS_TRUE("et plus vive", Early.Heat[0] > 1.6f * Early.Heat[1]);
	BS_TRUE("elle garde seule le terrain commun, hors dalles à cheval sur sa limite", Early.Shared < Late.Shared / 20);
	BS_TRUE("la seconde ne disparaît jamais", Early.Top[1] > 8.f && Early.Heat[1] > 0.12f);
	BS_TRUE("elle prend la place dès que la première est tombée", Late.Shared > 100 && Late.Top[1] > 1.6f * Early.Top[1]);
	BS_TRUE("ensemble : aucune ne s'efface", Same.Top[1] > 0.7f * Same.Top[0] && Same.Shared > 100);
	BS_TRUE("chacune chez soi : aucune ne s'efface", Apart.Top[1] > 1.2f * Early.Top[1]);
	BS_PASS;
}

namespace BSGroundTurnKit
{
	FBSGroundShape Round(double X, float R)
	{
		FBSGroundShape Disc;
		Disc.Center = FVector(X, 0, 0);
		Disc.Along = Disc.Across = R;
		return Disc;
	}

	/** Deux annonces suivies d'image en image ; Slip : recalages ajoutés à la jauge de la première à chaque image. Rend la place de chacune. */
	void Follow(const FBSGroundShape& A, const FBSGroundShape& B, float LandsA, float LandsB, float UntilS, const TFunction<float(int32)>& Slip, FBSGroundCrowd::FTurn& OutA, FBSGroundCrowd::FTurn& OutB, const TFunction<void()>& Each = nullptr)
	{
		FBSGroundCrowd Crowd;
		TArray<FVector> In[2];
		TArray<BSBrokenGround::FPiece> Cut;
		BSBrokenGround::Pieces(A, Cut);
		for (const BSBrokenGround::FPiece& Piece : Cut) { In[0].Add(FVector(Piece.Heart().X, Piece.Heart().Y, 0)); }
		Cut.Reset();
		BSBrokenGround::Pieces(B, Cut);
		for (const BSBrokenGround::FPiece& Piece : Cut) { In[1].Add(FVector(Piece.Heart().X, Piece.Heart().Y, 0)); }
		for (int32 I = 0; static_cast<float>(I) / 60.f <= UntilS; ++I)
		{
			const float T = static_cast<float>(I) / 60.f;
			Crowd.Open(FVector::ZeroVector);
			OutA = Crowd.TurnOf(A, In[0], FMath::Clamp(T / LandsA + Slip(I), 0.f, 1.f), T, 1.f);
			OutB = Crowd.TurnOf(B, In[1], FMath::Min(T / LandsB, 1.f), T, 1.f);
			if (Each) { Each(); }
		}
	}

	const TFunction<float(int32)> Steady = [](int32) { return 0.f; };
}

BS_TEST(FBSGroundStraddleTest, "BestSlayer.Sol.Foule.ToutPointQuiBlesseGardeUneDalle")
{
	using namespace BSGroundTurnKit;
	// La seconde s'efface sous la première : chaque point de l'une ou de l'autre reste sous une dalle montrée
	int32 Hurt = 0, Lost = 0, Gone = 0;
	for (int32 Step = 0; Step < 12; ++Step)
	{
		const FBSGroundShape First = Round(0.0, 240.f), Second = Round(60.0 + 35.0 * Step, 300.f);
		FBSGroundCrowd::FTurn A, B;
		Follow(First, Second, 0.9f, 1.8f, 0.6f, Steady, A, B);
		TArray<BSBrokenGround::FPiece> Cut, Shown;
		BSBrokenGround::Pieces(Second, Cut);
		for (const BSBrokenGround::FPiece& Piece : Cut)
		{
			if (B.CoverOf(Piece, 0.0) > 0.94f) { ++Gone; }
			else { Shown.Add(Piece); }
		}
		for (double X = -300.0; X <= 300.0; X += 7.0)
		{
			for (double Y = -300.0; Y <= 300.0; Y += 7.0)
			{
				const FVector P(Second.Center.X + X, Y, 0.0);
				if (Second.Depth(P) <= 0.f || First.Depth(P) > 0.f) { continue; }
				++Hurt;
				bool bUnder = false;
				for (int32 I = 0; I < Shown.Num() && !bUnder; ++I)
				{
					const BSBrokenGround::FPiece& Piece = Shown[I];
					int32 Plus = 0, Minus = 0;
					for (int32 K = 0; K < Piece.Num; ++K)
					{
						const FVector2D& U = Piece.P[K];
						const FVector2D& V = Piece.P[(K + 1) % Piece.Num];
						const double Cross = (V.X - U.X) * (P.Y - U.Y) - (V.Y - U.Y) * (P.X - U.X);
						Plus += Cross > 0.5 ? 1 : 0;
						Minus += Cross < -0.5 ? 1 : 0;
					}
					bUnder = Plus == 0 || Minus == 0;
				}
				Lost += bUnder ? 0 : 1;
			}
		}
	}
	std::printf("  mesure : %d points hors du terrain commun, %d sans dalle ; %d dalles retirées\n", Hurt, Lost, Gone);
	BS_TRUE("des dalles cèdent bien la place", Gone > 40);
	BS_EQ("aucun point qui blesse sans dalle", Lost, 0);
	BS_PASS;
}

BS_TEST(FBSGroundShareTest, "BestSlayer.Sol.Foule.UnPetitCoupNAffaiblitPasUneGrandeZone")
{
	using namespace BSGroundTurnKit;
	FBSGroundCrowd::FTurn Small, Big;
	Follow(Round(500.0, 190.f), Round(0.0, 620.f), 0.9f, 1.8f, 0.6f, Steady, Small, Big);
	std::printf("  mesure : grande zone croisée par un petit coup, force gardée %.2f\n", Big.Share);
	BS_TRUE("croisée sur un dixième, elle garde presque toute sa force", Big.Share > 0.88f && Big.Share < 1.f);
	BS_TRUE("mais cède le terrain commun", Big.CoverAt(FVector(500, 0, 0)) > 0.94f && Big.CoverAt(FVector(-300, 0, 0)) <= 0.f);
	Follow(Round(40.0, 300.f), Round(0.0, 300.f), 0.9f, 1.8f, 0.6f, Steady, Small, Big);
	BS_NEAR("presque toute recouverte : 70 % au moins hors du terrain commun", Big.Share, 0.7f, 0.02f);
	BS_PASS;
}

BS_TEST(FBSGroundResyncTest, "BestSlayer.Sol.Foule.UnRecalageReseauNeChangePasLOrdre")
{
	using namespace BSGroundTurnKit;
	// La plus lente des deux est recalée d'un coup, en avant puis en arrière : elle reste la seconde à toutes les images
	for (const float Jump : {0.15f, -0.12f})
	{
		FBSGroundCrowd::FTurn Late, Soon;
		int32 Frame = 0, Wrong = 0;
		const auto Slip = [Jump](int32 I) { return I >= 24 ? Jump : 0.f; };
		Follow(Round(0.0, 260.f), Round(250.0, 260.f), 1.8f, 0.9f, 0.8f, Slip, Late, Soon, [&]() { if (++Frame > 16) { Wrong += Late.Lead > 0.f || Soon.Share < 1.f || Late.Share > 0.9f ? 1 : 0; } });
		std::printf("  mesure : recalage de %.2f, %d images où l'ordre se trompe\n", Jump, Wrong);
		BS_EQ("l'ordre ne bouge pas", Wrong, 0);
	}
	BS_PASS;
}

BS_TEST(FBSGroundBlindTest, "BestSlayer.Sol.Daltonien.LaFlaqueResteUneFlaque")
{
	FBSDangerPalette Palette;
	FBSAaaZoneMark Pool;
	Pool.HalfAlong = Pool.HalfAcross = 220.f;
	Pool.Color = FLinearColor(0.11f, 0.34f, 0.03f);
	Pool.Progress = 0.95f;
	Pool.bPersistent = true;
	const auto Draw = [&](EBSColorblindMode Mode, const FBSAaaZoneMark& Mark)
	{
		BSVfxDanger::Set(Palette, Mode);
		FBSVfxMesh Glow, Rock;
		Glow.Stone = &Rock;
		BSAaaZone::Break(Mark, 0.3f, nullptr, FVector(-300, 0, 330), 4.f, Glow);
		BSVfxDanger::Set(Palette, EBSColorblindMode::None);
		return Rock;
	};
	const FBSVfxMesh Plain = Draw(EBSColorblindMode::None, Pool);
	FBSAaaZoneMark Dry = Pool;
	Dry.Color = FLinearColor(0.8f, 0.05f, 0.02f);
	BS_TRUE("une flaque ne se dessine pas comme un feu", Draw(EBSColorblindMode::None, Dry).Vertices.Num() != Plain.Vertices.Num());
	for (const EBSColorblindMode Mode : {EBSColorblindMode::Protanopia, EBSColorblindMode::Deuteranopia, EBSColorblindMode::Tritanopia})
	{
		const FBSVfxMesh Seen = Draw(Mode, Pool);
		BS_EQ("mêmes îlots de pierre noyés dans ce mode", Seen.Vertices.Num(), Plain.Vertices.Num());
		bool bSame = true;
		for (int32 I = 0; I < Seen.Vertices.Num(); ++I) { bSame &= (Seen.Vertices[I] - Plain.Vertices[I]).Size() < 0.01; }
		BS_TRUE("à la même place", bSame);
	}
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
	// Une zone garde assez de pierre nue pour ne jamais faire un ruban uni, et assez de teinte pour se lire
	int32 Bare = 0;
	for (int32 Id = 0; Id < 1000; ++Id) { Bare += BSBrokenGround::PaintOf(Id, 0.5f) < 0.3f ? 1 : 0; }
	BS_TRUE("une dalle sur deux reste nue", Bare > 420 && Bare < 580);
	BS_PASS;
}
