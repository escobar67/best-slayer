// Effets visuels (Vfx/) : logique pure sur les vraies données. Cloud : unreal/tools/cloud-tests/run.sh vfx.

#include <cstdio>
#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Items/BSItemCueFx.h"
#include "Vfx/BSBrokenGround.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxFeedback.h"
#include "Vfx/BSDemainFx.h"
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
		case 27: SevereFan(S, C, P + FVector(0, -10, 80), P, Fwd, 40.f, 1.f, 6); return true;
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
		case 42: FBSDemainFx().Echo(S, C, Zero, FVector(320, 0, 0), 120.f); FBSDemainFx::EchoHit(S, C, Fwd, FBSDemainTarget(), Zero); return true;
		case 43: DemainStep(S, C, Zero, FVector(400, 0, 0)); return true;
		case 44: DemainEcho(S, C, Zero, Fwd, 250.f); return true;
		case 45: DemainDive(S, C, Zero, 300.f, true); return true;
		case 46: DemainCharge(S, C, Zero, true); DemainWindup(S, C, Zero, 0.6f); GroundBreak(S, C, Zero, FLinearColor(1.f, 0.1f, 0.05f), 0.6f, 1.f, 3); DemainMark(S, C, FVector(0, 0, 210)); return true;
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
		case 83: { FBSDemainFx D; D.Dash(S, C, Zero, Fwd); D.LungeStart(Zero, Fwd, true); D.LungeHit(S, C, Zero, Fwd, FBSDemainTarget(), Zero, 120.f, true); D.LungeEnd(S, C, FVector(500, 0, 0)); return true; }
		case 68: ItemHeldRiposte(S, C, Zero, 0.3f, FLinearColor(1.f, 0.8f, 0.2f)); return true;
		case 69: FantassinThrust(S, C, Zero, Fwd, 500.f, 1.f); return true;
		case 70: FantassinChargeHeld(S, C, P, P + FVector(70, 0, 60), 0.5f, 0.f); FantassinCharge(S, C, P, P + FVector(70, 0, 60), 1.f, true); return true;
		case 71: FantassinRising(S, C, Zero, Fwd, 300.f, true); return true;
		case 72: FantassinBladeThrow(S, C, P, Fwd); FantassinBladeTurn(S, C, P, Fwd); return true;
		case 73: FantassinBladeCatch(S, C, P, Fwd, true); FantassinBladeEmbers(S, C, P); FantassinBladeCross(S, C, P, FantassinBladeAxis(C, Fwd), FantassinBladeSpin(3, 0.4f), 1.f, 1.f); return true;
		case 74: FantassinEmpriseRip(S, C, FVector(500, 0, 0), P, 3); FantassinEmpriseSeep(S, C, Zero, 40.f, 180.f, 2); return true;
		case 75: FantassinEmpriseBurst(S, C, FVector(0, 0, 80), Zero, 300.f); return true;
		case 76: FantassinStormGather(S, C, Zero, 8, 0.7f); FantassinStormRelease(S, C, Zero, Zero, FVector(1, 0, 0), 8); FantassinMarks(S, C, FVector(400, 0, 190), FVector(-600, 0, 300), 2, 3, 3, 0.5f); return true;
		case 77: SevereChargeBeat(S, C, P, -1.f); SevereChargeBeat(S, C, P, 1.f); SevereChargeCancel(S, C, P); SevereChargeLaunch(S, C, P, Fwd); SevereChargeMark(S, C, P, false); SevereChargeMark(S, C, P, true);
			SevereChargeHold(S, C, P, Fwd, 1.f, 5, 0.3f, 0.1f); return true;
		case 78: FantassinSpinThrow(S, C, P, Fwd, 8, 500.f); return true;
		case 79: FantassinCharge(S, C, P, P + FVector(70, 0, 60), -1.f, false); FantassinChargeReady(S, C, P, P + FVector(70, 0, 60)); return true;
		case 80: FantassinReturnSlash(S, C, P, Fwd, 280.f, 50.f, 1.f, 20.f); return true;
		case 81: FantassinDashCatch(S, C, P, Fwd); return true;
		case 82: FantassinSwordLit(S, C, P, P + FVector(70, 0, 60), 1.f, 0.3f); FantassinBladeLight(S, C, P); return true;
		case 84: BrecheLeap(S, C, Zero, Fwd); BrecheChargeReady(S, C, P); BrecheChargeEdge(S, C, P, Fwd, 1, -20.f, 0.5f, 1.f); return true;
		case 85: FantassinReturnSpin(S, C, P, Fwd, 280.f); FantassinStormCaught(S, C, P); return true;
		case 86: FantassinMarkSet(S, C, Zero, P, 3); FantassinCracks(S, C, P, 40.f, 180.f, FVector(-400, 100, 200), 3, 3, 7); return true;
		case 87: { const FLinearColor Teal(0.2f, 1.f, 0.8f); for (const TCHAR* Kind : {TEXT("slam"), TEXT("rift"), TEXT("echo"), TEXT("rise"), TEXT("embers"), TEXT("fall"), TEXT("dust")}) { HeroStage(S, C, Kind, Zero, Fwd, Teal, true); } return true; }
		case 88: AstralLine(S, C, Zero, Fwd, 1400.f, 1.5f); return true;
		case 89: CorpseFall(S, C, Zero, 0.6f, 2.f, false); CorpseFall(S, C, Zero, 0.f, 2.f, true); CorpseReward(S, C, Zero, 2.f); return true;
		case 90: ItemHeldBark(S, C, Zero, FLinearColor(0.2f, 0.7f, 1.f)); return true;
		case 91: ItemHeldHeavy(S, C, Zero, 0.3f, FLinearColor(0.2f, 0.7f, 1.f)); return true;
		case 92: ItemHeldCracked(S, C, Zero, FLinearColor(0.2f, 0.7f, 1.f)); return true;
		default: return false;
		}
	}
	const int32 RecipeCount = 93;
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

BS_TEST(FBSVfxGestureFormTest, "BestSlayer.Vfx.Items.EachGestureHasItsShape")
{
	FBSVfxConfig C;
	BSVfxTestKit::Config(C);
	FBSFlatJson Loot;
	BS_TRUE("gestes lus", BSVfxTestData::LoadTuned(TEXT("loot_items"), Loot));
	const auto Look = [&C](const FString& Id, const TCHAR* Key) { return C.Items.Json.TextOr(FString(TEXT("look.")) + Id + TEXT(".") + Key, FString()); };
	const FVector At(400, 0, 0);
	const FLinearColor Grey(0.2f, 0.2f, 0.2f);
	// Les dix-huit mutations : deux gestes du même héros n'ont jamais la même forme
	const TArray<TArray<FString>> Heroes = {
		{TEXT("geste_faille_ouverte"), TEXT("geste_taille_croix"), TEXT("geste_lame_aimant"), TEXT("geste_lame_fendue"), TEXT("geste_contre_pied"), TEXT("geste_estoc_vide")},
		{TEXT("geste_marteau"), TEXT("geste_mur_roulant"), TEXT("geste_dette_de_fer"), TEXT("geste_epines"), TEXT("geste_harpon")},
		{TEXT("geste_soleil_froid"), TEXT("geste_nid"), TEXT("geste_sceau_jumeau"), TEXT("geste_sceau_prede"), TEXT("geste_trainee"), TEXT("geste_pas_de_cendre")},
		{TEXT("geste_deuxieme_passage"), TEXT("geste_point_mort"), TEXT("geste_couloir"), TEXT("geste_paradoxe"), TEXT("geste_temps_mort")}};
	for (const TArray<FString>& Kit : Heroes)
	{
		TArray<FString> Seen;
		for (const FString& Id : Kit)
		{
			const FString Style = Look(Id, TEXT("style"));
			BS_FALSE("une forme à soi", Style.IsEmpty() || Seen.Contains(Style));
			Seen.Add(Style);
		}
	}
	int32 Laid = 0;
	for (const TCHAR* const Id : {TEXT("geste_faille_ouverte"), TEXT("geste_soleil_froid"), TEXT("geste_nid"), TEXT("geste_sceau_jumeau"), TEXT("geste_pas_de_cendre"),
		TEXT("geste_deuxieme_passage"), TEXT("geste_paradoxe"), TEXT("geste_braise_canalisation")})
	{
		// L'objet posé tient exactement le temps que le geste met à partir : il ne ment pas sur le moment
		const FString G = FString(TEXT("gestes.")) + Id;
		const float Hold = static_cast<float>(C.Items.Json.NumberOr(FString(TEXT("look.")) + Id + TEXT(".hold_s"), 0.0));
		const double Delay = Loot.NumberOr(G + TEXT(".delay"), 0.0);
		const double Whole = Delay + (Loot.NumberOr(G + TEXT(".pulses"), 1.0) - 1.0) * Loot.NumberOr(G + TEXT(".interval"), 0.0);
		BS_NEAR("tenu jusqu'au bout", Hold, Whole, 0.06);
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BS_TRUE("objet connu", BSVfxRecipes::ItemLaid(S, C, Look(Id, TEXT("laid")), At, 260.f, Grey, Hold));
		BSVfxTestKit::Run(S, Hold * 0.6f);
		BS_TRUE("encore là avant de partir", S.GetSpikes().Num() > 0);
		BSVfxTestKit::Run(S, Hold * 0.4f + 0.3f);
		BS_EQ("parti après", S.GetSpikes().Num(), 0);
		++Laid;
	}
	BS_EQ("huit objets posés", Laid, 8);
	for (const TCHAR* const Form : {TEXT("hatch"), TEXT("spit"), TEXT("scatter"), TEXT("hammer"), TEXT("hooks"), TEXT("magnet"), TEXT("dial"), TEXT("standstill"), TEXT("shatter"), TEXT("again"), TEXT("pyre"), TEXT("bastion"), TEXT("lances")})
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BS_TRUE("zone connue, en foule aussi", BSVfxRecipes::ItemZone(S, C, Form, At, 280.f, Grey, 0.4f, 0.8f));
		BS_EQ("aucun cratère ni cercle au sol", S.GetCraters().Num(), 0);
	}
	for (const TCHAR* const Form : {TEXT("march"), TEXT("trail"), TEXT("stitch"), TEXT("feints"), TEXT("comet"), TEXT("rungs"), TEXT("brands")})
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BS_TRUE("trait connu, même sans longueur", BSVfxRecipes::ItemWay(S, C, Form, At, At, 100.f, Grey) && BSVfxRecipes::ItemWay(S, C, Form, At, FVector(0, 0, 90), 100.f, Grey));
	}
	BS_PASS;
}

