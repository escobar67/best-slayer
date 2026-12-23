// Effets visuels (Vfx/) : logique pure sur les vraies données. Cloud : unreal/tools/cloud-tests/run.sh vfx.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Items/BSItemCueFx.h"
#include "Vfx/BSVfxFeedback.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxSim.h"

namespace BSVfxTestKit
{
	const FVector Fwd(1, 0, 0);
	const FVector Zero(0, 0, 0);

	bool Config(FBSVfxConfig& C, const FBSDangerPalette* Palette = nullptr, EBSColorblindMode Mode = EBSColorblindMode::None)
	{
		FBSVfxSources S;
		TArray<FString> Errors;
		return BSVfxTestData::LoadAll(S) && C.Load(S, Errors, Palette, Mode) && Errors.Num() == 0;
	}

	FBSVfxSim Sim(const FBSVfxConfig& C)
	{
		FBSVfxSim S;
		S.Budget = C.Budget;
		return S;
	}

	void Run(FBSVfxSim& S, float Seconds)
	{
		for (float T = 0.f; T < Seconds; T += 1.f / 60.f)
		{
			S.BeginFrame();
			S.Step(1.f / 60.f);
		}
	}

	bool Finite(const FBSVfxMesh& M)
	{
		for (const FVector& V : M.Vertices)
		{
			if (!(FMath::Abs(V.X) < 1.0e6) || !(FMath::Abs(V.Y) < 1.0e6) || !(FMath::Abs(V.Z) < 1.0e6))
			{
				return false;
			}
		}
		return M.Vertices.Num() == M.Colors.Num() && M.Vertices.Num() == M.UVs.Num() && M.Triangles.Num() % 3 == 0;
	}

