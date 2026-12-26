// Aperçu cloud des formes du PvP : le vrai modèle du Fanal, l'arène, le cadeau, les malédictions et l'arrivée des
// mini-boss, dessinés par le petit rendu logiciel de tools/vfx-preview (BSPreviewRenderer.h en est l'extrait).
// Compilé et lancé par preview.sh. Ce n'est PAS une capture Unreal.
#include "BSPreviewRenderer.h"
#include "BSPvpFanalFile.h"
#include "BSPvpTestData.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSPvpEndShow.h"
#include "PvP/BSPvpFx.h"
#include "PvP/BSPvpFanalModel.h"

namespace
{
	struct FScene
	{
		std::string Name;
		std::vector<float> Times;
		FVector From, To;
		std::function<void(float, FBSVfxMesh&, FBSVfxMesh&, FBSVfxMesh&)> Draw;
		float Fov = 60.f;
		bool bHero = true;
	};

	FLinearColor Rgb(const char* Hex) { return BSVfxMath::HexToLinear(FString(Hex), FLinearColor(1, 1, 1)); }
	FLinearColor Dim(FLinearColor C, float K) { return FLinearColor(C.R * K, C.G * K, C.B * K, 1.f); }

	std::vector<Px> ShotImg;

	void Frame(const FScene& Sc, float T, const std::string& Path)
	{
		Img.assign(W * H, Px{0.02f, 0.024f, 0.034f});
		Depth.assign(W * H, 1.0e9f);
		TimeS = T;
		Cam = Sc.From;
		Look(Sc.To);
		Focal = (W * 0.5f) / std::tan(Sc.Fov * 0.5f * 3.14159f / 180.f);
		FBSVfxMesh So, G, D, Slabs;
		G.Stone = &Slabs;
		Lights.clear();
		Sc.Draw(T, So, G, D);
		const FVector Mid = Sc.To;
		for (int Y = -14; Y < 14; ++Y)
		{
			for (int X = -14; X < 14; ++X)
			{
				const float X0 = std::floor(static_cast<float>(Mid.X) / 200.f + X) * 200.f, Y0 = std::floor(static_cast<float>(Mid.Y) / 200.f + Y) * 200.f;
				const float Tone = 0.05f + 0.02f * Rnd(X0 * 0.01f, Y0 * 0.01f);
				const FLinearColor C(Tone, Tone * 0.98f, Tone);
				for (int S = 0; S < 16; ++S)
				{
					const float A = X0 + 2 + (S % 4) * 49.f, B = Y0 + 2 + (S / 4) * 49.f;
					const V P{FVector(A, B, 0), C}, Q{FVector(A + 49, B, 0), C}, R{FVector(A + 49, B + 49, 0), C}, U{FVector(A, B + 49, 0), C};
					Tri(P, Q, R, Solid);
					Tri(P, R, U, Solid);
				}
			}
		}
		DrawMesh(So, Solid);
		DrawSlabs(Slabs);
		DrawMesh(D, Dust);
		DrawMesh(G, Glow);
		if (FILE* F = std::fopen(Path.c_str(), "wb"))
		{
			std::fwrite(Img.data(), sizeof(Px), Img.size(), F);
			std::fclose(F);
		}
	}

	void Lamp(const FVector& At, const FLinearColor& C, float Energy, float RangeCm)
	{
		FBSVfxLight L;
		L.At = At;
		L.Color = C;
		L.Energy = Energy;
		L.RangeCm = RangeCm;
		L.Life = 1.0e6f;
		L.Rise = 0.f;
		L.Age = 0.001f;
		Lights.push_back(L);
	}

	void Hero(FBSVfxMesh& So, const FBSPvpFrame& F, const FLinearColor& C)
	{
		BSPvpShapes::Tube(So, F.P(0, 14, 0), F.P(0, 11, 88), 9.f, 11.f, 8, Dim(C, .7f));
		BSPvpShapes::Tube(So, F.P(0, -14, 0), F.P(0, -11, 88), 9.f, 11.f, 8, Dim(C, .7f));
		BSPvpShapes::Tube(So, F.P(0, 0, 85), F.P(0, 0, 148), 17.f, 26.f, 9, C);
		BSPvpShapes::Tube(So, F.P(0, 0, 150), F.P(0, 0, 178), 11.f, 10.f, 9, FLinearColor(.3f, .21f, .16f));
		for (const double S : {-1.0, 1.0}) { BSPvpShapes::Tube(So, F.P(0, S * 28, 143), F.P(8, S * 34, 82), 8.f, 6.f, 7, Dim(C, .85f)); }
	}