BS_TEST(FBSGroundEarlyTest, "BestSlayer.Sol.Jour.LeDebutDeMonteeSeLitAuRadome")
{
	const FBSGroundStone Was = BSBrokenGround::Stone();
	FBSVfxConfig C;
	BSVfxTestKit::Config(C);
	const auto Glow = [](float Early, float Progress)
	{
		FBSGroundStone Stone;
		Stone.Early = Early;
		BSBrokenGround::UseStone(Stone);
		FBSGroundShape Disc;
		Disc.Along = Disc.Across = 200.f;
		FBSGroundLook L;
		L.Progress = Progress;
		FBSVfxMesh Light, Rock;
		Light.Stone = &Rock;
		BSBrokenGround::Build(Disc, L, BSBrokenGround::FFloor(), FVector(-300, 0, 330), 1.f, Light);
		float Sum = 0.f;
		for (const FLinearColor& V : Rock.Colors) { Sum += V.A; }
		return Sum;
	};
	const float Early = C.GroundStone(TEXT("radome")).Early;
	BS_TRUE("réglé dans les données", Early > 0.2f);
	BS_NEAR("les autres lieux ne changent pas", C.GroundStone(TEXT("cour_nuit")).Early, 0.f, 1e-6);
	BS_TRUE("départ nettement plus chaud", Glow(Early, 0.05f) > 1.4f * Glow(0.f, 0.05f));
	BS_NEAR("coup inchangé", Glow(Early, 1.f), Glow(0.f, 1.f), 0.02f * Glow(0.f, 1.f));
	BS_TRUE("la chaleur monte encore jusqu'au coup", Glow(Early, 1.f) > 1.15f * Glow(Early, 0.05f));
	BSBrokenGround::UseStone(Was);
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
	// Deux effets qui partent souvent ensemble n'ont pas la même silhouette
	const auto Style = [&C](const TCHAR* Id) { return C.Items.Json.TextOr(FString(TEXT("look.")) + Id + TEXT(".style"), FString()); };
	BS_FALSE("garde et rempart", Style(TEXT("guard_shock")) == Style(TEXT("bulwark_pulse")));
	BS_FALSE("mort et coup de grâce", Style(TEXT("kill_burst")) == Style(TEXT("finisher_blast")));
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
	BS_EQ("mort de masse : deux explosions entières au plus", Full, 1);
	BS_EQ("six dessinées au plus", Shown, 5);
	BS_NEAR("tout redevient entier ensuite", Gate.Ask(Death, 2.0).Density, 1.0, 1e-6);
	// En pleine foule, les états du héros passent toujours ; un soin répété à chaque coup ne s'empile pas
	for (int32 I = 1; I <= 20; ++I)
	{
		Death.From = FVector(3.0 * I, 0.0, 0.0);
		Gate.Ask(Death, 5.0);
	}
	for (const EBSItemCue State : {EBSItemCue::Broken, EBSItemCue::Pulse, EBSItemCue::Ready})
	{
		FBSItemCue Vital;
		Vital.Effect = TEXT("skill_ward");
		Vital.Shape = State;
		BS_NEAR("état du héros entier", Gate.Ask(Vital, 5.0).Density, 1.0, 1e-6);
		BS_NEAR("sa répétition immédiate : rien de plus", Gate.Ask(Vital, 5.05).Density, 0.0, 1e-6);
	}
	FBSItemCue Breath;
	Breath.Effect = TEXT("last_breath");
	Breath.Radius = 6.f;
	BS_NEAR("second souffle entier", Gate.Ask(Breath, 5.0).Density, 1.0, 1e-6);
	// Trois zones de 5 m couvrent déjà l'arène : la surface cumulée allège, même sous le plafond de nombre
	FBSItemCueGate Wide;
	FBSItemCue Big = Death;
	Big.Radius = 5.f;
	Big.From = FVector(0.0, 0.0, 0.0);
	BS_NEAR("première grande zone entière", Wide.Ask(Big, 1.0).Density, 1.0, 1e-6);
	Big.From = FVector(8.0, 0.0, 0.0);
	BS_TRUE("deuxième allégée", Wide.Ask(Big, 1.0).Density < 0.5f);
	Death.From = FVector(0.0, 0.0, 0.0);
	Death.Shape = EBSItemCue::Line;
	BS_NEAR("un trait juste après une explosion est montré", Gate.Ask(Death, 5.5).Density, 1.0, 1e-6);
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
	for (const FBSVfxSheet* Sheet : {&C.Fantassin, &C.Severe, &C.Demain9, &C.Breche, &C.Petard, &C.OrbSheet, &C.TankSlam, &C.RamStart, &C.WallCrash, &C.Items, &C.DemainHeld, &C.BrecheMoves})
	{
		BS_EQ("Aucune clé absente des données", Sheet->Missing.Num(), 0);
#ifdef BS_CLOUD_TESTS
		for (const FString& K : Sheet->Missing) { std::printf("    clé absente : %s\n", std::string(*K).c_str()); }
#endif
	}
	BS_PASS;
}

BS_TEST(FBSVfxCorpseTest, "BestSlayer.Vfx.Boss.CorpseDustThenGold")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim Weak = BSVfxTestKit::Sim(C);
	BSVfxRecipes::CorpseFall(Weak, C, BSVfxTestKit::Zero, 0.4f, 2.f, false);
	const int32 Puffs = Weak.Count(EBSVfxPart::Dust);
	BS_TRUE("Chaque choc lève de la poussière et des éclats", Puffs >= 8 && Weak.Count(EBSVfxPart::Chunk) >= 10);
	FBSVfxSim Last = BSVfxTestKit::Sim(C);
	BSVfxRecipes::CorpseFall(Last, C, BSVfxTestKit::Zero, 0.f, 2.f, true);
	BS_TRUE("Le dernier lance la vague", Last.Count(EBSVfxPart::Dust) > 3 * Puffs);
	BS_EQ("Aucune onde de danger", Last.GetWaves().Num(), 0);
	BS_EQ("Aucune marque au sol", Last.GetCraters().Num(), 0);
	BS_EQ("La poussière n'a pas de lumière", Last.GetLights().Num(), 0);
	BSVfxTestKit::Run(Last, 3.f);
	BS_TRUE("Tout retombe", Last.IsEmpty());
	FBSVfxSim Gold = BSVfxTestKit::Sim(C);
	BSVfxRecipes::CorpseReward(Gold, C, BSVfxTestKit::Zero, 2.f);
	BS_TRUE("Gerbe dorée", Gold.Count(EBSVfxPart::Ember) >= 15 && Gold.Count(EBSVfxPart::Flare) == 1);
	BS_TRUE("De l'or, pas du feu", C.Corpse.Reward.G > 0.5f && C.Corpse.Reward.R > C.Corpse.Reward.G);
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
	BS_TRUE("Main levée, à gauche, devant", Hand.Z > 180.0 && Hand.Y < 0.0 && Hand.X > 100.0);
	// Caméra de jeu : 1,10 m à droite du héros. Il reste plus de 25 cm entre l'éventail plein et la ligne de visée
	FBSVfxSim Open = BSVfxTestKit::Sim(C);
	SevereChargeHold(Open, C, SevereChargeHand(C, BSVfxTestKit::Zero, FVector(1, 0, 0)), FVector(1, 0, 0), 1.f, 5, 0.08f, 0.1f);
	FBSVfxMesh OpenGlow, OpenDust, OpenSolid;
	Open.Build(FVector(-384, 110, 228), OpenGlow, OpenDust, OpenSolid);
	double Rightmost = -1.0e9;
	for (const FVector& V : OpenGlow.Vertices) { Rightmost = FMath::Max(Rightmost, V.Y); }
	BS_TRUE("Viseur dégagé", Rightmost < 85.0);
	// Départ : l'éclat sort de la main, puis suit exactement sa trajectoire
	const FVector From(60, 0, 120);
	BS_TRUE("Départ de la main", (SevereFanPath(C, From, From, Hand) - Hand).Size() < 0.01);
	const FVector Far = From + FVector(1, 0, 0) * (C.SevereCharge.N(TEXT("launch_join")) * 100.0 + 1.0);
	BS_TRUE("Trajectoire rejointe", (SevereFanPath(C, Far, From, Hand) - Far).Size() < 0.01);
	const FVector Near = From + FVector(1, 0, 0) * 100.0;
	BS_TRUE("Cible à 1 m du départ : l'éclat montré passe par elle", (SevereFanPath(C, Near, From, Hand) - Near).Size() < 40.0);
	// Fin de partie : zone annoncée et front de la Couronne s'éteignent, même ce qui n'était pas encore sorti
	FBSVfxSim Ended = BSVfxTestKit::Sim(C);
	SevereOmen(Ended, C, BSVfxTestKit::Zero, 300.f, 1.f);
	SevereWave(Ended, C, BSVfxTestKit::Zero, FVector(1, 0, 0), 1000.f, 45.f, 0.4f, false);
	Ended.Step(0.05f);
	Ended.EndOmen(SevereOmenMark);
	Ended.EndOmen(SevereWaveMark);
	for (int32 I = 0; I < 10; ++I) { Ended.Step(1.f / 60.f); }
	BS_EQ("Plus aucune flamme annoncée", Ended.GetTongues().Num(), 0);
	// Ultime annulé : la couronne s'éteint
	FBSVfxSim Crown = BSVfxTestKit::Sim(C);
	SevereCrown(Crown, C, BSVfxTestKit::Zero, FVector(1, 0, 0), 0.7f);
	Crown.Step(0.1f);
	BS_TRUE("Couronne allumée", Crown.GetTongues().Num() > 0);
	Crown.EndOmen(SevereCrownMark);
	for (int32 I = 0; I < 10; ++I) { Crown.Step(1.f / 60.f); }
	BS_EQ("Couronne éteinte", Crown.GetTongues().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSVfxMeltColorTest, "BestSlayer.Vfx.Boss.MeltStaysOrange")
{
	// La Fonte et le four sont du feu : orange comme leur annonce. Griffes et pilon sont des chocs : rouges
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const auto Ember = [&](const TCHAR* Boss, const TCHAR* Feel) { return BSVfxRecipes::MakeWave(C, C.SignatureFor(Boss, Feel), 1, BSVfxTestKit::Zero, 300.f, 1600.f, 1.3f, 120.f, 54.f).Look.Ember; };
	const auto Fire = [](const FLinearColor& Hue) { return Hue.R > 0.7f && Hue.G > Hue.R * 0.1f && Hue.B < Hue.G; };
	BS_TRUE("Ondes de la Fonte : orange", Fire(Ember(TEXT("grand_recycleur"), TEXT("meltdown_wave"))));
	BS_TRUE("Four du Contremaître : orange", Fire(Ember(TEXT("contremaitre"), TEXT("furnace"))));
	BS_TRUE("Griffes : rouges", !Fire(Ember(TEXT("grand_recycleur"), TEXT("claws"))));
	BS_TRUE("Pilon : rouge", !Fire(Ember(TEXT("contremaitre"), TEXT("pilon_stomp"))));
	BS_PASS;
}

BS_TEST(FBSVfxBossRingTest, "BestSlayer.Vfx.Boss.CouronneVideAuCentre")
{
	// Purge, 2e temps : la bande de 4,2 à 7,4 m frappe, le centre est l'abri. Rien n'y naît, tout le tour se lit
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const auto Look = [&C](bool bRing, float& Nearest, float& Farthest, int32& Quarters)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		if (bRing) { BSVfxRecipes::BossRing(S, C, C.SignatureOf(TEXT("contremaitre")), BSVfxTestKit::Zero, 420.f, 740.f); }
		else { BSVfxRecipes::BossDisc(S, C, C.SignatureOf(TEXT("contremaitre")), BSVfxTestKit::Zero, 740.f, false); }
		S.BeginFrame();
		S.Step(1.f / 60.f);
		Nearest = 1.0e6f;
		Farthest = 0.f;
		bool Seen[4] = {};
		FBSVfxMesh Meshes[3];
		S.Build(FVector(0.0, 0.0, 2000.0), Meshes[0], Meshes[1], Meshes[2]);
		for (const FBSVfxMesh& M : Meshes)
		{
			for (const FVector& V : M.Vertices)
			{
				const float Far = static_cast<float>(FVector(V.X, V.Y, 0.0).Size());
				Nearest = FMath::Min(Nearest, Far);
				Farthest = FMath::Max(Farthest, Far);
				Seen[(V.X > 0.0 ? 1 : 0) + (V.Y > 0.0 ? 2 : 0)] = true;
			}
		}
		for (const FBSVfxLight& L : S.GetLights()) { Nearest = FMath::Min(Nearest, static_cast<float>(FVector(L.At.X, L.At.Y, 0.0).Size())); }
		Quarters = Seen[0] + Seen[1] + Seen[2] + Seen[3];
	};
	float Near = 0.f, Far = 0.f, DiscNear = 0.f, DiscFar = 0.f;
	int32 Quarters = 0, Unused = 0;
	Look(true, Near, Far, Quarters);
	Look(false, DiscNear, DiscFar, Unused);
#ifdef BS_CLOUD_TESTS
	std::printf("  effets les plus proches du centre : disque %.0f cm, couronne %.0f cm (bord intérieur 420)\n", DiscNear, Near);