	/** Joue toutes les recettes, une par numéro ; faux quand il n'y en a plus. */
	bool Play(int32 N, FBSVfxSim& S, const FBSVfxConfig& C)
	{
		using namespace BSVfxRecipes;
		const FBSVfxSignature& L = C.SignatureOf(TEXT("contremaitre"));
		const FVector P(0, 0, 100);
		float Drip = 0.f;
		switch (N)
		{
		case 0: BossDisc(S, C, L, Zero, 400.f, true); return true;
		case 1: BossSector(S, C, L, Zero, Fwd, 500.f, 90.f); return true;
		case 2: BossRect(S, C, L, Zero, Fwd, 900.f, 300.f); return true;
		case 3: WallCrash(S, C, L, P, Fwd, 0.f); return true;
		case 4: S.StartWave(MakeWave(C, L, 1, Zero, 100.f, 1200.f, 0.8f, 120.f, 50.f)); return true;
		case 5: RamStart(S, C, L, Zero, Fwd, 150.f); return true;
		case 6: FurnaceLane(S, C, L, 1, Zero, Fwd, 150.f, 900.f, 200.f, 0.6f); return true;
		case 7: PetardExplosion(S, C, P, 0.f, 300.f); return true;
		case 8: TankSlam(S, C, Zero, Fwd, 350.f, 60.f); return true;
		case 9: OrbFlight(S, C, 3, P, Fwd, false, 200.f, Drip); return true;
		case 10: OrbPop(S, C, P, Fwd, false, true); return true;
		case 11: OrbReflect(S, C, P, Fwd); return true;
		case 12: FantassinDash(S, C, Zero, Fwd, 450.f); return true;
		case 13: FantassinThrust(S, C, Zero, Fwd, 350.f); return true;
		case 14: FantassinFinisher(S, C, Zero, Fwd, 300.f); return true;
		case 15: FantassinMoulinet(S, C, Zero, 300.f); return true;
		case 16: FantassinPlungeDive(S, C, Zero, Fwd); return true;
		case 17: FantassinPlungeLand(S, C, Zero, FVector(50, 0, 0), 300.f); return true;
		case 18: SevereEruption(S, C, Zero, 300.f, 1.f); return true;
		case 19: S.StartZone(SevereSeal(C, 5, Zero, 300.f)); return true;
		case 20: SevereSealPulse(S, C, 5, Zero, 300.f); return true;
		case 21: SevereOmen(S, C, Zero, 300.f, 0.5f); return true;
		case 22: SevereCast(S, C, Zero, Fwd, false); SevereCast(S, C, Zero, Fwd, true); return true;
		case 23: SevereSplit(S, C, P, Fwd); return true;
		case 24: SevereDash(S, C, Zero, Fwd); SevereComet(S, C, Zero, Fwd, 500.f); return true;
		case 25: SevereLift(S, C, Zero, true); return true;
		case 26: SevereBoltHit(S, C, Zero); SevereHit(S, C, P, Fwd, true); return true;
		case 27: SevereFan(S, C, P, Fwd, 1.f, 6); return true;
		case 28: SevereCrown(S, C, Zero, Fwd, 0.6f); return true;
		case 29: SevereWave(S, C, Zero, Fwd, 1000.f, 45.f, 0.4f, false); return true;
		case 30: SevereCrescent(S, C, 8, P, Fwd, 1.f, true, true, 0.3f); SevereCrescent(S, C, 9, P, Fwd, 1.f, false, false, 0.3f); SevereBolt(S, C, 10, P, Fwd); return true;
		case 31: BrecheSwing(S, C, Zero, Fwd, 0); BrecheSwing(S, C, Zero, Fwd, 2); return true;
		case 32: BrecheLaunch(S, C, Zero, Fwd, true); BrecheRempart(S, C, 11, P); return true;
		case 33: BrecheHit(S, C, Zero, Fwd, false); return true;
		case 34: BrecheWave(S, C, Zero, Fwd, 500.f, 0.35f, 1.f); return true;
		case 35: BrecheRam(S, C, Zero, Fwd); return true;
		case 36: BrecheCharge(S, C, Zero, 1.f, true); return true;
		case 37: BrechePush(S, C, Zero, Fwd, 500.f, 50.f); return true;
		case 38: BrecheLine(S, C, Zero, Fwd, 800.f, 200.f); return true;
		case 39: BrecheGuard(S, C, Zero, Fwd, 1.f); BrecheGuardHit(S, C, Zero, Fwd, true); return true;
		case 40: BrecheCitadelRise(S, C, Zero, Fwd, 0.6f); return true;
		case 41: DemainKick(S, C, Zero, Fwd, 0, false); DemainKick(S, C, Zero, Fwd, 1, false); DemainKick(S, C, Zero, Fwd, 2, true); return true;
		case 42: DemainThrust(S, C, Zero, Fwd, 0.f); return true;
		case 43: DemainStep(S, C, Zero, FVector(400, 0, 0)); return true;
		case 44: DemainEcho(S, C, Zero, Fwd, 250.f); return true;
		case 45: DemainDive(S, C, Zero, 300.f, true); return true;
		case 46: DemainCharge(S, C, Zero, true); DemainMark(S, C, FVector(0, 0, 210)); return true;
		case 47: DemainUltimate(S, C, Zero, 500.f); return true;
		case 48: ZoneOmen(S, C, ZoneKindOf(C, TEXT("feu")), Zero, 260.f, 0.6f); return true;
		case 49: ZoneOmen(S, C, ZoneKindOf(C, TEXT("foudre")), Zero, 260.f, 0.6f); return true;
		case 50: ZoneStrike(S, C, ZoneKindOf(C, TEXT("feu")), Zero, 260.f); S.StartZone(MakeZone(ZoneKindOf(C, TEXT("feu")), 7, Zero, 260.f, -1.f)); return true;
		case 52: BrecheDisc(S, C, Zero, Fwd, 400.f, 0.3f, 1.f); return true;
		case 53: BrechePull(S, C, Zero, 600.f, 0.5f); return true;
		case 51: ZoneStrike(S, C, ZoneKindOf(C, TEXT("foudre")), Zero, 260.f); return true;
		case 54: ItemBurst(S, C, Zero, 300.f, FLinearColor(1.f, 0.2f, 0.05f)); return true;
		case 55: ItemSlash(S, C, Zero, FVector(900, 0, 0), 90.f, FLinearColor(0.1f, 0.5f, 1.f)); return true;
		case 56: ItemPulse(S, C, Zero, FLinearColor(0.2f, 1.f, 0.6f)); return true;
		case 57: ItemReady(S, C, Zero, FLinearColor(0.6f, 0.8f, 1.f)); return true;
		case 58: ItemBroken(S, C, Zero, FLinearColor(0.7f, 0.8f, 1.f)); return true;
		case 59: ItemWhirl(S, C, Zero, 300.f, FLinearColor(0.7f, 0.8f, 1.f)); return true;
		case 60: ItemRampart(S, C, Zero, 350.f, FLinearColor(0.7f, 0.8f, 1.f)); return true;
		case 61: ItemStar(S, C, Zero, 320.f, FLinearColor(0.2f, 1.f, 0.8f)); return true;
		case 62: ItemCross(S, C, Zero, 220.f, FLinearColor(0.9f, 0.9f, 1.f)); return true;
		case 63: ItemBloom(S, C, Zero, 300.f, FLinearColor(1.f, 0.9f, 0.6f)); return true;
		case 64: ItemArc(S, C, FVector(0, 0, 90), FVector(500, 100, 190), FLinearColor(0.3f, 0.6f, 1.f)); return true;
		case 65: ItemRail(S, C, FVector(0, 0, 90), FVector(500, 0, 90), FLinearColor(0.3f, 0.6f, 1.f)); return true;
		case 66: ItemShard(S, C, FVector(0, 0, 90), FVector(500, 0, 90), FLinearColor(1.f, 0.5f, 0.2f)); return true;
		case 67: ItemHeldShield(S, C, Zero, 0.3f, FLinearColor(0.7f, 0.8f, 1.f)); ItemHeldCharges(S, C, Zero, 0.3f, 3, FLinearColor(0.2f, 1.f, 0.8f)); return true;
		case 68: ItemHeldRiposte(S, C, Zero, 0.3f, FLinearColor(1.f, 0.8f, 0.2f)); return true;
		case 69: FantassinThrust(S, C, Zero, Fwd, 500.f, 1.f); return true;
		case 70: FantassinCharge(S, C, Zero, Fwd, 0.5f, false); FantassinCharge(S, C, Zero, Fwd, 1.f, true); return true;
		case 71: FantassinRising(S, C, Zero, Fwd, 300.f, true); return true;
		case 72: FantassinBladeThrow(S, C, P, Fwd); FantassinBladeTurn(S, C, P, Fwd); return true;
		case 73: FantassinBladeCatch(S, C, P, true); FantassinBladeEmbers(S, C, P); FantassinBladeCross(S, C, P, FantassinBladeAxis(C, Fwd), FantassinBladeSpin(3, 0.4f), 1.f, 1.f); return true;
		case 74: FantassinEmpriseRip(S, C, FVector(500, 0, 0), P, 3); FantassinEmpriseSeep(S, C, Zero, 40.f, 180.f, 2); return true;
		case 75: FantassinEmpriseBurst(S, C, FVector(0, 0, 80), Zero, 300.f); return true;
		case 76: FantassinStormGather(S, C, Zero, 8, 0.7f); FantassinStormRelease(S, C, Zero, 8); FantassinMarks(S, C, FVector(400, 0, 190), FVector(-600, 0, 300), 2, 3, 3, 0.5f); return true;
		case 77: SevereChargeBeat(S, C, P, -1.f); SevereChargeBeat(S, C, P, 1.f); SevereChargeCancel(S, C, P); SevereChargeLaunch(S, C, P, Fwd, 1.f, 5, P + Fwd * 140.0); SevereChargeMark(S, C, P, false); SevereChargeMark(S, C, P, true);
			SevereChargeHold(S, C, P, Fwd, 1.f, 5, 0.3f, 0.1f); return true;
		case 78: FantassinSpinThrow(S, C, P, Fwd, 8, 500.f); return true;
		case 79: FantassinCharge(S, C, Zero, Fwd, -1.f, false); FantassinChargeReady(S, C, Zero, Fwd); return true;
		case 80: FantassinReturnSlash(S, C, P, Fwd, 280.f, 50.f, 1.f, 20.f); return true;
		case 81: FantassinDashCatch(S, C, P, Fwd); return true;
		case 82: FantassinSwordLit(S, C, P, P + FVector(70, 0, 60), 1.f, 0.3f); FantassinBladeLight(S, C, P); return true;
		default: return false;
		}
	}
	const int32 RecipeCount = 83;
}

