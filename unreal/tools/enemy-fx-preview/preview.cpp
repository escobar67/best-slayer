// Aperçu cloud des annonces et impacts des ennemis (Enemies/BSEnemyFx), avec le rendu logiciel de vfx-preview.
// Ce n'est PAS une capture Unreal. Compilé et lancé par preview.sh ; les corps viennent des vrais modèles (pose_dump.py).
#define main BSVfxPreviewMain
#include <fstream>
#include "../vfx-preview/preview.cpp"
#undef main

#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "BSBestiaryFixture.h"
#include "Enemies/BSLateAttack.h"
#include "BSEnemyTestData.h"

namespace
{
	/** Modèle posé : triangles de sommets (x, y, z en cm, r, g, b linéaires), pieds à l'origine, regard vers −X. */
	std::vector<float> ReadBody(const std::string& Path)
	{
		std::vector<float> Out;
		if (FILE* F = std::fopen(Path.c_str(), "rb"))
		{
			float V6[6];
			while (std::fread(V6, sizeof(float), 6, F) == 6) { Out.insert(Out.end(), V6, V6 + 6); }
			std::fclose(F);
		}
		return Out;
	}

	/** Sol en relief au lieu du sol plat (filtre « relief »). */
	bool bRelief = false;
	float Relief(const FVector& P)
	{
		if (!bRelief) { return 0.f; }
		const float X = static_cast<float>(P.X), Y = static_cast<float>(P.Y);
		return Y > 60.f ? 45.f : X > 120.f ? std::min((X - 120.f) * .36f, 90.f) : 0.f;
	}
	void DrawRelief()
	{
		for (int I = 0; bRelief && I < 40; ++I)
		{
			for (int J = 0; J < 40; ++J)
			{
				const double X = -100 + I * 20, Y = -400 + J * 20;
				const auto At = [](double A, double B, double Hx, double Hy) { return V{FVector(A, B, Relief(FVector(Hx, Hy, 0))), FLinearColor(.06f, .058f, .056f)}; };
				const double In = Y + 10;
				const V A = At(X, Y, X, In), B = At(X + 20, Y, X + 20, In), D = At(X + 20, Y + 20, X + 20, In), E = At(X, Y + 20, X, In);
				Tri(A, B, D, Solid);
				Tri(A, D, E, Solid);
				if (Y == 60)
				{
					const V F = At(X, Y, X, 50), G = At(X + 20, Y, X + 20, 50);
					Tri(A, B, G, Solid);
					Tri(A, G, F, Solid);
				}
			}
		}
	}

	void DrawBody(const std::vector<float>& B, const FVector& At)
	{
		for (size_t I = 0; I + 17 < B.size(); I += 18)
		{
			V T[3];
			for (int K = 0; K < 3; ++K)
			{
				const float* P = &B[I + K * 6];
				T[K] = V{At + FVector(P[0], P[1], P[2]), FLinearColor(P[3], P[4], P[5])};
			}
			Tri(T[0], T[1], T[2], Solid);
		}
	}
}