#endif
	BS_TRUE("le disque, lui, éclate au centre", DiscNear < 200.f);
	BS_TRUE("rien dans l'abri", Near > 420.f - 25.f);
	BS_TRUE("jusqu'au bord dehors", Far > 640.f);
	BS_EQ("tout autour", Quarters, 4);
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
BS_TEST(FBSVfxRiposteSoundTest, "BestSlayer.Vfx.Boss.ChaqueRiposteASonSon")
{
	FBSVfxSources S;
	TArray<FString> Errors;
	FBSVfxConfig C;
	BSVfxTestData::LoadAll(S);
	FBSFlatJson Tuned;
	BS_TRUE("réglages Unreal lus", BSVfxTestData::LoadTuned(TEXT("feedback"), Tuned));
	S.Feedback = Tuned;
	BS_TRUE("Réglages", C.Load(S, Errors, nullptr, EBSColorblindMode::None));
	const FString Boss(TEXT("contremaitre"));
	const FString Pilon = C.SoundFor(Boss, FString(TEXT("pilon_stomp")));
	const TCHAR* Feels[] = {TEXT("purge"), TEXT("exhaust"), TEXT("gutters")};
	for (int32 i = 0; i < 3; ++i)
	{
		const FString Mine = C.SoundFor(Boss, FString(Feels[i]));
		BS_FALSE("ne sonne pas comme le pilon", Mine.IsEmpty() || Mine == Pilon);
		for (int32 j = 0; j < i; ++j) { BS_FALSE("ni comme une autre", Mine == C.SoundFor(Boss, FString(Feels[j]))); }
		BS_TRUE("les coups du même instant se taisent", C.SoundFor(Boss, FString(Feels[i]) + TEXT("_quiet")).IsEmpty());
	}
	BS_TRUE("une attaque sans son garde celui du boss", C.SoundFor(Boss, FString(TEXT("inconnue"))) == C.SignatureOf(Boss).Sound);
	BS_FALSE("Ferraille et Remontage diffèrent", C.SoundFor(FString(TEXT("grand_recycleur")), FString(TEXT("scrap"))) == C.SoundFor(FString(TEXT("grand_recycleur")), FString(TEXT("rebuild"))));
	BS_FALSE("Pustules et Glandes diffèrent", C.SoundFor(FString(TEXT("mere_crachat")), FString(TEXT("pustules"))) == C.SoundFor(FString(TEXT("mere_crachat")), FString(TEXT("glands"))));
	BS_PASS;
}
#endif

BS_TEST(FBSVfxFoeStonesTest, "BestSlayer.Vfx.Sim.FoeStonesStay")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const auto Foes = [](const FBSVfxSim& S)
	{
		int32 N = 0;
		for (const FBSVfxSpike& P : S.GetSpikes()) { N += P.bFoe ? 1 : 0; }
		return N;
	};
	// Le Tank frappe, une foudre est annoncée au sol, puis Brèche lâche son disque et sa Citadelle
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	BSVfxRecipes::TankSlam(S, C, FVector(450, 0, 0), FVector(-1, 0, 0), 300.f, 60.f);
	const int32 Tank = Foes(S);
	BS_TRUE("Le Tank lève ses pierres", Tank > 15);
	S.Step(0.05f);
	BSVfxRecipes::BrecheDisc(S, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 400.f, 0.3f, 1.f);
	BSVfxRecipes::BrecheCitadelRise(S, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 0.7f);
	BSVfxRecipes::BrecheWave(S, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 400.f, 0.3f, 1.f);
	BS_EQ("Aucune pierre du Tank évincée", Foes(S), Tank);
	BS_TRUE("Plafond tenu", S.GetSpikes().Num() <= C.Budget.Spikes);
	// Budget plein de pierres du héros : le coup ennemi passe quand même en entier
	FBSVfxSim Late = BSVfxTestKit::Sim(C);
	for (int32 I = 0; I < 3; ++I) { BSVfxRecipes::BrecheDisc(Late, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 400.f, 0.3f, 1.f); }
	BSVfxRecipes::TankSlam(Late, C, FVector(450, 0, 0), FVector(-1, 0, 0), 300.f, 60.f);
	BS_EQ("Le Tank passe devant le héros", Foes(Late), Tank);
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
	{
		FBSVfxSim Full = BSVfxTestKit::Sim(C);
		FBSVfxEmit Many;
		Many.Count = C.Budget.Particles;
		Full.Burst(C.Bursts.Debris, Many, FVector::ZeroVector, FVector(0, 0, 1), FLinearColor(1.f, 1.f, 1.f));
		FBSVfxEmit One;
		One.Count = 1;
		Full.Burst(C.Bursts.Flare, One, FVector::ZeroVector, FVector(0, 0, 1), FLinearColor(1.f, 1.f, 1.f));
		BS_EQ("Même plein, une touche montre son éclair", Full.Count(EBSVfxPart::Flare), 1);
		BS_EQ("Sans dépasser le plafond", Full.Count(EBSVfxPart::Chunk) + 1, C.Budget.Particles);
	}
	BS_TRUE("Plafond de langues", S.GetTongues().Num() <= C.Budget.Tongues);
	BS_TRUE("Plafond de lames", S.GetBlades().Num() <= C.Budget.Blades);
	BS_TRUE("Plafond de cratères", S.GetCraters().Num() <= C.Budget.Craters);
	S.Step(0.05f);
	FBSVfxMesh Glow, Dust, Solid;
	S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
	std::printf("  mesure : pire cas, %d + %d + %d sommets, %d ondes\n", Glow.Vertices.Num(), Dust.Vertices.Num(), Solid.Vertices.Num(), S.GetWaves().Num());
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
	FBSVfxMesh Glow, Dust, Solid, Stone;
	Glow.Stone = &Stone;
	FBSVfxSim Bare = BSVfxTestKit::Sim(C);
	FBSVfxWave W = BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), 7, BSVfxTestKit::Zero, 100.f, 1100.f, 1.f, 160.f, 50.f);
	W.DebrisPerS = W.DustPerS = W.SparksPerS = 0.f;
	Bare.StartWave(W);
	Bare.Step(0.5f);
	Bare.Build(FVector(-900, 0, 400), Glow, Dust, Solid);
	double Min = 1.0e9, Max = 0.0, Top = 0.0;
	for (const FVector& V : Stone.Vertices)
	{
		const double R = FMath::Sqrt(V.X * V.X + V.Y * V.Y);
		Min = FMath::Min(Min, R);
		Max = FMath::Max(Max, R);
		Top = FMath::Max(Top, V.Z);
	}
	const double Over = FBSVfxWave::SlabOverCm + 0.1; // une dalle entière au bord de la bande
	BS_TRUE("Des dalles se lèvent", Stone.Vertices.Num() > 0);
	BS_TRUE("Bord intérieur dans la bande", Min >= 520.0 - Over && Min < 545.0);
	BS_TRUE("Front dans la bande", Max <= 680.0 + Over && Max > 655.0);
	BS_TRUE("La crête reste sautable à l'œil", Top > 20.0 && Top < 110.0);
	// Effets réduits : la bande est la même, sans pan dressé ni front ardent
	const auto Hottest = [](const FBSVfxMesh& M) { float A = 0.f; for (const FLinearColor& Tone : M.Colors) { A = FMath::Max(A, Tone.A); } return A; };
	FBSVfxMesh CalmGlow, CalmDust, CalmSolid, CalmStone;
	CalmGlow.Stone = &CalmStone;
	BSBrokenGround::UseCalm(true);
	Bare.Build(FVector(-900, 0, 400), CalmGlow, CalmDust, CalmSolid);
	BSBrokenGround::UseCalm(false);
	double CalmTop = 0.0, CalmMin = 1.0e9, CalmMax = 0.0;
	for (const FVector& V : CalmStone.Vertices)
	{
		const double R = FMath::Sqrt(V.X * V.X + V.Y * V.Y);
		CalmTop = FMath::Max(CalmTop, V.Z);
		CalmMin = FMath::Min(CalmMin, R);
		CalmMax = FMath::Max(CalmMax, R);
	}
	BS_TRUE("Effets réduits : pans plus bas, lueur plus douce", CalmTop < 0.75 * Top && CalmTop > 15.0 && Hottest(CalmStone) < 0.75f * Hottest(Stone));
	BS_TRUE("Effets réduits : la bande qui touche ne change pas", FMath::Abs(CalmMin - Min) < 8.0 && FMath::Abs(CalmMax - Max) < 8.0);
	S.EndWave(7);
	BSVfxTestKit::Run(S, 4.f);
	BS_TRUE("L'onde retombe", S.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSVfxWaveHoleTest, "BestSlayer.Vfx.Wave.NoFalseGap")
{
	// V40 : tout l'anneau blesse, donc aucun passage de plus de 80 cm entre deux pierres de la bande, et rien de plus haut que la règle
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	float Widest = 0.f, Top = 0.f;
	for (int32 Id = 1; Id <= 12; ++Id)
	{
		for (int32 Shot = 2; Shot <= 9; ++Shot)
		{
			FBSVfxSim S = BSVfxTestKit::Sim(C);
			FBSVfxWave W = BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), Id, BSVfxTestKit::Zero, 100.f, 1300.f, 1.f, 110.f, 45.f);
			W.DebrisPerS = W.DustPerS = W.SparksPerS = 0.f;
			S.StartWave(W);
			S.Step(0.1f * static_cast<float>(Shot));
			const float R = S.GetWaves()[0].Radius();
			FBSVfxMesh Glow, Dust, Solid, Stone;
			Glow.Stone = &Stone;
			S.Build(FVector(-900, 0, 400), Glow, Dust, Solid);
			// Tour découpé en cases d'un quart de degré, cochées par l'arc que couvre chaque triangle de la bande
			constexpr int32 Cells = 1440;
			TArray<uint8> Full;
			for (int32 I = 0; I < Cells; ++I) { Full.Add(0); }
			for (int32 I = 0; I + 2 < Stone.Triangles.Num(); I += 3)
			{
				float From = 0.f, Lo = 0.f, Hi = 0.f, High = 0.f;
				bool bFront = false;
				for (int32 K = 0; K < 3; ++K)
				{
					const FVector& V = Stone.Vertices[Stone.Triangles[I + K]];
					const float A = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(V.Y), static_cast<float>(V.X)));
					bFront = bFront || FMath::Abs(FMath::Sqrt(V.X * V.X + V.Y * V.Y) - R) < 55.0;
					High = FMath::Max(High, static_cast<float>(V.Z));
					if (K == 0) { From = A; }
					const float Off = BSVfxMath::Wrap(A - From + 180.f, 360.f) - 180.f;
					Lo = FMath::Min(Lo, Off);
					Hi = FMath::Max(Hi, Off);
				}
				Top = FMath::Max(Top, High);
				if (!bFront || High < 8.f) { continue; } // moins de 8 cm : invisible de la caméra de jeu
				for (int32 Cell = FMath::FloorToInt((From + Lo) * 4.f); Cell <= FMath::FloorToInt((From + Hi) * 4.f); ++Cell) { Full[((Cell % Cells) + Cells) % Cells] = 1; }
			}
			int32 Run = 0, Worst = 0;
			for (int32 I = 0; I < Cells * 2; ++I)
			{
				Run = Full[I % Cells] != 0 ? 0 : Run + 1;
				Worst = FMath::Max(Worst, Run);
			}
			Widest = FMath::Max(Widest, 2.f * PI * R * static_cast<float>(FMath::Min(Worst, Cells)) / static_cast<float>(Cells));
		}
	}
	BS_TRUE("Aucun trou de plus de 80 cm", Widest < 80.f);
	BS_TRUE("Aucune pierre plus haute qu'avant", Top < 45.f * 1.35f * 1.2f + 1.f);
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
	// La nappe couvre toute la largeur qui brûle : personne ne prend feu sur un sol qui paraît propre (V47)
	FBSVfxMesh MeltGlow, MeltDust, MeltSolid;
	S.Build(FVector(500, -600, 300), MeltGlow, MeltDust, MeltSolid);
	for (int32 I = 1; I < 8; ++I)
	{
		const double X = 200.0 + 100.0 * I;
		double Left = 0.0, Right = 0.0;
		for (const FVector& V : MeltGlow.Vertices)
		{
			if (FMath::Abs(V.X - X) < 40.0 && V.Z < 20.0)
			{
				Left = FMath::Min(Left, V.Y);
				Right = FMath::Max(Right, V.Y);
			}
		}
		BS_TRUE("La coulée se voit jusqu'au bord", Left <= -98.0 && Right >= 98.0);
	}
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
	BS_EQ("L'onde de Brèche est en pierre : aucune nappe ni croissant", B.GetBlades().Num(), 0);
	double Reach = 0.0, Behind = 1.0;
	for (const FBSVfxSpike& X : B.GetSpikes())
	{
		Reach = FMath::Max(Reach, X.Base.Size());
		Behind = FMath::Min(Behind, FVector::DotProduct(X.Base.GetSafeNormal(), BSVfxTestKit::Fwd));
	}
	BS_TRUE("Son front va jusqu'au rayon qui touche, sans le dépasser", Reach > 440.0 && Reach <= 500.0);
	BS_TRUE("Jamais un anneau fermé", Behind > -0.87);
	FBSVfxSim Cut = BSVfxTestKit::Sim(C);
	BSVfxRecipes::BossSector(Cut, C, C.SignatureOf(TEXT("contremaitre")), BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 500.f, 100.f);
	int32 Edge[2] = {0, 0};
	for (const FBSVfxSpike& X : Cut.GetSpikes())
	{
		const double A = FMath::RadiansToDegrees(FMath::Atan2(X.Base.Y, X.Base.X));
		BS_TRUE("Le secteur d'un boss ne déborde pas de son angle", FMath::Abs(A) <= 53.0 && X.Base.Size() <= 500.0);
		if (FMath::Abs(A) > 40.0) { ++Edge[A > 0.0 ? 1 : 0]; }
	}
	BS_TRUE("Deux arêtes continues", Edge[0] >= 8 && Edge[1] >= 8);
	BS_PASS;
}

