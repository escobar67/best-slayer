// Tests des effets de coup (étincelles, éclat, croissant de lame, chiffres de dégâts).
// Unreal : Automation RunTests BestSlayer.Presentation ; cloud : bash unreal/tools/cloud-tests/run.sh scene

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Presentation/BSCombatFxSim.h"

BS_TEST(FBSCombatFxImpactTest, "BestSlayer.Presentation.ImpactBurstsThenDies")
{
	FBSCombatFxConfig Cfg;
	Cfg.Heavy.Cut = 0.4f;
	Cfg.Heavy.Sparks = 18;
	FBSCombatFxSim Sim;
	Sim.AddImpact(Cfg, Cfg.Light, false, FVector(0, 0, 100), FVector(1, 0, 0), Cfg.HeroColor);
	BS_EQ("Coup léger : étincelles du palier", Sim.NumSparks(), Cfg.Light.Sparks);
	BS_EQ("Coup léger : éclat sans entaille", Sim.NumFlashes(), 1);
	Sim.AddImpact(Cfg, Cfg.Heavy, true, FVector(0, 0, 100), FVector(1, 0, 0), Cfg.HeroColor);
	BS_EQ("Coup lourd : éclat et entaille en plus", Sim.NumFlashes(), 3);
	Sim.Step(0.02f);
	FBSFxMesh Mesh;
	Sim.Build(FVector(-500, 0, 200), Mesh);
	BS_TRUE("Des triangles sont dessinés", Mesh.Vertices.Num() > 0 && Mesh.Vertices.Num() == Mesh.Colors.Num());
	double SumX = 0;
	for (int32 I = 0; I < Mesh.Vertices.Num(); ++I)
	{
		SumX += Mesh.Vertices[I].X;
		BS_TRUE("Sommet fini", Mesh.Vertices[I].Size() < 5000.0);
		BS_TRUE("Opacité bornée", Mesh.Colors[I].A >= 0.f && Mesh.Colors[I].A <= 1.f);
	}
	BS_TRUE("La gerbe part dans le sens du coup", SumX > 0.0);
	for (int32 I = 0; I < 60; ++I) { Sim.Step(1.f / 60.f); }
	BS_TRUE("Tout est éteint après une seconde", Sim.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSCombatFxCapacityTest, "BestSlayer.Presentation.FxStayInsideFixedBuffer")
{
	FBSCombatFxConfig Cfg;
	Cfg.Finisher.Cut = 0.55f;
	Cfg.Finisher.Sparks = 28;
	FBSCombatFxSim Sim;
	for (int32 I = 0; I < 60; ++I)
	{
		Sim.AddImpact(Cfg, Cfg.Finisher, true, FVector(I, 0, 100), FVector(0, 1, 0), Cfg.HeroColor);
		Sim.AddArc(FVector(0, 0, 100), FVector(1, 0, 0), 250.f, 75.f, I % 2 == 0 ? 1.f : -1.f, 22.f, 85.f, 0.3f, Cfg.HeroColor);
	}
	BS_EQ("Croissants plafonnés", Sim.NumArcs(), FBSCombatFxSim::MaxArcs);
	FBSFxMesh Mesh;
	Sim.Step(0.01f);
	Sim.Build(FVector(-500, 0, 200), Mesh);
	BS_TRUE("Jamais plus que la réserve", Mesh.Vertices.Num() <= FBSCombatFxSim::MaxVertices);
	Mesh.Pad(FBSCombatFxSim::MaxVertices, FVector(0, 0, 0));
	BS_EQ("Réserve pleine", Mesh.Vertices.Num(), FBSCombatFxSim::MaxVertices + 0);
	BS_EQ("Un indice par sommet", Mesh.Triangles.Num(), Mesh.Vertices.Num());
	BS_PASS;
}

BS_TEST(FBSCombatFxArcTest, "BestSlayer.Presentation.SwordArcCoversTheReach")
{
	FBSCombatFxSim Sim;
	Sim.AddArc(FVector(0, 0, 100), FVector(1, 0, 0), 300.f, 60.f, 1.f, 0.f, 80.f, 0.3f, FLinearColor(0.f, 1.f, 1.f));
	FBSFxMesh Mesh;
	Sim.Build(FVector(-500, 0, 200), Mesh);
	double Far = 0.0;
	for (int32 I = 0; I < Mesh.Vertices.Num(); ++I)
	{
		const FVector P = Mesh.Vertices[I] - FVector(0, 0, 100);
		Far = FMath::Max(Far, P.GetSafeNormal2D().X > 0.0 ? FVector(P.X, P.Y, 0).Size() : 0.0);
		BS_TRUE("Le croissant reste devant le héros", P.X > 0.0);
	}
	BS_NEAR("Le fil passe à la portée du coup", Far, 300.0, 1.0);
	Sim.Step(0.31f);
	BS_EQ("Croissant éteint", Sim.NumArcs(), 0);
	BS_PASS;
}

BS_TEST(FBSDamageNumbersTest, "BestSlayer.Presentation.DamageNumbersMergeAndCap")
{
	FBSDamageNumbers N;
	BS_EQ("Premier coup", N.Add(1, 1.f, 12.f, false, FVector(0, 0, 0)), 12);
	BS_EQ("Coup rapproché : additionné", N.Add(1, 1.1f, 8.f, true, FVector(0, 0, 0)), 20);
	BS_EQ("Un seul chiffre", N.GetItems().Num(), 1);
	BS_TRUE("Critique gardé", N.GetItems()[0].bCrit);
	const FBSDamageNumberLook Start = N.Look(N.GetItems()[0], 1.1f);
	BS_NEAR("Claque critique", Start.Pop, N.Cfg.CritPopFrom, 0.001);
	BS_TRUE("Hauteur plafonnée", Start.SizePx <= N.Cfg.MaxHeightPx);
	BS_EQ("Après la fenêtre : nouveau chiffre", N.Add(1, 1.75f, 5.f, false, FVector(0, 0, 0)), 5);
	N.Prune(4.f);
	BS_EQ("Chiffres éteints", N.GetItems().Num(), 0);
	for (int32 I = 0; I < 6; ++I) { N.Add(10 + I, 5.f, 10.f + I, false, FVector(0, 0, 0)); }
	BS_EQ("Plafond : un petit coup n'apparaît pas", N.Add(50, 5.f, 3.f, false, FVector(0, 0, 0)), 0);
	BS_EQ("Plafond : un gros coup prend la place du plus petit", N.Add(51, 5.f, 40.f, false, FVector(0, 0, 0)), 40);
	BS_EQ("Toujours six chiffres", N.GetItems().Num(), 6);
	BS_PASS;
}

BS_TEST(FBSDamageNumberColorTest, "BestSlayer.Presentation.DamageNumberColors")
{
	FBSDamageNumbers N;
	const FBSDamageNumberConfig& C = N.Cfg;
	const auto Same = [](const FLinearColor& A, const FLinearColor& B) { return A.R == B.R && A.G == B.G && A.B == B.B; };
	// Valeurs d'enemies.json : Tank de face (résistance 0,25, armure 40, bouclier 0,8), Pétard contre le feu (0,5)
	BS_TRUE("Bouclier du Tank : gris", Same(C.ColorOf(TEXT("physique"), C.KeptShare(TEXT("physique"), 0.25f, 40.f, 0.8f)), C.Reduced));
	BS_TRUE("Tank de dos : blanc", Same(C.ColorOf(TEXT("physique"), C.KeptShare(TEXT("physique"), 0.25f, 40.f, 0.f)), C.Color));
	BS_TRUE("Tank Blindé de dos : gris", Same(C.ColorOf(TEXT("physique"), C.KeptShare(TEXT("physique"), 0.25f, 90.f, 0.f)), C.Reduced));
	BS_TRUE("La moitié tout juste n'est pas grise", Same(C.ColorOf(TEXT("feu"), C.KeptShare(TEXT("feu"), 0.5f, 0.f, 0.f)), C.Fire));
	BS_TRUE("La foudre ignore l'armure", Same(C.ColorOf(TEXT("foudre"), C.KeptShare(TEXT("foudre"), 0.f, 500.f, 0.f)), C.Lightning));
	BS_TRUE("Faille", Same(C.ColorOf(TEXT("faille"), 1.f), C.Rift));
	N.Add(1, 1.f, 10.f, false, FVector(0, 0, 0), C.Color);
	N.Add(1, 1.1f, 10.f, false, FVector(0, 0, 0), C.Lightning);
	BS_TRUE("Coup ajouté : la couleur du dernier", Same(N.GetItems()[0].Color, C.Lightning));
	BS_PASS;
}

#endif
