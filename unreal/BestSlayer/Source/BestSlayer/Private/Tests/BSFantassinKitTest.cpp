// Tests du kit du Fantassin (Combat/BSFantassinKit) sur les VRAIES données : lame boomerang, rappel, Emprise, Tempête
// dévorante, jauge, objets liés. Monde : BSFakeHeroWorld.h (sol plat, cibles = cylindres).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Fantassin; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh fantassin

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSCombatTestUtil.h"
#include "Core/BSHoldLatch.h"
#include "BSFakeHeroWorld.h"
#include "BSHeroTestData.h"
#include "Combat/BSFantassinKit.h"
#include "Hero/Common/BSFlatJson.h"

namespace BSFantassinKitTestUtil
{
	inline bool LoadConfig(FBSFantassinConfig& Out, TArray<FString>& Errors)
	{
		FBSFlatJson Hero, Feedback, Loot;
		return BSHeroTestData::Load(TEXT("heroes/fantassin.json"), Hero) && BSHeroTestData::Load(TEXT("feedback.json"), Feedback)
			&& BSHeroTestData::Load(TEXT("loot_items.json"), Loot) && FBSFantassinConfig::Load(Hero, Feedback, Loot, Out, Errors);
	}

	inline int32 Ticks60(float Seconds) { return FMath::RoundToInt(Seconds * 60.f); }

	/** Le faux monde, plus le journal des attirances du Ressac. */
	struct FWorld : public FBSFakeHeroWorld
	{
		TArray<uint64> Pulled;
		TArray<uint64> Heroes;
		virtual bool IsHero(uint64 Id) const override { return Heroes.Contains(Id); }
		virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override { Pulled.Add(Id); }
	};

	/** Le Fantassin complet (combat + kit) dans l'ordre d'un vrai tick ; le héros reste au sol à sa place. */
	struct FFantassinRig
	{
		FBSHeroCombat Combat;
		FBSFantassinKit Kit;
		FWorld World;
		FBSCombatTickInput Next;
		FVector Pos = FVector(0, 0, 0);
		bool bSkill = false;
		bool bUltimate = false;
		TArray<FBSFantassinEventData> All;
		TArray<FBSCombatEventData> CombatLog;

		FFantassinRig()
		{
			Combat.Configure(BSCombatTestUtil::FantassinConfig());
			FBSFantassinConfig C;
			TArray<FString> Errors;
			LoadConfig(C, Errors);
			Kit.Configure(C);
			Next.bGrounded = true;
		}
		const FBSFantassinConfig& C() const { return Kit.GetConfig(); }
		void Step()
		{
			Next.Position = Pos;
			Kit.PreTick(Pos, Combat, World);
			Combat.BeginTick(Next);
			Kit.Act(Next, bSkill, bUltimate, Combat, World);
			Combat.EndTick(Next);
			Kit.TickBlades(Pos, Combat, World);
			for (const FBSCombatEventData& E : Combat.GetEvents()) { CombatLog.Add(E); }
			for (const FBSFantassinEventData& E : Kit.GetEvents()) { All.Add(E); }
			Kit.ClearEvents();
			Next.bAttackPressed = Next.bDashPressed = Next.bJumpPressed = bSkill = bUltimate = false;
		}
		void Run(int32 N) { for (int32 I = 0; I < N; ++I) { Step(); } }
		void Skill() { bSkill = true; Step(); }
		void Ultimate() { bUltimate = true; Step(); }
		int32 Count(EBSFantassinEvent Type) const
		{
			int32 N = 0;
			for (const FBSFantassinEventData& E : All) { N += E.Type == Type ? 1 : 0; }
			return N;
		}
		int32 CountCombat(EBSCombatEvent Type) const
		{
			int32 N = 0;
			for (const FBSCombatEventData& E : CombatLog) { N += E.Type == Type ? 1 : 0; }
			return N;
		}
		/** Pose N marques par des coups de combo. */
		void Mark(uint64 Id, int32 N)
		{
			for (int32 I = 0; I < N; ++I) { Kit.OnMeleeLanded(Id, EBSHitTag::Combo, Combat, World); }
		}
	};
}

using namespace BSFantassinKitTestUtil;