BS_TEST(FBSVfxStonesInsideTest, "BestSlayer.Vfx.Zone.StonesStayInside")
{
	// V65 : pointe comprise, aucune pierre debout à plus de 15 cm de la forme qui frappe
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	constexpr float MaxCm = 15.f;
	const FVector Zero = BSVfxTestKit::Zero, Fwd = BSVfxTestKit::Fwd;
	// Deuxième mesure : jusqu'où vont les pierres, pour que la limite ne vide pas le bord
	const auto Worst = [&](FBSVfxSim& S, float Reach, float Half, float& Far)
	{
		float Out = 0.f;
		for (int32 I = 0; I < 30; ++I)
		{
			S.Step(1.f / 30.f);
			FBSVfxSim Stones = BSVfxTestKit::Sim(C);
			for (const FBSVfxSpike& K : S.GetSpikes())
			{
				if (K.bSolid && K.Age >= 0.f) { FBSVfxSpike One = K; One.DelayS = -K.Age; Stones.Add(One); }
			}
			FBSVfxMesh Glow, Dust, Solid;
			Stones.Build(FVector(-300, 0, 300), Glow, Dust, Solid);
			for (const FVector& V : Solid.Vertices)
			{
				if (V.Z < 2.0) { continue; } // sous le sol : invisible
				Out = FMath::Max(Out, BSVfxMath::ConeGap(Zero, Fwd, Reach, Half, V));
				Far = FMath::Max(Far, static_cast<float>(FVector(V.X, V.Y, 0).Size()));
			}
		}
		return Out;
	};
	for (const float Reach : {250.f, 400.f, 550.f})
	{
		float Far = 0.f;
		FBSVfxSim Tank = BSVfxTestKit::Sim(C);
		BSVfxRecipes::TankSlam(Tank, C, Zero, Fwd, Reach, 50.f);
		BS_TRUE("Coup du Tank dans son cône", Worst(Tank, Reach, 50.f, Far) <= MaxCm);
		BS_TRUE("Coup du Tank jusqu'au bout", Far > Reach * 0.93f);
		Far = 0.f;
		FBSVfxSim Wave = BSVfxTestKit::Sim(C);
		BSVfxRecipes::BrecheWave(Wave, C, Zero, Fwd, Reach, 0.35f, 1.f);
		BS_TRUE("Onde de Brèche dans son rayon", Worst(Wave, Reach, 180.f, Far) <= MaxCm);
		BS_TRUE("Onde de Brèche jusqu'au bord", Far > Reach * 0.93f);
		Far = 0.f;
		FBSVfxSim Ult = BSVfxTestKit::Sim(C);
		BSVfxRecipes::DemainUltimate(Ult, C, Zero, Reach);
		BS_TRUE("Ultime de Demain-9 dans son rayon", Worst(Ult, Reach, 180.f, Far) <= MaxCm);
		BS_TRUE("Ultime de Demain-9 jusqu'au bord", Far > Reach * 0.93f);
	}
	BS_PASS;
}

BS_TEST(FBSVfxFarStonesTest, "BestSlayer.Vfx.Sim.FarStonesAreLight")
{
	// V63 : de loin, mêmes pierres et même hauteur, mais presque deux fois moins de triangles
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const FVector NearEye(-100, 0, 100), FarEye(-6000, 0, 1500);
	// Mêmes pierres, nées sous un œil donné puis regardées depuis un autre
	const auto Look = [&](const FVector& Born, const FVector& Eye, double& Top)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		S.bShowBacks = true;
		FBSVfxMesh Glow, Dust, Solid;
		S.Build(Born, Glow, Dust, Solid);
		BSVfxRecipes::BrecheWave(S, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 500.f, 0.35f, 1.f);
		S.Step(0.3f);
		S.Build(Eye, Glow, Dust, Solid);
		Top = 0.0;
		for (const FVector& V : Solid.Vertices) { Top = FMath::Max(Top, V.Z); }
		return Solid.Triangles.Num() / 3;
	};
	double NearTop = 0.0, FarTop = 0.0, Same = 0.0;
	const int32 Near = Look(NearEye, NearEye, NearTop), Far = Look(FarEye, FarEye, FarTop);
	BS_TRUE("Des pierres à mesurer", Near > 300);
	BS_TRUE("Allégées au loin", static_cast<float>(Far) < static_cast<float>(Near) * 0.72f);
	BS_NEAR("Même hauteur", static_cast<float>(FarTop), static_cast<float>(NearTop), 0.5f);
	// V71 : la caméra qui avance ou recule ne change jamais une pierre déjà née
	BS_EQ("Née près, vue de loin : inchangée", Look(NearEye, FarEye, Same), Near);
	BS_EQ("Née loin, vue de près : inchangée", Look(FarEye, NearEye, Same), Far);
	// Une onde en plein élan reste dans le budget de pierre d'une image
	FBSVfxSim Wave = BSVfxTestKit::Sim(C);
	Wave.StartWave(BSVfxRecipes::MakeWave(C, C.SignatureOf(TEXT("contremaitre")), 7, BSVfxTestKit::Zero, 100.f, 1800.f, 1.f, 160.f, 50.f));
	Wave.Step(0.95f);
	FBSVfxMesh Glow, Dust, Solid, Stone;
	Glow.Stone = &Stone;
	Wave.Build(FVector(-600, 0, 400), Glow, Dust, Solid);
	std::printf("  mesure : onde de 17 m, %d sommets\n", Stone.Vertices.Num());
	BS_TRUE("Onde de boss : sous 32 000 sommets", Stone.Vertices.Num() > 2000 && Stone.Vertices.Num() < 32000);
	BS_PASS;
}

BS_TEST(FBSVfxFoeBlowTest, "BestSlayer.Vfx.Sim.FoeBlowStaysOnTop")
{
	// V69 : autour du coup du Tank, la lumière du héros baisse ; la sienne ne bouge pas ; une demi-seconde après, tout revient
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	BSVfxRecipes::TankSlam(S, C, BSVfxTestKit::Zero, BSVfxTestKit::Fwd, 260.f, 40.f);
	S.Step(0.1f);
	BS_EQ("Le coup est noté", S.GetFoeBlows().Num(), 1);
	BS_NEAR("Au cœur du coup", FBSVfxFoeBlow::Left(S.GetFoeBlows(), FVector(130, 0, 100)), 0.2f, 0.01f);
	BS_NEAR("Loin du coup", FBSVfxFoeBlow::Left(S.GetFoeBlows(), FVector(900, 0, 100)), 1.f, 0.001f);
	int32 Foes = 0;
	for (const FBSVfxSpear& One : S.GetSpears()) { Foes += One.bFoe ? 1 : 0; }
	BS_EQ("Les traits du Tank sont marqués", Foes, S.GetSpears().Num());
	S.Step(0.6f);
	BS_EQ("Passé", S.GetFoeBlows().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSVfxSignalTest, "BestSlayer.Vfx.Sim.SignalsAndFoesKeepTheirForce")
{
	// V75 et V74 : sous le coup du Tank, une flamme de signal ou d'ennemi garde toute sa lumière, celle d'un allié baisse
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim Main = BSVfxTestKit::Sim(C);
	Main.NoteFoeBlow(BSVfxTestKit::Zero, 200.f);
	Main.Step(0.1f);
	enum class EMark : uint8 { Hero, Signal, Foe };
	const auto Light = [&](EMark Mark, bool bBlow)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSVfxTongue T;
		T.Ramp = C.SevereRamp;
		FBSVfxBlade B;
		B.Center = FVector(0, 0, 100);
		B.Ramp = C.SevereRamp;
		const auto Put = [&] { S.Add(T); S.Hold(B); };
		if (Mark == EMark::Signal) { const FBSVfxSignal Signal(S); Put(); }
		else if (Mark == EMark::Foe) { const FBSVfxFoeStones Foe(S); Put(); }
		else { Put(); }
		S.Step(0.1f);
		if (bBlow) { S.FollowFoeBlows(Main.GetFoeBlows()); } // le chemin d'un allié en coop
		FBSVfxMesh Glow, Dust, Solid;
		S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
		float Sum = 0.f;
		for (const FLinearColor& One : Glow.Colors) { Sum += One.A; }
		return Sum;
	};
	const float Full = Light(EMark::Hero, false);
	BS_TRUE("De la lumière à mesurer", Full > 1.f);
	BS_NEAR("Allié : 20 %", Light(EMark::Hero, true) / Full, 0.2f, 0.03f);
	BS_NEAR("Signal : entier", Light(EMark::Signal, true) / Light(EMark::Signal, false), 1.f, 0.001f);
	BS_NEAR("Ennemi : entier", Light(EMark::Foe, true) / Light(EMark::Foe, false), 1.f, 0.001f);
	BS_PASS;
}

