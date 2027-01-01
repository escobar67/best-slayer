// Pose du décor de la Fonderie (FBSFonderieKit), sur les vraies cotes du jeu et les boîtes du kit Blender exporté :
// tout module posé existe, le décor n'empiète jamais sur la cour, la porte du boss reste libre, chaque lampe éclaire.
// Cloud seulement : unreal/tools/cloud-tests/run.sh fonderie (fixture générée depuis arena_fonderie.json et kit_fonderie.json).

#include "Arena/BSFonderieKit.h"
#include "../Tests/BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSFonderieFixture.h"

#include <cmath>

namespace BSFonderieKitTest
{
	template <typename... T> std::string Text(const char* Format, T... Args)
	{
		char Buffer[256];
		std::snprintf(Buffer, sizeof(Buffer), Format, Args...);
		return Buffer;
	}
	double Flat(const FVector& A, const FVector& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
	double Far(const FVector& A, const FVector& B) { return std::hypot(A.X - B.X, A.Y - B.Y, A.Z - B.Z); }
	template <typename T, typename F> bool Any(const TArray<T>& List, F Test)
	{
		for (const T& Item : List)
		{
			if (Test(Item))
			{
				return true;
			}
		}
		return false;
	}

	/** Contrôle dont le message porte la mesure. */
	void Check(const std::string& What, bool bOk)
	{
		if (!bOk)
		{
			BSCloud::Fail(What.c_str(), "faux");
		}
	}

	const BSFonderieFixture::FKitModule* Find(const FString& Name)
	{
		for (const BSFonderieFixture::FKitModule& M : BSFonderieFixture::KitModules)
		{
			if (Name == M.Name)
			{
				return &M;
			}
		}
		return nullptr;
	}

	/** Boîte posée : coins du module (x, y, z en m) → Unreal (cm). */
	struct FPosed
	{
		FVector Min = FVector(1e9, 1e9, 1e9);
		FVector Max = FVector(-1e9, -1e9, -1e9);
	};

	FPosed Pose(const FBSFonderiePlacement& P, const BSFonderieFixture::FKitModule& M)
	{
		FPosed Out;
		const double A = FMath::DegreesToRadians(static_cast<double>(P.YawDeg));
		const double C = FMath::Cos(A), S = FMath::Sin(A);
		for (int32 k = 0; k < 8; ++k)
		{
			const double X = ((k & 1) ? M.Max[0] : M.Min[0]) * 100.0 * P.Scale.X;
			const double Y = ((k & 2) ? M.Max[2] : M.Min[2]) * 100.0 * P.Scale.Y;
			const double Z = ((k & 4) ? M.Max[1] : M.Min[1]) * 100.0 * P.Scale.Z;
			const FVector W(P.Location.X + X * C - Y * S, P.Location.Y + X * S + Y * C, P.Location.Z + Z);
			Out.Min = FVector(FMath::Min(Out.Min.X, W.X), FMath::Min(Out.Min.Y, W.Y), FMath::Min(Out.Min.Z, W.Z));
			Out.Max = FVector(FMath::Max(Out.Max.X, W.X), FMath::Max(Out.Max.Y, W.Y), FMath::Max(Out.Max.Z, W.Z));
		}
		return Out;
	}

	/** De combien (cm) la boîte entre dans la cour (carré de demi-côté Half) ; ≤ 0 : dehors. */
	double Intrusion(const FPosed& B, double Half)
	{
		return FMath::Min(FMath::Min(Half - B.Min.X, B.Max.X + Half), FMath::Min(Half - B.Min.Y, B.Max.Y + Half));
	}

	/** Posé dans la cour : sol, socles, îlots, éboulis (cotes vérifiées à part), ciel et particules (sans matière). */
	bool InsideByDesign(const FString& Module)
	{
		return FBSFonderieKit::IsEffect(Module) || Module.StartsWith(TEXT("sol")) || Module == TEXT("socle") || Module == TEXT("eboulis") || Module.StartsWith(TEXT("eclats")) || Module.StartsWith(TEXT("ilot"))
			|| Module == TEXT("dalle_porte") || Module == TEXT("poche") || Module == TEXT("grande_roue");
	}
}

BS_TEST(FBSFonderieKitFilesTest, "BestSlayer.Arena.Fonderie.KitMatchesGame")
{
	const FBSArenaLayout L = BSFonderieFixture::MakeLayout();
	BS_EQ("kit exporté pour le demi-côté du jeu", BSFonderieFixture::KitHalf, L.Half);
	BS_EQ("kit exporté pour le nombre de travées du jeu", BSFonderieFixture::KitBays, L.BayCount());
	for (const TCHAR* Module : FBSFonderieKit::Modules())
	{
		BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s est dans kit_fonderie.glb"), Module), BSFonderieKitTest::Find(Module) != nullptr);
	}
	for (const BSFonderieFixture::FKitModule& M : BSFonderieFixture::KitModules)
	{
		BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s est chargé par l'acteur"), M.Name),
			BSFonderieKitTest::Any(FBSFonderieKit::Modules(), [&M](const TCHAR* Name) { return FString(Name) == M.Name; }));
	}
	FBSFonderieKit Kit, Wide;
	FBSFonderieKit::Build(L, true, Kit);
	FBSFonderieKit::Build(BSFonderieFixture::MakeCourt(), true, Wide);
	for (const TCHAR* Module : FBSFonderieKit::Modules())
	{
		const auto Same = [Module](const FBSFonderiePlacement& P) { return FString(P.Module) == Module; };
		BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s est posé au moins une fois"), Module),
			BSFonderieKitTest::Any(Kit.Placements, Same) || BSFonderieKitTest::Any(Wide.Placements, Same));
	}
	BS_PASS;
}

