// Tests de Sévère (Hero/Severe/) sur les VRAIES données : réglages, croissants, combo, Sceau, Éventail, Comète, Frappe
// céleste, ultime, augments, coups reçus. Monde : BSFakeHeroWorld.h (sol plat, cibles = cylindres).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Severe; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh severe

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSFakeHeroWorld.h"
#include "BSHeroTestData.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Severe/BSSevereKit.h"

namespace BSSevereTestUtil
{
	inline bool LoadConfig(FBSSevereConfig& Out, FBSHeroStats& Catalog, TArray<FString>& Errors)
	{
		FBSFlatJson Hero, Controller, Feedback, StatsJson, Loot;
		if (!BSHeroTestData::Load(TEXT("heroes/severe.json"), Hero) || !BSHeroTestData::Load(TEXT("hero_controller.json"), Controller)
			|| !BSHeroTestData::Load(TEXT("feedback.json"), Feedback) || !BSHeroTestData::Load(TEXT("stats.json"), StatsJson)
			|| !BSHeroTestData::Load(TEXT("loot_items.json"), Loot))
		{
			return false;
		}
		Catalog.LoadCatalog(StatsJson);
		return FBSSevereConfig::Load(Hero, Controller, Feedback, StatsJson, Loot, Out, Errors);
	}

	/** Sévère et son faux monde : chaque Step pose les entrées, avance un tick et intègre la vitesse. */
	struct FRig
	{
		FBSSevereKit Kit;
		FBSFakeHeroWorld World;
		FBSSevereTickInput Next;
		FVector Pos = FVector(0, 0, 0);
		FVector Vel = FVector(0, 0, 0);
		bool bGrounded = true;
		int32 Ticks = 0;
		/** Événements de toute la partie. */
		TArray<FBSSevereEventData> All;

		FRig()
		{
			FBSSevereConfig C;
			FBSHeroStats S;
			TArray<FString> Errors;
			LoadConfig(C, S, Errors);
			Kit.Configure(C, S);
		}
		const FBSSevereConfig& C() const { return Kit.GetConfig(); }
		void Step()
		{
			++Ticks;
			Next.Position = Pos;
			Next.Velocity = Vel;
			Next.bGrounded = bGrounded;
			Kit.Tick(Next, World);
			for (const FBSSevereEventData& E : Kit.GetEvents()) { All.Add(E); }
			Kit.ClearEvents();
			Vel = Kit.GetMove().Velocity;
			Pos += Vel / 60.0;
			bGrounded = Pos.Z <= 0.0 && Vel.Z <= 0.0;
			if (bGrounded)
			{
				Pos.Z = 0.0;
				Vel.Z = 0.0;
			}
			Next.bAttackPressed = Next.bDashPressed = Next.bJumpPressed = Next.bSkillPressed = Next.bUltimatePressed = false;
		}
		void Wait(int32 N) { for (int32 I = 0; I < N; ++I) { Step(); } }
		void Click() { Next.bAttackPressed = true; Step(); }
		int32 Count(EBSSevereEvent Type, const FString& Name = FString()) const
		{
			int32 N = 0;
			for (const FBSSevereEventData& E : All) { N += E.Type == Type && (Name.IsEmpty() || E.Name == Name) ? 1 : 0; }
			return N;
		}
		bool AddStat(const FString& Name, float Value, EBSStatLayer Layer = EBSStatLayer::Flat)
		{
			const bool bOk = Kit.GetStats().AddModifier(Name, Layer, Value, TEXT("test"));
			Kit.SyncStats();
			return bOk;
		}
		void FillUltimate() { Kit.GetGauge().SetCharge(C().UltChargeMax); }
		/** Dégâts infligés sous cette étiquette (tous les coups). */
		float DamageOf(const FString& Tag) const
		{
			float Sum = 0.f;
			for (const FBSFakeHeroWorld::FLog& L : World.Log) { Sum += L.Hit.Tag == Tag ? L.Hit.Damage : 0.f; }
			return Sum;
		}
	};
}

using BSSevereTestUtil::FRig;

// --- Réglages -----------------------------------------------------------------------------------------------------

BS_TEST(FBSSevereConfigLoadsTest, "BestSlayer.Severe.Config.LoadsRealData")
{
	FBSSevereConfig C;
	FBSHeroStats S;
	TArray<FString> Errors;
	BS_TRUE("Réglages lus sans erreur", BSSevereTestUtil::LoadConfig(C, S, Errors));
	BS_EQ("Aucune erreur", Errors.Num(), 0);
	BS_NEAR("PV", C.Body.MaxHealth, 83.0, 1e-4);
	BS_NEAR("Finisher", C.ComboDamage[2], 32.0, 1e-4);
	BS_NEAR("Rayon du Sceau", C.SealRadius, 3.6, 1e-4);
	BS_NEAR("Couronne ardente", C.UltDamage, 95.0, 1e-4);
	BS_TRUE("Tous les combos présents", C.bHasCharge && C.bHasJumpCancel && C.bHasSealCarry && C.bHasBurningReturn
		&& C.bHasIgnitedShards && C.bHasSealedCrown && C.bHasCounterSpell && C.bHasBraise);
	BS_EQ("Trois motifs d'orbite", C.Orbit.Patterns.Num(), 3);
	BS_TRUE("Son du lancer", C.Sounds.Swing == TEXT("severe_swing"));
	BS_TRUE("Stats des augments connues", S.Has(TEXT("couronne_echo_mult")) && S.Has(TEXT("ember_count_add"))
		&& S.Has(TEXT("shard_count_add")) && S.Has(TEXT("seal_contained_mult")) && S.Has(TEXT("air_detonate"))
		&& S.Has(TEXT("braise_pulses_add")) && S.Has(TEXT("crescent_count_add")) && S.Has(TEXT("eruption_damage_mult"))
		&& S.Has(TEXT("braise_radius_mult")) && S.Has(TEXT("braise_interval_mult")) && S.Has(TEXT("braise_detonation_mult")));

	FBSFlatJson Empty;
	TArray<FString> Missing;
	BS_FALSE("Fiche vide refusée", FBSSevereConfig::Load(Empty, Empty, Empty, Empty, Empty, C, Missing));
	BS_TRUE("Erreurs nommées", Missing.Num() > 10);
	BS_PASS;
}