BS_TEST(FBSVfxShareTest, "BestSlayer.Vfx.Sim.CloseHitsShareLight")
{
	FBSVfxShare One;
	BS_NEAR("Un coup seul est entier", One.Take(BSVfxTestKit::Zero), 1.f, 1e-5f);
	float Last = 1.f, Sum = 1.f;
	for (int32 I = 0; I < 9; ++I)
	{
		const float Next = One.Take(FVector(12.0 * I, 0, 0));
		BS_TRUE("Jamais plus fort que le précédent", Next <= Last);
		Last = Next;
		Sum += Next;
	}
	BS_TRUE("Dix coups ensemble : moins de quatre fois un seul", Sum < 4.f);
	BS_NEAR("Ailleurs, un coup reste entier", One.Take(FVector(900, 0, 0)), 1.f, 1e-5f);
	One.Step(0.2f);
	BS_NEAR("Plus tard aussi", One.Take(BSVfxTestKit::Zero), 1.f, 1e-5f);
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

BS_TEST(FBSVfxDemainHeldTest, "BestSlayer.Vfx.Demain.HeldEffects")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	constexpr float Dt = 1.f / 60.f;
	const auto Tick = [&](FBSVfxSim& S, FBSDemainFx& D, const FBSDemainFxFrame& F)
	{
		S.BeginFrame();
		D.Step(S, C, F, Dt);
		S.Step(Dt);
	};

	// Dash : lances et traîne dès la première image ; la traîne suit puis s'efface
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.Dash(S, C, FVector::ZeroVector, BSVfxTestKit::Fwd);
		BS_EQ("Lances du départ", S.GetSpears().Num(), C.Demain9.I(TEXT("aaa.step.lances")));
		FBSDemainFxFrame F;
		F.bDashing = true;
		for (int32 I = 1; I <= 10; ++I)
		{
			F.Feet = FVector(50.0 * I, 0, 0);
			Tick(S, D, F);
		}
		BS_EQ("Une traîne et deux filets", S.GetTrails().Num(), 3);
		BS_TRUE("Elle va jusqu'à l'héroïne", S.GetTrails()[0].Points.Last().At.X > 499.0);
		BS_TRUE("Elle garde plus de 3 m", S.GetTrails()[0].Points.Last().At.X - S.GetTrails()[0].Points[0].At.X > 300.0);
		F.bDashing = false;
		for (int32 I = 0; I < 90; ++I) { Tick(S, D, F); }
		BS_TRUE("Plus rien après le dash", S.IsEmpty());
	}

	// Dash le long d'un mur : aucune lance dans la pierre
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.Dash(S, C, FVector::ZeroVector, BSVfxTestKit::Fwd, 100000.f, 20.f, 400.f);
		for (const FBSVfxSpear& Each : S.GetSpears())
		{
			BS_TRUE("Le mur de droite serre les lances", Each.From.Y <= 20.0);
		}
	}

	// Ruée : visible dès la première image, elle s'arrête où l'héroïne s'arrête (gel, mur), la touche éclate sur la cible
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false);
		FBSDemainFxFrame F;
		F.bLunging = true;
		F.Feet = FVector(56, 0, 0);
		Tick(S, D, F);
		BS_TRUE("La lance part avec le coup", S.GetHeldSpears().Num() > 0);
		const float First = S.GetHeldSpears()[0].LengthCm;
		F.Feet = FVector(280, 0, 0);
		Tick(S, D, F);
		const float Long = S.GetHeldSpears()[0].LengthCm;
		BS_TRUE("Elle s'étire avec la ruée", Long - First > 200.f);
		const FVector Tip = S.GetHeldSpears()[0].From + S.GetHeldSpears()[0].Dir * static_cast<double>(Long);
		BS_TRUE("La pointe finit dans l'axe du coup", FMath::Abs(Tip.Y) < 30.0);
		BS_NEAR("Devant le corps, à portée du pied", Tip.X, 410.0, 0.5);
		BS_NEAR("À hauteur du pied tendu", Tip.Z, 100.0, 0.5);
		Tick(S, D, F);
		BS_NEAR("Elle attend pendant le gel", S.GetHeldSpears()[0].LengthCm, Long, 0.5f);
		BS_EQ("Rien n'annonce l'arrivée en route", S.Count(EBSVfxPart::Shard), 0);
		FBSDemainTarget Foe;
		Foe.Feet = FVector(380, 0, 0);
		const FVector Behind(-110, 110, 228);
		D.LungeHit(S, C, F.Feet, BSVfxTestKit::Fwd, Foe, Behind, 90.f, false);
		BS_EQ("L'étoile éclate au contact, en pleine ruée", S.Count(EBSVfxPart::Flare), 1);
		BS_EQ("Une seule lumière", S.GetLights().Num(), 1);
		Foe.Feet = FVector(380, 80, 0);
		D.LungeHit(S, C, F.Feet, BSVfxTestKit::Fwd, Foe, Behind, 90.f, false);
		BS_EQ("La suivante a sa touche", S.Count(EBSVfxPart::Flare), 2);
		BS_EQ("Sans seconde lumière", S.GetLights().Num(), 1);
		const int32 Shards = S.Count(EBSVfxPart::Shard);
		D.LungeEnd(S, C, F.Feet);
		BS_EQ("L'arrivée n'ajoute rien", S.Count(EBSVfxPart::Shard), Shards);
		F.bLunging = false;
		Tick(S, D, F);
		BS_EQ("La lance n'est plus tenue", S.GetHeldSpears().Num(), 0);
		BS_TRUE("Elle se dissout", S.GetSpears().Num() > 0);
	}

	// La touche reste près de la pointe, sur le corps, quelle que soit sa taille, et l'héroïne ne la cache pas de dos
	for (const FVector& Size : {FVector(32, 180, 0), FVector(45, 120, 0), FVector(90, 340, 0), FVector(190, 780, 0)})
	{
		for (const double Off : {-60.0, 0.0, 60.0})
		{
			FBSVfxSim S = BSVfxTestKit::Sim(C);
			FBSDemainFx D;
			D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false);
			FBSDemainFxFrame F;
			F.bLunging = true;
			F.Feet = FVector(300, 0, 0);
			F.Camera = FVector(-84, 110, 228);
			Tick(S, D, F);
			FBSDemainTarget Foe;
			Foe.RadiusCm = static_cast<float>(Size.X);
			Foe.HeightCm = static_cast<float>(Size.Y);
			const double Reach = 85.0 + Size.X; // distance du premier contact, un peu de biais
			Foe.Feet = FVector(300.0 + FMath::Sqrt(Reach * Reach - Off * Off), Off, 0);
			const FVector At = D.Contact(C, F.Feet, Foe, F.Camera);
			BS_NEAR("À hauteur du pied", At.Z, 100.0, 9.0);
			BS_TRUE("Sur la peau du corps", FMath::Abs(FVector(At.X - Foe.Feet.X, At.Y - Foe.Feet.Y, 0.0).Size() - Size.X) < 26.0);
			// La pointe se plante dans le corps : ce qu'on en voit est l'endroit où la lance maîtresse y entre
			const FBSVfxSpear& Master = S.GetHeldSpears()[0];
			const FVector Gap = At - Master.From;
			if (Off == 0.0)
			{
				BS_TRUE("Sur la lance, à moins de 40 cm", (Gap - Master.Dir * FVector::DotProduct(Gap, Master.Dir)).Size() < 40.0);
				BS_TRUE("Près de la pointe", Master.LengthCm - FVector::DotProduct(Gap, Master.Dir) < 80.0);
			}
			if (Off >= 0.0)
			{
				// Où la ligne de vue passe à hauteur de l'héroïne : à côté de son buste
				const double K = (F.Feet.X - F.Camera.X) / (At.X - F.Camera.X);
				BS_TRUE("Visible à côté d'elle", F.Camera.Y + (At.Y - F.Camera.Y) * K > 32.0);
			}
		}
	}

	// De profil, la lance passe derrière le corps : l'étoile reste du côté de l'œil, sur la face touchée
	{
		FBSDemainFx D;
		const FVector Side(0, -400, 170);
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false, 90.f, FBSDemainFx::PassLeft(FVector::ZeroVector, BSVfxTestKit::Fwd, Side, 90.f, 400.f, 400.f));
		FBSDemainTarget Foe;
		Foe.Feet = FVector(110, 0, 0);
		const FVector At = D.Contact(C, FVector::ZeroVector, Foe, Side);
		BS_TRUE("Du côté de l'œil", At.Y < 0.0);
		BS_TRUE("Sur la face touchée", At.X < Foe.Feet.X - 15.0);
	}

	// L'écho pose ses éclats sur la cible, même au milieu du trajet
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx().Echo(S, C, FVector::ZeroVector, FVector(500, 0, 0), 120.f);
		BS_EQ("Rien au bout du trajet", S.Count(EBSVfxPart::Shard), 0);
		FBSDemainFx::EchoHit(S, C, BSVfxTestKit::Fwd, FBSDemainTarget(), FVector(-400, 110, 228));
		BS_EQ("Des éclats sur elle", S.Count(EBSVfxPart::Shard), 9);
	}

	// Dans le vide : la lance se dissout, sans étoile, éclat ni lumière
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false);
		D.LungeEnd(S, C, FVector(500, 0, 0));
		BS_TRUE("Elle se dissout aussi", S.GetSpears().Num() > 0);
		BS_EQ("Aucun éclat", S.Count(EBSVfxPart::Shard), 0);
		BS_EQ("Aucune étoile", S.Count(EBSVfxPart::Flare), 0);
		BS_EQ("Aucune lumière", S.GetLights().Num(), 0);
	}

	// Les lances de bord disent la largeur frappée, et l'écho de l'Élan rejoue la même lance
	for (const float Radius : {90.f, 120.f})
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, true, Radius, true);
		D.LungeEnd(S, C, FVector(500, 0, 0));
		double Right = 0.0;
		double Left = 0.0;
		for (const FBSVfxSpear& Each : S.GetSpears())
		{
			Right = FMath::Max(Right, Each.From.Y + Each.WidthCm * 0.5);
			Left = FMath::Max(Left, Each.WidthCm * 0.5 - Each.From.Y);
		}
		BS_NEAR("Bord droit au rayon frappé", Right, static_cast<double>(Radius), 1.0);
		BS_NEAR("Bord gauche au rayon frappé", Left, static_cast<double>(Radius), 1.0);
		FBSVfxSim Past = BSVfxTestKit::Sim(C);
		D.Echo(Past, C, FVector::ZeroVector, FVector(500, 0, 0), Radius);
		BS_EQ("Autant de lances", Past.GetSpears().Num(), S.GetSpears().Num());
		for (int32 I = 0; I < Past.GetSpears().Num(); ++I)
		{
			BS_NEAR("Même départ", (Past.GetSpears()[I].From - S.GetSpears()[I].From).Size(), 0.0, 0.01);
			BS_TRUE("Plus pâle", Past.GetSpears()[I].Energy < S.GetSpears()[I].Energy);
		}
	}

	// Ruée coupée : elle se dissout sans point d'impact
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, true);
		FBSDemainFxFrame F;
		F.bLunging = true;
		F.Feet = FVector(100, 0, 0);
		Tick(S, D, F);
		F.bLunging = false;
		F.Feet = FVector(3000, 0, 0);
		Tick(S, D, F);
		BS_TRUE("Ruée close", !D.IsLunging());
		BS_EQ("Pas de point d'impact", S.Count(EBSVfxPart::Shard), 0);
		BS_TRUE("Jamais un trait jusqu'à la réapparition", S.GetSpears()[0].LengthCm < 400.f);
	}

	// Charge : une impulsion toutes les 12 images (hero_moves.gd), de plus en plus fournie
	{
		int32 Before = 0;
		for (const float Ratio : {-1.f, 0.4f, 1.f})
		{
			FBSVfxSim S = BSVfxTestKit::Sim(C);
			FBSDemainFx D;
			FBSDemainFxFrame F;
			F.bCharging = true;
			F.ChargeRatio = Ratio;
			int32 Births = 0;
			int32 Best = 0;
			int32 Had = 0;
			for (int32 I = 0; I < 60; ++I)
			{
				F.Feet = FVector(3.5 * I, 0, 0);
				S.BeginFrame();
				D.Step(S, C, F, Dt);
				const int32 Shards = S.Count(EBSVfxPart::Shard);
				Births += Shards > Had ? 1 : 0;
				Best = FMath::Max(Best, S.GetHeldSpears().Num());
				TArray<FBSVfxLight> Lamps;
				S.ZoneLights(Lamps);
				BS_EQ("Une seule lampe tenue", Lamps.Num(), 1);
				BS_NEAR("Elle suit le corps", Lamps[0].At.X, F.Feet.X, 0.01f);
				S.Step(Dt);
				Had = S.Count(EBSVfxPart::Shard);
			}
			BS_TRUE("Une impulsion toutes les 12 images", Births == 4 || Births == 5);
			BS_TRUE("La charge monte", Best > Before);
			Before = Best;
			F.bCharging = false;
			for (int32 I = 0; I < 60; ++I) { Tick(S, D, F); }
			BS_TRUE("Rien ne reste après la charge", S.IsEmpty());
		}
	}

	// Ancre : le temps restant se lit sur les éclats
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		S.SetAnchor(FBSDemainFx::AnchorKey, FVector::ZeroVector, C.DemainRamp.Body);
		FBSDemainFxFrame F;
		F.bAnchor = true;
		F.AnchorLeft = 0.4f;
		Tick(S, D, F);
		BS_NEAR("Temps restant suivi", S.GetAnchors()[0].Left, 0.4f, 0.001f);
		F.bAnchor = false;
		Tick(S, D, F);
		BS_EQ("Ancre disparue du kit : retirée", S.GetAnchors().Num(), 0);
		F.bAnchor = true;
		F.AnchorAt = FVector(300, 0, 0);
		Tick(S, D, F);
		BS_NEAR("Ancre reposée ou pose manquée : montrée au bon endroit", S.GetAnchors()[0].At.X, 300.0, 0.001f);
	}

	// Pas instantané : la traîne couvre tout le trajet, même si l'héroïne reste ensuite immobile
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.Leap(S, C, FVector::ZeroVector, FVector(900, 0, 0));
		FBSDemainFxFrame F;
		F.Feet = FVector(900, 0, 0);
		Tick(S, D, F);
		const TArray<FBSVfxTrail::FPoint>& Points = S.GetTrails()[0].Points;
		BS_TRUE("Traîne du départ à l'arrivée", Points[0].At.X < 1.0 && Points.Last().At.X > 899.0);
		BS_TRUE("Plus vieille au départ", Points[0].Age > Points.Last().Age);
	}

	// Cadence de l'écran : la même longueur de traîne à 60 et à 240 images par seconde
	{
		double Long[2] = {0.0, 0.0};
		for (int32 Case = 0; Case < 2; ++Case)
		{
			FBSVfxSim S = BSVfxTestKit::Sim(C);
			FBSDemainFx D;
			FBSDemainFxFrame F;
			F.bDashing = true;
			const int32 Frames = Case == 0 ? 10 : 40;
			for (int32 I = 1; I <= Frames; ++I)
			{
				F.Feet = FVector(500.0 * I / Frames, 0, 0);
				S.BeginFrame();
				D.Step(S, C, F, 1.f / 60.f * 10.f / Frames);
				S.Step(1.f / 60.f * 10.f / Frames);
			}
			const TArray<FBSVfxTrail::FPoint>& Points = S.GetTrails()[0].Points;
			Long[Case] = Points.Last().At.X - Points[0].At.X;
		}
		BS_NEAR("Traîne indépendante de la cadence", Long[1], Long[0], 60.f);
	}

	// Pente et mur : la lance suit le corps qui monte, et sa pointe s'arrête devant la pierre
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		FBSDemainFx D;
		D.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false, 90.f, false, 30.f, 30.f);
		FBSDemainFxFrame F;
		F.bLunging = true;
		F.Feet = FVector(400, 0, 180);
		F.ClearCm = 20.f;
		F.SideCm = 30.f;
		F.OtherCm = 30.f;
		Tick(S, D, F);
		const FBSVfxSpear& L = S.GetHeldSpears()[0];
		const FVector Tip = L.From + L.Dir * static_cast<double>(L.LengthCm);
		BS_NEAR("La pointe monte avec le corps", Tip.Z, 100.0 + 180.0 + 20.0 * D.Axis(F.Feet).Z, 1.f);
		BS_TRUE("Elle s'arrête devant le mur", Tip.X < 421.0);
		for (const FBSVfxSpear& Each : S.GetHeldSpears())
		{
			BS_TRUE("Aucune lance dans le mur de droite", Each.From.Y < 30.0);
		}
		const FVector Eye(-384, 110, 228);
		BS_TRUE("De dos : du côté de l'œil", !FBSDemainFx::PassLeft(FVector::ZeroVector, BSVfxTestKit::Fwd, Eye, 90.f, 400.f, 400.f));
		BS_TRUE("De profil : derrière le corps", FBSDemainFx::PassLeft(FVector::ZeroVector, FVector(0, 1, 0), Eye, 90.f, 400.f, 400.f) == (BSVfxMath::Yaw(FVector(0, 1, 0), 90.f).X < 0.0));
		BS_TRUE("Mur à droite : elle passe à gauche", FBSDemainFx::PassLeft(FVector::ZeroVector, BSVfxTestKit::Fwd, Eye, 90.f, 30.f, 400.f));
		BS_TRUE("Couloir : le côté le plus libre", FBSDemainFx::PassLeft(FVector::ZeroVector, BSVfxTestKit::Fwd, Eye, 90.f, 20.f, 30.f));
		FBSDemainFx Left;
		Left.LungeStart(FVector::ZeroVector, BSVfxTestKit::Fwd, false, 90.f, true);
		BS_TRUE("La lance passe à gauche", Left.Foot(C, FVector::ZeroVector).Y < 0.0);
	}
	BS_PASS;
}