namespace BSFonderieKitTest
{
/** Cour dégagée, sol et obstacles à leur place : pour la cour du jeu et pour celle du PvP. */
void CheckCourt(const FBSArenaLayout& L)
{
	const double Half = L.Half * 100.0;
	FBSFonderieKit Kit;
	FBSFonderieKit::Build(L, true, Kit);
	int32 Rubble = 0, Slabs = 0, Ladles = 0, Wheels = 0;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Module(P.Module);
		const BSFonderieFixture::FKitModule* M = Find(Module);
		if (!M)
		{
			BSFonderieKitTest::Check(Text("%s : module inconnu", *Module), false);
			continue;
		}
		const FPosed B = Pose(P, *M);
		if (!InsideByDesign(Module))
		{
			// aucune collision sur le décor : ce qui dépasserait du muret à hauteur d'homme se traverserait à l'écran
			double Over = Intrusion(B, Half);
			double Allowed = B.Min.Z > 160.0 ? 30.0 : 6.0;
			if (Module == TEXT("tour_angle"))
			{
				// tour octogonale, un pan face au coin de la cour : distance de ce pan au coin, sur la diagonale ;
				// un corps de 40 cm de rayon reste à 57 cm du coin, il ne la touche jamais
				const double Flat = -M->Min[0] * 100.0;
				Over = Flat - (std::fabs(P.Location.X) - Half) * std::sqrt(2.0);
				Allowed = 40.0;
			}
			Check(Text("%s reste derrière le muret (%.1f cm dans la cour)", *Module, Over), Over <= Allowed);
		}
		else if (Module == TEXT("eboulis"))
		{
			++Rubble;
			BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("éboulis bas (%.0f cm)"), B.Max.Z), B.Max.Z <= 35.0);
			BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("éboulis collé au muret (%.0f cm)"), Intrusion(B, Half)), Intrusion(B, Half) <= 95.0);
		}
		else if (Module.StartsWith(TEXT("eclats")))
		{
			Check(Text("éclats sous la cheville (%.1f cm)", B.Max.Z), B.Max.Z <= 9.0);
			Check(Text("éclats au pied du muret (%.0f cm dans la cour)", Intrusion(B, Half)), Intrusion(B, Half) <= 180.0);
		}
		else if (Module == TEXT("dalle_porte"))
		{
			++Slabs;
			Check(Text("dalle sans marche (%.1f cm)", B.Max.Z), B.Max.Z > 0.0 && B.Max.Z < 10.0);
			// le liseré du module (z < 0) est du côté du centre
			const double A = FMath::DegreesToRadians(static_cast<double>(P.YawDeg));
			const FVector Edge(P.Location.X + FMath::Sin(A) * 60.0, P.Location.Y - FMath::Cos(A) * 60.0, 0.0);
			Check("liseré de la dalle vers le centre", Flat(Edge, FVector(0, 0, 0)) < Flat(P.Location, FVector(0, 0, 0)) - 59.0);
		}
		else if (Module == TEXT("poche"))
		{
			++Ladles;
			Check(Text("poche bien au-dessus des têtes (%.0f cm)", B.Min.Z), B.Min.Z >= 550.0);
			Check(Text("poche près du mur (%.0f cm dans la cour)", Intrusion(B, Half)), Intrusion(B, Half) <= 480.0);
		}
		else if (Module == TEXT("grande_roue"))
		{
			++Wheels;
			Check(Text("grande roue bien au-dessus des têtes (%.0f cm)", B.Min.Z), B.Min.Z >= 440.0);
			Check(Text("grande roue contre le mur (%.0f cm dans la cour)", Intrusion(B, Half)), Intrusion(B, Half) <= 200.0);
			Check(Text("grande roue plus haute que la crête (%.0f cm)", B.Max.Z), B.Max.Z >= 1500.0);
		}
		else if (Module.StartsWith(TEXT("sol")))
		{
			BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("dessus du sol à la hauteur de la collision (%.1f cm)"), B.Max.Z), FMath::Abs(B.Max.Z) <= 2.0);
		}
	}
	BSFonderieKitTest::Check(std::string("des éboulis au pied des murs"), Rubble > 8);
	int32 Outer = 0;
	for (const FVector2D& G : L.GatePoints) { Outer += G.Size() >= L.SlabMinRadius ? 1 : 0; }
	BS_EQ("une dalle par porte du bord", Slabs, Outer);
	// Le Débordement a ses propres portes : aucune dalle de la cour solo
	BS_EQ("portes au bord de la cour", Outer, L.Half > 30.0 ? 0 : 8);
	BS_EQ("une poche de coulée, à l'est", Ladles, 1);
	BS_EQ("une grande roue, au sud", Wheels, 1);
	BS_TRUE("départ du héros au sud, face à la porte", L.HeroStart.X == 0.0 && L.HeroStart.Y == 9.0);
	FBSArenaLayout Bare = L;
	Bare.bGateSlabs = false;
	FBSFonderieKit BareKit;
	FBSFonderieKit::Build(Bare, true, BareKit);
	BS_TRUE("réglage coupé : pas de dalle", !Any(BareKit.Placements, [](const FBSFonderiePlacement& P) { return FString(P.Module) == TEXT("dalle_porte"); }));

	// Socles et îlots : la silhouette suit la collision du jeu (décor sans collision propre)
	auto Matches = [&](const TCHAR* Module, const FVector& At, double HalfWidth, double Height)
	{
		for (const FBSFonderiePlacement& P : Kit.Placements)
		{
			if (FString(P.Module) == Module && BSFonderieKitTest::Flat(P.Location, At) < 1.0)
			{
				const BSFonderieFixture::FKitModule& M = *Find(P.Module);
				const double Wide = FMath::Max(M.Max[0] - M.Min[0], M.Max[2] - M.Min[2]) * 50.0 * P.Scale.X;
				const double Tall = M.Max[1] * 100.0 * P.Scale.Z;
				BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s : demi-largeur %.0f cm pour %.0f"), Module, Wide, HalfWidth), FMath::Abs(Wide - HalfWidth) <= 18.0);
				BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s : hauteur %.0f cm pour %.0f"), Module, Tall, Height), FMath::Abs(Tall - Height) <= 15.0);
				return;
			}
		}
		BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s absent à sa place"), Module), false);
	};
	for (const FBSArenaPlinth& P : L.Plinths)
	{
		Matches(TEXT("socle"), BSArenaSpace::GroundToUnreal(P.Pos), P.Radius * 100.0, P.Height * 100.0);
	}
	for (const FBSArenaIsland& I : L.Islands)
	{
		Matches(I.Kind == TEXT("futs") ? TEXT("ilot_caisses") : *(FString(TEXT("ilot_")) + I.Kind), BSArenaSpace::GroundToUnreal(I.Pos), FMath::Max(I.Size.X, I.Size.Z) * 50.0, I.Size.Y * 100.0);
	}

	// Dallage et cendres jusqu'aux murs (contrôle R53 : 48 m de dalles pour une cour de 80 m en PvP)
	int32 Floors = 0;
	FPosed Ash;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Module(P.Module);
		if (!Module.StartsWith(TEXT("sol")) && Module != TEXT("cendres")) { continue; }
		const FPosed B = Pose(P, *Find(Module));
		if (Module == TEXT("cendres"))
		{
			Ash.Min = FVector(FMath::Min(Ash.Min.X, B.Min.X), FMath::Min(Ash.Min.Y, B.Min.Y), 0);
			Ash.Max = FVector(FMath::Max(Ash.Max.X, B.Max.X), FMath::Max(Ash.Max.Y, B.Max.Y), 0);
			continue;
		}
		++Floors;
		// fond sombre sous les arcades : 8 m de plus que la cour, jamais au-delà
		Check(Text("%s : %.0f cm pour une cour de %.0f", *Module, B.Max.X, Half), FMath::Abs(B.Max.X - Half - 800.0) <= 10.0 && FMath::Abs(B.Min.X + Half + 800.0) <= 10.0
			&& FMath::Abs(B.Max.Y - Half - 800.0) <= 10.0 && FMath::Abs(B.Min.Y + Half + 800.0) <= 10.0);
	}
	Check(std::string("un seul sol"), Floors == 1);
	Check(Text("cendres jusqu'aux murs (%.0f cm)", Ash.Max.X), FMath::Min(FMath::Min(Ash.Max.X, Ash.Max.Y), FMath::Min(-Ash.Min.X, -Ash.Min.Y)) >= Half);
}
}