BS_TEST(FBSSeverePureRulesTest, "BestSlayer.Severe.Rules.ChargeFanAndAim")
{
	BS_NEAR("Sous le seuil", FBSSevereKit::ChargeRatioOf(10, 18, 54), -1.0, 1e-6);
	BS_NEAR("Au seuil", FBSSevereKit::ChargeRatioOf(18, 18, 54), 0.0, 1e-6);
	BS_NEAR("À mi-charge", FBSSevereKit::ChargeRatioOf(36, 18, 54), 0.5, 1e-6);
	BS_NEAR("Pleine", FBSSevereKit::ChargeRatioOf(90, 18, 54), 1.0, 1e-6);
	FRig R;
	BS_EQ("Éventail sans bonus : 2", FBSSevereKit::FanCount(R.C(), 0), 2);
	BS_EQ("Bonus 3 : 3", FBSSevereKit::FanCount(R.C(), 3), 3);
	BS_EQ("Bonus 6 : plafond 5", FBSSevereKit::FanCount(R.C(), 6), 5);
	BS_NEAR("45° vers le bas : minimum 1,5 m", FBSSevereKit::GroundDistance(-45.f, 1.2f, 1.5f, 6.f), 1.5, 1e-5);
	BS_NEAR("À l'horizontale : portée max", FBSSevereKit::GroundDistance(0.f, 1.2f, 1.5f, 6.f), 6.0, 1e-5);
	BS_NEAR("20° : 1,2 / tan 20°", FBSSevereKit::GroundDistance(-20.f, 1.2f, 1.5f, 6.f), 1.2 / 0.36397, 1e-3);
	BS_PASS;
}

// --- Croissants et combo ------------------------------------------------------------------------------------------

BS_TEST(FBSSevereOrbitTest, "BestSlayer.Severe.Crescents.OrbitStaysAroundBody")
{
	FRig R;
	BS_EQ("Deux croissants", R.Kit.GetCrescents().Count(), 2);
	for (int32 T = 0; T < 600; ++T)
	{
		R.Step();
		for (const FBSSevereCrescents::FFragment& F : R.Kit.GetCrescents().GetFragments())
		{
			const double Flat = FVector(F.Pos.X - R.Pos.X, F.Pos.Y - R.Pos.Y, 0).Size();
			BS_TRUE("À moins de 2 m et au-dessus du sol", Flat < 2.0 && F.Pos.Z > 0.2 && F.Pos.Z < 3.0);
		}
	}
	// Repère : devant le modèle Godot (−Z) = +X Unreal ; droite (+X) = +Y ; haut (+Y) = +Z
	const FVector P = FBSSevereCrescents::ModelToWorld(FVector(1, 2, -3), FVector(0, 0, 0), 0.f);
	BS_NEAR("Devant", P.X, 3.0, 1e-5);
	BS_NEAR("Droite", P.Y, 1.0, 1e-5);
	BS_NEAR("Haut", P.Z, 2.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSSevereComboTest, "BestSlayer.Severe.Combo.LeftRightThenFinisher")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(6, 0, 0));
	R.Click();
	BS_EQ("Premier clic : gauche", R.Kit.ComboStep(), 0);
	while (R.Kit.IsAttacking()) { R.Step(); }
	R.Click();
	BS_EQ("Deuxième clic : droite", R.Kit.ComboStep(), 1);
	while (R.Kit.IsAttacking()) { R.Step(); }
	R.Click();
	BS_EQ("Troisième clic : finisher", R.Kit.ComboStep(), 2);
	R.Wait(90);
	BS_EQ("Deux touches de combo", R.World.CountTag(TEXT("combo"), E), 2);
	BS_NEAR("Dégâts du combo : 11 + 14", R.DamageOf(TEXT("combo")), 25.0, 1e-4);
	BS_EQ("Un seul finisher par cible", R.World.CountTag(TEXT("finisher"), E), 1);
	BS_NEAR("Finisher : 32", R.DamageOf(TEXT("finisher")), 32.0, 1e-4);
	BS_TRUE("Feu, critique tiré, pas de zone", R.World.FirstTag(TEXT("combo")).DamageType == TEXT("feu")
		&& R.World.FirstTag(TEXT("combo")).bCanCrit && !R.World.FirstTag(TEXT("combo")).bArea);
	BS_EQ("Écart des croissants", R.Count(EBSSevereEvent::CrescentSplit), 1);
	BS_EQ("Trois braises posées", R.Kit.BraiseCount(E), 3);
	BS_EQ("Croissants revenus", R.Kit.GetCrescents().ReadyCount(), 2);
	BS_NEAR("Jauge : 3 touches × 0,5", R.Kit.GetGauge().Charge, 1.5, 1e-4);
	R.Wait(60 * 4);
	BS_EQ("Braises éteintes après 4 s", R.Kit.BraiseCount(E), 0);
	BS_PASS;
}

BS_TEST(FBSSevereStraightAheadTest, "BestSlayer.Severe.Crescents.HitTargetStraightAhead")
{
	// Cible immobile dans l'axe, de 1 à 6,5 m, à plusieurs moments de l'orbite : les deux premiers coups touchent toujours
	for (int32 HalfMeters = 2; HalfMeters <= 13; ++HalfMeters)
	{
		for (int32 Phase = 0; Phase < 8; ++Phase)
		{
			FRig R;
			const uint64 E = R.World.AddTarget(FVector(HalfMeters * 0.5, 0, 0));
			R.Wait(Phase * 7);
			for (int32 Hit = 0; Hit < 2; ++Hit)
			{
				R.Click();
				while (R.Kit.IsAttacking()) { R.Step(); }
			}
			R.Wait(60);
			BS_EQ("Gauche et droite touchent", R.World.CountTag(TEXT("combo"), E), 2);
		}
	}
	BS_PASS;
}

BS_TEST(FBSSevereWallTest, "BestSlayer.Severe.Crescents.WallsStopThem")
{
	FRig R;
	R.World.bWall = true;
	R.World.WallX = 2.f;
	const uint64 E = R.World.AddTarget(FVector(6, 0, 0));
	R.Click();
	R.Wait(60);
	BS_EQ("Rien ne traverse le mur", R.World.CountTag(TEXT("combo"), E), 0);
	for (const FBSSevereCrescents::FFragment& F : R.Kit.GetCrescents().GetFragments())
	{
		BS_TRUE("Croissant du bon côté", F.Pos.X < 2.0);
	}
	BS_PASS;
}

BS_TEST(FBSSevereExtraCrescentsTest, "BestSlayer.Severe.Augments.MoreCrescentsStrongerFinisher")
{
	FRig R;
	BS_TRUE("Stat connue", R.AddStat(TEXT("crescent_count_add"), 2.f));
	BS_EQ("Quatre croissants", R.Kit.GetCrescents().Count(), 4);
	BS_NEAR("Finisher +16", R.Kit.GetCrescents().FinisherBonus(), 16.0, 1e-5);
	R.AddStat(TEXT("shard_count_add"), 3.f);
	R.World.AddTarget(FVector(6, 0, 0));
	for (int32 I = 0; I < 5; ++I)
	{
		R.Click();
		while (R.Kit.IsAttacking()) { R.Step(); }
	}
	R.Wait(40);
	BS_NEAR("Finisher à 48", R.World.FirstTag(TEXT("finisher")).Damage, 48.0, 1e-4);
	BS_TRUE("Tessons projetés", R.World.CountTag(TEXT("tesson")) >= 1);
	BS_PASS;
}