BS_TEST(FBSVfxStruckColorTest, "BestSlayer.Vfx.Boss.PhysicalBlowsAreRed")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const auto Lamp = [&C](const TCHAR* Boss)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BSVfxRecipes::BossDisc(S, C, C.SignatureOf(Boss), BSVfxTestKit::Zero, 350.f, false);
		return S.GetLights().Num() > 0 ? S.GetLights()[0].Color : FLinearColor(0.f, 0.f, 0.f);
	};
	const FLinearColor Forge = Lamp(TEXT("contremaitre")), Rift = Lamp(TEXT("astrarique")), Bile = Lamp(TEXT("mere_crachat"));
	BS_TRUE("Masse du Contremaître : rouge, pas orange", Forge.R > 0.9f && Forge.G < 0.2f);
	BS_TRUE("La Faille reste violette", Rift.B > Rift.G && Rift.B > 0.5f);
	BS_TRUE("La bile reste verte", Bile.G > Bile.R && Bile.G > Bile.B);
	BS_PASS;
}

BS_TEST(FBSVfxBrecheMovesTest, "BestSlayer.Vfx.Recipes.BrecheLeapAndCharge")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim Leap = BSVfxTestKit::Sim(C);
	const FVector From(300, 200, 0);
	BSVfxRecipes::BrecheLeap(Leap, C, From, FVector(0, 1, 0));
	BS_EQ("Bond : aucune onde, ce n'est pas un coup", Leap.GetBlades().Num(), 0);
	BS_TRUE("L'appui casse le sol", Leap.GetSpikes().Num() >= 4);
	for (const FBSVfxSpike& X : Leap.GetSpikes())
	{
		BS_TRUE("Dalles derrière lui, près de l'appui", X.Base.Y < From.Y && (X.Base - From).Size() < 90.0);
	}
	BS_EQ("Sans lumière : ce n'est pas un coup", Leap.GetLights().Num(), 0);
	// Le vrai coup porté, à la même échelle (RempartHit, émis au sol)
	FBSVfxSim Blow = BSVfxTestKit::Sim(C);
	BSVfxRecipes::BrecheHit(Blow, C, From, FVector(0, 1, 0), false);
	BS_TRUE("Un coup porté lève la pierre, sans croissant", Blow.GetSpikes().Num() >= 4 && Blow.GetBlades().Num() == 0);
	BS_TRUE("Un coup porté éclaire", Blow.GetLights().Num() > 0);

	FBSVfxSim Edge = BSVfxTestKit::Sim(C);
	Edge.BeginFrame();
	const FVector Wall(42, 37, 131);
	BSVfxRecipes::BrecheChargeEdge(Edge, C, Wall, FVector(1, 0, 0), 1, 0.f, -1.f, 1.f);
	BS_EQ("Pas prête : les remparts restent éteints", Edge.GetHeld().Num(), 0);
	BSVfxRecipes::BrecheChargeEdge(Edge, C, Wall, FVector(1, 0, 0), 1, 0.f, 0.f, 0.f);
	BSVfxRecipes::BrecheChargeEdge(Edge, C, Wall, FVector(1, 0, 0), 1, 0.f, 0.f, 1.f);
	BSVfxRecipes::BrecheChargeEdge(Edge, C, Wall, FVector(1, 0, 0), 1, 0.f, 1.f, 0.f);
	BSVfxRecipes::BrecheChargeEdge(Edge, C, Wall, FVector(1, 0, 0), 1, -20.f, 0.f, 0.f);
	BS_EQ("Prête : ils s'allument, en quatre éclats", Edge.GetHeld().Num(), 16);
	if (Edge.GetHeld().Num() != 16)
	{
		BS_PASS;
	}
	const FBSVfxBlade& Ready = Edge.GetHeld()[0];
	const FBSVfxBlade& Pop = Edge.GetHeld()[4];
	const FBSVfxBlade& Full = Edge.GetHeld()[8];
	const FBSVfxBlade& Open = Edge.GetHeld()[12];
	BS_TRUE("Sursaut au moment où elle est prête", Pop.Energy > Ready.Energy * 1.3f && Pop.WidthCm > Ready.WidthCm * 1.3f);
	BS_TRUE("Pleine : plus vif et plus large", Full.Energy > Ready.Energy * 1.3f && Full.WidthCm > Ready.WidthCm * 1.3f);
	const FVector Rim = Ready.Center + Ready.Dir * static_cast<double>(Ready.R1);
	BS_TRUE("Le fil est au bord extérieur du rempart", Rim.Y > Wall.Y + 20.0 && Rim.Y < Wall.Y + 45.0);
	const FVector Turned = BSVfxMath::Yaw(FVector(0, 1, 0), -20.f);
	BS_NEAR("Il tourne avec le rempart ouvert", FVector::DotProduct(BSVfxMath::Flat(Open.Dir), Turned), 1.0, 1e-3);

	int32 Last = 0;
	for (int32 I = 0; I < 3; ++I)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		BSVfxRecipes::BrecheCharge(S, C, FVector::ZeroVector, 0.5f * I, false);
		S.Step(1.f / 60.f);
		FBSVfxMesh Glow, Dust, Solid;
		S.Build(FVector(-600, 0, 300), Glow, Dust, Solid);
		const int32 Seen = Glow.Vertices.Num() + Dust.Vertices.Num() + Solid.Vertices.Num();
		BS_TRUE("Chaque battement montre plus que le précédent", Seen > Last);
		BS_EQ("Un battement n'est pas un flash", S.GetLights().Num(), 0);
		Last = Seen;
	}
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