BS_TEST(FBSFonderieKitCourtTest, "BestSlayer.Arena.Fonderie.CourtStaysClear")
{
	BSFonderieKitTest::CheckCourt(BSFonderieFixture::MakeLayout());
	BS_PASS;
}

BS_TEST(FBSFonderieKitPvpCourtTest, "BestSlayer.Arena.Fonderie.PvpCourtIsCovered")
{
	BSFonderieKitTest::CheckCourt(BSFonderieFixture::MakeCourt());
	BS_PASS;
}

BS_TEST(FBSFonderieKitMachinesTest, "BestSlayer.Arena.Fonderie.MachinesAndDoor")
{
	const FBSArenaLayout L = BSFonderieFixture::MakeLayout();
	FBSFonderieKit Kit;
	FBSFonderieKit::Build(L, true, Kit);
	const int32 Bays = L.BayCount();
	for (int32 Side = 0; Side < 4; ++Side)
	{
		for (int32 Bay = 0; Bay + 1 < Bays; ++Bay)
		{
			BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("côté %d, travées %d et %d : machines différentes"), Side, Bay, Bay + 1), !(FString(FBSFonderieKit::MachineOf(Side, Bay)) == FBSFonderieKit::MachineOf(Side, Bay + 1)));
		}
	}
	// porte du boss : rien devant ni dedans, sauf l'arcade et son fond
	const float DoorX = -L.Half + L.BayWidth() * (L.BossDoorBay + 0.5f);
	const FVector Sill = BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(L.BossDoorSide, L.Half, FVector(DoorX, 0, 1.0)));
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Module(P.Module);
		const bool bFrame = Module == TEXT("seuil") || Module == TEXT("portail") || Module.StartsWith(TEXT("vantail")) || Module.StartsWith(TEXT("travee")) || Module.StartsWith(TEXT("fond"));
		if (!bFrame && BSFonderieKitTest::Flat(P.Location, Sill) < 250.0)
		{
			BSFonderieKitTest::Check(BSFonderieKitTest::Text(TEXT("%s encombre la porte du boss"), *Module), false);
		}
	}
	BS_PASS;
}