BS_TEST(FBSSevereCounterSpellTest, "BestSlayer.Severe.Combos.CounterSpellRefundsSeal")
{
	FRig R;
	FBSFakeHeroWorld::FOrb O;
	O.Id = 77;
	O.Pos = FVector(6.0, 0, 1.05);
	R.World.Orbs.Add(O);
	R.Next.bSkillPressed = true;
	R.Step();
	R.Click();
	while (!R.World.Orbs[0].bReflected && R.Kit.IsAttacking()) { R.Step(); }
	R.Wait(30);
	BS_TRUE("Orbe renvoyée", R.World.Orbs[0].bReflected);
	BS_EQ("Indice Contre-sort", R.Count(EBSSevereEvent::ComboCue, TEXT("counter_spell")), 1);
	BS_NEAR("0,5 s rendue en plus du temps écoulé", R.Kit.GetBody().SkillCooldownLeft(),
		R.C().SkillCooldown - (R.Ticks - 1) / 60.0 - R.C().CounterSpellRefundS, 0.02);
	BS_PASS;
}

// --- Sceau de braise ----------------------------------------------------------------------------------------------

BS_TEST(FBSSevereSealPulsesTest, "BestSlayer.Severe.Seal.PulsesThenVanishes")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(4, 0, 0));
	R.Next.bSkillPressed = true;
	R.Step();
	BS_TRUE("Sceau posé à 4,7 m", R.Kit.IsSealActive());
	BS_NEAR("Position", R.Kit.SealCenter().X, 4.7, 1e-4);
	BS_NEAR("Recharge 3,6 s", R.Kit.GetBody().SkillCooldownLeft(), 3.6, 1e-3);
	R.Wait(100);
	BS_EQ("Quatre pulsations", R.World.CountTag(TEXT("braise"), E), 4);
	BS_NEAR("20 dégâts, zone", R.World.FirstTag(TEXT("braise")).Damage, 20.0, 1e-4);
	BS_TRUE("Zone de feu", R.World.FirstTag(TEXT("braise")).bArea);
	BS_FALSE("Sceau éteint", R.Kit.IsSealActive());
	BS_EQ("Effacé une seule fois", R.Count(EBSSevereEvent::SealCleared), 1);
	BS_EQ("Sans détonation", R.World.CountTag(TEXT("detonation_braise")), 0);
	R.Next.bSkillPressed = true;
	R.Step();
	BS_FALSE("En recharge : refusé", R.Kit.IsSealActive());
	BS_PASS;
}

BS_TEST(FBSSevereSealAimTest, "BestSlayer.Severe.Seal.LandsUnderCrosshairAndWalls")
{
	FRig R;
	R.Next.AimPitchDeg = -30.f;
	R.Next.AimYawDeg = 90.f;
	R.Next.bSkillPressed = true;
	R.Step();
	BS_NEAR("1,2 / tan 30° à droite", R.Kit.SealCenter().Y, 1.2 / 0.57735, 1e-3);
	BS_NEAR("Rien devant", R.Kit.SealCenter().X, 0.0, 1e-4);
	FRig W;
	W.World.bWall = true;
	W.World.WallX = 3.f;
	W.Next.bSkillPressed = true;
	W.Step();
	BS_TRUE("Sceau arrêté par le mur", W.Kit.SealCenter().X < 3.0 && W.Kit.SealCenter().X > 2.8);
	BS_PASS;
}

BS_TEST(FBSSevereDetonationTest, "BestSlayer.Severe.Seal.FinisherDetonatesWithFallenPulsesAndEmbers")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(6, 0, 0));
	R.Click();
	while (R.Kit.IsAttacking()) { R.Step(); }
	R.Click();
	while (R.Kit.IsAttacking()) { R.Step(); }
	R.Next.bSkillPressed = true;
	R.Step();
	R.Click();
	int32 Pulses = 0;
	for (int32 I = 0; I < 60 && R.World.CountTag(TEXT("detonation_braise")) == 0; ++I)
	{
		Pulses = R.World.CountTag(TEXT("braise"), E);
		R.Step();
	}
	BS_EQ("Une détonation", R.World.CountTag(TEXT("detonation_braise"), E), 1);
	BS_NEAR("40 + 25 par pulsation tombée", R.DamageOf(TEXT("detonation_braise")), 40.0 + 25.0 * Pulses, 1e-3);
	BS_NEAR("Braise royale : 3 × 10", R.DamageOf(TEXT("braise_royale")), 30.0, 1e-4);
	BS_EQ("Braises consommées", R.Kit.BraiseCount(E), 0);
	BS_FALSE("Sceau consommé", R.Kit.IsSealActive());
	BS_PASS;
}

BS_TEST(FBSSevereSealAugmentsTest, "BestSlayer.Severe.Augments.EmbersContainedAndBurst")
{
	FRig R;
	const uint64 A = R.World.AddTarget(FVector(4, 0, 0));
	const uint64 B = R.World.AddTarget(FVector(4.7, 7.5, 0));   // hors du Sceau, à portée des flammèches
	R.AddStat(TEXT("ember_count_add"), 1.f);
	R.Next.bSkillPressed = true;
	R.Step();
	R.Wait(120);
	BS_EQ("Une flammèche par pulsation, hors du Sceau d'abord", R.World.CountTag(TEXT("flammeche"), B), 4);
	BS_EQ("Aucune sur la cible du Sceau", R.World.CountTag(TEXT("flammeche"), A), 0);
	BS_NEAR("9 dégâts", R.World.FirstTag(TEXT("flammeche")).Damage, 9.0, 1e-4);
	BS_NEAR("Les flammèches ne chargent pas l'ultime", R.Kit.GetGauge().Charge, 4 * 0.5, 1e-4);

	FRig U;
	U.Kit.SetSpecialCount(TEXT("unique_seal_burst"), 1);
	U.World.AddTarget(FVector(4, 0, 0));
	U.Next.bSkillPressed = true;
	U.Step();
	U.Wait(100);
	BS_NEAR("Sceau fini : détonation 40 + 4 × 25", U.DamageOf(TEXT("detonation_braise")), 140.0, 1e-3);
	BS_PASS;
}

// --- Éventail d'éclats --------------------------------------------------------------------------------------------

namespace
{
	/** Garde le clic jusqu'à la charge pleine de l'Éventail ; vrai si elle y arrive. */
	bool SevereChargeFully(FRig& R)
	{
		R.Next.bAttackPressed = true;
		R.Next.bAttackHeld = true;
		for (int32 I = 0; I < 300 && !(R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f); ++I) { R.Step(); }
		return R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f;
	}
}