BS_TEST(FBSVfxPriorityTest, "BestSlayer.Vfx.Feedback.VitalHorsBudget")
{
	FBSFlatJson J;
	TArray<FString> E;
	FBSVfxReadability R;
	BS_TRUE("Réglages", BSVfxTestData::Load(TEXT("feedback.json"), J) && R.Load(J, E));
	for (int32 I = 0; I < 100; ++I)
	{
		BS_NEAR("Un effet vital sort toujours plein", R.Register(1, 0.0, 1.f), 1.f, 1e-6);
	}
	BS_EQ("Cent effets vitaux ne chargent rien", R.Update(0.0), 0);
	BS_NEAR("L'ambiance reste entière", R.ScaleFor(4), 1.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSVfxHitLoadTest, "BestSlayer.Vfx.Feedback.ChargeDesCoups")
{
	// V94 : quinze coups par seconde sur cinq cibles, comme `feedback_service.gd` (éclat, entaille, et un chiffre par cible toutes les 0,6 s)
	FBSFlatJson J;
	TArray<FString> E;
	FBSVfxReadability R;
	BS_TRUE("Réglages", BSVfxTestData::Load(TEXT("feedback.json"), J) && R.Load(J, E));
	R.RegisterHit(0.0, true, false);
	BS_NEAR("Un coup lourd pèse deux", R.LoadAt(0.0), 2.f, 1e-6);
	BS_NEAR("L'entaille part avant l'éclat", R.LoadAt(0.135), 1.f, 1e-6);
	R.Reset();
	R.RegisterHit(0.0, false, true);
	BS_NEAR("Un coup de zone n'a pas d'entaille", R.LoadAt(0.0), 1.f, 1e-6);
	R.Reset();
	// Soixante ennemis fauchés d'un coup : l'ambiance se coupe, les coups suivants tombent à moitié
	for (int32 I = 0; I < 60; ++I) { R.RegisterHit(1.0, true, false); }
	BS_EQ("Surcharge atteinte", R.Update(1.0), 2);
	BS_NEAR("Coup réduit de moitié", R.RegisterHit(1.0, true, false), 0.5f, 1e-6);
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

BS_TEST(FBSVfxDangerTest, "BestSlayer.Vfx.Danger.ColorblindInArena")
{
	const auto Hex = [](const TCHAR* Text) { return BSVfxMath::HexToLinear(Text, FLinearColor(0.f, 0.f, 0.f)); };
	const auto Near = [](const FLinearColor& A, const FLinearColor& B)
	{
		return FMath::Abs(A.R - B.R) < 0.01f && FMath::Abs(A.G - B.G) < 0.01f && FMath::Abs(A.B - B.B) < 0.01f;
	};
	FBSVfxSources Src;
	TArray<FString> Errors;
	BS_TRUE("Données", BSVfxTestData::LoadAll(Src));
	FBSDangerPalette Palette;
	BS_TRUE("Palette lue", BSVfxDanger::ReadPalette(Src.Feedback, Palette, Errors) && Errors.Num() == 0);
	const FLinearColor Melee = Hex(TEXT("#E0331F")), Ranged = Hex(TEXT("#6CFF4F")), Bone = Hex(TEXT("#D8CFC0"));
	const FLinearColor Puddle(0.11f, 0.34f, 0.03f, 0.8f);

	BSVfxDanger::Set(Palette, EBSColorblindMode::None);
	BS_TRUE("Sans option : rien ne change", BSVfxMath::Same(BSVfxDanger::Seen(Melee), Melee) && BSVfxMath::Same(BSVfxDanger::SeenZone(Puddle), Puddle));
	BSVfxDanger::Set(Palette, EBSColorblindMode::Deuteranopia);
	BS_TRUE("Corps à corps", Near(BSVfxDanger::Seen(Melee), Hex(TEXT("#FFC20A"))));
	BS_TRUE("Tir", Near(BSVfxDanger::Seen(Ranged), Hex(TEXT("#3E7CFF"))));
	BS_TRUE("Une couleur hors danger reste", BSVfxMath::Same(BSVfxDanger::Seen(Bone), Bone));
	const FLinearColor Acid = BSVfxDanger::SeenZone(Puddle);
	BS_TRUE("La flaque sombre devient bleue, à la même force", Acid.B > Acid.G && Acid.B > Acid.R && FMath::Abs(Acid.B - 0.34f) < 0.02f);
	BS_NEAR("Opacité gardée", Acid.A, 0.8, 0.001);

	// Option changée en pleine partie : la flaque déjà au sol prend l'aspect des nouveaux réglages
	FBSVfxConfig Before, After;
	Before.Load(Src, Errors);
	After.Load(Src, Errors, &Palette, EBSColorblindMode::Deuteranopia);
	FBSVfxSim Live = BSVfxTestKit::Sim(Before);
	FBSVfxZone Pool;
	Pool.Id = 7;
	Pool.Kind = Before.Acid;
	Pool.Duration = 5.f;
	Live.StartZone(Pool);
	Live.Repaint(Before.Fire, After.Fire);
	BS_TRUE("Une autre nature ne la touche pas", BSVfxMath::Same(Live.GetZones()[0].Kind.Color, Before.Acid.Color));
	Live.Repaint(Before.Acid, After.Acid);
	BS_TRUE("Zone vivante repeinte", BSVfxMath::Same(Live.GetZones()[0].Kind.Color, After.Acid.Color) && !BSVfxMath::Same(After.Acid.Color, Before.Acid.Color));

	// Marques d'arrivée : quatre genres, distincts avec et sans l'option
	for (int32 M = 0; M < 4; ++M)
	{
		BSVfxDanger::Set(Palette, static_cast<EBSColorblindMode>(M));
		const FLinearColor Marks[4] = {BSVfxDanger::Seen(BSVfxDanger::Arrival(TEXT("faucheur"))), BSVfxDanger::Seen(BSVfxDanger::Arrival(TEXT("tireur"))),
			BSVfxDanger::Seen(BSVfxDanger::Arrival(TEXT("petard"))), BSVfxDanger::Seen(BSVfxDanger::Arrival(TEXT("soigneur")))};
		for (int32 A = 0; A < 4; ++A)
		{
			for (int32 B = A + 1; B < 4; ++B)
			{
				const float Far = FMath::Abs(Marks[A].R - Marks[B].R) + FMath::Abs(Marks[A].G - Marks[B].G) + FMath::Abs(Marks[A].B - Marks[B].B);
				BS_TRUE("Deux marques ne se confondent pas", Far > 0.2f);
			}
		}
	}
	BS_TRUE("Fissureur comme Pétard", BSVfxMath::Same(BSVfxDanger::Arrival(TEXT("fissureur")), BSVfxDanger::Arrival(TEXT("petard"))));
	BSVfxDanger::Set(FBSDangerPalette(), EBSColorblindMode::None);
	BS_PASS;
}

BS_TEST(FBSVfxDialBurstTest, "BestSlayer.Vfx.Boss.DialLeavesSafeQuarters")
{
	// B30 : cadran de l'Astrarique, 14 m ; quartiers de 90° (phase 1) puis de 60°, un sur deux frappe
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	for (const int32 Quarters : {4, 6})
	{
		const float Width = 360.f / static_cast<float>(Quarters);
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		for (int32 I = 0; I < Quarters; I += 2)
		{
			const float Axis = FMath::DegreesToRadians(Width * (static_cast<float>(I) + 0.5f));
			BSVfxRecipes::BossSector(S, C, C.SignatureFor(TEXT("astrarique"), TEXT("dial")), BSVfxTestKit::Zero, FVector(FMath::Cos(Axis), FMath::Sin(Axis), 0.0), 1400.f, Width);
		}
		int32 Struck = 0;
		const auto Check = [&](const FVector& P, double SlackCm)
		{
			const double R = FMath::Sqrt(P.X * P.X + P.Y * P.Y);
			if (R < 150.0) { return true; }
			const double A = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(P.Y, P.X)) + 720.0, 2.0 * Width);
			++Struck;
			const double Out = A <= Width ? 0.0 : FMath::Min(A - Width, 2.0 * Width - A);
			return R * FMath::Sin(FMath::DegreesToRadians(FMath::Min(Out, 90.0))) <= SlackCm;
		};
		for (const FBSVfxSpike& X : S.GetSpikes()) { BS_TRUE("Aucune pierre dans un quartier sûr", Check(X.Base, 20.0)); }
		for (const FBSVfxLight& L : S.GetLights()) { BS_TRUE("Aucune lumière au cœur d'un quartier sûr", Check(L.At, 20.0)); }
		BS_TRUE("Les quartiers qui frappent éclatent", Struck > 60);
	}
	BS_PASS;
}

BS_TEST(FBSVfxFlameTest, "BestSlayer.Vfx.Severe.FlammesLisibles")
{
	FBSVfxSim S;
	const FVector Eye(-500, 0, 250);
	BS_NEAR("Sans héros connu, rien ne pâlit", S.BeforeHero(FVector(-60, 0, 0), 20.f, Eye), 1.f, 0.0001f);
	S.SetHeroAt(FVector(0, 0, 0));
	BS_TRUE("Devant le héros, elle pâlit", S.BeforeHero(FVector(-60, 0, 0), 20.f, Eye) < 0.35f);
	BS_NEAR("Derrière lui, elle garde sa force", S.BeforeHero(FVector(60, 0, 0), 20.f, Eye), 1.f, 0.0001f);
	BS_NEAR("À côté de lui aussi", S.BeforeHero(FVector(-60, 160, 0), 20.f, Eye), 1.f, 0.0001f);
	// Un brasier : chaque flamme rend de sa lumière à ses voisines, jamais un aplat blanc
	const auto Glare = [&Eye](int32 Count)
	{
		FBSVfxSim Fire;
		for (int32 I = 0; I < Count; ++I)
		{
			FBSVfxTongue T;
			T.Base = FVector(300, 14.0 * I, 0);
			T.Ramp.Core = FLinearColor(1.f, 0.88f, 0.6f);
			T.Ramp.Body = FLinearColor(1.f, 0.32f, 0.04f);
			T.Ramp.Deep = FLinearColor(0.17f, 0.003f, 0.001f);
			Fire.Add(T);
		}
		Fire.Step(0.15f);
		FBSVfxMesh Glow, Dust, Solid;
		Fire.Build(Eye, Glow, Dust, Solid);
		float Most = 0.f;
		for (const FLinearColor& C : Glow.Colors) { Most = FMath::Max(Most, C.B * C.A); }
		return Most;
	};
	BS_TRUE("Une flamme seule garde un cœur clair, dix serrées non", Glare(1) > 0.f && Glare(10) < 0.45f * Glare(1));
	BS_PASS;
}