int main(int Argc, char** Argv)
{
	const std::string Out = Argc > 1 ? Argv[1] : ".", Bodies = Argc > 2 ? Argv[2] : ".", Only = Argc > 3 ? Argv[3] : "";
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> E;
	if (!BSVfxTestData::LoadAll(Src) || !C.Load(Src, E))
	{
		std::printf("données illisibles\n");
		return 1;
	}
	GainK = C.Gain;
	const float Ref = C.Budget.EnergyRef;
	const FLinearColor Red(1.f, .06f, .02f), Nacre(.8f, 1.f, .92f), Dive(.745f, .033f, .014f);
	const FVector Hero(0, 0, 0), To(-1, 0, 0);
	const auto View0 = [&] { return BSEnemyFx::FView{Cam, TimeS, Ref}; };
	// Valeurs du jeu (enemies.json), jamais recopiées ici
	const auto Of = [](const char* Type) { return [Type](const TCHAR* Key, float Default) { return BSEnemyTestData::Number(Type, Key, Default); }; };
	const FBSTankTuning TankT = FBSTankTuning::FromData(Of("tank"));
	const FBSFissureurTuning BeastT = FBSFissureurTuning::FromData(Of("fissureur"));
	const float TankPrep = BSEnemyTestData::Number("tank", "windup", 0.f);
	BSEnemyFx::FFissureLook Lava;
	Lava.Read(Of("fissureur"));
	Lava.Omen = FLinearColor(.687f, .051f, .003f);
	Lava.Molten = Lava.Omen;
	Lava.Hot = FLinearColor(1.f, .254f, .023f);
	const BSEnemyFx::FDiveLook DiveLook;
	const auto Body = [&](const char* Name) { return ReadBody(Bodies + "/" + Name + ".tri"); };
	const auto Tank = Body("tank"), Beast = Body("fissureur"), Healer = Body("soigneur_prep"), HealerHit = Body("soigneur_impulsion"), Reaper = Body("faucheur"),
		Rear = Body("volant_cabre"), Diving = Body("volant_pique"), Down = Body("volant_sol");

	// Plaques posées sur la même pose que le corps (pose_dump.py)
	struct FArmor { TArray<FBSArmorPlate> Plates; double HalfCm = 0.0; };
	const auto Armor = [&](const char* Name, const FVector& At) {
		FArmor Read;
		std::ifstream In(Bodies + "/" + Name + ".tri.plaques");
		In >> Read.HalfCm;
		for (double V[6]; In >> V[0] >> V[1] >> V[2] >> V[3] >> V[4] >> V[5];) { Read.Plates.Add({At + FVector(V[0], V[1], V[2]), FVector(V[3], V[4], V[5])}); }
		return Read; };
	const FVector ArmoredAt[2] = {FVector(-40, -170, 0), FVector(-60, 130, 0)};
	const FArmor TankArmor = Armor("tank", ArmoredAt[0]), ReaperArmor = Armor("faucheur", ArmoredAt[1]);

	// Vingt ennemis autour du héros, trois Tanks en pleine préparation
	std::vector<FVector> Crowd = {FVector(210, -130, 0), FVector(250, 170, 0), FVector(-60, 230, 0), FVector(420, 10, 0), FVector(620, -260, 0)};
	for (int I = 0; I < 15; ++I)
	{
		const float A = (-75.f + 10.5f * static_cast<float>(I)) * PI / 180.f, R = 420.f + 95.f * static_cast<float>(I * 7 % 4);
		Crowd.push_back(FVector(R * std::cos(A), R * std::sin(A), 0));
	}

	struct Shot
	{
		std::string Name;
		std::vector<float> Times;
		std::function<void(FBSVfxSim&, float, float)> Each;
		std::function<void(FBSVfxMesh&, FBSVfxMesh&)> Draw;
		std::function<void()> Scene;
	};
	const auto& View = View0;
	const auto Once = [](float T, float Dt, float When) { return T >= When && T - Dt < When; };
	const FVector TankAt(240, 0, 0);
	// Relief d'essai : une rampe de 20° qui monte vers la droite de l'image, puis une estrade de 45 cm
	bRelief = Only.find("relief") != std::string::npos;
	const FBSFloorPatch::FProbe Probe = [](const FVector& P, float& OutZ) { OutZ = Relief(P); return true; };
	const auto Patch = [&](const FVector& Middle, float ReachCm) { FBSFloorPatch F; F.Open(Middle, ReachCm, Probe); return F; };
	const FVector TankFeet(TankAt.X, TankAt.Y, Relief(TankAt));
	FBSFloorPatch TankFloor = Patch(TankFeet, TankT.SlamReach());
	// Fissure ouverte devant le Fissureur, face au héros
	const FVector BeastAt(400, 190, 0), ZoneDir = FVector(-1, -.3, 0).GetSafeNormal();
	const FBSFissure Fresh = FBSFissure::Make(BeastT, BeastAt, ZoneDir);
	FBSFissure Zone = Fresh;
	const FBSFloorPatch ZoneFloor = Patch(Zone.Origin + Zone.Dir * (Zone.LengthCm * .5f), Zone.LengthCm * .5f + Zone.HalfWidthCm);
	const float Tele = Zone.Telegraph, End = Tele + Zone.Rush;
	const auto DrawZone = [&](FBSVfxMesh& G, FBSVfxMesh& D) {
		BSEnemyFx::Fissure(G, D, Zone, ZoneFloor, 3, View0(), Lava);
		BSEnemyFx::FissureSlabs(nullptr, &G, Zone, ZoneFloor, 3, Ref, Lava);
	};
	const auto DrawRock = [&](const FBSFissure& Z, const FBSFloorPatch& F, int32 Seed) {
		FBSVfxMesh Rock;
		BSEnemyFx::FissureSlabs(&Rock, nullptr, Z, F, Seed, 1.f, Lava);
		for (FLinearColor& Tint : Rock.Colors) { Tint = FLinearColor(Tint.R * .42f, Tint.G * .42f, Tint.B * .42f); } // le sol de l'aperçu est sombre
		DrawMesh(Rock, Solid);
	};
	const FVector HealAt(520, -60, 0), Lamp = HealAt + FVector(-22, -58, 285);
	const FVector Hurt[2] = {FVector(260, 210, 0), FVector(330, -250, 0)};
	const FVector FlyFrom(600, 60, 190), FlyBody = FlyFrom + FVector(0, 0, 45), Feet(40, 0, 0);
	const float VolantHit = static_cast<float>(BSEnemyTestData::Number(TEXT("volant"), TEXT("hit_radius"), .7f)) * 100.f;
	std::vector<Shot> Shots = {
		{"tank_cone_relief", {.15f * TankPrep, .5f * TankPrep, .8f * TankPrep, .98f * TankPrep}, {},
			[&](FBSVfxMesh& G, FBSVfxMesh&) { BSEnemyFx::SlamCone(G, TankFloor, TankFeet, To, TankT.SlamReach(), TankT.SlamHalfAngle, std::min(TimeS / TankPrep, 1.f), View0(), Red); },
			[&] { DrawBody(Tank, TankFeet); }},
		{"fissure_relief", {.45f * Tele, .95f * Tele, Tele + .7f * Zone.Rush, End + .35f * Zone.BurnTime},
			[&](FBSVfxSim& S, float T, float Dt) {
				Zone.Age = T;
				if (T < Tele && static_cast<int>(T * 60.f) % 9 == 0) { BSEnemyFx::FissureCrust(S, C, Zone, ZoneFloor, std::fmod(T * 3.1f, 1.f) * T / Tele); }
				if (Once(T, Dt, Tele)) { BSEnemyFx::FissureErupt(S, C, Zone, ZoneFloor, Lava); }
				if (T >= Tele && static_cast<int>(T / Lava.EmberEvery) != static_cast<int>((T - Dt) / Lava.EmberEvery)) { BSEnemyFx::FissureEmber(S, C, Zone, ZoneFloor, 3, static_cast<int>(T / Lava.EmberEvery), Lava); }
			},
			DrawZone,
			[&] { DrawBody(Beast, BeastAt + FVector(0, 0, Relief(BeastAt))); DrawRock(Zone, ZoneFloor, 3); }},
		{"foule", {.25f, .5f, .7f, .88f},
			[&](FBSVfxSim& S, float T, float Dt) {
				Zone.Age = T;
				if (Once(T, Dt, Tele)) { BSEnemyFx::FissureErupt(S, C, Zone, ZoneFloor, Lava); }
				if (T >= Tele && static_cast<int>(T / Lava.EmberEvery) != static_cast<int>((T - Dt) / Lava.EmberEvery)) { BSEnemyFx::FissureEmber(S, C, Zone, ZoneFloor, 3, static_cast<int>(T / Lava.EmberEvery), Lava); }
			},
			[&](FBSVfxMesh& G, FBSVfxMesh& D) {
				// Trois coups décalés de 0,2 s : le premier à tomber doit se désigner sur une image fixe
				TArray<BSEnemyFx::FConeOmen> Cones;
				for (int I = 0; I < 3; ++I)
				{
					BSEnemyFx::FConeOmen Cone;
					Cone.Feet = Crowd[I];
					Cone.Fwd = -Crowd[I].GetSafeNormal();
					Cone.ReachCm = TankT.SlamReach();
					Cone.LeftS = std::max(TankPrep + .2f * static_cast<float>(I) - TimeS, 0.f);
					Cones.Add(Cone);
				}
				for (int I = 0; I < 3; ++I)
				{
					BSEnemyFx::SlamCone(G, FBSFloorPatch(), Cones[I].Feet, Cones[I].Fwd, Cones[I].ReachCm, TankT.SlamHalfAngle, std::clamp(1.f - Cones[I].LeftS / TankPrep, 0.f, 1.f), View0(), Red,
						BSEnemyFx::ShareCones(Cones, I));
				}
				DrawZone(G, D);
			},
			[&] {
				for (size_t I = 0; I < Crowd.size(); ++I) { DrawBody(I < 3 ? Tank : I < 5 ? Beast : Reaper, Crowd[I]); }
				DrawRock(Zone, ZoneFloor, 3);
			}},
		{"fissureur_terre", {.12f, .5f, .95f, 1.25f},
			[&](FBSVfxSim& S, float T, float Dt) {
				const FVector At(420.f - 260.f * std::min(T, 1.f), 40, 0);
				if (Once(T, Dt, .05f)) { BSEnemyFx::DigBurst(S, C, At, 1.f, Lava.Hot); }
				if (T > .1f && T < 1.f && static_cast<int>(T * 60.f) % 6 == 0) { BSEnemyFx::TunnelTrail(S, C, At, Lava.Hot); }
				if (Once(T, Dt, 1.1f)) { BSEnemyFx::DigBurst(S, C, At, 1.4f, Lava.Hot); }
			}, {}, [&] { if (TimeS > 1.1f) { DrawBody(Beast, FVector(160, 40, 0)); } }},
		{"soigneur", {.2f, .55f, .88f, 1.05f},
			[&](FBSVfxSim& S, float T, float Dt) {
				if (Once(T, Dt, .9f))
				{
					BSEnemyFx::HealBurst(S, C, Lamp - FVector(0, 0, 30), true, Nacre);
					for (const FVector& H : Hurt) { BSEnemyFx::HealBurst(S, C, H + FVector(0, 0, 90), false, Nacre); }
				}
			},
			[&](FBSVfxMesh& G, FBSVfxMesh&) {
				const float K = TimeS < .9f ? TimeS / .9f : std::max(0.f, 1.f - (TimeS - .9f) / .65f);
				BSEnemyFx::HealColumn(G, Lamp, K, 1.f, View(), Nacre);
				for (const FVector& H : Hurt) { BSEnemyFx::HealFilament(G, Lamp, H + FVector(0, 0, 90), K, View(), Nacre); }
			},
			[&] { DrawBody(TimeS < .9f ? Healer : HealerHit, HealAt); for (const FVector& H : Hurt) { DrawBody(Reaper, H); } }},
		{"volant_ligne_pique", {.25f, .8f, 1.1f, 1.35f},
			[&](FBSVfxSim& S, float T, float Dt) {
				const FVector Dir = (Feet - FlyFrom).GetSafeNormal();
				if (Once(T, Dt, .85f)) { BSEnemyFx::DiveStart(S, C, FlyBody, Dir); }
				if (Once(T, Dt, 1.2f)) { BSEnemyFx::DiveLand(S, C, Feet, Dir, Dive); }
			},
			[&](FBSVfxMesh& G, FBSVfxMesh&) {
				if (TimeS < .85f) { BSEnemyFx::DiveLine(G, FlyBody + To * 50.f, FVector(0, 0, 100), TimeS / .85f, View(), Dive, DiveLook); BSEnemyFx::AttackZone(G, FBSAttackZone::Strip(FVector(FlyFrom.X, FlyFrom.Y, 0), BSVfxMath::Flat(Feet - FlyFrom), 0.f, static_cast<float>(FVector(FlyFrom.X - Feet.X, FlyFrom.Y - Feet.Y, 0).Size()), VolantHit), FBSFloorPatch(), TimeS / .85f, EBSLateKind::Gust, View(), Dive); return; }
				const float K = Sat((TimeS - .85f) / .35f);
				BSEnemyFx::DiveStreak(G, FlyBody, FlyBody + (Feet + FVector(0, 0, 45) - FlyBody) * K, 1.f - Sat((TimeS - 1.2f) / .35f), View(), Dive, DiveLook);
			},
			[&] {
				const float K = Sat((TimeS - .85f) / .35f);
				DrawBody(TimeS < .85f ? Rear : K < 1.f ? Diving : Down, FlyFrom + (Feet - FlyFrom) * K);
			}},
	};
	// Deuxièmes attaques, rupture et affixes (filtre « tard ») : valeurs de Data/reglages si la fixture les a écrites
	const auto LateOf = [](const char* Type, EBSLateKind Kind) { return FBSLateTuning::FromData(Kind, [Type](const TCHAR* Key, float Default) { return BSEnemyTestData::Number(Type, Key, Default); }); };
	const FLinearColor Orange(1.f, .27f, .02f), Green(.15f, 1.f, .08f), Violet(.26f, .05f, 1.f);
	const auto AddZones = [&](const char* Name, const FBSLateTuning& T, const FVector& At, const FVector& Dir, float ReachCm, const std::vector<float>& Body3, const FLinearColor& Tint) {
		const TArray<FBSAttackZone> Zones = BSLateRules::Zones(T, At, Dir, ReachCm);
		const float W = T.Windup;
		Shots.push_back({Name, {.2f * W, .6f * W, .95f * W, W + .12f},
			[&, Zones, T, W, Tint](FBSVfxSim& S, float Now, float Dt) { if (Once(Now, Dt, W) && T.Kind != EBSLateKind::PearlWire) { BSEnemyFx::ZoneBurst(S, C, Zones, FBSFloorPatch(), T.Kind, Tint); } },
			[&, Zones, T, W, Tint](FBSVfxMesh& G, FBSVfxMesh&) {
				const bool bWire = T.Kind == EBSLateKind::PearlWire;
				if (TimeS >= W && !bWire) { return; }
				for (const FBSAttackZone& Z : Zones) { BSEnemyFx::AttackZone(G, Z, FBSFloorPatch(), std::min(TimeS / W, 1.f), T.Kind, View0(), Tint); }
			},
			[&, At, Dir, ReachCm] { DrawBody(Body3, At); if (ReachCm > 0.f) { DrawBody(Reaper, At + Dir * ReachCm); } }});
	};
	AddZones("tard_fauche", LateOf("faucheur", EBSLateKind::LongReap), FVector(300, 0, 0), To, 0.f, Reaper, Red);
	AddZones("tard_rappel", LateOf("tank", EBSLateKind::Recall), FVector(560, 60, 0), FVector(-1, -.1, 0).GetSafeNormal(), 0.f, Tank, Red);
	AddZones("tard_meches", LateOf("petard", EBSLateKind::FourFuses), FVector(330, 40, 0), FVector(-1, -.35, 0).GetSafeNormal(), 0.f, Reaper, Orange);
	AddZones("tard_coup_aile", LateOf("volant", EBSLateKind::Gust), FVector(620, 0, 0), To, 0.f, Rear, Red);
	AddZones("tard_fil", LateOf("soigneur", EBSLateKind::PearlWire), FVector(480, -330, 0), FVector(-.35, 1, 0).GetSafeNormal(), 640.f, Healer.empty() ? Reaper : Healer, Red);
	{
		// Étau : le Fissureur frappe de loin, ses deux fissures s'annoncent autour du héros, ouvertes vers le Tank
		const FBSLateTuning T = LateOf("fissureur", EBSLateKind::Vise);
		const FVector Self(330, -330, 0), Ally(780, 90, 0);
		TArray<FBSLateAlly> Allies;
		FBSLateAlly One;
		One.Feet = Ally;
		One.bShooter = true;
		Allies.Add(One);
		static TArray<FBSFissure> Jaws;
		Jaws = BSLateRules::ViseJaws(T, BeastT, Self, FVector(60, 0, 0), Allies);
		const float W = T.Windup;
		const auto Aged = [W](const FBSFissure& Of) { FBSFissure F = Of; F.Age = std::max(TimeS - W, 0.f); return F; };
		Shots.push_back({"tard_etau", {.8f * W, W + .35f * T.HoldS, W + .95f * T.HoldS, W + T.HoldS + .22f},
			[&, W, T](FBSVfxSim& S, float Now, float Dt) {
				if (Once(Now, Dt, W)) { BSEnemyFx::DigBurst(S, C, Self, .8f, Lava.Hot); }
				if (Once(Now, Dt, W + T.HoldS)) { for (const FBSFissure& J : Jaws) { BSEnemyFx::FissureErupt(S, C, J, FBSFloorPatch(), Lava); } }
			},
			[&, W, Aged](FBSVfxMesh& G, FBSVfxMesh& D) {
				for (int I = 0; TimeS >= W && I < Jaws.Num(); ++I) { BSEnemyFx::Fissure(G, D, Aged(Jaws[I]), FBSFloorPatch(), 3 + I, View0(), Lava); BSEnemyFx::FissureSlabs(nullptr, &G, Aged(Jaws[I]), FBSFloorPatch(), 3 + I, Ref, Lava); }
			},
			[&, Self, Ally, W, Aged] {
				DrawBody(Beast, Self);
				DrawBody(Tank, Ally);
				for (int I = 0; TimeS >= W && I < Jaws.Num(); ++I) { DrawRock(Aged(Jaws[I]), FBSFloorPatch(), 3 + I); }
			}});
	}
	{
		FBSLateTuning Cut;
		Cut.Kind = EBSLateKind::FourFuses;
		const FBSAttackZone Z = FBSAttackZone::Strip(FVector(520, 60, 0), FVector(-1, -.1, 0), 0.f, 500.f, 70.f);
		Shots.push_back({"tard_entaille", {.2f, .55f, .86f, 1.f}, [&, Z](FBSVfxSim& S, float T, float Dt) {
			TArray<FBSAttackZone> One;
			One.Add(Z);
			if (Once(T, Dt, .9f)) { BSEnemyFx::ZoneBurst(S, C, One, FBSFloorPatch(), EBSLateKind::None, Violet); } },
			[&, Z](FBSVfxMesh& G, FBSVfxMesh&) { if (TimeS < .9f) { BSEnemyFx::AttackZone(G, Z, FBSFloorPatch(), TimeS / .9f, EBSLateKind::None, View0(), Violet); } },
			[&] { DrawBody(Reaper, FVector(600, 70, 0)); }});
	}
	Shots.push_back({"tard_plaques", {.3f, .62f, 1.2f, 1.86f}, [&](FBSVfxSim& S, float T, float Dt) {
			for (int I = 1; I <= 4; ++I) { if (Once(T, Dt, .45f * static_cast<float>(I))) { BSEnemyFx::PlateBurst(S, C, ArmoredAt[0] + FVector(0, 0, 130), I == 4); } } },
		[&](FBSVfxMesh& G, FBSVfxMesh& D) { const int Lost = std::min(static_cast<int>(TimeS / .45f), 4); for (const auto* One : {&TankArmor, &ReaperArmor}) { BSEnemyFx::PoisePlates(G, D, One->Plates, Lost, TimeS - .45f * static_cast<float>(Lost), One->HalfCm, View0()); } },
		[&] { DrawBody(Tank, ArmoredAt[0]); DrawBody(Reaper, ArmoredAt[1]); }});
	const FVector Hub[4] = {FVector(420, -300, 0), FVector(520, 120, 0), FVector(180, -190, 0), FVector(300, 330, 0)}, Up(0, 0, 85);
	const FLinearColor SwapTint(.11f, .62f, .51f), LeechTint(.8f, .34f, .4f), BraceTint(.55f, .6f, .43f);
	Shots.push_back({"tard_liens", {.2f, .5f, .8f, 1.1f}, [&](FBSVfxSim& S, float T, float Dt) { if (Once(T, Dt, 1.f)) { BSEnemyFx::SwapBurst(S, C, Hub[0] + Up, Hub[1] + Up, SwapTint); } },
		[&](FBSVfxMesh& G, FBSVfxMesh&) {
			BSEnemyFx::Bond(G, Hub[0] + Up, Hub[1] + Up, BSEnemyFx::EBond::Swap, View0(), SwapTint);
			BSEnemyFx::Bond(G, Hub[0] + Up, Hub[2] + Up, BSEnemyFx::EBond::Leech, View0(), LeechTint);
			BSEnemyFx::Bond(G, Hub[1] + Up, Hub[3] + Up, BSEnemyFx::EBond::Brace, View0(), BraceTint); },
		[&] { for (const FVector& P : Hub) { DrawBody(Reaper, P); } }});
	Shots.push_back({"tard_garde", {.1f, .45f, .8f, .88f}, {},
		[&](FBSVfxMesh& G, FBSVfxMesh&) { BSEnemyFx::DiveLine(G, FVector(430, 90, 100), FVector(-400, -80, 100), std::min(TimeS / .9f, 1.f), View0(), Green, DiveLook); },
		[&] { DrawBody(Reaper, FVector(700, -200, 0)); }});
	// Bestiaire : l'entaille sur l'esquive, la note en cône, la hotte déversée, la ferraille qui vole puis se renverse
	const auto Compass = Body("arpenteur"), Bell = Body("bourdon"), Gleaner = Body("glaneur"), GleanerPour = Body("glaneur_verse");
	const auto Move = [](const std::string& Key) { for (const auto& One : BSBestiaryFixture::enemiesAfter) { if ("types." + Key == One.Key) { return One.Number; } } std::printf("clé absente : %s\n", Key.c_str()); return 1.f; };
	const auto AddFoe = [&](const char* Name, const FBSAttackZone& Z, EBSLateKind Look, const std::vector<float>& Body3, const std::vector<float>& After, const FVector& At, const FLinearColor& Tint, float W, bool bDump) {
		Shots.push_back({Name, {.9f * W, W + .08f, W + .25f, W + .9f},
			[&, Z, Look, Tint, W, bDump](FBSVfxSim& S, float Now, float Dt) {
				if (!Once(Now, Dt, W)) { return; }
				if (bDump) { BSEnemyFx::DumpBurst(S, C, Z, FBSFloorPatch(), Tint); return; }
				if (Look == EBSLateKind::Gust) { BSEnemyFx::BellBurst(S, C, Z, FBSFloorPatch(), Tint); return; }
				TArray<FBSAttackZone> One;
				One.Add(Z);
				BSEnemyFx::ZoneBurst(S, C, One, FBSFloorPatch(), Look, Tint);
			},
			[&, Z, Look, Tint, W, At](FBSVfxMesh& G, FBSVfxMesh&) {
				if (TimeS >= W) { return; }
				BSEnemyFx::AttackZone(G, Z, FBSFloorPatch(), TimeS / W, Look, View0(), Tint);
				if (Look == EBSLateKind::None) { BSEnemyFx::CompassThread(G, At + FVector(-17, 0, 120), Z, TimeS / W, View0(), Tint); }
			},
			[&, At, W] { DrawBody(TimeS < W ? Body3 : After, At); DrawBody(Reaper, FVector(520, -260, 0)); }});
	};
	const FVector FoeAt(560, 60, 0), FoeDir = (Hero - FoeAt).GetSafeNormal();
	AddFoe("bestiaire_entaille", FBSAttackZone::Strip(FVector(-60, -190, 0), FVector(.75, 1, 0).GetSafeNormal(), 0.f, 520.f, 55.f), EBSLateKind::None, Compass, Compass, FVector(640, 40, 0), Violet,
		Move("arpenteur.moves.trace.windup"), false);
	AddFoe("bestiaire_note", FBSAttackZone::Arc(FoeAt, FoeDir, 0.f, 100.f * Move("bourdon.moves.overload.far"), Move("bourdon.moves.overload.half_angle")),
		EBSLateKind::Gust, Bell, Bell, FoeAt, Red, Move("bourdon.moves.overload.windup"), false);
	AddFoe("bestiaire_deverse", FBSAttackZone::Strip(FoeAt, FoeDir, 60.f, 640.f, 90.f), EBSLateKind::Vise, Gleaner, GleanerPour, FoeAt, Red, Move("glaneur.moves.dump.windup"), true);
	Shots.push_back({"bestiaire_ramasse", {.3f, 1.05f, 1.3f, 1.9f},
		[&](FBSVfxSim& S, float T, float Dt) { if (Once(T, Dt, .9f)) { BSEnemyFx::ScrapSpill(S, C, FVector(420, 60, 0), FVector(1, 0, 0), 5); } },
		[&](FBSVfxMesh& G, FBSVfxMesh& D) {
			const FVector From[3] = {FVector(200, -260, 60), FVector(560, -300, 60), FVector(330, 380, 60)};
			for (int I = 0; I < 3; ++I) { const float K = (TimeS - .06f * static_cast<float>(I)) / .7f; if (K > 0.f && K < 1.f) { BSEnemyFx::ScrapFlight(G, D, From[I], FVector(440, 60, 200), K, View0()); } } },
		[&] { DrawBody(Gleaner, FVector(420, 60, 0)); DrawBody(Reaper, FVector(560, -60, 0)); }});
	for (size_t I = 0; I < Shots.size(); ++I)
	{
		const Shot& Sh = Shots[I];
		if (!Only.empty() && Sh.Name.find(Only) == std::string::npos) { continue; }
		FBSVfxSim S;
		S.Budget = C.Budget;
		// Caméra de jeu : derrière l'épaule du héros
		Cam = FVector(-430, 130, 290);
		Look(FVector(260, 0, 90));
		Props = [&Sh] { DrawRelief(); if (Sh.Scene) { Sh.Scene(); } };
		Zone = Fresh;
		size_t Next = 0;
		for (int F = 1; Next < Sh.Times.size(); ++F)
		{
			TimeS = static_cast<float>(F) / 60.f;
			S.BeginFrame();
			if (Sh.Each) { Sh.Each(S, TimeS, 1.f / 60.f); }
			S.Step(1.f / 60.f);
			if (TimeS + .001f >= Sh.Times[Next])
			{
				Render(S, (Out + "/0" + std::to_string(I) + "_" + Sh.Name + "_" + std::to_string(Next) + ".raw").c_str(), Sh.Draw);
				++Next;
			}
		}
	}
	return 0;
}