// Le jeu relâche le clic à la place du joueur : cartes, pause, fin de partie
BS_TEST(FBSSevereAbandonTest, "BestSlayer.Severe.Charge.AbandonThrowsNothing")
{
	for (const bool bStillHeld : {false, true})
	{
		FRig R;
		BS_TRUE("Charge pleine", SevereChargeFully(R));
		R.Kit.AbandonCharge();
		R.Next.bAttackHeld = bStillHeld; // clic lâché par le jeu, ou encore tenu au retour du menu
		R.Wait(90);
		BS_FALSE("Charge perdue, et le clic tenu ne la relance pas", R.Kit.IsCharging());
		BS_EQ("Annulation annoncée", R.Count(EBSSevereEvent::Special, TEXT("charge_cancel")), 1);
		R.Next.bAttackHeld = false;
		R.Step();
		BS_EQ("Aucun éclat", R.Kit.GetBolts().Num(), 0);
		BS_TRUE("La charge suivante se remplit", SevereChargeFully(R));
		R.Next.bAttackHeld = false;
		R.Step();
		BS_TRUE("Et part", R.Kit.GetBolts().Num() > 0);
	}
	BS_PASS;
}

BS_TEST(FBSSevereStandDownTest, "BestSlayer.Severe.MatchEnd.NothingFires")
{
	FRig R;
	const uint64 Front = R.World.AddTarget(FVector(8, 0, 0));
	R.FillUltimate();
	R.Next.bUltimatePressed = true;
	R.Step();
	R.Wait(5);
	BS_TRUE("Ultime en préparation", R.Kit.IsUltimateWindup());
	R.Kit.StandDown();
	R.Wait(180);
	BS_FALSE("Plus de préparation", R.Kit.IsUltimateWindup());
	BS_EQ("Annulation annoncée une fois", R.Count(EBSSevereEvent::UltimateCancel), 1);
	BS_EQ("La Couronne ne part pas", R.World.CountTag(TEXT("couronne"), Front), 0);
	BS_EQ("Croissants revenus", R.Kit.GetCrescents().ReadyCount(), 2);
	R.FillUltimate();
	R.Next.bUltimatePressed = true;
	R.Step();
	R.Wait(110);
	BS_EQ("Partie suivante : l'ultime marche", R.World.CountTag(TEXT("couronne"), Front), 1);
	FRig L;
	BS_TRUE("Charge pleine", SevereChargeFully(L));
	L.Next.bAttackHeld = false;
	L.Kit.StandDown();
	L.Wait(30);
	BS_EQ("L'Éventail ne part pas", L.Kit.GetBolts().Num(), 0);
	// Déjà partis à la fin : éclats de l'Éventail, puis Sceau, puis ultime
	FRig B;
	B.World.AddTarget(FVector(8, 0, 0));
	BS_TRUE("Charge pleine", SevereChargeFully(B));
	B.Next.bAttackHeld = false;
	B.Wait(4);
	BS_TRUE("Éclats en vol", B.Kit.GetBolts().Num() > 0);
	int32 Struck = B.World.Log.Num();
	B.Kit.StandDown();
	B.Wait(120);
	BS_EQ("Les éclats ne touchent plus", B.World.Log.Num(), Struck);
	BS_TRUE("Chaque éclat s'éteint à l'image", B.Count(EBSSevereEvent::Fizzle) > 0);
	BS_EQ("Arrêt annoncé une fois", B.Count(EBSSevereEvent::StandDown), 1);
	FRig Z;
	Z.World.AddTarget(FVector(4, 0, 0));
	Z.Next.bSkillPressed = true;
	Z.Step();
	BS_TRUE("Sceau posé", Z.Kit.IsSealActive());
	Struck = Z.World.Log.Num();
	Z.Kit.StandDown();
	Z.Wait(120);
	BS_EQ("Le Sceau ne brûle plus", Z.World.Log.Num(), Struck);
	BS_EQ("Sceau effacé, annoncé une fois", Z.Count(EBSSevereEvent::SealCleared), 1);
	FRig W;
	const uint64 Far = W.World.AddTarget(FVector(9, 0, 0));
	W.FillUltimate();
	W.Next.bUltimatePressed = true;
	for (int32 I = 0; I < 200 && W.Count(EBSSevereEvent::UltimateWave) == 0; ++I) { W.Step(); }
	BS_EQ("Couronne partie", W.Count(EBSSevereEvent::UltimateWave), 1);
	Struck = W.World.Log.Num();
	W.Kit.StandDown();
	W.Wait(180);
	BS_EQ("La Couronne partie ne touche plus", W.World.Log.Num(), Struck);
	BS_EQ("Couronne arrêtée avant la cible", W.World.CountTag(TEXT("couronne"), Far), 0);
	BS_EQ("Croissants revenus en orbite", W.Kit.GetCrescents().ReadyCount(), 2);
	// Bûcher annoncé et seconde vague attendue : ni l'un ni l'autre n'arrivent
	FRig Y;
	Y.AddStat(TEXT("couronne_echo_mult"), 0.5f);
	Y.Kit.SetSpecialCount(TEXT("crown_pyres"), 1);
	const uint64 Close = Y.World.AddTarget(FVector(5, 0, 0));
	Y.FillUltimate();
	Y.Next.bUltimatePressed = true;
	for (int32 I = 0; I < 200 && Y.Count(EBSSevereEvent::PyrePlanted) == 0; ++I) { Y.Step(); }
	BS_EQ("Bûcher annoncé", Y.Count(EBSSevereEvent::PyrePlanted), 1);
	const int32 Waves = Y.Count(EBSSevereEvent::UltimateWave);
	Y.Kit.StandDown();
	Y.Wait(180);
	BS_EQ("Le bûcher ne s'embrase pas", Y.World.CountTag(TEXT("bûcher"), Close), 0);
	BS_EQ("Pas de seconde vague", Y.Count(EBSSevereEvent::UltimateWave), Waves);
	BS_PASS;
}

BS_TEST(FBSSevereFanTest, "BestSlayer.Severe.Charge.FullFanPiercesAndBlastsOnce")
{
	FRig R;
	R.AddStat(TEXT("crescent_count_add"), 2.f);   // 3 éclats : celui du milieu part droit devant
	const uint64 A = R.World.AddTarget(FVector(3, 0, 0));
	const uint64 B = R.World.AddTarget(FVector(6.5, 0, 0));
	R.Next.bAttackHeld = true;
	R.Next.bAttackPressed = true;
	R.Step();
	for (int32 I = 0; I < 200 && R.Kit.ChargeRatio() < 1.f; ++I) { R.Step(); }
	BS_TRUE("Charge pleine", R.Kit.IsCharging());
	BS_EQ("Indice charge prête", R.Count(EBSSevereEvent::ComboCue, TEXT("charge_ready")), 1);
	BS_EQ("Indice charge pleine", R.Count(EBSSevereEvent::ComboCue, TEXT("charge_full")), 1);
	const int32 ComboBefore = R.World.CountTag(TEXT("combo"));
	R.Next.bAttackHeld = false;
	R.Step();
	BS_EQ("Trois éclats", R.Kit.GetBolts().Num(), 3);
	R.Wait(40);
	BS_EQ("Le clic de départ a lancé un croissant", ComboBefore, R.World.CountTag(TEXT("combo")));
	BS_NEAR("28 dégâts à pleine charge", R.World.FirstTag(TEXT("eventail")).Damage, 28.0, 1e-4);
	BS_NEAR("Explosion 30", R.World.FirstTag(TEXT("eventail_explosion")).Damage, 30.0, 1e-4);
	BS_TRUE("Les éclats traversent la première cible", R.World.CountTag(TEXT("eventail"), A) >= 1
		&& R.World.CountTag(TEXT("eventail"), B) >= 1);
	BS_EQ("Une explosion par éclat", R.Count(EBSSevereEvent::Eruption, TEXT("fan")), 3);
	BS_TRUE("Les éclats posent des braises", R.Kit.BraiseCount(A) >= 1);
	BS_PASS;
}