BS_TEST(FBSVfxMarksLayerTest, "BestSlayer.Vfx.Fantassin.MarksHaveTheirOwnLayer")
{
	using namespace BSVfxTestKit;
	FBSVfxConfig C;
	BS_TRUE("Données lues", BSVfxTestKit::Config(C));
	FBSVfxSim S;
	S.Budget = C.Budget;
	S.BeginFrame();
	BSVfxRecipes::FantassinMarks(S, C, FVector(400, 0, 190), FVector(-600, 0, 300), 2, 3, 3, 0.5f);
	FBSVfxMesh Glow, Dust, Solid, Marks;
	S.Build(FVector(-600, 0, 300), Glow, Dust, Solid, &Marks);
	BS_TRUE("Les marques vont dans leur couche", Marks.Vertices.Num() > 0);
	BS_EQ("Rien dans la lumière commune", Glow.Vertices.Num(), 0);
	S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
	BS_TRUE("Sans couche à part : dans la lumière commune", Glow.Vertices.Num() > 0);
	BS_PASS;
}

BS_TEST(FBSVfxHeldLightTest, "BestSlayer.Vfx.Fantassin.BladeAndSwordCarryLight")
{
	using namespace BSVfxTestKit;
	FBSVfxConfig C;
	BS_TRUE("Données lues", BSVfxTestKit::Config(C));
	FBSVfxSim S;
	S.Budget = C.Budget;
	S.BeginFrame();
	BSVfxRecipes::FantassinBladeLight(S, C, FVector(100, 0, 90));
	BSVfxRecipes::FantassinSwordLit(S, C, FVector(0, 0, 90), FVector(0, 0, 190), 1.f, 0.f);
	TArray<FBSVfxLight> Lit;
	S.ZoneLights(Lit);
	BS_EQ("Une lumière pour la lame, une pour l'épée", Lit.Num(), 2);
	BS_NEAR("Lame : 1,2 comme Godot", Lit[0].Now(), 1.2f, 1e-4);
	BS_NEAR("Lame : 3 m", Lit[0].RangeCm, 300.f, 1e-4);
	S.BeginFrame();
	TArray<FBSVfxLight> Off;
	S.ZoneLights(Off);
	BS_EQ("Tenue une seule image", Off.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSVfxStormLandsOnBladesTest, "BestSlayer.Vfx.Fantassin.StormEndsOnBladeHeadings")
{
	using namespace BSVfxTestKit;
	FBSVfxConfig C;
	BS_TRUE("Données lues", BSVfxTestKit::Config(C));
	const int32 Counts[] = {5, 8, 12};
	for (const int32 Count : Counts)
	{
		FBSVfxSim S;
		S.Budget = C.Budget;
		S.BeginFrame();
		BSVfxRecipes::FantassinStormGather(S, C, FVector(0, 0, 0), Count, 1.f);
		const TArray<FBSVfxBlade>& Held = S.GetHeld();
		BS_EQ("Deux sabres par lame", Held.Num(), 2 * Count);
		for (int32 I = 0; I < Count; ++I)
		{
			// Milieu de la croix = centre du sabre + 0,93 R vers son dos ; son cap doit être un cap de départ
			const FVector Mid = Held[2 * I].Center + Held[2 * I].Dir * (Held[2 * I].R0 * 0.93f);
			const float Step = 360.f / static_cast<float>(Count);
			const float Deg = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Mid.Y), static_cast<float>(Mid.X))) / Step;
			BS_NEAR("Cap d'une vraie lame", Deg, static_cast<float>(FMath::RoundToInt(Deg)), 2e-2);
			BS_NEAR("Même avance que les vraies lames", FVector(Mid.X, Mid.Y, 0.0).Size(), 80.0, 0.5);
			BS_NEAR("Hauteur de main", Mid.Z, 110.0, 0.5);
		}
	}
	BS_PASS;
}

