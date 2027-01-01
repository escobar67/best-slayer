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
	Sim.Build(FVector(0, 0, 110), Mesh);
	for (const FLinearColor& Shown : Mesh.Colors) { BS_TRUE("Contre la caméra, plus rien ne brille", Shown.A < 0.05f); }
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
	const FLinearColor Ivory(0.85f, 0.62f, 0.34f);
	BS_TRUE("Type propre du héros : sa couleur", Same(C.ColorOf(TEXT("faille"), 1.f, &Ivory), Ivory));
	BS_TRUE("Réduit : gris quand même", Same(C.ColorOf(TEXT("faille"), 0.1f, &Ivory), C.Reduced));
	BS_TRUE("La foudre ignore l'armure", Same(C.ColorOf(TEXT("foudre"), C.KeptShare(TEXT("foudre"), 0.f, 500.f, 0.f)), C.Lightning));
	BS_TRUE("Faille", Same(C.ColorOf(TEXT("faille"), 1.f), C.Rift));
	N.Add(1, 1.f, 10.f, false, FVector(0, 0, 0), C.Color);
	N.Add(1, 1.1f, 10.f, false, FVector(0, 0, 0), C.Lightning);
	BS_TRUE("Coup ajouté : la couleur du dernier", Same(N.GetItems()[0].Color, C.Lightning));
	BS_PASS;
}

BS_TEST(FBSNumberLayoutTest, "BestSlayer.Presentation.DamageNumberLayout")
{
	FBSDamageNumbers N;
	// Cinq ennemis serrés, touchés à la même image, à droite du héros ; 0,6 px par cm
	const FBSScreenBox Hero = {900.0, 500.0, 90.0, 200.0};
	TArray<FBSNumberView> Views;
	for (int32 I = 0; I < 5; ++I)
	{
		N.Add(I, 1.f, 25.f, false, FVector(0, 0, 0));
		FBSNumberView V;
		V.bVisible = true;
		V.Anchor = FVector2D(1010.0 + 45.0 * I, 480.0);
		V.PxPerCm = 0.6f;
		Views.Add(V);
	}
	N.Arrange(1.f, 0.016f, 1.f, Views, Hero);
	const auto Box = [&](int32 I)
	{
		const FBSDamageNumber& D = N.GetItems()[I];
		return FBSScreenBox::Label(Views[I].Anchor + D.Offset, N.Look(D, 1.f).SizePx, 2);
	};
	int32 Over = 0;
	for (int32 I = 0; I < 5; ++I)
	{
		BS_TRUE("Aucun chiffre sur le héros", Box(I).Overlap(Hero) <= 0.0 && N.GetItems()[I].Veil == 0.f);
		BS_TRUE("Près de sa cible", FMath::Abs(N.GetItems()[I].Offset.X) <= N.Cfg.MaxSidePx && -N.GetItems()[I].Offset.Y <= N.Cfg.MaxUpPx);
		for (int32 K = 0; K < I; ++K) { Over += Box(I).Overlap(Box(K)) > 0.0 ? 1 : 0; }
	}
	BS_EQ("Aucun recouvrement entre voisins", Over, 0);
	// Le héros dashe sous un chiffre : il s'efface en fondu, puis revient
	const FBSScreenBox Under = {Box(0).X - 10.0, Box(0).Y - 60.0, 200.0, 200.0};
	N.Arrange(1.02f, 0.02f, 1.f, Views, Under);
	BS_NEAR("Fondu en route", N.GetItems()[0].Veil, 0.2f, 1e-4);
	N.Arrange(1.12f, 0.1f, 1.f, Views, Under);
	BS_NEAR("Presque transparent", N.GetItems()[0].Veil, N.Cfg.OverHero, 1e-4);
	BS_PASS;
}