BS_TEST(FBSSevereChargeCancelTest, "BestSlayer.Severe.Charge.EarlyReleaseAndHitCancel")
{
	FRig R;
	R.Next.bAttackHeld = true;
	R.Next.bAttackPressed = true;
	R.Step();
	for (int32 I = 0; I < 60 && !R.Kit.IsCharging(); ++I) { R.Step(); }
	BS_TRUE("Charge commencée", R.Kit.IsCharging());
	R.Wait(5);
	R.Next.bAttackHeld = false;
	R.Step();
	BS_EQ("Relâché trop tôt : rien", R.Kit.GetBolts().Num(), 0);
	BS_EQ("Geste annulé", R.Count(EBSSevereEvent::Special, TEXT("charge_cancel")), 1);

	R.Wait(60);
	R.Next.bAttackHeld = true;
	R.Next.bAttackPressed = true;
	R.Step();
	for (int32 I = 0; I < 90 && !R.Kit.IsCharging(); ++I) { R.Step(); }
	FBSHeroIncomingHit H;
	H.Damage = 10.f;
	H.Knockback = 6.f;
	H.From = FVector(1, 0, 0);
	H.bInterrupts = true;
	const FBSHeroHurtResult Res = R.Kit.ReceiveHit(H);
	BS_TRUE("Coup reçu", Res.Taken > 0);
	BS_FALSE("Charge perdue", R.Kit.IsCharging());
	BS_NEAR("Jauge : 1 par 5 PV perdus", R.Kit.GetGauge().Charge, 2.0, 1e-4);
	R.Wait(30);
	BS_FALSE("Le clic tenu ne relance pas la charge", R.Kit.IsCharging());
	BS_PASS;
}

// --- Dash et Comète -----------------------------------------------------------------------------------------------

BS_TEST(FBSSevereDashStrikeTest, "BestSlayer.Severe.Dash.CometHitsOnceCarriesSealAndOpensCombo")
{
	FRig R;
	R.Next.AimPitchDeg = -30.f;
	R.Next.bSkillPressed = true;
	R.Step();
	const FVector Before = R.Kit.SealCenter();
	const uint64 E = R.World.AddTarget(FVector(4.5, 0, 0));
	R.Next.MoveDir = FVector(1, 0, 0);
	R.Next.bDashPressed = true;
	R.Step();
	R.Step();
	BS_TRUE("Invulnérable pendant le dash", R.Kit.IsInvulnerable() && R.Kit.GetBody().IsDashing());
	R.Click();
	BS_TRUE("Comète", R.Kit.IsLunging() && R.Kit.IsInvulnerable());
	// Le dash est fini, la ruée le prolonge : un coup évité pendant elle est lu comme pendant le dash
	FBSHeroIncomingHit Evaded;
	Evaded.Damage = 10.f;
	const FBSHeroHurtResult Read = R.Kit.ReceiveHit(Evaded);
	BS_TRUE("Coup évité et lu pendant la Comète", Read.bEvaded && Read.bReadDodge && !R.Kit.GetBody().IsDashing());
	BS_FALSE("Une seule esquive lue par dash", R.Kit.ReceiveHit(Evaded).bReadDodge);
	R.Wait(R.C().DashAttackStrikeTicks);
	BS_FALSE("Fin de la ruée", R.Kit.IsLunging());
	BS_EQ("Une touche par cible", R.World.CountTag(TEXT("dash_attack"), E), 1);
	BS_NEAR("Dégâts de la Comète", R.World.FirstTag(TEXT("dash_attack")).Damage, R.C().DashAttackDamage, 1e-4);
	BS_EQ("Braise au contact", R.World.CountTag(TEXT("braise_dash"), E), 1);
	BS_NEAR("Sceau entraîné de 3 m, une fois", R.Kit.SealCenter().X - Before.X, 3.0, 1e-3);
	BS_EQ("Indice Sceau porté", R.Count(EBSSevereEvent::ComboCue, TEXT("seal_carry")), 1);
	R.Wait(R.C().DashAttackRecoverTicks + 1);
	BS_EQ("Enchaînement ouvert", R.Count(EBSSevereEvent::ComboCue, TEXT("dash_followup")), 1);
	BS_FALSE("Libre après la récupération", R.Kit.IsAttacking());
	BS_PASS;
}

BS_TEST(FBSSevereDashRulesTest, "BestSlayer.Severe.Dash.CancelsComboRechargesAndReadsHits")
{
	FRig R;
	R.Click();
	R.Next.MoveDir = FVector(0, 1, 0);
	R.Next.bDashPressed = true;
	R.Step();
	BS_FALSE("Le dash coupe le coup", R.Kit.IsAttacking());
	BS_TRUE("Dash parti", R.Kit.GetBody().IsDashing());
	R.Step();
	BS_NEAR("Dash à droite", R.Kit.GetMove().Velocity.Y, R.C().Body.DashSpeed, 1e-2);
	FBSHeroIncomingHit H;
	H.Damage = 10.f;
	H.bInterrupts = true;
	const FBSHeroHurtResult Read = R.Kit.ReceiveHit(H);
	BS_TRUE("Coup esquivé et lu", Read.bEvaded && Read.bReadDodge);
	BS_TRUE("Prochain coup renforcé", R.Kit.DamageStat() > 1.f);
	R.World.AddTarget(FVector(0, 6, 0));
	R.Next.AimYawDeg = 90.f;
	R.Wait(10);
	R.Click();
	R.Wait(40);
	BS_TRUE("Bonus dépensé au premier coup porté", R.World.Log.Num() > 0 && R.Kit.DamageStat() == 1.f);
	BS_PASS;
}

// --- Élévation et Frappe céleste ----------------------------------------------------------------------------------