BS_TEST(FBSVfxConfigTest, "BestSlayer.Vfx.Config.RealData")
{
	FBSVfxConfig C;
	BS_TRUE("Les réglages se lisent sans erreur", BSVfxTestKit::Config(C));
	BS_TRUE("Matière du Contremaître trouvée", C.SignatureOf(TEXT("contremaitre")).EmberEnergy > 0.f);
	BS_TRUE("Attaque inconnue : aucune", C.AttackOf(TEXT("contremaitre"), TEXT("inconnue")) == nullptr);
	BS_TRUE("Table des attaques lue", C.Attacks.Num() > 10);
	BS_EQ("Une base vide est refusée", static_cast<int32>([] { FBSVfxConfig X; TArray<FString> E; return X.Load(FBSVfxSources(), E); }()), 0);
	// Code couleur de l'art bible
	BS_TRUE("Feu orange", C.Fire.Color.R > C.Fire.Color.G && C.Fire.Color.G > C.Fire.Color.B);
	BS_TRUE("Tir vert acide", C.Orb.Enemy.Body.G > C.Orb.Enemy.Body.R && C.Orb.Enemy.Body.G > C.Orb.Enemy.Body.B);
	BS_TRUE("Fantassin turquoise", C.FantassinRamp.Body.G > C.FantassinRamp.Body.R && C.FantassinRamp.Body.B > C.FantassinRamp.Body.R);
	BS_PASS;
}

BS_TEST(FBSVfxItemLookTest, "BestSlayer.Vfx.Items.LookAndCrowd")
{
	FBSVfxConfig C;
	BSVfxTestKit::Config(C);
	// Tous les effets d'objets ont leur couleur, et aucun ne prend le rouge réservé au corps à corps ennemi
	for (const TCHAR* const Effect : {TEXT("kill_burst"), TEXT("finisher_blast"), TEXT("kill_shards"), TEXT("blade_wave"), TEXT("skill_fan"),
		TEXT("whirl_cleave"), TEXT("dash_strike"), TEXT("dash_echo"), TEXT("dash_landing"), TEXT("dash_through"), TEXT("overcharge_chain"),
		TEXT("skill_nova"), TEXT("skill_empower"), TEXT("skill_ward"), TEXT("skill_dash_reset"), TEXT("hurt_recharge"), TEXT("hit_mend"),
		TEXT("kill_pulse"), TEXT("blood_nova"), TEXT("thorns"), TEXT("guard_shock"), TEXT("bulwark_pulse"), TEXT("last_breath")})
	{
		const FString Key = FString(TEXT("look.")) + Effect + TEXT(".color");
		BS_TRUE("couleur donnée", !C.Items.Json.TextOr(Key, FString()).IsEmpty());
		const FLinearColor Shown = BSItemCueFx::ColorOf(C, Effect, FString());
		BS_FALSE("jamais le rouge ennemi", Shown.R > 0.6f && Shown.G < 0.12f && Shown.B < 0.12f);
	}
	FBSItemCue Death;
	Death.Effect = TEXT("kill_burst");
	Death.Radius = 3.f;
	FBSItemCueGate Gate;
	BS_NEAR("première explosion entière", Gate.Ask(Death, 1.0).Density, 1.0, 1e-6);
	const FBSItemCueGate::FAnswer Twin = Gate.Ask(Death, 1.01);
	BS_NEAR("sa jumelle au même endroit : fondue", Twin.Density, 0.0, 1e-6);
	BS_FALSE("un seul son", Twin.bSound);
	int32 Full = 0;
	int32 Shown = 0;
	for (int32 I = 1; I <= 40; ++I)
	{
		Death.From = FVector(3.0 * I, 0.0, 0.0);
		const float Density = Gate.Ask(Death, 1.02).Density;
		Full += Density >= 1.f ? 1 : 0;
		Shown += Density > 0.f ? 1 : 0;
	}
	BS_EQ("mort de masse : trois explosions entières au plus", Full, 2);
	BS_EQ("neuf dessinées au plus", Shown, 8);
	BS_NEAR("tout redevient entier ensuite", Gate.Ask(Death, 2.0).Density, 1.0, 1e-6);
	Death.Shape = EBSItemCue::Line;
	BS_NEAR("un trait est toujours montré", Gate.Ask(Death, 2.0).Density, 1.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSVfxFeltTest, "BestSlayer.Vfx.Config.FeltShake")
{
	BS_NEAR("Au centre : trauma entier", FBSVfxConfig::FeltTrauma(0.6f, 30.f, 0.f, 0.15f), 0.6f, 1e-4);
	BS_NEAR("À mi-rayon : le quart", FBSVfxConfig::FeltTrauma(0.6f, 30.f, 15.f, 0.f), 0.15f, 1e-4);
	BS_NEAR("Hors rayon : part minimale", FBSVfxConfig::FeltTrauma(0.6f, 30.f, 50.f, 0.15f), 0.09f, 1e-4);
	FBSVfxNearShake S;
	S.Trauma = 0.5f;
	S.RadiusM = 12.f;
	BS_NEAR("Pétard à 6 m", S.At(6.f), 0.125f, 1e-4);
	BS_NEAR("Pétard au-delà", S.At(13.f), 0.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSVfxAllTest, "BestSlayer.Vfx.Recipes.AllLiveAndDie")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	int32 Played = 0;
	for (int32 N = 0; N < BSVfxTestKit::RecipeCount; ++N)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		if (!BSVfxTestKit::Play(N, S, C))
		{
			break;
		}
		++Played;
		S.Step(1.f / 60.f);
		S.Step(1.f / 60.f);
		FBSVfxMesh Glow, Dust, Solid;
		int32 Best = 0;
		for (int32 I = 0; I < 30; ++I)
		{
			S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
			BS_TRUE("Maillage sain", BSVfxTestKit::Finite(Glow) && BSVfxTestKit::Finite(Dust) && BSVfxTestKit::Finite(Solid));
			Best = FMath::Max(Best, Glow.Vertices.Num() + Dust.Vertices.Num() + Solid.Vertices.Num());
			S.Step(1.f / 60.f);
		}
		BS_TRUE("L'effet se voit", Best > 0);
		for (int32 Id = 0; Id < 12; ++Id)
		{
			S.StopZone(Id);
			S.EndWave(Id);
		}
		BSVfxTestKit::Run(S, 10.f);
		BS_TRUE("L'effet finit et rend la place", S.IsEmpty());
	}
	BS_EQ("Toutes les recettes jouées", Played, BSVfxTestKit::RecipeCount);
	for (const FBSVfxSheet* Sheet : {&C.Fantassin, &C.Severe, &C.Demain9, &C.Breche, &C.Petard, &C.OrbSheet, &C.TankSlam, &C.RamStart, &C.WallCrash, &C.Items})
	{
		BS_EQ("Aucune clé absente des données", Sheet->Missing.Num(), 0);
#ifdef BS_CLOUD_TESTS
		for (const FString& K : Sheet->Missing) { std::printf("    clé absente : %s\n", std::string(*K).c_str()); }
#endif
	}
	BS_PASS;
}