BS_TEST(FBSFonderieKitLightsTest, "BestSlayer.Arena.Fonderie.EveryLampHasALight")
{
	const FBSArenaLayout L = BSFonderieFixture::MakeLayout();
	FBSFonderieKit Kit, Again;
	FBSFonderieKit::Build(L, true, Kit);
	FBSFonderieKit::Build(L, true, Again);
	int32 Count[7] = {0, 0, 0, 0, 0, 0, 0};
	for (const FBSFonderieLight& Light : Kit.Lights)
	{
		++Count[static_cast<int32>(Light.Kind)];
		if (Light.Kind == EBSFonderieLight::Alcove || Light.Kind == EBSFonderieLight::Brazier)
		{
			const bool bLamp = Light.Kind == EBSFonderieLight::Alcove;
			BSFonderieKitTest::Check(std::string("une source visible à moins de 1,2 m de chaque lumière"), BSFonderieKitTest::Any(Kit.Placements, [&](const FBSFonderiePlacement& P)
			{
				const FString Module(P.Module);
				return (bLamp ? Module.StartsWith(TEXT("lampe")) : Module == TEXT("flamme")) && BSFonderieKitTest::Far(P.Location, Light.Location) < 120.0;
			}));
		}
	}
	int32 Breach = 0;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		for (int32 Bay = 0; Bay < L.BayCount(); ++Bay) { Breach += FBSFonderieKit::IsBreach(L, Side, Bay) ? 1 : 0; }
	}
	BS_EQ("une seule brèche, de deux travées", Breach, 2);
	int32 Lit = 0, Dead = 0, Flames = 0, Forges = 0, Windows = 0;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Module(P.Module);
		if (Module == TEXT("flamme")) { ++Flames; }
		if (Module == TEXT("forge")) { ++Forges; }
		if (Module == TEXT("verriere")) { ++Windows; }
		if (Module == TEXT("lampe_eteinte")) { ++Dead; }
		else if (Module.StartsWith(TEXT("lampe"))) { ++Lit; }
	}
	BS_EQ("une vasque par forge du jeu", Forges, 4 * L.ForgeX.Num());
	BS_EQ("une lumière par flamme, aucune pour un feu couvert", Count[static_cast<int32>(EBSFonderieLight::Brazier)], Flames);
	BS_TRUE("au moins la moitié des feux brûlent", Flames * 2 >= Forges && Flames < Forges);
	BS_EQ("deux verrières au sud", Windows, 2);
	const int32 Machines = 4 * L.BayCount() - 2 - Breach - Windows;   // sans la porte du boss, le haut-fourneau, la brèche ni les verrières
	BS_EQ("une lampe par machine", Lit + Dead, Machines);
	BS_EQ("une lumière par lampe allumée, aucune pour un tube mort", Count[static_cast<int32>(EBSFonderieLight::Alcove)], Lit);
	BS_TRUE("quelques travées mortes, la plupart éclairées", Dead >= 3 && Dead * 2 < Lit);
	BS_EQ("un appoint par machine, deux dans une travée morte, un par verrière, aucun dans la brèche, un sur la porte, un sur le haut-fourneau, un sur la poche et deux sur la grande roue", Count[static_cast<int32>(EBSFonderieLight::BayFill)], Machines + Dead + Windows + 5);
	BS_EQ("une lueur de haut-fourneau", Count[static_cast<int32>(EBSFonderieLight::Focal)], 1);
	BS_EQ("une lueur de porte", Count[static_cast<int32>(EBSFonderieLight::Door)], 1);
	BS_EQ("lune à l'est : trois appoints, sur le seul mur qui la cache", Count[static_cast<int32>(EBSFonderieLight::CourtFill)], 3);
	BS_EQ("un seuil de porte", Count[static_cast<int32>(EBSFonderieLight::DoorSill)], 1);

	TArray<FBSFonderieLight> Old;
	FBSFonderieKit::FallbackLights(L, Old);
	int32 OldCount[7] = {0, 0, 0, 0, 0, 0, 0};
	for (const FBSFonderieLight& Light : Old) { ++OldCount[static_cast<int32>(Light.Kind)]; }
	BS_EQ("sans kit : tous les feux éclairent, comme avant", OldCount[static_cast<int32>(EBSFonderieLight::Brazier)], 4 * L.ForgeX.Num());
	BS_EQ("sans kit : une lampe par alcôve sauf la porte", OldCount[static_cast<int32>(EBSFonderieLight::Alcove)], 4 * L.BayCount() - 1);
	BS_EQ("sans kit : un appoint par machine", OldCount[static_cast<int32>(EBSFonderieLight::BayFill)], Machines + Breach + Windows);
	BS_EQ("sans kit : pas d'appoint de cour", OldCount[static_cast<int32>(EBSFonderieLight::CourtFill)], 0);

	// ferrures de la porte : chaque demi-soleil du côté de son battant (repère de la porte : X = regard vers la cour × haut)
	const FVector Sill = BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(L.BossDoorSide, L.Half, FVector(-L.Half + L.BayWidth() * (L.BossDoorBay + 0.5f), 0, L.BossDoorDepth)));
	const FVector Court = BSArenaSpace::ToUnreal(BSArenaSpace::SidePointGodot(L.BossDoorSide, L.Half, FVector(-L.Half + L.BayWidth() * (L.BossDoorBay + 0.5f), 0, L.BossDoorDepth - 1.f))) - Sill;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Leaf = FBSFonderieKit::DoorLeafOf(P.Module);
		if (Leaf.IsEmpty()) { continue; }
		const BSFonderieFixture::FKitModule* M = BSFonderieKitTest::Find(P.Module);
		const double Mid = (M->Min[0] + M->Max[0]) * 0.5, A = FMath::DegreesToRadians(static_cast<double>(P.YawDeg));
		// X de la porte = Court × haut (FRotationMatrix::MakeFromYZ)
		const double Along = Mid * (FMath::Cos(A) * Court.Y - FMath::Sin(A) * Court.X);
		BSFonderieKitTest::Check(std::string("demi-soleil gauche sur le battant gauche (x < 0 de la porte)"), Leaf == TEXT("PorteBattantG") ? Along < 0.0 : Along > 0.0);
	}

	int32 Night = 0;
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		if (FBSFonderieKit::DimsAtNight(P.Module)) { ++Night; }
	}
	BS_TRUE("ciel et forteresse s'éteignent la nuit, pas la cour", FBSFonderieKit::DimsAtNight(TEXT("ciel")) && Night > 5 && !FBSFonderieKit::DimsAtNight(TEXT("sol")) && !FBSFonderieKit::DimsAtNight(TEXT("pilier")));

	bool bSame = Kit.Placements.Num() == Again.Placements.Num();
	for (int32 i = 0; bSame && i < Kit.Placements.Num(); ++i)
	{
		bSame = FString(Kit.Placements[i].Module) == Again.Placements[i].Module && BSFonderieKitTest::Far(Kit.Placements[i].Location, Again.Placements[i].Location) <= 0.0
			&& Kit.Placements[i].YawDeg == Again.Placements[i].YawDeg;
	}
	BSFonderieKitTest::Check(std::string("même forme, même décor"), bSame);
	BSFonderieKitTest::Check(std::string("la vapeur ne porte pas d'ombre"), !(FBSFonderieKit::CastsShadow(TEXT("vapeur"))));
	BSFonderieKitTest::Check(std::string("les machines portent ombre"), FBSFonderieKit::CastsShadow(TEXT("presse")));
	BS_PASS;
}

#endif