BS_TEST(FBSFantassinKitConfigTest, "BestSlayer.Fantassin.Reglages")
{
	FBSFantassinConfig C;
	TArray<FString> Errors;
	BS_TRUE("JSON lus sans erreur", LoadConfig(C, Errors) && Errors.Num() == 0);
	BS_TRUE("recharge", C.Cooldown > 0.f);
	BS_TRUE("portée", C.Range > 0.f);
	BS_TRUE("lames de l'ultime", C.UltBlades > 0);
	BS_TRUE("étiquette de l'ultime", C.UltimateTags.Contains(FString(TEXT("blade_ult"))));
	FBSFlatJson Empty;
	BS_TRUE("clé absente signalée", !FBSFantassinConfig::Load(Empty, Empty, Empty, C, Errors) && Errors.Num() > 0);
	BS_PASS;
}

BS_TEST(FBSFantassinKitThrowTest, "BestSlayer.Fantassin.LameAllerRetour")
{
	FFantassinRig R;
	const uint64 Id = R.World.AddTarget(FVector(6, 0, 0));
	R.Skill();
	BS_EQ("une lame part", R.Kit.GetBlades().Num(), 1);
	BS_NEAR("HUD : recharge pleine tant qu'elle vole", R.Kit.CooldownRatio(), 1.f, 1e-4f);
	float Farthest = 0.f;
	for (int32 I = 0; I < 300 && R.Kit.HasBladeOut(); ++I)
	{
		R.Step();
		for (const FBSBlade& B : R.Kit.GetBlades()) { Farthest = FMath::Max(Farthest, static_cast<float>(B.Position.X)); }
	}
	BS_NEAR("portée", Farthest, R.C().Range + FBSFantassinKit::BladeStartAhead, 0.4f);
	BS_EQ("touche à l'aller et au retour", R.World.CountTag(TEXT("blade"), Id), 2);
	BS_NEAR("dégâts", R.World.FirstTag(TEXT("blade")).Damage, R.C().Damage, 1e-3f);
	BS_EQ("rattrapée une fois", R.Count(EBSFantassinEvent::BladeCatch), 1);
	BS_EQ("sans rappel, pas de Tranche de retour", R.CountCombat(EBSCombatEvent::ReturnCutReady), 0);
	BS_TRUE("recharge entamée et réduite par la prise", R.Kit.CooldownLeft() < R.C().Cooldown * 0.5f);
	BS_TRUE("jauge gagnée", R.Kit.GetGauge().Charge >= R.C().GainHit * 2.f - 1e-3f);
	R.Skill();
	BS_EQ("en recharge : rien ne part", R.Kit.GetBlades().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSFantassinKitThrowFacingTest, "BestSlayer.Fantassin.LancerEnCourantFaceAuViseur")
{
	FFantassinRig R;
	R.Next.MoveDir = FVector(0, 1, 0); // course latérale, viseur vers +X
	R.Step();
	BS_NEAR("Il court de côté", R.Combat.Facing().Y, 1.0, 1e-3);
	R.Skill();
	BS_NEAR("Au lancer, le corps fait face au viseur", R.Combat.Facing().X, 1.0, 1e-3);
	R.Step();
	BS_NEAR("Puis la course reprend", R.Combat.Facing().Y, 1.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSFantassinKitRecallTest, "BestSlayer.Fantassin.RappelEtTranche")
{
	FFantassinRig R;
	R.Kit.Specials.UniqueRecallBlades = 1;
	R.Skill();
	R.Run(8);
	R.Skill();
	BS_EQ("rappel", R.Count(EBSFantassinEvent::BladeRecall), 1);
	BS_EQ("éventail de l'objet", R.Kit.GetBlades().Num(), 1 + R.C().RecallBladeCount);
	for (int32 I = 0; I < 120 && R.Count(EBSFantassinEvent::BladeCatch) == 0; ++I) { R.Step(); }
	BS_TRUE("Tranche de retour ouverte", R.Combat.ReturnCutLeft() > 0);
	R.Step();
	R.Next.bAttackPressed = true;
	R.Step();
	BS_TRUE("le coup la dépense", R.Combat.IsReturnCutActive());
	BS_NEAR("dégâts ajoutés", R.Combat.CurrentHit().Damage, R.Combat.GetConfig().ComboDamage[0] + R.C().ReturnCutBonus, 1e-3f);
	R.Kit.Stats.RecallRustMarks = 1.f;
	const uint64 Id = R.World.AddTarget(FVector(1, 0, 0));
	R.Kit.OnMeleeLanded(Id, EBSHitTag::Combo, R.Combat, R.World);
	BS_EQ("marque en plus au rappel", R.Kit.MarksOn(Id), 2);
	BS_PASS;
}

BS_TEST(FBSFantassinKitWallTest, "BestSlayer.Fantassin.LameMurOrbeEventail")
{
	{
		FFantassinRig R;
		R.World.bWall = true;
		R.World.WallX = 5.f;
		FBSFakeHeroWorld::FOrb Orb;
		Orb.Id = 900;
		Orb.Pos = FVector(3, 0, 1.1);
		R.World.Orbs.Add(Orb);
		R.Skill();
		float Farthest = 0.f;
		for (int32 I = 0; I < 200 && R.Kit.HasBladeOut(); ++I)
		{
			R.Step();
			for (const FBSBlade& B : R.Kit.GetBlades()) { Farthest = FMath::Max(Farthest, static_cast<float>(B.Position.X)); }
		}
		BS_TRUE("demi-tour au mur", Farthest < 5.f && Farthest > 4.f);
		BS_TRUE("orbe renvoyée vers l'avant", R.World.Orbs[0].bReflected && R.World.Orbs[0].ReflectDir.X > 0.9);
	}
	BS_NEAR("deux lames : pas plein", FBSFantassinKit::FanStepDeg(2, 22.f, 75.f), 22.f, 1e-4f);
	BS_NEAR("éventail borné", FBSFantassinKit::FanStepDeg(11, 22.f, 75.f), 15.f, 1e-4f);
	BS_NEAR("alternance", FBSFantassinKit::FanOffsetDeg(3, 10.f) + FBSFantassinKit::FanOffsetDeg(4, 10.f), 0.f, 1e-4f);
	{
		FFantassinRig R;
		R.Kit.Specials.TwinBoomerang = 1;
		R.Kit.Stats.BladeCountAdd = 1.f;
		R.Skill();
		BS_EQ("trois lames", R.Kit.GetBlades().Num(), 3);
		int32 Primary = 0;
		for (const FBSBlade& B : R.Kit.GetBlades()) { Primary += B.bPrimary ? 1 : 0; }
		BS_EQ("une seule principale", Primary, 1);
	}
	BS_PASS;
}

BS_TEST(FBSFantassinKitEmpriseTest, "BestSlayer.Fantassin.Emprise")
{
	FFantassinRig R;
	const uint64 A = R.World.AddTarget(FVector(4, 0, 0));
	const uint64 B = R.World.AddTarget(FVector(4, 2, 0));
	R.Mark(A, 5);
	BS_EQ("plafond de marques", R.Kit.MarksOn(A), R.C().MaxMarks);
	R.Kit.OnMeleeLanded(B, EBSHitTag::PlungeWave, R.Combat, R.World);
	BS_EQ("l'onde ne marque pas", R.Kit.MarksOn(B), 0);
	FBSIncomingHit Hurt;
	Hurt.Damage = 40.f;
	R.Combat.ReceiveHit(Hurt);
	R.Run(80);
	const float Before = R.Combat.GetHealth();
	const float Gauge = R.Kit.GetGauge().Charge;
	R.Skill();
	for (int32 I = 0; I < 40 && R.Kit.MarksOn(A) > 0; ++I) { R.Step(); }
	const float Marks = static_cast<float>(R.C().MaxMarks);
	BS_NEAR("arrachage : dégâts", R.World.FirstTag(TEXT("blade")).Damage, R.C().Damage + R.C().RipDamagePerMark * Marks, 1e-3f);
	BS_NEAR("arrachage : soin", R.Combat.GetHealth() - Before, R.C().HealPerMark * Marks, 1e-3f);
	BS_EQ("éclat sur le voisin", R.World.CountTag(TEXT("rust_burst"), B), 1);
	BS_EQ("pas sur la cible", R.World.CountTag(TEXT("rust_burst"), A), 0);
	BS_TRUE("éclat : jauge", R.Kit.GetGauge().Charge - Gauge >= R.C().GainBurst);
	R.Mark(A, 1);
	R.Run(Ticks60(R.C().MarkDuration) + 2);
	BS_EQ("les marques s'effacent", R.Kit.MarksOn(A), 0);
	BS_PASS;
}

BS_TEST(FBSFantassinKitCutBudgetTest, "BestSlayer.Fantassin.PlafondDeRecharge")
{
	// Une foule marquée : la recharge baisse, mais pas plus que le plafond d'un lancer
	FFantassinRig R;
	for (int32 I = 0; I < 6; ++I) { R.Mark(R.World.AddTarget(FVector(3.0 + I, 0, 0)), 3); }
	R.Skill();
	const float Start = R.Kit.CooldownLeft();
	R.Run(28);
	const float Elapsed = 28.f / 60.f;
	const float Cut = Start - Elapsed - R.Kit.CooldownLeft();
	BS_NEAR("réduction plafonnée", Cut, R.C().CooldownCutMaxPerThrow, 0.12f);
	BS_PASS;
}

BS_TEST(FBSFantassinKitDevourTest, "BestSlayer.Fantassin.EstocDevorant")
{
	FFantassinRig R;
	const uint64 A = R.World.AddTarget(FVector(1, 0, 0));
	R.Mark(A, R.C().DevourMinMarks - 1);
	BS_NEAR("pas assez de marques", R.Kit.Devour(A, R.Combat, R.World), 0.f, 1e-4f);
	R.Mark(A, 1);
	const float Bonus = R.Kit.Devour(A, R.Combat, R.World);
	BS_NEAR("dégâts dévorés", Bonus, R.C().RipDamagePerMark * static_cast<float>(R.C().DevourMinMarks), 1e-3f);
	R.Kit.OnMeleeLanded(A, EBSHitTag::Devour, R.Combat, R.World);
	BS_EQ("l'estoc remarque", R.Kit.MarksOn(A), R.C().StabRustMarks);
	BS_PASS;
}

BS_TEST(FBSFantassinKitDashCatchTest, "BestSlayer.Fantassin.RattrapageEnDash")
{
	FFantassinRig R;
	R.Skill();
	R.Next.bDashPressed = true;
	R.Step();
	R.Run(2);
	BS_EQ("une lame à peine lancée ne se rattrape pas", R.Count(EBSFantassinEvent::BladeCatch), 0);
	R.Run(24); // la lame est loin, le dash est rechargé
	R.Skill();
	for (int32 I = 0; I < 60; ++I)
	{
		const FBSBlade* B = R.Kit.GetBlades().Num() > 0 ? &R.Kit.GetBlades()[0] : nullptr;
		if (B == nullptr || B->Position.X < 3.0) { break; }
		R.Step();
	}
	R.Run(1);
	R.Combat.GetDash().Reset();
	R.Next.bDashPressed = true;
	R.Next.MoveDir = FVector(0, 1, 0);
	R.Step();
	R.Pos = R.Kit.GetBlades().Num() > 0 ? R.Kit.GetBlades()[0].Position - FVector(0, 0, 1.1) : R.Pos;
	R.Next.MoveDir = FVector(0, 0, 0);
	R.Step();
	BS_EQ("rattrapée en dash", R.CountCombat(EBSCombatEvent::DashCatch), 1);
	R.Next.bAttackPressed = true;
	R.Step();
	BS_TRUE("le clic est le finisher", R.Combat.IsAttacking() && R.Combat.IsFinisher());
	BS_PASS;
}

BS_TEST(FBSFantassinKitStormTest, "BestSlayer.Fantassin.TempeteDevorante")
{
	FFantassinRig R;
	const uint64 A = R.World.AddTarget(FVector(4, 0, 0));
	R.Ultimate();
	BS_TRUE("jauge vide : refusé", !R.Kit.IsUltimateWindingUp());
	R.Kit.GetGauge().SetCharge(R.C().ChargeMax);
	R.Ultimate();
	BS_TRUE("préparation", R.Kit.IsUltimateWindingUp() && R.Combat.IsInvulnerable());
	BS_NEAR("jauge dépensée", R.Kit.GetGauge().Charge, 0.f, 1e-4f);
	const int32 Windup = Ticks60(R.C().UltWindup);
	R.Run(Windup);
	BS_EQ("pas encore partie", R.Count(EBSFantassinEvent::UltRelease), 0);
	R.Step();
	BS_EQ("départ", R.Count(EBSFantassinEvent::UltRelease), 1);
	BS_EQ("lames", R.Kit.GetBlades().Num(), R.C().UltBlades);
	BS_TRUE("les lames de l'ultime ne bloquent pas la compétence", !R.Kit.HasBladeOut());
	const int32 Guard = Ticks60(R.C().UltInvulnerability - R.C().UltWindup);
	R.Run(Guard - 1);
	BS_TRUE("encore invulnérable", R.Combat.IsInvulnerable());
	R.Run(2);
	BS_TRUE("puis plus", !R.Combat.IsInvulnerable());
	R.Run(120);
	BS_TRUE("la cible est touchée", R.World.CountTag(TEXT("blade_ult"), A) >= 1);
	BS_NEAR("dégâts", R.World.FirstTag(TEXT("blade_ult")).Damage, R.C().UltDamage, 1e-3f);
	BS_NEAR("l'ultime ne se recharge pas seul", R.Kit.GetGauge().Charge, 0.f, 1e-4f);
	BS_EQ("lames rentrées", R.Kit.GetBlades().Num(), 0);
	BS_PASS;
}

/** Débordement : l'adversaire voit venir l'ultime (0,4 s) et porte l'Emprise 3 s ; un monstre, comme en solo. */
BS_TEST(FBSFantassinKitDuelTest, "BestSlayer.Fantassin.EnDuel")
{
	FFantassinRig R;
	const uint64 Foe = R.World.AddTarget(FVector(4, 0, 0));
	const uint64 Beast = R.World.AddTarget(FVector(4, 2, 0));
	R.World.Heroes.Add(Foe);
	R.Kit.HoldUltWindup(0.4f);
	R.Kit.HeroMarkS = 3.f;
	R.Mark(Foe, 1);
	R.Mark(Beast, 1);
	R.Run(Ticks60(3.f) + 2);
	BS_EQ("héros : effacée en 3 s", R.Kit.MarksOn(Foe), 0);
	BS_EQ("monstre : encore là", R.Kit.MarksOn(Beast), 1);
	R.Kit.GetGauge().SetCharge(R.C().ChargeMax);
	R.Ultimate();
	R.Run(Ticks60(0.4f));
	BS_EQ("0,4 s pour réagir", R.Count(EBSFantassinEvent::UltRelease), 0);
	BS_TRUE("protégé jusqu'au départ", R.Combat.IsInvulnerable());
	R.Step();
	BS_EQ("puis elle part", R.Count(EBSFantassinEvent::UltRelease), 1);
	const float Held = R.C().UltWindup;
	R.Kit.HoldUltWindup(0.1f);
	BS_NEAR("ne raccourcit jamais", R.C().UltWindup, Held, 1e-4f);
	BS_PASS;
}

BS_TEST(FBSFantassinKitStormEndTest, "BestSlayer.Fantassin.FinDeLaTempete")
{
	FFantassinRig R;
	R.Kit.GetGauge().Charge = 1000.f;
	R.Ultimate();
	bool bSeen = false;
	for (int32 I = 0; I < 600 && !(bSeen && R.Kit.GetBlades().Num() == 0); ++I)
	{
		R.Step();
		bSeen = bSeen || R.Kit.GetBlades().Num() > 0;
	}
	BS_EQ("Les lames sont toutes revenues", R.Kit.GetBlades().Num(), 0);
	BS_EQ("La fin s'annonce une seule fois", R.Count(EBSFantassinEvent::UltCaught), 1);
	BS_PASS;
}

BS_TEST(FBSFantassinKitStormItemsTest, "BestSlayer.Fantassin.ObjetsDeLaTempete")
{
	FFantassinRig R;
	const uint64 A = R.World.AddTarget(FVector(3, 0, 0));
	int32* Slot = R.Kit.Specials.Find(TEXT("storm_blades"));
	BS_TRUE("effet reconnu", Slot != nullptr && R.Kit.Specials.Find(TEXT("autre")) == nullptr);
	*Slot = 2;
	R.Kit.Specials.StormUndertow = 1;
	R.Kit.Specials.StormRust = 1;
	R.Kit.GetGauge().SetCharge(R.C().ChargeMax);
	R.Skill();
	R.Run(2);
	R.Ultimate();
	R.Run(Ticks60(R.C().UltWindup) + 1);
	int32 Storm = 0;
	int32 Converging = 0;
	for (const FBSBlade& B : R.Kit.GetBlades())
	{
		Storm += B.bFromUlt && !B.bConverging ? 1 : 0;
		Converging += B.bConverging ? 1 : 0;
	}
	BS_EQ("lames de plus", Storm, R.C().UltBlades + 2 * R.C().StormBladesAdd);
	BS_EQ("Ressac : lames qui convergent", Converging, R.C().UndertowBlades);
	BS_EQ("Ressac : ennemi attiré", R.World.Pulled.Num(), 1);
	R.Run(25);
	BS_TRUE("Tempête d'Emprise : marques reposées", R.Kit.MarksOn(A) > 0);
	BS_NEAR("dégâts accrus", R.World.FirstTag(TEXT("blade_ult")).Damage, R.C().UltDamage * (1.f + R.C().StormRustDamageBonus), 1e-3f);
	BS_TRUE("éclats sans jauge pendant le verrou", R.World.CountTag(TEXT("blade_ult"), A) > 0 && R.Kit.GetGauge().Charge < R.C().GainBurst);
	BS_PASS;
}

BS_TEST(FBSFantassinKitDeathTest, "BestSlayer.Fantassin.MortEtReset")
{
	FFantassinRig R;
	R.Kit.GetGauge().SetCharge(40.f);
	R.Skill();
	FBSIncomingHit Hit;
	Hit.Damage = 9999.f;
	R.Combat.ReceiveHit(Hit);
	R.Step();
	BS_EQ("lame disparue à la mort", R.Kit.GetBlades().Num(), 0);
	R.Skill();
	BS_EQ("mort : aucun lancer", R.Kit.GetBlades().Num(), 0);
	R.Combat.Reset();
	R.Kit.Reset(true);
	BS_NEAR("jauge gardée", R.Kit.GetGauge().Charge, 40.f, 1e-4f);
	BS_NEAR("compétence prête", R.Kit.CooldownRatio(), 0.f, 1e-4f);
	R.Kit.Reset(false);
	BS_NEAR("nouvelle partie", R.Kit.GetGauge().Charge, 0.f, 1e-4f);
	BS_PASS;
}

// --- Le jeu relâche le clic à la place du joueur : cartes, pause, fin de partie --------------------------------------

namespace BSFantassinKitTestUtil
{
	/** Garde le clic jusqu'à la charge pleine ; vrai si elle y arrive. */
	inline bool ChargeFully(FFantassinRig& R)
	{
		R.Next.bAttackPressed = true;
		R.Next.bAttackHeld = true;
		for (int32 I = 0; I < 300 && !(R.Combat.IsCharging() && R.Combat.ChargeRatio() >= 1.f); ++I) { R.Step(); }
		return R.Combat.IsCharging() && R.Combat.ChargeRatio() >= 1.f;
	}
}

BS_TEST(FBSFantassinAbandonTest, "BestSlayer.Fantassin.Charge.AbandonThrowsNothing")
{
	for (const bool bStillHeld : {false, true})
	{
		FFantassinRig R;
		BS_TRUE("charge pleine", ChargeFully(R));
		R.Combat.AbandonCharge();
		R.Next.bAttackHeld = bStillHeld; // clic lâché par le jeu, ou encore tenu au retour du menu
		R.Run(90);
		BS_FALSE("charge perdue, et le clic tenu ne la relance pas", R.Combat.IsCharging());
		BS_EQ("annulation annoncée", R.CountCombat(EBSCombatEvent::ChargeCancel), 1);
		R.Next.bAttackHeld = false;
		R.Run(30);
		BS_EQ("aucune ruée", R.CountCombat(EBSCombatEvent::LungeStart), 0);
		BS_TRUE("la charge suivante se remplit", ChargeFully(R));
		R.Next.bAttackHeld = false;
		R.Step();
		BS_EQ("et part", R.CountCombat(EBSCombatEvent::LungeStart), 1);
	}
	BS_PASS;
}

// « Appuyer au lieu de Maintenir » : même boucle que les contrôleurs (Follow à chaque image, héros lu dans sa vraie simulation)
BS_TEST(FBSFantassinLatchTest, "BestSlayer.Fantassin.Charge.AppuiAccrocheAuKO")
{
	for (const bool bFollow : {true, false})
	{
		FFantassinRig R;
		FBSHoldLatch Latch;
		double Now = 0.0;
		bool bHeld = false;
		const auto Play = [&](int32 Ticks)
		{
			for (int32 I = 0; I < Ticks; ++I)
			{
				if (bFollow && Latch.Follow(!R.Combat.IsDead())) { bHeld = false; }
				R.Next.bAttackHeld = bHeld;
				R.Step();
				Now += 1.0 / 60.0;
			}
		};
		BS_TRUE("l'appui frappe", Latch.Press(Now));
		R.Next.bAttackPressed = true;
		bHeld = true;
		Play(30);
		bHeld = Latch.Release(Now, true);
		BS_TRUE("bouton rendu : l'attaque reste accrochée", bHeld && Latch.IsLatched());
		Play(30);
		BS_TRUE("et la charge monte sans la main", R.Combat.IsCharging());
		FBSIncomingHit Deadly;
		Deadly.Damage = 100000.f;
		R.Combat.ReceiveHit(Deadly);
		BS_TRUE("K.O.", R.Combat.IsDead());
		Play(5);
		BS_EQ("à terre : décrochée", Latch.IsLatched(), !bFollow);
		R.Combat.Reset(0.5f, 1.f);
		Play(120);
		BS_EQ("au retour, rien n'est tenu à la place du joueur", bHeld, !bFollow);
		BS_EQ("et aucune charge ne monte seule", R.Combat.IsCharging() && bFollow, false);
		BS_TRUE("le prochain appui frappe au lieu de relâcher", !bFollow || Latch.Press(Now));
	}
	BS_PASS;
}

BS_TEST(FBSFantassinStandDownTest, "BestSlayer.Fantassin.FinDePartie.RienNePart")
{
	FFantassinRig R;
	R.World.AddTarget(FVector(4, 0, 0));
	R.Kit.GetGauge().SetCharge(R.C().ChargeMax);
	R.Ultimate();
	R.Run(5);
	BS_TRUE("ultime en préparation", R.Kit.IsUltimateWindingUp());
	const int32 Hits = R.World.Log.Num();
	R.Combat.StandDown();
	R.Kit.StandDown();
	R.Run(180);
	BS_EQ("la Tempête ne part pas", R.Count(EBSFantassinEvent::UltRelease), 0);
	BS_EQ("annulation annoncée une fois (pose et lames)", R.Count(EBSFantassinEvent::UltCancel), 1);
	BS_EQ("aucune lame", R.Kit.GetBlades().Num(), 0);
	BS_EQ("aucune touche", R.World.Log.Num(), Hits);
	R.Kit.GetGauge().SetCharge(R.C().ChargeMax);
	R.Ultimate();
	R.Run(Ticks60(R.C().UltWindup) + 1);
	BS_EQ("partie suivante : l'ultime marche", R.Count(EBSFantassinEvent::UltRelease), 1);
	FFantassinRig L;
	BS_TRUE("charge pleine", ChargeFully(L));
	L.Next.bAttackHeld = false;
	L.Combat.StandDown();
	L.Run(60);
	BS_EQ("l'Estoc chargé ne part pas", L.CountCombat(EBSCombatEvent::LungeStart), 0);
	// Lames déjà en vol à la fin : compétence, puis ultime
	for (const bool bUlt : {false, true})
	{
		FFantassinRig F;
		F.World.AddTarget(FVector(6, 0, 0));
		if (bUlt)
		{
			F.Kit.GetGauge().SetCharge(F.C().ChargeMax);
			F.Ultimate();
			F.Run(Ticks60(F.C().UltWindup));
		}
		else
		{
			F.Skill();
		}
		F.Run(2);
		BS_TRUE("lames en vol", F.Kit.GetBlades().Num() > 0);
		const int32 Struck = F.World.Log.Num();
		F.Kit.StandDown();
		F.Run(240);
		BS_EQ("plus aucune lame", F.Kit.GetBlades().Num(), 0);
		BS_EQ("aucune touche après la fin", F.World.Log.Num(), Struck);
	}
	// Plongée coupée au tick même où elle touche le sol : aucun coup, et la pose tenue est relâchée
	FFantassinRig P;
	P.Next.bGrounded = false;
	P.Pos = FVector(0, 0, 4);
	P.Run(8);
	P.Next.bAttackPressed = true;
	P.Run(30);
	BS_EQ("plongée", P.CountCombat(EBSCombatEvent::PlungeStart), 1);
	P.Combat.StandDown();
	P.Next.bGrounded = true;
	P.Run(30);
	BS_EQ("aucune réception", P.CountCombat(EBSCombatEvent::PlungeLand), 0);
	BS_EQ("pose relâchée", P.CountCombat(EBSCombatEvent::AttackCancelled), 1);
	BS_PASS;
}

#endif