BS_TEST(FBSVfxSevereChargeTest, "BestSlayer.Vfx.Severe.ChargeReadsInThreeSteps")
{
	using namespace BSVfxRecipes;
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	struct FLook { int32 Embers = 0; int32 Flames = 0; float FlameCm = 0.f; float ArcCm = 0.f; float Width = 0.f; float Deep = 0.f; };
	auto Look = [&C](float Ratio)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FLook L;
		SevereChargeBeat(S, C, BSVfxTestKit::Zero, Ratio);
		L.Embers = S.Count(EBSVfxPart::Ember);
		// Les éclats seuls : hauteur, largeur vues de dos, et épaisseur dans l'axe du regard
		FBSVfxSim Arc = BSVfxTestKit::Sim(C);
		SevereChargeHold(Arc, C, BSVfxTestKit::Zero, FVector(0.6, 0.8, 0), Ratio, 3, 0.f, -1.f);
		L.Flames = Arc.GetHeldTongues().Num();
		L.FlameCm = L.Flames > 0 ? Arc.GetHeldTongues()[0].HeightCm * static_cast<float>((FVector(0, 0, 1) + Arc.GetHeldTongues()[0].Lean).Size()) : 0.f;
		FBSVfxMesh Glow, Dust, Solid;
		Arc.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
		for (const FVector& V : Glow.Vertices)
		{
			L.ArcCm = FMath::Max(L.ArcCm, static_cast<float>(V.Z));
			L.Width = FMath::Max(L.Width, static_cast<float>(FMath::Abs(V.X * -0.8 + V.Y * 0.6)));
			L.Deep = FMath::Max(L.Deep, static_cast<float>(FMath::Abs(V.X * 0.6 + V.Y * 0.8)));
		}
		return L;
	};
	const FLook Start = Look(-1.f), Ready = Look(0.f), Half = Look(0.5f), Full = Look(1.f);
	BS_EQ("Début : quatre braises, comme Godot", Start.Embers, 4);
	BS_EQ("À mi-charge : huit", Half.Embers, 8);
	BS_EQ("Pleine : douze", Full.Embers, 12);
	BS_TRUE("Début : ni flamme ni éclat", Start.Flames == 0 && Start.ArcCm == 0.f);
	BS_TRUE("Prête : une flamme et un éclat par projectile", Ready.Flames == 3 && Ready.ArcCm > 0.f);
	BS_TRUE("La flamme grandit", Ready.FlameCm < Half.FlameCm && Half.FlameCm < Full.FlameCm);
	BS_TRUE("L'éventail s'ouvre en travers du regard", Ready.Width * 1.5f < Half.Width && Half.Width < Full.Width);
	BS_TRUE("Pleine : les éclats montent plus haut", Full.ArcCm > Half.ArcCm * 1.2f);
	// En marche, tout ce qui est tenu suit la main : l'image d'après, rien ne reste derrière
	FBSVfxSim Walk = BSVfxTestKit::Sim(C);
	SevereChargeHold(Walk, C, BSVfxTestKit::Zero, FVector(1, 0, 0), 1.f, 3, 0.f, 0.1f);
	Walk.BeginFrame();
	SevereChargeHold(Walk, C, FVector(500, 0, 0), FVector(1, 0, 0), 1.f, 3, 0.1f, 0.2f);
	FBSVfxMesh WalkGlow, WalkDust, WalkSolid;
	Walk.Build(FVector(-600, 0, 300), WalkGlow, WalkDust, WalkSolid);
	double Behind = 1.0e9;
	for (const FVector& V : WalkGlow.Vertices) { Behind = FMath::Min(Behind, V.X); }
	BS_TRUE("Les flammes suivent la main", Behind > 400.0);
	BS_TRUE("Éclats à plat face à la caméra de dos", Full.Deep < Full.Width * 0.15f);
	const FVector Hand = SevereChargeHand(C, FVector(100, 0, 0), FVector(1, 0, 0));
	BS_TRUE("Main à 1,30 m", FMath::Abs(Hand.Z - 130.0) < 0.01);
	// Caméra de jeu : 1,10 m à droite du héros. L'éventail plein reste à plus de 60 cm de la ligne de visée
	FBSVfxSim Open = BSVfxTestKit::Sim(C);
	SevereChargeHold(Open, C, SevereChargeHand(C, BSVfxTestKit::Zero, FVector(1, 0, 0)), FVector(1, 0, 0), 1.f, 5, 0.08f, 0.1f);
	FBSVfxMesh OpenGlow, OpenDust, OpenSolid;
	Open.Build(FVector(-384, 110, 228), OpenGlow, OpenDust, OpenSolid);
	double Rightmost = -1.0e9;
	for (const FVector& V : OpenGlow.Vertices) { Rightmost = FMath::Max(Rightmost, V.Y); }
	BS_TRUE("Viseur dégagé", Rightmost < 50.0);
	BS_PASS;
}