BS_TEST(FBSSevereRiseTest, "BestSlayer.Severe.Air.RiseFallsSoftlyAndLandsOnce")
{
	FRig R;
	R.Next.bJumpPressed = true;
	R.Step();
	double Top = 0.0;
	double Fall = 0.0;
	for (int32 I = 0; I < 240 && !(R.bGrounded && I > 2); ++I)
	{
		R.Step();
		Top = FMath::Max(Top, R.Pos.Z);
		Fall = FMath::Min(Fall, R.Vel.Z);
	}
	BS_TRUE("Montée d'environ v²/2g", Top > 1.2 && Top < 1.6);
	BS_TRUE("Chute plafonnée", Fall >= -static_cast<double>(R.C().FallSpeedMax) - 1e-6);
	R.Wait(3);
	BS_EQ("Une seule pose", R.Count(EBSSevereEvent::Landed), 1);
	BS_EQ("Une seule élévation", R.Count(EBSSevereEvent::Rise), 1);
	BS_PASS;
}

BS_TEST(FBSSevereAirCastTest, "BestSlayer.Severe.Air.SkyStrikeHitsAheadOncePerRise")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(3.2, 0, 0));
	R.Next.bJumpPressed = true;
	R.Step();
	R.Wait(6);
	R.Click();
	BS_TRUE("Frappe céleste", R.Kit.IsAirCasting());
	const double Height = R.Pos.Z;
	R.Wait(R.C().AirCastImpactTick - 2);
	BS_EQ("Pas encore d'impact", R.World.CountTag(TEXT("plunge")), 0);
	R.Step();
	BS_EQ("Impact au tick prévu", R.World.CountTag(TEXT("plunge"), E), 1);
	BS_NEAR("Suspendue", R.Pos.Z, Height, 1e-6);
	BS_NEAR("28 dégâts", R.World.FirstTag(TEXT("plunge")).Damage, 28.0, 1e-4);
	R.Wait(R.C().AirCastHoverTicks - R.C().AirCastImpactTick);
	BS_FALSE("Finie", R.Kit.IsAirCasting());
	BS_TRUE("Descente douce", R.Vel.Z < 0.0 && R.Vel.Z >= -1.21);
	R.Click();
	BS_FALSE("Une seule par envol", R.Kit.IsAirCasting());
	BS_PASS;
}

BS_TEST(FBSSevereEmberRiseTest, "BestSlayer.Severe.Combos.JumpDuringComboRepels")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(1.5, 0, 0));
	R.Click();
	R.Next.bJumpPressed = true;
	R.Step();
	BS_EQ("Envol de braise", R.World.CountTag(TEXT("envol_braise"), E), 1);
	FRig Plain;
	Plain.World.AddTarget(FVector(1.5, 0, 0));
	Plain.Next.bJumpPressed = true;
	Plain.Step();
	BS_EQ("Saut simple : rien", Plain.World.CountTag(TEXT("envol_braise")), 0);
	BS_PASS;
}

BS_TEST(FBSSevereAirDetonateTest, "BestSlayer.Severe.Augments.SkyStrikeDetonatesFarSeal")
{
	FRig R;
	BS_TRUE("Chute ardente connue", R.AddStat(TEXT("air_detonate"), 1.f));
	R.Next.bSkillPressed = true;
	R.Next.AimYawDeg = 180.f;
	R.Step();
	R.Next.AimYawDeg = 0.f;
	R.Next.bJumpPressed = true;
	R.Step();
	R.Wait(2);
	R.Click();
	const float Left = R.Kit.GetBody().SkillCooldownLeft();
	R.Wait(R.C().AirCastImpactTick);
	BS_FALSE("Sceau détoné derrière elle", R.Kit.IsSealActive());
	BS_EQ("Éruption", R.Count(EBSSevereEvent::Eruption, TEXT("detonation")), 1);
	BS_NEAR("1 s rendue", Left - R.Kit.GetBody().SkillCooldownLeft(), 1.0 + R.C().AirCastImpactTick / 60.0, 0.02);
	BS_PASS;
}

// --- Ultime -------------------------------------------------------------------------------------------------------

BS_TEST(FBSSevereUltimateTest, "BestSlayer.Severe.Ultimate.CrownWaveHitsConeOnce")
{
	FRig R;
	const uint64 Front = R.World.AddTarget(FVector(8, 0, 0));
	const uint64 Behind = R.World.AddTarget(FVector(-3, 0, 0));
	R.Next.bUltimatePressed = true;
	R.Step();
	BS_FALSE("Jauge vide : refusé", R.Kit.IsUltimateWindup());
	R.FillUltimate();
	R.Next.bUltimatePressed = true;
	R.Step();
	BS_TRUE("Préparation invulnérable", R.Kit.IsUltimateWindup() && R.Kit.IsInvulnerable());
	BS_NEAR("Jauge vidée", R.Kit.GetGauge().Charge, 0.0, 1e-6);
	int32 Ticks = 0;
	while (R.Kit.IsUltimateWindup() && Ticks < 100) { R.Step(); ++Ticks; }
	BS_EQ("43 ticks de préparation (0,7 s, comme Godot)", Ticks, 43);
	R.Wait(60);
	BS_EQ("Devant : une touche", R.World.CountTag(TEXT("couronne"), Front), 1);
	BS_EQ("Derrière : rien", R.World.CountTag(TEXT("couronne"), Behind), 0);
	BS_NEAR("95 dégâts", R.World.FirstTag(TEXT("couronne")).Damage, 95.0, 1e-3);
	BS_NEAR("L'ultime ne recharge pas la jauge", R.Kit.GetGauge().Charge, 0.0, 1e-6);
	BS_EQ("Croissants revenus", R.Kit.GetCrescents().ReadyCount(), 2);
	BS_PASS;
}

BS_TEST(FBSSevereUltimateAugmentsTest, "BestSlayer.Severe.Augments.DoubleCrownPyresAndSealedCrown")
{
	FRig R;
	BS_TRUE("Double couronne connue", R.AddStat(TEXT("couronne_echo_mult"), 0.5f));
	const float Scale = R.Kit.GetStats().Get(TEXT("couronne_echo_mult"));
	R.Kit.SetSpecialCount(TEXT("crown_pyres"), 1);
	const uint64 E = R.World.AddTarget(FVector(5, 0, 0));
	R.FillUltimate();
	R.Next.bUltimatePressed = true;
	R.Step();
	while (R.Kit.IsUltimateWindup()) { R.Step(); }
	R.Wait(90);
	BS_EQ("Deux vagues", R.World.CountTag(TEXT("couronne"), E), 2);
	BS_NEAR("Seconde vague réduite", R.DamageOf(TEXT("couronne")), 95.0 * (1.0 + Scale), 1e-2);
	BS_EQ("Un bûcher", R.World.CountTag(TEXT("bûcher"), E), 1);
	BS_NEAR("Bûcher", R.DamageOf(TEXT("bûcher")), 95.0 * R.C().PyreDamageRatio, 1e-2);

	FRig S;
	S.World.AddTarget(FVector(4, 0, 0));
	S.FillUltimate();
	S.Next.bUltimatePressed = true;
	S.Step();
	S.Wait(20);
	BS_FALSE("Pas de Sceau pendant la préparation", S.Kit.IsSealActive());
	FRig T;
	T.AddStat(TEXT("braise_pulses_add"), 4.f);
	T.World.AddTarget(FVector(4, 0, 0));
	T.FillUltimate();
	T.Next.bSkillPressed = true;
	T.Step();
	T.Next.bUltimatePressed = true;
	T.Step();
	T.Wait(80);
	BS_EQ("Couronne scellée", T.World.CountTag(TEXT("couronne_scellee")), 1);
	BS_EQ("Indice", T.Count(EBSSevereEvent::ComboCue, TEXT("sealed_crown")), 1);
	BS_PASS;
}

