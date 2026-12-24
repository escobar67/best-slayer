#include "CoreMinimal.h"
#include "PvP/BSPvpFx.h"
#include "PvP/BSPvpFanalModel.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Tests/BSTestMacros.h"
#include "BSPvpFanalFile.h"

namespace BSPvpFxTestNs
{
	/** Fait tenir un maillage dans une boîte et vérifie ses opacités. */
	bool IsSane(const FBSVfxMesh& M, double Reach)
	{
		if (M.Triangles.Num() == 0 || M.Triangles.Num() % 3 != 0) { return false; }
		for (int32 I = 0; I < M.Vertices.Num(); ++I)
		{
			const double D = M.Vertices[I].Size();
			if (!(D < Reach) || !(M.Colors[I].A >= 0.f)) { return false; }
		}
		return true;
	}
	double Highest(const FBSVfxMesh& M)
	{
		double Z = -1.0e9;
		for (const FVector& V : M.Vertices) { Z = FMath::Max(Z, V.Z); }
		return Z;
	}
}

BS_TEST(FBSPvpModelFanalTest, "BestSlayer.PvP.Modele.Fanal")
{
	TArray<uint8> Bytes;
	BS_TRUE("le modèle du Fanal est dans le dépôt", BSPvpFanalFile::Load(Bytes));
	TArray<FBSPvpModelPart> Parts;
	FString Error;
	BS_TRUE("le GLB du Fanal se lit", BSPvpModel::Read(Bytes, Parts, Error));
	int32 Tris = 0, Panes = 0;
	bool bNormals = true;
	double Top = 0.0;
	const FBSPvpModelPart* Tower = nullptr;
	for (const FBSPvpModelPart& P : Parts)
	{
		Tris += P.Triangles.Num() / 3;
		if (P.Node.StartsWith(TEXT("vitre_"))) { ++Panes; }
		if (P.Node == TEXT("tour") && P.Material == TEXT("pierre")) { Tower = &P; }
		if (P.Node == TEXT("fleche")) { for (const FVector& V : P.Points) { Top = FMath::Max(Top, V.Z + P.At.Z); } }
		for (int32 I = 0; I + 2 < P.Triangles.Num(); I += 3)
		{
			const FVector& A = P.Points[P.Triangles[I]];
			const FVector N = FVector::CrossProduct(P.Points[P.Triangles[I + 1]] - A, P.Points[P.Triangles[I + 2]] - A);
			bNormals = bNormals && FVector::DotProduct(N, P.Normals[P.Triangles[I]]) >= 0.0;
		}
		if (P.Node == TEXT("contrefort_1"))
		{
			// Godot : (−3,135 ; 0 ; 1,81), −150° → Unreal : (−181 ; −313,5 ; 0), 150°
			BS_NEAR("contrefort 1 : X", P.At.X, -181.0, 0.2);
			BS_NEAR("contrefort 1 : Y", P.At.Y, -313.5, 0.2);
			BS_NEAR("contrefort 1 : lacet", BSVfxMath::Wrap(P.YawDeg, 360.f), 150.f, 0.1f);
		}
	}
	BS_EQ("47 400 triangles, comme dans le fichier", Tris, 47400);
	BS_TRUE("16 vitraux", Panes >= 16);
	BS_TRUE("les triangles suivent les normales", bNormals);
	BS_NEAR("pointe de la flèche à 13,25 m", Top, 1325.0, 1.0);
	BS_TRUE("le fût de pierre est une pièce", Tower != nullptr);
	if (Tower != nullptr)
	{
		const FBSPvpModelPart Cut = BSPvpModel::Broken(*Tower, 520.f, 60.f);
		double High = 0.0;
		for (const int32 I : Cut.Triangles) { High = FMath::Max(High, Cut.Points[I].Z); }
		BS_TRUE("fût rompu : rien au-dessus de la cassure", High <= 580.0 && Cut.Triangles.Num() > 300 && Cut.Triangles.Num() < Tower->Triangles.Num());
	}
	FBSFanalModel Model;
	FBSFanalLookConfig Cfg;
	Model.Build(Parts, Cfg);
	double Low = 1.0e9;
	int32 Glass = 0;
	for (const FBSFanalPiece& P : Model.Pieces)
	{
		Glass += P.Material == TEXT("verre") ? 1 : 0;
		if (P.Group == EBSFanalGroup::Spire) { for (const FVector& V : P.Points) { Low = FMath::Min(Low, V.Z); } }
	}
	BS_EQ("pas de verre opaque devant la flamme", Glass, 0);
	BS_TRUE("le cône plein est remonté dans la flèche", Low > -60.0);
	BS_TRUE("veines : assez pour lire la montée, pas trop pour l'image", Model.Veins.Num() > 400 && Model.Veins.Num() < 4500);
	FBSFanalPose Up, Down;
	Down.Collapse = 1.f;
	for (float& K : Down.Pinnacle) { K = 1.f; }
	BS_TRUE("debout : fût entier", Model.IsShown(EBSFanalGroup::Shaft, Up) && !Model.IsShown(EBSFanalGroup::Stump, Up));
	BS_TRUE("tombé : fût rompu", !Model.IsShown(EBSFanalGroup::Shaft, Down) && Model.IsShown(EBSFanalGroup::Stump, Down));
	BS_NEAR("flèche couchée près du sol", Model.Place(EBSFanalGroup::Spire, Down).At.Z, 105.0, 0.5);
	BS_NEAR("pinacle posé sur les dalles", Model.Place(EBSFanalGroup::Pinnacle1, Down).At.Z, 36.0, 0.5);
	BS_NEAR("lanterne affaissée de 2 m", Model.Place(EBSFanalGroup::Head, Up).At.Z - Model.Place(EBSFanalGroup::Head, Down).At.Z, 200.0, 0.5);
	Bytes[25] = 'x';
	TArray<FBSPvpModelPart> None;
	BS_FALSE("un fichier abîmé est refusé", BSPvpModel::Read(TArray<uint8>(), None, Error));
	BS_PASS;
}