BS_TEST(FBSVfxBudgetTest, "BestSlayer.Vfx.Sim.BudgetHolds")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	for (int32 I = 0; I < 40; ++I)
	{
		for (int32 N = 0; N < BSVfxTestKit::RecipeCount; ++N)
		{
			BSVfxTestKit::Play(N, S, C);
		}
	}
	int32 Parts = 0;
	for (const EBSVfxPart K : {EBSVfxPart::Spark, EBSVfxPart::Ember, EBSVfxPart::Flare, EBSVfxPart::Dust, EBSVfxPart::Chunk, EBSVfxPart::Shard})
	{
		Parts += S.Count(K);
	}
	BS_TRUE("Plafond de particules", Parts <= C.Budget.Particles);
	BS_TRUE("Plafond de langues", S.GetTongues().Num() <= C.Budget.Tongues);
	BS_TRUE("Plafond de lames", S.GetBlades().Num() <= C.Budget.Blades);
	BS_TRUE("Plafond de cratères", S.GetCraters().Num() <= C.Budget.Craters);
	S.Step(0.05f);
	FBSVfxMesh Glow, Dust, Solid;
	S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
	BS_TRUE("Pire cas borné", Glow.Vertices.Num() + Dust.Vertices.Num() + Solid.Vertices.Num() < 140000);
	S.Clear();
	BS_TRUE("Clear vide tout", S.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSVfxOmenTest, "BestSlayer.Vfx.Zone.WarningsSurviveBrawl")
{
	using namespace BSVfxRecipes;
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	for (const TCHAR* Damage : {TEXT("feu"), TEXT("foudre")})
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		auto Marks = [&S](int32 Id)
		{
			int32 N = 0;
			for (const FBSVfxTongue& T : S.GetTongues()) { N += T.Omen == Id ? 1 : 0; }
			for (const FBSVfxSpike& K : S.GetSpikes()) { N += K.Omen == Id ? 1 : 0; }
			return N;
		};
		for (int32 Id = 1; Id <= 3; ++Id)
		{
			ZoneOmen(S, C, ZoneKindOf(C, Damage), FVector(500.0 * Id, 0, 0), 260.f, 0.6f, Id);
		}
		const int32 Before = Marks(1) + Marks(2) + Marks(3);
		BS_TRUE("Bord dense", Marks(1) >= 12);
		for (int32 N = 0; N < BSVfxTestKit::RecipeCount; ++N)
		{
			if (N != 48 && N != 49)
			{
				BSVfxTestKit::Play(N, S, C);
			}
		}
		BS_EQ("Aucune marque évincée par la mêlée", Marks(1) + Marks(2) + Marks(3), Before);
		S.EndOmen(2);
		for (int32 I = 0; I < 12; ++I) { S.Step(1.f / 60.f); }
		BS_EQ("La zone éteinte perd ses marques", Marks(2), 0);
		BS_TRUE("Les autres restent", Marks(1) > 0 && Marks(3) > 0);
	}
	BS_PASS;
}