BS_TEST(FBSNumberGrowTest, "BestSlayer.Presentation.DamageNumbersKeepApart")
{
	// Mêlée serrée (V93) : cinq cibles dans 400 px, trois vagues de coups, 400 tirages ; des totaux grossissent, d'autres deviennent critiques
	const FBSScreenBox Hero = {900.0, 500.0, 90.0, 200.0};
	uint32 State = 12345u;
	const auto Rand = [&State] { State = State * 1664525u + 1013904223u; return static_cast<float>(State >> 8) / 16777216.f; };
	int32 Seen = 0, Hidden = 0, Astray = 0;
	double Farthest = 0.0;
	double Fastest = 0.0;
	for (int32 Draw = 0; Draw < 400; ++Draw)
	{
		FBSDamageNumbers N;
		TArray<FVector2D> At;
		for (int32 I = 0; I < 5; ++I) { At.Add(FVector2D(745.0 + 400.0 * Rand(), 440.0 + 60.0 * Rand())); }
		for (int32 Frame = 0; Frame < 72; ++Frame)
		{
			const float Now = static_cast<float>(Frame) / 60.f;
			N.Prune(Now);
			if (Frame % 15 == 0 && Frame < 45)
			{
				for (int32 I = 0; I < 5; ++I)
				{
					if (Rand() < 0.8f) { N.Add(I, Now, 18.f + 70.f * Rand(), Rand() < 0.2f, FVector(0, 0, 0)); }
				}
			}
			TArray<FBSNumberView> Views;
			TArray<FVector2D> Was;
			for (const FBSDamageNumber& D : N.GetItems())
			{
				FBSNumberView V;
				V.bVisible = true;
				V.Anchor = At[D.TargetId];
				V.PxPerCm = 0.6f;
				Views.Add(V);
				Was.Add(D.Offset);
			}
			TArray<int32> Old;
			for (const FBSDamageNumber& D : N.GetItems()) { Old.Add(D.bPlaced ? 1 : 0); }
			N.Arrange(Now, 1.f / 60.f, 1.f, Views, Hero);
			TArray<FBSScreenBox> Boxes;
			for (int32 I = 0; I < N.GetItems().Num(); ++I)
			{
				const FBSDamageNumber& D = N.GetItems()[I];
				const FBSDamageNumberLook L = N.Look(D, Now);
				if (Old[I] == 1) { Fastest = FMath::Max(Fastest, (D.Offset - Was[I]).Size()); }
				if (L.Alpha < 0.3f) { continue; }
				const FVector2D C = Views[I].Anchor + D.Offset;
				Farthest = FMath::Max(Farthest, D.Offset.Size());
				bool bOther = false;
				for (int32 K = 0; K < 5; ++K) { bOther = bOther || (C - At[K]).Size() < D.Offset.Size() - 0.01; }
				Astray += bOther ? 1 : 0;
				Boxes.Add(FBSScreenBox::Label(FVector2D(C.X, C.Y - L.RiseCm * 0.6f), L.SizePx, FString::FromInt(FMath::RoundToInt(D.Total)).Len()));
			}
			for (int32 I = 0; I < Boxes.Num(); ++I)
			{
				double Cover = 0.0;
				for (int32 K = 0; K < Boxes.Num(); ++K) { Cover = K == I ? Cover : FMath::Max(Cover, Boxes[I].Overlap(Boxes[K])); }
				++Seen;
				Hidden += Cover > 0.25 * Boxes[I].W * Boxes[I].H ? 1 : 0;
			}
		}
	}
	BS_TRUE("Jamais à plus de 90 px de sa cible", Farthest < 90.5);
	BS_TRUE("Moins de 15 % de chiffres plus proches d'une autre cible", Astray * 100 < Seen * 15);
	BS_TRUE("Moins de 3 % de chiffres recouverts d'un quart", Hidden * 100 < Seen * 3);
	BS_TRUE("Aucun saut : un chiffre glisse", Fastest < 14.0);
	BS_PASS;
}

BS_TEST(FBSNumberBusyTest, "BestSlayer.Presentation.DamageNumbersWhenBusy")
{
	FBSDamageNumbers N;
	N.Cfg.StackMergeS = 0.f;
	N.Add(1, 1.f, 10.f, false, FVector(0, 0, 0));
	N.Add(1, 1.4f, 10.f, false, FVector(0, 0, 0));
	BS_EQ("Au calme, 0,4 s sépare deux chiffres", N.GetItems().Num(), 2);
	FBSDamageNumbers B;
	B.Cfg.StackMergeS = 0.f;
	B.bBusy = true;
	B.Add(1, 1.f, 10.f, false, FVector(0, 0, 0));
	const float Rise = B.Look(B.GetItems()[0], 1.4f).RiseCm;
	BS_EQ("En surcharge, ils s'additionnent", B.Add(1, 1.4f, 10.f, false, FVector(0, 0, 0)), 20);
	BS_NEAR("Il grossit sans retomber", B.Look(B.GetItems()[0], 1.5f).RiseCm, Rise, 1e-3);
	BS_PASS;
}

#endif