BS_TEST(FBSVfxClearViewTest, "BestSlayer.Vfx.VueDegagee.RienDevantLaCamera")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const FBSVfxBudget& B = C.Budget;
	BS_TRUE("Réglages lus", B.EyeCm > B.FoeEyeCm && B.FoeEyeCm > 0.f && B.DriftMaxS >= B.SwingMaxS && B.SwingMaxS > 0.f);
	FBSVfxSim S = BSVfxTestKit::Sim(C);
	const FVector Eye(0, 0, 0);
	BS_NEAR("Loin : entier", S.EyeFade(FVector(B.EyeCm + 1.f, 0, 0), Eye, 0.f, false), 1.f, 0.001f);
	BS_NEAR("Contre l'objectif : rien", S.EyeFade(FVector(B.EyeCm * 0.4f, 0, 0), Eye, 0.f, false), 0.f, 0.001f);
	BS_TRUE("Entre les deux : un fondu", S.EyeFade(FVector(B.EyeCm * 0.7f, 0, 0), Eye, 0.f, false) > 0.2f && S.EyeFade(FVector(B.EyeCm * 0.7f, 0, 0), Eye, 0.f, false) < 0.8f);
	BS_NEAR("Un coup ennemi reste vu de plus près", S.EyeFade(FVector(B.FoeEyeCm + 1.f, 0, 0), Eye, 0.f, true), 1.f, 0.001f);
	// Durée : aucune lame du héros ne traîne, quoi que demande la recette
	FBSVfxBlade Long;
	Long.Life = 5.f;
	S.Add(Long);
	Long.bStays = true;
	S.Add(Long);
	FBSVfxSpear Lance;
	Lance.Life = 5.f;
	S.Add(Lance);
	BS_NEAR("Lame plafonnée", S.GetBlades()[0].Life, B.SwingMaxS, 0.001f);
	BS_NEAR("Forme tenue d'un ultime plafonnée", S.GetBlades()[1].Life, B.DriftMaxS, 0.001f);
	BS_NEAR("Lance plafonnée", S.GetSpears()[0].Life, B.SwingMaxS, 0.001f);
	// Toutes les recettes, l'œil planté au milieu de l'effet : aucune lumière vive contre l'objectif
	for (int32 N = 0; N < BSVfxTestKit::RecipeCount; ++N)
	{
		FBSVfxSim One = BSVfxTestKit::Sim(C);
		BSVfxTestKit::Play(N, One, C);
		for (int32 Beat = 0; Beat < 4; ++Beat)
		{
			One.Step(0.06f);
			const FVector In(-60, 40, 120);
			FBSVfxMesh Glow, Dust, Solid;
			One.Build(In, Glow, Dust, Solid);
			for (int32 I = 0; I < Glow.Vertices.Num(); ++I)
			{
				if ((Glow.Vertices[I] - In).Size() < B.FoeEyeCm * 0.2f && Glow.Colors[I].A > 0.05f)
				{
					std::printf("  recette %d : %.0f cm, %.2f\n", N, (Glow.Vertices[I] - In).Size(), Glow.Colors[I].A);
					BS_TRUE("Rien de vif contre l'objectif", false);
					break;
				}
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSVfxOwnHueTest, "BestSlayer.Vfx.Teintes.VioletReserveALaFaille")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSFlatJson Feedback;
	BS_TRUE("Réglages du jeu", BSVfxTestData::LoadTuned(TEXT("feedback"), Feedback));
	const auto Hex = [&Feedback](const TCHAR* Key) { return BSVfxMath::HexToLinear(Feedback.TextOr(Key, TEXT("")), FLinearColor(0.f, 0.f, 0.f)); };
	const FLinearColor Astral = Hex(TEXT("boss_impacts.signatures.astral.ember"));
	const FLinearColor Own[3] = {C.Gem, C.DemainRamp.Body, Astral};
	const FLinearColor Rift = Hex(TEXT("numbers.colors.faille"));
	const auto Gap = [](const FLinearColor& A, const FLinearColor& B) { return FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B); };
	for (int32 I = 0; I < 3; ++I)
	{
		BS_TRUE("Pas de violet : le bleu ne domine jamais le vert", Own[I].B < Own[I].G && Own[I].G > 0.1f);
		BS_TRUE("Loin de la Faille", Gap(Own[I], Rift) > 0.8f);
		for (int32 K = I + 1; K < 3; ++K) { BS_TRUE("Une teinte à chacun", Gap(Own[I], Own[K]) > 0.15f); }
	}
	// Loin de toutes les couleurs de danger, avec chaque palette daltonienne
	FBSDangerPalette Palette;
	TArray<FString> Errors;
	BS_TRUE("Palette", BSVfxDanger::ReadPalette(Feedback, Palette, Errors));
	for (int32 M = 0; M < 4; ++M)
	{
		BSVfxDanger::Set(Palette, static_cast<EBSColorblindMode>(M));
		for (const TCHAR* Danger : {TEXT("#E0331F"), TEXT("#6CFF4F"), TEXT("#FF7A20")})
		{
			const FLinearColor Seen = BSVfxDanger::Seen(BSVfxMath::HexToLinear(Danger, FLinearColor(0.f, 0.f, 0.f)));
			for (const FLinearColor& Mine : Own)
			{
				BS_TRUE("Jamais la couleur d'un danger", Gap(Mine, Seen) > 0.4f);
				BS_TRUE("Et l'option daltonien n'y touche pas", BSVfxMath::Same(BSVfxDanger::Seen(Mine), Mine));
			}
		}
	}
	BSVfxDanger::Set(FBSDangerPalette(), EBSColorblindMode::None);
	BS_PASS;
}

BS_TEST(FBSVfxBossExecutionTest, "BestSlayer.Vfx.Boss.UneExecutionParHeros")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	constexpr float Height = 560.f, Radius = 150.f;
	const FVector Feet(300, 0, 0), Impact(150, 20, 250);
	const auto Played = [&](const TCHAR* Hero)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		S.Density = 0.45f;
		BSVfxRecipes::BossExecution(S, C, Hero, Feet, Impact, FVector(1, 0, 0), Height, Radius);
		return S;
	};
	const FBSVfxSim Sword = Played(TEXT("fantassin")), Fire = Played(TEXT("severe")), Wall = Played(TEXT("breche")), Heel = Played(TEXT("demain_9"));
	// Une forme par héros, jamais partagée
	BS_TRUE("Fantassin : une seule grande lame et sa plaie", Sword.GetBlades().Num() == 1 && Sword.GetSpears().Num() == 1 && Sword.GetTongues().Num() == 0);
	BS_TRUE("Sévère : une colonne de flammes", Fire.GetTongues().Num() >= 7 && Fire.GetBlades().Num() == 0);
	BS_TRUE("Brèche : un bras de pierres, sans lame ni flamme", Wall.GetSpikes().Num() >= 18 && Wall.GetBlades().Num() == 0 && Wall.GetTongues().Num() == 0);
	BS_TRUE("Demain-9 : une aiguille pleine et ses échos, sans croissant ordinaire", Heel.GetSpikes().Num() == 12 && Heel.GetBlades().Num() == 0 && Heel.GetSpears().Num() == 4);
	BS_TRUE("L'écho vient après l'aiguille", Heel.GetSpears()[0].DelayS <= 0.f && Heel.GetSpears()[2].DelayS > 0.1f && Heel.GetSpears()[3].DelayS > Heel.GetSpears()[2].DelayS);
	// À la taille du boss, même en qualité basse
	const auto Arc = [](const FBSVfxBlade& B) { return 2.f * B.R1 * FMath::Sin(FMath::DegreesToRadians(B.HalfDeg)); };
	BS_TRUE("La lame le traverse de part en part", Arc(Sword.GetBlades()[0]) > Height);
	const FBSVfxSpear& Hand = Heel.GetSpears()[0];
	const double Until = FVector::DotProduct(Impact - Hand.From, Hand.Dir);
	BS_TRUE("L'aiguille passe par le point touché", (Hand.From + Hand.Dir * Until - Impact).Size() < 40.0);
	BS_TRUE("Et ressort de l'autre côté du corps", Until > 0.0 && Hand.LengthCm - Until > 2.0 * Radius && Hand.LengthCm > Height);
	float Tall = 0.f;
	for (const FBSVfxTongue& T : Fire.GetTongues()) { Tall = FMath::Max(Tall, T.HeightCm); }
	BS_TRUE("La colonne sort par le crâne", Tall > Height * 1.2f);
	double Right = -1.0e9, Near = 1.0e9;
	for (const FBSVfxSpike& K : Wall.GetSpikes())
	{
		if (K.Base.X > Feet.X) { continue; }
		Right = FMath::Max(Right, K.Base.Y);
		Near = FMath::Min(Near, (K.Base - Impact).Size());
		BS_TRUE("Des blocs, pas des planches", K.HeightCm < 2.2f * K.WidthCm && K.WidthCm < Radius);
		BS_TRUE("Le bras vole en éclats aussitôt", K.DelayS + K.Rise + K.Hold + K.Fall < 0.25f);
	}
	BS_TRUE("Il vient d'un côté et laisse voir le boss", Right < Impact.Y + Radius * 0.5);
	BS_TRUE("Il s'écrase au point touché", Near < Radius);
	for (const FBSVfxSim* S : {&Sword, &Fire, &Wall, &Heel})
	{
		for (const FBSVfxSpear& L : S->GetSpears()) { BS_TRUE("Bornée dans le temps", L.Life <= C.Budget.DriftMaxS); }
		for (const FBSVfxLight& L : S->GetLights()) { BS_TRUE("La lumière reste sur le boss, le sol ne se teinte pas", L.RangeCm < Height && L.At.Z > 200.0); }
		BS_TRUE("Le coup part du point touché", S->GetLights().ContainsByPredicate([&](const FBSVfxLight& L) { return (L.At - Impact).Size() < 60.0; }));
		int32 Furrow = 0;
		for (const FBSVfxSpike& K : S->GetSpikes()) { Furrow += K.Base.X > Feet.X ? 1 : 0; BS_TRUE("Rien ne se dresse sur le héros", K.Base.X > Feet.X - Radius * 1.5); }
		BS_EQ("Ses pieds creusent deux sillons derrière lui", Furrow, 10);
	}
	BS_PASS;
}

BS_TEST(FBSVfxUltimateLightTest, "BestSlayer.Vfx.Ultimes.SolJamaisRepeint")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	FBSVfxSim Hour = BSVfxTestKit::Sim(C), Storm = BSVfxTestKit::Sim(C);
	BSVfxRecipes::DemainUltimate(Hour, C, FVector(0, 0, 0), 400.f);
	BSVfxRecipes::FantassinStormRelease(Storm, C, FVector(0, 0, 50), FVector(0, 0, 0), FVector(1, 0, 0), 8);
	BS_TRUE("Elles éclairent", Hour.GetLights().Num() > 0 && Storm.GetLights().Num() > 0);
	for (const FBSVfxLight& L : Hour.GetLights()) { BS_TRUE("Demain-9 : jamais plus large que le coup", L.RangeCm <= 400.f); }
	for (const FBSVfxLight& L : Storm.GetLights()) { BS_TRUE("Fantassin : six mètres au plus", L.RangeCm <= 600.f); }
	for (const FBSVfxSpike& K : Hour.GetSpikes()) { BS_TRUE("La pierre levée reste de la pierre, pas du kaki", FMath::Max(K.Color.R, K.Color.G) - K.Color.B < 0.03f); }
	BS_PASS;
}

BS_TEST(FBSVfxUltimateShapeTest, "BestSlayer.Vfx.Ultimes.FormeSansDensite")
{
	FBSVfxConfig C;
	BS_TRUE("Réglages", BSVfxTestKit::Config(C));
	const FVector Ground(0, 0, 0), Ahead(1, 0, 0);
	const auto Shape = [&](int32 Hero, float Density)
	{
		FBSVfxSim S = BSVfxTestKit::Sim(C);
		S.Density = Density;
		if (Hero == 0) { BSVfxRecipes::FantassinStormRelease(S, C, FVector(0, 0, 50), Ground, Ahead, 8); }
		else if (Hero == 1) { BSVfxRecipes::BrecheCitadelWalls(S, C, Ground, Ahead, 600.f, 0.6f); }
		else { BSVfxRecipes::DemainUltimate(S, C, Ground, 400.f); }
		return S;
	};
	for (int32 Hero = 0; Hero < 3; ++Hero)
	{
		const FBSVfxSim Full = Shape(Hero, 1.f), Low = Shape(Hero, 0.45f);
		BS_TRUE("Une forme propre, dessinée hors particules", Full.GetBlades().Num() + Full.GetSpears().Num() + Full.GetSpikes().Num() >= 6);
		BS_EQ("Densité basse : mêmes lames", Low.GetBlades().Num(), Full.GetBlades().Num());
		BS_EQ("Mêmes lances", Low.GetSpears().Num(), Full.GetSpears().Num());
		BS_EQ("Mêmes pierres", Low.GetSpikes().Num(), Full.GetSpikes().Num());
	}
	// Demain-9 : un cadran complet, douze heures dressées juste en dedans du bord
	const FBSVfxSim Dial = Shape(2, 0.45f);
	int32 Hours = 0;
	for (const FBSVfxSpear& L : Dial.GetSpears()) { Hours += L.bStays && FMath::Abs(FVector(L.From.X, L.From.Y, 0).Size() - 376.0) < 1.0 ? 1 : 0; }
	BS_EQ("Douze heures", Hours, 12);
	// Celle qui se dresse entre la caméra et elle s'efface, les autres restent
	const auto Drawn = [&](double Turn)
	{
		FBSVfxSim One = BSVfxTestKit::Sim(C);
		for (const FBSVfxSpear& L : Dial.GetSpears())
		{
			const FVector Out = FVector(L.From.X, L.From.Y, 0).GetSafeNormal();
			if (L.bRing && FVector::DotProduct(Out, FVector(Turn, 0, 0)) > 0.99) { One.Add(L); }
		}
		for (int32 I = 0; I < 18; ++I) { One.Step(1.f / 60.f); };
		FBSVfxMesh Glow, Dust, Solid;
		One.Build(FVector(-1400, 0, 300), Glow, Dust, Solid);
		return Glow.Vertices.Num();
	};
	BS_EQ("Rien entre la caméra et elle", Drawn(-1.0), 0);
	BS_TRUE("Au fond, l'heure reste", Drawn(1.0) > 0);
	BS_PASS;
}