BS_TEST(FBSVfxFlashAskTest, "BestSlayer.Vfx.Sim.FlashAskedOncePerEffect")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	FBSVfxFlashGate G;
	G.bPhotosensitive = true;
	S.FlashGate = &G;
	for (int32 I = 0; I < 20; ++I) { S.OpenFlash(0.01 * I); } // des événements sans éclat ne coûtent rien
	FBSVfxLight L;
	L.Energy = 1.f;
	for (int32 I = 0; I < G.MaxPerS; ++I)
	{
		S.OpenFlash(0.3);
		S.Add(L);
		S.Add(L); // même effet : une seule demande
	}
	BS_TRUE("Les flashs du quota sont adoucis, pas perdus", S.GetLights().Last().Energy > 0.f && S.GetLights().Last().Energy < 1.f);
	S.OpenFlash(0.35);
	S.Add(L);
	BS_NEAR("Le suivant est refusé", S.GetLights().Last().Energy, 0.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSVfxWaveTest, "BestSlayer.Vfx.Wave.ShowsExactHitBand")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	S.StartWave(BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), 7, BSVfxTestKit::Zero, 100.f, 1100.f, 1.f, 160.f, 50.f));
	S.Density = 0.f;
	for (int32 I = 0; I < 30; ++I)
	{
		S.Step(1.f / 60.f);
	}
	BS_NEAR("À mi-course : rayon de la règle", S.GetWaves()[0].Radius(), 600.f, 1.f);
	FBSVfxMesh Glow, Dust, Solid;
	FBSVfxSim Bare = BSVfxTestKit::Sim(C);
	FBSVfxWave W = BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), 7, BSVfxTestKit::Zero, 100.f, 1100.f, 1.f, 160.f, 50.f);
	W.DebrisPerS = W.DustPerS = W.SparksPerS = 0.f;
	Bare.StartWave(W);
	Bare.Step(0.5f);
	Bare.Build(FVector(-900, 0, 400), Glow, Dust, Solid);
	double Min = 1.0e9, Max = 0.0, Top = 0.0;
	for (const FVector& V : Solid.Vertices)
	{
		const double R = FMath::Sqrt(V.X * V.X + V.Y * V.Y);
		Min = FMath::Min(Min, R);
		Max = FMath::Max(Max, R);
		Top = FMath::Max(Top, V.Z);
	}
	BS_TRUE("Des dalles se lèvent", Solid.Vertices.Num() > 0);
	BS_TRUE("Bord intérieur dans la bande", Min >= 520.0 - 6.0 && Min < 545.0);
	BS_TRUE("Front dans la bande", Max <= 680.0 + 6.0 && Max > 655.0);
	BS_TRUE("La crête reste sautable à l'œil", Top > 20.0 && Top < 110.0);
	S.EndWave(7);
	BSVfxTestKit::Run(S, 4.f);
	BS_TRUE("L'onde retombe", S.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSVfxZoneTest, "BestSlayer.Vfx.Zone.EnvelopeAndLanes")
{
	FBSVfxZoneLayer L;
	L.PerM2 = 2.f;
	L.Min = 3;
	L.Max = 16;
	BS_EQ("Rayon 1,5 m", L.Amount(PI * 1.5f * 1.5f), 14);
	BS_EQ("Rayon 5 m : plafond", L.Amount(PI * 25.f), 16);
	BS_EQ("Rayon 0,2 m : plancher", L.Amount(PI * 0.04f), 3);
	BS_NEAR("Naissance à moitié", FBSVfxZone::Envelope(0.15f, -1.f, 0.3f, 0.6f), 0.5f, 1e-4);
	BS_NEAR("Extinction à moitié", FBSVfxZone::Envelope(5.3f, 5.f, 0.3f, 0.6f), 0.5f, 1e-4);

	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	BSVfxRecipes::FurnaceLane(S, C, C.SignatureOf(TEXT("contremaitre")), 1, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 150.f, 900.f, 200.f, 0.6f);
	for (const FBSVfxTongue& T : S.GetTongues())
	{
		BS_TRUE("Le feu naît dans le couloir", T.Base.X >= 150.0 && T.Base.X <= 1050.0 && FMath::Abs(T.Base.Y) <= 100.0);
	}
	BSVfxTestKit::Run(S, 2.f);
	BS_EQ("La coulée tient jusqu'à l'ordre d'arrêt", S.GetZones().Num(), 1);
	TArray<FBSVfxLight> Lights;
	S.ZoneLights(Lights);
	BS_TRUE("Elle éclaire", Lights.Num() > 0 && Lights[0].Energy > 0.f);
	S.StopZone(1);
	BSVfxTestKit::Run(S, 6.f);
	BS_TRUE("Puis elle s'éteint", S.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSVfxRadiusTest, "BestSlayer.Vfx.Recipes.StayInTheirZone")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	BSVfxRecipes::SevereEruption(S, C, BSVfxTestKit::Zero, 300.f, 1.f);
	BSVfxRecipes::PetardExplosion(S, C, FVector(0, 0, 60), 0.f, 300.f);
	double Far = 0.0;
	for (const FBSVfxTongue& T : S.GetTongues())
	{
		Far = FMath::Max(Far, T.Base.Size());
	}
	BS_TRUE("Les flammes couvrent la zone sans la dépasser", Far > 200.0 && Far <= 300.0);
	FBSVfxSim B = BSVfxTestKit::Sim(C);
	BSVfxRecipes::BrecheWave(B, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 500.f, 0.35f, 1.f);
	BS_NEAR("L'onde de Brèche finit au rayon qui touche", B.GetBlades()[0].R1, 500.f, 1e-3);
	for (const FBSVfxBlade& X : B.GetBlades())
	{
		BS_TRUE("Jamais un anneau fermé", X.HalfDeg <= 150.f);
	}
	BS_PASS;
}