// --- Combos croissants × Sceau × Éventail -------------------------------------------------------------------------

BS_TEST(FBSSevereBurningReturnTest, "BestSlayer.Severe.Combos.ReturnThroughSealBurns")
{
	FRig R;
	// Sceau à 1,5 m (réduit) entre elle et le croissant posé à 6,4 m
	R.AddStat(TEXT("braise_radius_mult"), -0.6f, EBSStatLayer::Add);
	const uint64 E = R.World.AddTarget(FVector(2.5, 0, 0));
	R.Next.AimPitchDeg = 0.f;
	R.Click();
	R.Wait(20);
	R.Next.AimPitchDeg = -28.f;
	R.Next.bSkillPressed = true;
	R.Step();
	const int32 Start = R.Kit.SealPulsesLeft();
	R.Wait(60);
	BS_TRUE("Sceau posé", Start > 0);
	BS_EQ("Retour brûlant", R.Count(EBSSevereEvent::ComboCue, TEXT("burning_return")), 1);
	BS_EQ("Une brûlure par retour", R.World.CountTag(TEXT("retour_brulant"), E), 1);
	BS_NEAR("20 dégâts", R.World.FirstTag(TEXT("retour_brulant")).Damage, 20.0, 1e-4);
	BS_EQ("Une pulsation prise", R.Count(EBSSevereEvent::SealPulse), 3);
	BS_PASS;
}

// --- Coups reçus, mort, base commune ------------------------------------------------------------------------------

BS_TEST(FBSSevereDeathTest, "BestSlayer.Severe.Hurt.DeathClearsKitAndRespawnRestores")
{
	FRig R;
	R.Next.bSkillPressed = true;
	R.Step();
	R.Click();
	FBSHeroIncomingHit H;
	H.Damage = 9999.f;
	H.From = FVector(1, 0, 0);
	const FBSHeroHurtResult Res = R.Kit.ReceiveHit(H);
	BS_TRUE("Morte", Res.bDied && R.Kit.GetBody().IsDead());
	BS_FALSE("Sceau éteint", R.Kit.IsSealActive());
	BS_FALSE("Coup coupé", R.Kit.IsAttacking());
	R.Click();
	BS_FALSE("Morte : n'attaque pas", R.Kit.IsAttacking());
	BS_EQ("Événement de mort", R.Count(EBSSevereEvent::Died), 1);
	R.Kit.Respawn();
	BS_NEAR("PV pleins", R.Kit.GetBody().GetHealth(), 83.0, 1e-4);
	R.Click();
	BS_TRUE("Rejoue", R.Kit.IsAttacking());
	BS_PASS;
}

BS_TEST(FBSSevereHurtHookGaugeTest, "BestSlayer.Severe.Hurt.ShieldedHitCutsAttackAndFillsGaugeLess")
{
	// Bouclier de 30 (Égide, carte…) : la jauge d'ultime ne compte que les dégâts passés, le coup interrompt quand même
	struct FSevereTestWard : public IBSHeroHurtHook
	{
		float Left = 30.f;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			const float Passed = FMath::Max(Hurt.Damage - Left, 0.f);
			Left = FMath::Max(Left - Hurt.Damage, 0.f);
			return Passed;
		}
	};
	FSevereTestWard Ward;
	FRig R;
	R.Kit.GetBody().SetArmor(0.f);
	R.Kit.GetBody().AddHurtHook(&Ward);
	R.Click();
	BS_TRUE("Attaque en cours", R.Kit.IsAttacking());
	FBSHeroIncomingHit H;
	H.Damage = 30.f;
	H.From = FVector(1, 0, 0);
	const float Before = R.Kit.GetGauge().Charge;
	const FBSHeroHurtResult Res = R.Kit.ReceiveHit(H);
	BS_TRUE("Tout absorbé, mais le coup porte", Res.bLanded && Res.Taken == 0);
	BS_NEAR("Jauge inchangée", R.Kit.GetGauge().Charge, Before, 0.0);
	BS_FALSE("Attaque coupée", R.Kit.IsAttacking());
	R.Kit.GetBody().RemoveHurtHook(&Ward);
	R.Kit.Respawn();
	R.Kit.ReceiveHit(H);
	BS_TRUE("Sans bouclier : la jauge monte", R.Kit.GetGauge().Charge > Before);
	BS_PASS;
}

BS_TEST(FBSSevereRespawnTest, "BestSlayer.Severe.Hurt.RespawnIsPlacedAndInvulnerable")
{
	FRig R;
	R.Wait(30);
	FBSHeroIncomingHit H;
	H.Damage = 9999.f;
	H.From = FVector(1, 0, 0);
	R.Kit.ReceiveHit(H);
	const FVector At(50, 20, 0);
	R.Kit.Respawn(2.f, 0.5f);
	R.Kit.PlaceAt(At, 90.f);
	BS_NEAR("Relevée à la moitié des PV", R.Kit.GetBody().GetHealth(), 41.5, 1e-4);
	BS_EQ("2 s d'invulnérabilité", R.Kit.GetBody().HurtIframesLeft(), 120);
	for (const FBSSevereCrescents::FFragment& F : R.Kit.GetCrescents().GetFragments())
	{
		BS_TRUE("Croissants déjà autour d'elle", (F.Pos - At).Size() < 3.0 && (F.LastPos - F.Pos).Size() < 1e-6);
	}
	H.Damage = 10.f;
	BS_EQ("Touchée juste après : rien", R.Kit.ReceiveHit(H).Taken, 0);
	R.Pos = At;
	R.Wait(121);
	BS_TRUE("Protection finie : le coup porte", R.Kit.ReceiveHit(H).Taken > 0);
	BS_PASS;
}