BS_TEST(FBSPvpFxShapesTest, "BestSlayer.PvP.Effets.Formes")
{
	using namespace BSPvpFxTestNs;
	const FVector Eye(-600, 100, 300);
	const FBSPvpFrame F = FBSPvpFrame::Upright(FVector(0, 0, 0), 0.f);
	BS_NEAR("un repère tourné de 90° regarde vers Y", FBSPvpFrame::Upright(FVector(0, 0, 0), 90.f).X.Y, 1.0, 1.0e-6);
	const FBSPvpFrame T = F.Turned(1, 30.f).Turned(0, 20.f).Turned(2, 50.f);
	BS_NEAR("un repère tourné reste droit", FVector::DotProduct(FVector::CrossProduct(T.X, T.Y), T.Z), 1.0, 1.0e-5);

	FBSFanalLookConfig Cfg;
	FBSFanalAnimator Anim(Cfg);
	TArray<FBSPvpVein> Veins;
	for (int32 I = 0; I < 70; ++I)
	{
		FBSPvpVein& V = Veins.AddDefaulted_GetRef();
		V.A = FVector(-250, 0, 10.0 * I);
		V.B = V.A + FVector(0, 4, 10);
		V.Normal = FVector(-1, 0, 0);
	}
	const auto Draw = [&](float Health, float Pressure, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		Anim.SetHealthRatio(Health);
		Anim.SetPressure(Pressure);
		for (int32 I = 0; I < 600; ++I) { Anim.Tick(1.f / 60.f); }
		BSPvpFx::Fanal(Glow, Dust, Eye, F, Anim.GetPose(), Cfg, Veins, 10.f);
	};
	FBSVfxMesh Full, FullDust, Low, LowDust;
	Draw(1.f, 0.f, Full, FullDust);
	Draw(0.3f, 1.f, Low, LowDust);
	BS_TRUE("Fanal plein : lueurs saines", IsSane(Full, 3000.0));
	BS_TRUE("Fanal entamé : lueurs saines", IsSane(Low, 3000.0));
	BS_EQ("intact : pas de fumée", FullDust.Triangles.Num(), 0);
	BS_TRUE("entamé : il fume", LowDust.Triangles.Num() > 0);
	FBSVfxMesh Calm, CalmDust;
	Draw(0.3f, 0.f, Calm, CalmDust);
	BS_TRUE("la flamme descend avec les PV", Highest(Calm) < Highest(Full) - 200.0);

	FBSVfxMesh Solid, Glow, Dust;
	FBSPvpGiftLook Gift;
	BSPvpFx::Gift(Solid, Glow, Eye, F, Gift);
	BS_TRUE("cadeau : formes saines", IsSane(Solid, 250.0) && IsSane(Glow, 250.0));
	const double SparkFull = BSPvpFx::GiftSpark(F, Gift).Z;
	Gift.Fuse = 0.f;
	BS_NEAR("la mèche se consume de 39 cm", SparkFull - BSPvpFx::GiftSpark(F, Gift).Z, 39.0, 0.01);

	FBSVfxMesh Ally, Foe;
	FBSPvpBannerLook B;
	BSPvpFx::Banner(Ally, F, B, 1.f);
	B.bAlly = false;
	BSPvpFx::Banner(Foe, F, B, 1.f);
	BS_TRUE("bannières saines, broderies différentes", IsSane(Ally, 300.0) && IsSane(Foe, 300.0) && Ally.Triangles.Num() != Foe.Triangles.Num());

	FBSVfxMesh YokeSolid, YokeGlow;
	FBSPvpYokeLook Y;
	BSPvpFx::Yoke(YokeSolid, YokeGlow, Eye, F, Y);
	BS_TRUE("joug : formes saines", IsSane(YokeSolid, 300.0) && IsSane(YokeGlow, 300.0));
	Y.Fade = 0.f;
	FBSVfxMesh None;
	BSPvpFx::Yoke(None, None, Eye, F, Y);
	BSPvpFx::Fog(None, Eye, FVector(0, 0, 0), 0.f, 1.f);
	BSPvpFx::Curtain(None, F, 400.f, 280.f, FLinearColor(1, 1, 1), 0.f, 1.f);
	BSPvpFx::Rift(None, None, None, Eye, FVector(0, 0, 0), FLinearColor(1, 1, 1), false, 5.f, 2.5f, 0.4f);
	BS_EQ("effets éteints : rien à dessiner", None.Vertices.Num(), 0);
	BSPvpFx::Fog(Dust, Eye, FVector(0, 0, 0), 1.f, 3.f);
	BS_TRUE("brume saine", IsSane(Dust, 3200.0));
	BS_NEAR("lampe de l'arrivée à plein", BSPvpFx::RiftLight(2.5f, 2.5f, 0.4f), 5.f, 1.0e-3f);
	BS_PASS;
}

#endif