BS_TEST(FBSVfxDeterminismTest, "BestSlayer.Vfx.Sim.SameInputsSameImage")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxMesh A[3], B[3];
	for (int32 K = 0; K < 2; ++K)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BSVfxRecipes::PetardExplosion(S, C, FVector(0, 0, 60), 0.f, 300.f);
		S.Step(0.1f);
		FBSVfxMesh* M = K == 0 ? A : B;
		S.Build(FVector(-600, 0, 300), M[0], M[1], M[2]);
	}
	BS_EQ("Même nombre de sommets", A[0].Vertices.Num(), B[0].Vertices.Num());
	double Gap = 0.0;
	for (int32 I = 0; I < FMath::Min(A[0].Vertices.Num(), B[0].Vertices.Num()); ++I)
	{
		Gap = FMath::Max(Gap, (A[0].Vertices[I] - B[0].Vertices[I]).Size());
	}
	BS_NEAR("Mêmes positions", Gap, 0.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSVfxTrailTest, "BestSlayer.Vfx.Trail.FollowsAndFades")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	float Drip = 0.f;
	for (int32 I = 0; I < 20; ++I)
	{
		BSVfxRecipes::OrbFlight(S, C, 4, FVector(I * 20.0, 0, 100), BSVfxTestKit::Fwd, false, 20.f, Drip);
		S.Step(1.f / 60.f);
	}
	BS_EQ("Une seule traîne par orbe", S.GetTrails().Num(), 1);
	BS_TRUE("Des gouttes tombent", S.Count(EBSVfxPart::Ember) > 0);
	BSVfxRecipes::OrbFlight(S, C, 4, FVector(5000, 0, 100), BSVfxTestKit::Fwd, false, 0.f, Drip);
	BS_EQ("Une réapparition ne trace pas l'arène", S.GetTrails()[0].Points.Num(), 1);
	BSVfxTestKit::Run(S, 2.f);
	BS_TRUE("Elle s'efface seule", S.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSVfxReadabilityTest, "BestSlayer.Vfx.Feedback.Readability")
{
	FBSFlatJson J;
	TArray<FString> E;
	FBSVfxReadability R;
	BS_TRUE("Réglages", BSVfxTestData::Load(TEXT("feedback.json"), J) && R.Load(J, E));
	for (int32 I = 0; I < 31; ++I)
	{
		R.Register(2, 0.0, 1.f);
	}
	BS_EQ("62 de charge : niveau 1", R.Update(0.0), 1);
	BS_NEAR("Ambiance réduite", R.ScaleFor(4), 0.5f, 1e-6);
	for (int32 I = 0; I < 16; ++I)
	{
		R.Register(2, 0.0, 2.f);
	}
	BS_EQ("94 de charge : niveau 2", R.Update(0.0), 2);
	BS_NEAR("Ambiance coupée", R.ScaleFor(4), 0.f, 1e-6);
	BS_NEAR("Secondaire à moitié", R.ScaleFor(3), 0.5f, 1e-6);
	BS_NEAR("Vital jamais réduit", R.ScaleFor(2), 1.f, 1e-6);
	BS_EQ("Retour au calme", R.Update(1.5), 0);
	BS_PASS;
}

BS_TEST(FBSVfxFlashTest, "BestSlayer.Vfx.Feedback.FlashGate")
{
	FBSFlatJson J;
	TArray<FString> E;
	FBSVfxFlashGate G;
	BS_TRUE("Réglages", BSVfxTestData::Load(TEXT("feedback.json"), J) && G.Load(J, E));
	BS_NEAR("Mode normal : plein", G.Request(0.0, true), 1.f, 1e-6);
	G.bPhotosensitive = true;
	BS_NEAR("Plein écran interdit", G.Request(0.0, true), 0.f, 1e-6);
	for (int32 I = 0; I < 3; ++I)
	{
		BS_NEAR("Trois flashs doux", G.Request(0.1 * I), 0.45f, 1e-6);
	}
	BS_NEAR("Le quatrième est refusé", G.Request(0.4), 0.f, 1e-6);
	const FBSVfxFlashGate::FShow Rim = G.Resolve(0.f, 0.4);
	BS_TRUE("Repli : liseré faible", Rim.bRimOnly && !Rim.bPeak && FMath::Abs(Rim.Mix - 0.3f) < 1e-4f);
	for (int32 I = 0; I < 5; ++I)
	{
		G.Resolve(0.f, 0.5);
	}
	BS_NEAR("Liserés plafonnés aussi", G.Resolve(0.f, 0.6).Mix, 0.f, 1e-6);
	BS_NEAR("Une seconde plus tard", G.Request(1.2), 0.45f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSVfxHapticsTest, "BestSlayer.Vfx.Feedback.Haptics")
{
	FBSFlatJson J;
	TArray<FString> E;
	FBSVfxHaptics H;
	BS_TRUE("Réglages", BSVfxTestData::Load(TEXT("feedback.json"), J) && H.Load(J, E));
	BS_FALSE("Sous le seuil : rien", H.Pulse(0.1f, 1.f).IsPlayed());
	BS_FALSE("Vibrations coupées", H.Pulse(1.f, 0.f).IsPlayed());
	const FBSVfxHaptics::FPulse Finisher = H.Pulse(0.55f, 1.f);
	BS_NEAR("Moteur léger", Finisher.Weak, 0.495f, 1e-4);
	BS_NEAR("Moteur lourd", Finisher.Strong, 0.2f / 0.65f, 1e-4);
	BS_TRUE("Première impulsion jouée", H.Request(0.0, 0.8f, 1.f).IsPlayed());
	BS_FALSE("Une plus faible est couverte", H.Request(0.02, 0.3f, 1.f).IsPlayed());
	BS_TRUE("Une plus forte prend la place", H.Request(0.03, 1.f, 1.f).IsPlayed());
	BS_PASS;
}