	/** Le même, tombé sur le dos. */
	void Fallen(FBSVfxMesh& So, const FVector& Feet, float YawDeg, const FLinearColor& C)
	{
		FBSPvpFrame F = FBSPvpFrame::Upright(Feet + FVector(0, 0, 20), YawDeg);
		const FVector Up = F.Z;
		F.Z = F.X * -1.0;
		F.X = Up;
		Hero(So, F, C);
	}
}

int main(int Argc, char** Argv)
{
	const std::string Out = Argc > 1 ? Argv[1] : ".", Only = Argc > 2 ? Argv[2] : "";
	const int Shard = Argc > 3 ? std::atoi(Argv[3]) : 0, ShardCount = Argc > 4 ? std::atoi(Argv[4]) : 1;
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> E;
	if (!BSVfxTestData::LoadAll(Src) || !C.Load(Src, E)) { std::printf("données illisibles\n"); return 1; }
	GainK = C.Gain;

	TArray<uint8> Bytes;
	TArray<FBSPvpModelPart> Model;
	FString Error;
	if (!BSPvpFanalFile::Load(Bytes) || !BSPvpModel::Read(Bytes, Model, Error)) { std::printf("Fanal illisible : %s\n", *Error); return 1; }
	const FBSPvpMatchConfig Match = BSPvpTestData::Match();
	FBSFanalModel Built;
	Built.Build(Model, Match.FanalLook);
	std::printf("veines : %d\n", Built.Veins.Num());
	const FBSDebordementLayout Arena = FBSDebordementLayout::Build(BSPvpTestData::Arena(), BSPvpTestData::Debordement(), 6);
	const FLinearColor Ally = Rgb("#BCD0E6"), Foe = Rgb("#E8A25A"), Violet = Rgb("#9B4DFF");

	const auto Tower = [&](FBSVfxMesh& So, const FBSPvpFrame& F, const FBSFanalPose& P)
	{
		for (const FBSFanalPiece& Q : Built.Pieces)
		{
			if (!Built.IsShown(Q.Group, P)) { continue; }
			FLinearColor Col = Rgb("#45433F");
			if (Q.Material == TEXT("fonte") || Q.Material == TEXT("acier")) { Col = Rgb("#33312F"); }
			if (Q.Material == TEXT("cuivre")) { Col = Rgb("#3C4742"); }
			if (Q.Material == TEXT("jauge")) { Col = Rgb("#26242A"); }
			const FBSPvpFrame G = Built.Place(Q.Group, P);
			const auto Pt = [&](int32 I) { const FVector L = G.P(Q.Points[I].X, Q.Points[I].Y, Q.Points[I].Z); return F.P(L.X, L.Y, L.Z); };
			for (int32 I = 0; I + 2 < Q.Triangles.Num(); I += 3)
			{
				So.Tri(Pt(Q.Triangles[I]), Pt(Q.Triangles[I + 1]), Pt(Q.Triangles[I + 2]), Col, Col, Col, FVector2D(0, 0), FVector2D(0, 0), FVector2D(0, 0));
			}
		}
		Built.Rubble(So, F, P);
	};
	const auto Pose = [&](float Health, float Pressure, bool bDown)
	{
		FBSFanalAnimator A(Match.FanalLook);
		A.SetHealthRatio(Health);
		A.SetPressure(Pressure);
		if (bDown) { A.Collapse(); }
		for (int32 I = 0; I < 900; ++I) { A.Tick(1.f / 60.f); }
		return A.GetPose();
	};
	const auto Fanal = [&](float Health, float Pressure, bool bDown)
	{
		return [&, P = Pose(Health, Pressure, bDown)](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh& D)
		{
			const FBSPvpFrame F = FBSPvpFrame::Upright(FVector(0, 0, 0), 180.f);
			const double Sz = Match.FanalLook.LookScale.Z;
			Lamp(FVector(0, 0, (P.FlameY + .45) * 100 * Sz), Rgb("#FFE6C4"), P.FlameLight * .35f, 1600.f);
			Lamp(FVector(0, 0, std::max(P.RiftY - .8f, .6f) * 100 * Sz), Violet, P.RiftLight * .4f, 700.f);
			Lamp(FVector(0, 0, 70), Violet, std::min(Pressure, 1.f) * 1.4f, 800.f);
			Lamp(FVector(450, 0, 350), Rgb("#8A96A8"), 1.6f, 1600.f);
			Tower(So, F, P);
			BSPvpFx::Fanal(G, D, Cam, F, P, Match.FanalLook, Built.Veins, T);
			Hero(So, FBSPvpFrame::Upright(FVector(560, 300, 0), 200.f), Rgb("#3E5470"));
		};
	};
	const auto Yard = [&](bool bOpen, bool bHero = true)
	{
		return [&, bOpen, bHero](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh& D)
		{
			FBSPvpGateAnimator Gate;
			Gate.Set(bOpen, false);
			for (int32 I = 0; I < 400; ++I) { Gate.Tick(1.f / 60.f); }
			const char* Mats[5] = {"#57585A", "#6A6E75", "#5E6167", "#9DB2C6", "#E8782A"};
			for (const FBSPvpPart& P : Arena.Parts)
			{
				const FVector Fall = P.Gate >= 0 ? FVector(0, 0, -100.0 * Arena.Gates[P.Gate].Drop * Gate.Drop()) : FVector(0, 0, 0);
				const FLinearColor Col = Rgb(Mats[static_cast<int32>(P.Mat)]);
				BSPvpModel::Faces(P, [&](const FVector& A, const FVector& B, const FVector& Cc)
				{
					FBSVfxMesh& M = P.Mat == EBSPvpMat::Filet || P.Mat == EBSPvpMat::Braise ? G : So;
					const FLinearColor K = &M == &G ? BSVfxMath::WithAlpha(Col, .12f * Gate.Glow(Arena.Look)) : Col;
					M.Tri(A + Fall, B + Fall, Cc + Fall, K, K, K, FVector2D(0, -1), FVector2D(0, -1), FVector2D(0, -1));
				});
			}
			for (const FBSPvpBanner& B : Arena.Banners)
			{
				FBSPvpBannerLook L;
				L.bAlly = B.Team == EBSPvpTeam::Rouge;
				L.WidthCm = B.Width * 100.f;
				L.Aspect = Arena.Look.BannerAspect;
				L.ChargeSize = Arena.Look.ChargeSize;
				L.Cloth = Rgb(*(L.bAlly ? Arena.Look.ClothAlly : Arena.Look.ClothEnemy));
				L.Charge = Rgb(*(L.bAlly ? Arena.Look.ChargeAlly : Arena.Look.ChargeEnemy));
				FBSPvpFrame F;
				F.At = FVector(-B.Top.Z, B.Top.X, B.Top.Y) * 100.0;
				F.X = FVector(-B.Normal.Y, B.Normal.X, 0);
				F.Y = FVector::CrossProduct(FVector(0, 0, 1), F.X);
				BSPvpFx::Banner(So, F, L, T);
			}
			for (const FBSPvpGate& Q : Arena.Gates)
			{
				const FVector At(-Q.Center.Y * 100, Q.Center.X * 100, 0);
				Lamp(At + FVector(0, 0, Q.LampY * 100), Rgb(*Arena.Look.BreachColor), Gate.Light(Arena.Look), 550.f);
				BSPvpFx::Curtain(G, FBSPvpFrame::Upright(At, 90.f), Q.Width * 100.f, 260.f, Rgb(*Arena.Look.BreachColor), Gate.Curtain(Arena.Look), T);
			}
			int32 Seed = 0;
			for (const FVector2D& P : Arena.PitFires)
			{
				BSPvpFx::Brazier(G, Cam, FVector(-P.Y * 100, P.X * 100, 100), Rgb(*Arena.Look.PitFireColor), T, Seed++);
				Lamp(FVector(-P.Y * 100, P.X * 100, 160), Rgb(*Arena.Look.PitFireColor), 1.2f, 900.f);
			}
			if (bHero) Hero(So, FBSPvpFrame::Upright(FVector(0, -1500, 0), 90.f), Rgb("#3E5470"));
		};
	};
	const auto Gift = [&](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh&)
	{
		FBSPvpGiftLook L;
		L.Ribbon = Foe;
		L.Fuse = 1.f - T / 6.f;
		L.Time = T;
		const FBSPvpFrame F = FBSPvpFrame::Upright(FVector(0, 0, 0), -150.f);
		Lamp(BSPvpFx::GiftSpark(F, L), FLinearColor(1.f, .4f, .08f), 1.1f, 240.f);
		Lamp(FVector(0, 0, 140), BSPvpFx::Burnt(Foe), .5f, 300.f);
		BSPvpFx::Gift(So, G, Cam, F, L);
		Hero(So, FBSPvpFrame::Upright(FVector(60, 170, 0), 200.f), Rgb("#3E5470"));
	};
	const auto Yoke = [&](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh&)
	{
		const FBSPvpFrame F = FBSPvpFrame::Upright(FVector(0, 0, 0), 25.f);
		FBSPvpYokeLook L;
		L.Glow = Foe;
		L.Time = T;
		L.Fade = std::min(T * 2.f, 1.f);
		L.Ingots[0] = F.P(-125, -44, 0);
		L.Ingots[1] = F.P(-118, 38, 0);
		Hero(So, F, Rgb("#3E5470"));
		BSPvpFx::Yoke(So, G, Cam, F, L);
	};
	const auto Rift = [&](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh& D)
	{
		Lamp(FVector(0, 0, 140), Foe, BSPvpFx::RiftLight(T, 2.5f, .4f) * .2f, 900.f);
		BSPvpFx::Rift(So, G, D, Cam, FVector(0, 0, 0), Foe, false, T, 2.5f, .4f);
		Hero(So, FBSPvpFrame::Upright(FVector(-300, 160, 0), 0.f), Rgb("#3E5470"));
	};
	const auto Fog = [&](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh& D)
	{
		(void)G;
		for (int I = 0; I < 6; ++I) { Hero(So, FBSPvpFrame::Upright(FVector(200 + 260 * I, (I % 2 ? 1 : -1) * 170.0, 0), 180.f), Rgb("#5A2E2A")); }
		BSPvpFx::Fog(D, Cam, FVector(0, 0, 0), std::min(T, 1.f), T);
	};
	// Écran de fin : la vraie mise en scène dans la vraie cour ; les héros restent des silhouettes de tubes
	const FBSPvpEndShowConfig EndCfg = FBSPvpEndShowConfig::Load(BSPvpTestData::EndStage());
	const float FanalX = BSPvpTestData::Debordement().FanalX;
	const auto Finale = [&](EBSPvpEndResult Result, bool bFell)
	{
		FBSFanalAnimator A(Match.FanalLook);
		A.SetHealthRatio(bFell ? 0.f : (Result == EBSPvpEndResult::Lost ? .18f : .62f));
		A.SetPressure(Result == EBSPvpEndResult::Lost ? .8f : .2f);
		if (bFell) { A.Collapse(); }
		if (Result != EBSPvpEndResult::Draw) { A.SetVigil(Result == EBSPvpEndResult::Won); }
		for (int32 I = 0; I < 900; ++I) { A.Tick(1.f / 60.f); }
		return [&, Result, bFell, P = A.GetPose(), Court = Yard(false, false)](float T, FBSVfxMesh& So, FBSVfxMesh& G, FBSVfxMesh& D)
		{
			const FBSPvpEndShow Show(EndCfg, Result, FVector2D(-FanalX, 0.f));
			Court(T, So, G, D);
			const FBSPvpFrame F = FBSPvpFrame::Upright(FVector(0, -FanalX * 100.0, 0), -90.f);
			const double Sz = Match.FanalLook.LookScale.Z;
			Lamp(F.P(0, 0, (P.FlameY + .45) * 100 * Sz), Rgb("#FFE6C4"), P.FlameLight * .35f, 1600.f);
			Lamp(Show.WashPoint(), Rgb(Result == EBSPvpEndResult::Won ? *EndCfg.Flame : *EndCfg.Moon), Show.Mood().Wash * .35f, 1400.f);
			Tower(So, F, P);
			BSPvpFx::Fanal(G, D, Cam, F, P, Match.FanalLook, Built.Veins, T);
			if (bFell) { BSPvpFx::Embers(G, Cam, FVector(0, -FanalX * 100.0, 0), T); }
			for (const FBSPvpEndActor& Who : Show.Actors(1))
			{
				Lamp(Who.Key.From, Rgb("#FFFFFF"), Show.Mood().Key * .3f, Who.Key.RangeM * 100.f);
				Lamp(Who.Rim.From, Who.bMine ? (Result == EBSPvpEndResult::Won ? Rgb("#FFE6C4") : Ally) : Foe, Show.Mood().Rim * .3f, Who.Rim.RangeM * 100.f);
				const float Yaw = static_cast<float>(std::atan2(Who.Facing.Y, Who.Facing.X) * 180.0 / 3.14159265);
				if (Who.bDown) { Fallen(So, Who.Feet, Yaw, Dim(Rgb("#3E5470"), .5f)); continue; }
				Hero(So, FBSPvpFrame::Upright(Who.Feet, Yaw), Dim(Rgb(Who.bMine ? "#3E5470" : "#5A2E2A"), Result == EBSPvpEndResult::Lost ? .3f : 1.f));
			}
		};
	};
	const auto EndScene = [&](const char* Name, EBSPvpEndResult Result, bool bFell = false, float Table = 1.f)
	{
		FBSPvpEndShow Show(EndCfg, Result, FVector2D(-FanalX, 0.f));
		Show.Update(100.f);
		Show.SetTable(Table);
		const FBSPvpLobbyShow::FView V = Show.View();
		const float Wide = 2.f * std::atan(std::tan(V.VerticalFovDeg * .5f * 3.14159f / 180.f) * 16.f / 9.f) * 180.f / 3.14159f;
		return FScene{Name, {.3f, .9f, 1.6f, 2.4f}, V.Eye, V.Eye + V.Forward * 1000.0, Finale(Result, bFell), Wide};
	};
	const std::vector<float> Beats = {.3f, .9f, 1.6f, 2.4f};
	std::vector<FScene> Scenes = {
		{"fanal_plein", Beats, FVector(1900, 780, 330), FVector(0, 0, 720), Fanal(1.f, .1f, false)},
		{"fanal_pression", Beats, FVector(1900, 780, 330), FVector(0, 0, 720), Fanal(.7f, .7f, false)},
		{"fanal_deborde", Beats, FVector(1900, 780, 330), FVector(0, 0, 720), Fanal(.22f, 1.2f, false)},
		{"fanal_pres", Beats, FVector(900, 380, 220), FVector(0, 0, 420), Fanal(.5f, .6f, false)},
		{"fanal_tombe", Beats, FVector(1500, 620, 330), FVector(0, 0, 440), Fanal(0.f, 1.f, true)},
		{"breche_fermee", Beats, FVector(-1300, -1500, 260), FVector(-1700, 0, 220), Yard(false)},
		{"breche_ouverte", Beats, FVector(-1300, -1500, 260), FVector(-1700, 0, 220), Yard(true)},
		{"cour", Beats, FVector(-300, -2900, 420), FVector(0, 0, 250), Yard(false)},
		{"fosse", Beats, FVector(-250, -1900, 380), FVector(0, 0, 150), Yard(false)},
		{"cadeau", {.3f, 2.f, 4.4f, 5.8f}, FVector(-390, -120, 210), FVector(0, 40, 70), Gift},
		{"lourdeur", {.2f, .5f, 1.3f, 2.2f}, FVector(-330, -190, 210), FVector(-40, 0, 85), Yoke},
		{"mini_boss", {.4f, 1.4f, 2.45f, 2.7f}, FVector(-900, 200, 260), FVector(0, 0, 230), Rift},
		EndScene("fin_victoire", EBSPvpEndResult::Won),
		EndScene("fin_defaite", EBSPvpEndResult::Lost, true),
		EndScene("fin_egalite", EBSPvpEndResult::Draw),
		EndScene("fin_temps", EBSPvpEndResult::Lost),
		EndScene("fin_nue", EBSPvpEndResult::Won, false, 0.f),
		{"brume", {.2f, .6f, 1.2f, 4.f}, FVector(-420, 60, 230), FVector(200, 0, 130), Fog},
	};
	for (int I = 0; I < static_cast<int>(Scenes.size()); ++I)
	{
		const FScene& S = Scenes[I];
		if (I % ShardCount != Shard || (!Only.empty() && S.Name.find(Only) == std::string::npos)) { continue; }
		for (int K = 0; K < static_cast<int>(S.Times.size()); ++K)
		{
			Frame(S, S.Times[K], Out + "/" + (I < 10 ? "0" : "") + std::to_string(I) + "_" + S.Name + "_" + std::to_string(K) + ".raw");
		}
	}
	return 0;
}