BS_TEST(FBSSevereStatInFlightTest, "BestSlayer.Severe.Crescents.StatChangeKeepsFlight")
{
	FRig R;
	R.Click();
	R.Wait(12);
	const TArray<FBSSevereCrescents::FFragment> Before = R.Kit.GetCrescents().GetFragments();
	int32 Flying = 0;
	for (const FBSSevereCrescents::FFragment& F : Before) { Flying += F.Phase != FBSSevereCrescents::EPhase::Orbit ? 1 : 0; }
	BS_TRUE("Un croissant est parti", Flying > 0);
	R.AddStat(TEXT("damage_mult"), 0.2f, EBSStatLayer::Add);
	for (int32 I = 0; I < Before.Num(); ++I)
	{
		BS_NEAR("Course gardée", (R.Kit.GetCrescents().GetFragments()[I].Pos - Before[I].Pos).Size(), 0.0, 1e-9);
	}
	BS_PASS;
}

BS_TEST(FBSSevereHoverTest, "BestSlayer.Severe.Crescents.FollowFloatingModel")
{
	FRig R;
	double Low = 10.0;
	double High = -10.0;
	for (int32 T = 0; T < 600; ++T)
	{
		R.Step();
		Low = FMath::Min(Low, static_cast<double>(R.Kit.HoverLift()));
		High = FMath::Max(High, static_cast<double>(R.Kit.HoverLift()));
	}
	BS_TRUE("Flotte autour de 0,22 m", Low > 0.18 && Low < 0.21 && High > 0.23 && High < 0.26);
	FBSHeroIncomingHit H;
	H.Damage = 9999.f;
	R.Kit.ReceiveHit(H);
	R.Wait(90);
	BS_NEAR("Morte : posée au sol", R.Kit.HoverLift(), 0.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSSevereHighAimTest, "BestSlayer.Severe.Seal.AimFromHighLedge")
{
	FRig R;
	R.Pos = FVector(0, 0, 10);
	R.Next.AimPitchDeg = -70.f;
	R.Step();
	// Hauteur réelle 11,2 m : 11,2 / tan 70° = 4,08 m, et non 1,5 m comme avec un sol introuvable
	BS_NEAR("Point sous le viseur", R.Kit.AimGroundDistance(6.f, R.World), 4.08, 0.05);
	BS_PASS;
}

BS_TEST(FBSSevereStatsSyncTest, "BestSlayer.Severe.Stats.HealthFollowsMax")
{
	FRig R;
	R.AddStat(TEXT("max_health"), 20.f);
	BS_NEAR("PV max 103", R.Kit.GetBody().GetMaxHealth(), 103.0, 1e-4);
	BS_NEAR("PV suivent", R.Kit.GetBody().GetHealth(), 103.0, 1e-4);
	R.Kit.GetStats().RemoveSource(TEXT("test"));
	R.Kit.SyncStats();
	BS_NEAR("PV bornés", R.Kit.GetBody().GetHealth(), 83.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSSevereGaugeEventsTest, "BestSlayer.Severe.Ultimate.KillsAndInterruptsFillGauge")
{
	FRig R;
	const uint64 E = R.World.AddTarget(FVector(6, 0, 0), 5.f);
	R.World.Find(E)->bWindingUp = true;
	R.Click();
	R.Wait(40);
	BS_NEAR("Touche 0,5 + interruption 10 + mort 1", R.Kit.GetGauge().Charge, 11.5, 1e-4);
	R.Kit.CreditItemHit(TEXT("kill_burst"), true);
	BS_NEAR("Un effet d'objet charge comme un coup : +0,5 et +1", R.Kit.GetGauge().Charge, 13.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSSevereFeelTest, "BestSlayer.Severe.Feel.TiersFollowFeedbackKeys")
{
	FRig R;
	R.World.bCrit = true;
	R.World.AddTarget(FVector(6, 0, 0));
	R.Click();
	R.Wait(30);
	bool bFound = false;
	for (const FBSSevereEventData& Ev : R.All)
	{
		if (Ev.Type == EBSSevereEvent::Feel && !bFound)
		{
			bFound = true;
			BS_TRUE("Critique : palier crit", Ev.Name == TEXT("crit") && Ev.Name2 == TEXT("crit") && Ev.Name3 == TEXT("crit"));
		}
	}
	BS_TRUE("Ressenti émis", bFound);
	BS_PASS;
}

BS_TEST(FBSSevereCooldownCutTest, "BestSlayer.Severe.Common.CooldownCutAndCeil")
{
	BS_NEAR("Coupe normale", FBSHeroBody::CooldownAfterCut(3.f, 0.45f, 1.f), 2.55, 1e-5);
	BS_NEAR("Plancher", FBSHeroBody::CooldownAfterCut(1.2f, 0.45f, 1.f), 1.0, 1e-5);
	BS_NEAR("Déjà sous le plancher", FBSHeroBody::CooldownAfterCut(0.6f, 0.45f, 1.f), 0.6, 1e-5);
	BS_NEAR("Coupe négative : rien", FBSHeroBody::CooldownAfterCut(2.f, -1.f, 0.f), 2.0, 1e-5);
	BS_EQ("0,7 s = 42 ticks", FBSHeroBody::SecondsToCooldownTicks(0.7f), 42);
	BS_EQ("0,71 s arrondi au-dessus", FBSHeroBody::SecondsToCooldownTicks(0.705f), 43);
	BS_PASS;
}

BS_TEST(FBSSevereDeterminismTest, "BestSlayer.Severe.Sim.SameInputsSameResult")
{
	FRig A;
	FRig B;
	FRig* Rigs[] = {&A, &B};
	for (FRig* R : Rigs)
	{
		R->AddStat(TEXT("ember_count_add"), 2.f);
		R->AddStat(TEXT("shard_count_add"), 3.f);
		for (int32 I = 0; I < 6; ++I) { R->World.AddTarget(FVector(3.0 + I, (I % 3) - 1.0, 0)); }
		for (int32 T = 0; T < 900; ++T)
		{
			R->Next.bAttackPressed = T % 11 == 0;
			R->Next.bSkillPressed = T % 97 == 0;
			R->Next.bDashPressed = T % 131 == 0;
			R->Next.bJumpPressed = T % 173 == 0;
			R->Next.bUltimatePressed = T == 400;
			R->Next.MoveDir = FVector((T / 60) % 2 == 0 ? 1.0 : -1.0, 0, 0);
			if (T == 399) { R->FillUltimate(); }
			R->Step();
		}
	}
	BS_EQ("Même nombre de coups", A.World.Log.Num(), B.World.Log.Num());
	BS_TRUE("Une vraie partie", A.World.Log.Num() > 50);
	bool bSame = A.World.Log.Num() == B.World.Log.Num() && (A.Pos - B.Pos).Size() == 0.0;
	for (int32 I = 0; bSame && I < A.World.Log.Num(); ++I)
	{
		bSame = A.World.Log[I].Target == B.World.Log[I].Target && A.World.Log[I].Hit.Damage == B.World.Log[I].Hit.Damage
			&& A.World.Log[I].Hit.Tag == B.World.Log[I].Hit.Tag;
	}
	BS_TRUE("Coups identiques", bSame);
	BS_PASS;
}

#endif
