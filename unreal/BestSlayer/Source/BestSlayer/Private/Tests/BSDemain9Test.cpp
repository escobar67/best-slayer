// Tests du kit de Demain-9 en logique pure (Hero/Demain9/) : réglages lus dans les vrais JSON, combo « Contretemps »,
// Talon à retardement, Aller-retour (marques, Contre-temps, Paradoxe), Élan et son écho, percée, Piqué, Temps volé, ultime.
// Les nombres attendus sont ceux du jeu Godot (heroes/demain_9.json) : un écart de portage fait échouer le test.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Demain9; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh demain9

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Demain9/BSDemain9Config.h"
#include "Hero/Demain9/BSDemain9Kit.h"
#include "BSHeroTestData.h"

namespace BSDemain9TestUtil
{
	/** Ennemi de test : cylindre posé au sol. */
	struct FFakeEnemy
	{
		uint64 Id = 0;
		FVector Feet = FVector(0, 0, 0);
		float Health = 1000.f;
		bool bAlive = true;
		bool bWindingUp = false;
		bool bInterrupted = false;
	};

	/** Un coup reçu par un ennemi de test. */
	struct FFakeHit
	{
		uint64 Id = 0;
		FBSKitHit Hit;
		int32 Final = 0;
	};

	constexpr float EnemyRadius = 0.4f;
	constexpr float EnemyHeight = 1.8f;

	/** Monde de test : pas de murs, sol plat à Z = 0, aucun critique (le tirage est celui du composant). */
	class FFakeWorld : public IBSHeroWorld
	{
	public:
		FVector HeroPos = FVector(0, 0, 0);
		TArray<FFakeEnemy> Enemies;
		TArray<FFakeHit> Log;

		uint64 AddEnemy(const FVector& Feet)
		{
			FFakeEnemy& E = Enemies.AddDefaulted_GetRef();
			E.Id = static_cast<uint64>(Enemies.Num());
			E.Feet = Feet;
			return E.Id;
		}
		FFakeEnemy* Find(uint64 Id)
		{
			for (FFakeEnemy& E : Enemies) { if (E.Id == Id) { return &E; } }
			return nullptr;
		}
		const FFakeEnemy* FindConst(uint64 Id) const
		{
			for (const FFakeEnemy& E : Enemies) { if (E.Id == Id) { return &E; } }
			return nullptr;
		}
		int32 CountTag(const FString& Tag) const
		{
			int32 N = 0;
			for (const FFakeHit& H : Log) { if (H.Hit.Tag == Tag) { ++N; } }
			return N;
		}
		const FFakeHit* LastTag(const FString& Tag) const
		{
			const FFakeHit* Found = nullptr;
			for (const FFakeHit& H : Log) { if (H.Hit.Tag == Tag) { Found = &H; } }
			return Found;
		}

		virtual FVector ClipPath(const FVector& From, const FVector& To) const override { return To; }
		virtual FVector FloorPoint(const FVector& P) const override { return FVector(P.X, P.Y, 0.0); }

		/** Ennemis vivants qui passent le test, triés par distance à Ref puis par identifiant. */
		template <typename TTest>
		void Collect(const FVector& Ref, TTest Test, TArray<uint64>& Out) const
		{
			TArray<uint64> Ids;
			TArray<double> Dist;
			for (const FFakeEnemy& E : Enemies)
			{
				if (!E.bAlive || !Test(E.Feet))
				{
					continue;
				}
				const double D2 = (E.Feet - Ref).SizeSquared();
				int32 At = Ids.Num();
				while (At > 0 && Dist[At - 1] > D2) { --At; }
				Ids.Insert(E.Id, At);
				Dist.Insert(D2, At);
			}
			for (const uint64 Id : Ids) { Out.Add(Id); }
		}

		virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const override
		{
			Collect(CenterFeet, [&](const FVector& F) { return BSHitGeometry::DiscHits(CenterFeet, Radius, 2.4f, F, EnemyRadius, EnemyHeight); }, Out);
		}
		virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override
		{
			Collect(From, [&](const FVector& F) { return BSHitGeometry::SweepHits(From, To, Radius, F, EnemyRadius, EnemyHeight); }, Out);
		}
		virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override
		{
			Collect(OriginFeet, [&](const FVector& F) { return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f, F, EnemyRadius, EnemyHeight); }, Out);
		}
		virtual void QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float PitchDeg,
			float PivotHeight, TArray<uint64>& Out) const override
		{
			Collect(OriginFeet, [&](const FVector& F) { return BSHitGeometry::PitchedWedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f,
				PitchDeg, PivotHeight, F, EnemyRadius, EnemyHeight); }, Out);
		}
		virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override {}
		virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override
		{
			const FFakeEnemy* E = FindConst(Id);
			if (E == nullptr) { return false; }
			OutFeet = E->Feet;
			return true;
		}
		virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override
		{
			const bool bOk = TargetFeet(Id, OutCenter);
			OutCenter.Z += 0.9;
			return bOk;
		}
		virtual bool IsAlive(uint64 Id) const override
		{
			const FFakeEnemy* E = FindConst(Id);
			return E != nullptr && E->bAlive;
		}
		virtual bool IsWindingUp(uint64 Id) const override
		{
			const FFakeEnemy* E = FindConst(Id);
			return E != nullptr && E->bWindingUp;
		}
		virtual bool InterruptWindup(uint64 Id) override
		{
			FFakeEnemy* E = Find(Id);
			if (E == nullptr || !E->bWindingUp) { return false; }
			E->bWindingUp = false;
			E->bInterrupted = true;
			return true;
		}
		virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override
		{
			FBSKitHitResult R;
			FFakeEnemy* E = Find(Id);
			if (E == nullptr || !E->bAlive) { return R; }
			R.Final = FMath::Max(1, FMath::RoundToInt(Hit.Damage));
			E->Health -= static_cast<float>(R.Final);
			if (E->Health <= 0.f) { E->bAlive = false; R.bKilled = true; }
			FFakeHit& L = Log.AddDefaulted_GetRef();
			L.Id = Id;
			L.Hit = Hit;
			L.Final = R.Final;
			return R;
		}
		virtual void Stun(uint64 Id, float Seconds) override {}
		virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override {}
		virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override {}
		virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override { return false; }
		virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override { return 0; }
		virtual FVector MoveHero(const FVector& Delta) override
		{
			HeroPos = HeroPos + Delta;
			return HeroPos;
		}
		virtual float RandomUnit() override { return 0.5f; }
	};

	/** Charge les réglages et les stats de Demain-9 depuis les vrais JSON ; faux si un fichier manque. */
	inline bool LoadConfig(FBSDemain9Config& Out, FBSHeroStats& Stats, TArray<FString>& Errors)
	{
		FBSFlatJson Hero;
		FBSFlatJson Controller;
		FBSFlatJson Feedback;
		FBSFlatJson Loot;
		FBSFlatJson StatsJson;
		const bool bFiles = BSHeroTestData::Load(TEXT("heroes/demain_9.json"), Hero)
			&& BSHeroTestData::Load(TEXT("hero_controller.json"), Controller)
			&& BSHeroTestData::Load(TEXT("feedback.json"), Feedback)
			&& BSHeroTestData::Load(TEXT("loot_items.json"), Loot)
			&& BSHeroTestData::Load(TEXT("stats.json"), StatsJson);
		if (!bFiles)
		{
			return false;
		}
		Stats.LoadCatalog(StatsJson);
		return FBSDemain9Config::Load(Hero, Controller, Feedback, Loot, Out, Errors);
	}

	/** Demain-9 et son monde : un pas fait un tick du kit puis le déplacement (gravité simple, sol à Z = 0). */
	struct FRig
	{
		FBSDemain9Kit Kit;
		FFakeWorld World;
		FBSDemain9Input In;
		FVector Vel = FVector(0, 0, 0);
		TArray<FBSDemain9EventData> AllEvents;
		bool bLoaded = false;

		FRig()
		{
			FBSDemain9Config C;
			TArray<FString> Errors;
			bLoaded = LoadConfig(C, Kit.Stats, Errors);
			Kit.Configure(C);
		}
		bool Grounded() const { return World.HeroPos.Z <= 1e-4; }
		void Step(int32 Ticks = 1)
		{
			for (int32 I = 0; I < Ticks; ++I)
			{
				In.Position = World.HeroPos;
				In.Velocity = Vel;
				In.bGrounded = Grounded();
				Kit.Tick(In, World);
				for (const FBSDemain9EventData& E : Kit.GetEvents()) { AllEvents.Add(E); }
				const FBSDemain9Move& M = Kit.GetMove();
				if (M.bTeleport) { World.HeroPos = M.TeleportTo; }
				Vel = M.Velocity;
				if (!M.bOverrideZ)
				{
					Vel.Z = Grounded() && Vel.Z <= 0.0 ? 0.0 : Vel.Z - 9.8 * Kit.GetConfig().Body.GravityMultiplier / 60.0;
				}
				World.HeroPos = World.HeroPos + Vel / 60.0;
				if (World.HeroPos.Z < 0.0) { World.HeroPos.Z = 0.0; Vel.Z = 0.0; }
				In.bAttackPressed = false;
				In.bDashPressed = false;
				In.bJumpPressed = false;
				In.bSkillPressed = false;
				In.bUltimatePressed = false;
			}
		}
		/** Clic bref (appui + relâché). */
		void Click() { In.bAttackPressed = true; In.bAttackHeld = true; Step(); In.bAttackHeld = false; }
		/** Ticks jusqu'au retour au repos (fin de coup, de ruée et de récupération), au plus Max. */
		void Settle(int32 Max = 120)
		{
			for (int32 I = 0; I < Max && (Kit.IsAttacking() || Kit.IsLunging()); ++I) { Step(); }
		}
		int32 CountEvents(EBSDemain9Event Type) const
		{
			int32 N = 0;
			for (const FBSDemain9EventData& E : AllEvents) { if (E.Type == Type) { ++N; } }
			return N;
		}
		bool HasCue(EBSDemain9Cue Cue) const
		{
			for (const FBSDemain9EventData& E : AllEvents) { if (E.Type == EBSDemain9Event::Cue && E.Cue == Cue) { return true; } }
			return false;
		}
	};
}

using namespace BSDemain9TestUtil;

BS_TEST(FBSDemain9ConfigLoadsTest, "BestSlayer.Demain9.Config.ReadsGodotData")
{
	FBSDemain9Config C;
	FBSHeroStats S;
	TArray<FString> Errors;
	BS_TRUE("Fichiers lus et clés obligatoires présentes", LoadConfig(C, S, Errors));
	BS_EQ("Aucune erreur", Errors.Num(), 0);
	BS_EQ("3 coups au combo", C.ComboSize(), 3);
	BS_NEAR("Aller-retour : recharge 2,6 s", C.SkillCooldown, 2.6, 1e-5);
	BS_NEAR("Aller-retour : portée 4,8 m", C.SkillRange, 4.8, 1e-5);
	BS_NEAR("Marque : bonus 34", C.MarkBonus, 34.0, 1e-5);
	BS_NEAR("Plancher des réductions 1,4 s", C.CooldownCutFloor, 1.4, 1e-5);
	BS_NEAR("Élan : dégâts min 16", C.ChargeDamageMin, 16.0, 1e-5);
	BS_NEAR("Élan : dégâts max 54", C.ChargeDamageMax, 54.0, 1e-5);
	BS_EQ("Élan : seuil 15 ticks", C.ChargeMinTicks, 15);
	BS_EQ("Élan : pleine charge 48 ticks", C.ChargeFullTicks, 48);
	BS_TRUE("Écho de l'Élan actif", C.bChargeEcho);
	BS_EQ("Talon : écho à 21 ticks", C.HeelEchoDelayTicks, 21);
	BS_EQ("Percée : fenêtre par défaut de player.gd", C.DashAttackWindowTicks, 6);
	BS_TRUE("Combos de l'audit actifs", C.bParadox && C.bAnchoredDive && C.bReverseElan && C.bCounterTime && C.bHeelRefund);
	BS_NEAR("Ultime : 26 par appui", C.UltDamage, 26.0, 1e-5);
	BS_TRUE("Stats : anchor_time_mult connue", S.Has(TEXT("anchor_time_mult")));
	BS_PASS;
}

BS_TEST(FBSDemain9PureRulesTest, "BestSlayer.Demain9.Rules.ChargeAndDiveFormulas")
{
	BS_NEAR("Sous le seuil : -1", FBSDemain9Kit::ChargeRatioFor(14, 15, 48), -1.0, 1e-6);
	BS_NEAR("Au seuil : 0", FBSDemain9Kit::ChargeRatioFor(15, 15, 48), 0.0, 1e-6);
	BS_NEAR("À mi-course", FBSDemain9Kit::ChargeRatioFor(31, 15, 48), 16.0 / 33.0, 1e-6);
	BS_NEAR("Plein et au-delà : 1", FBSDemain9Kit::ChargeRatioFor(80, 15, 48), 1.0, 1e-6);
	BS_NEAR("Piqué : 18 + 4 × rebonds", FBSDemain9Kit::DiveDamageFor(18.f, 4.f, 2), 26.0, 1e-6);
	BS_EQ("0,3 s → 18 ticks", FBSDemain9Kit::CooldownTicks(0.3), 18);
	BS_PASS;
}

BS_TEST(FBSDemain9ComboTest, "BestSlayer.Demain9.Combo.ThreeHitsAndFinisherMarks")
{
	FRig R;
	BS_TRUE("Réglages chargés", R.bLoaded);
	const uint64 Enemy = R.World.AddEnemy(FVector(1.6, 0, 0));
	for (int32 I = 0; I < 3; ++I)
	{
		R.Click();
		for (int32 T = 0; T < 60 && R.Kit.IsAttacking(); ++T)
		{
			R.Step();
			if (R.Kit.GetEvents().Num() > 0 && R.Kit.GetEvents()[0].Type == EBSDemain9Event::SwingEnd) { break; }
		}
	}
	R.Settle();
	BS_EQ("Deux coups du combo", R.World.CountTag(TEXT("combo")), 2);
	BS_EQ("Un finisher", R.World.CountTag(TEXT("finisher")), 1);
	const FFakeHit* Fin = R.World.LastTag(TEXT("finisher"));
	BS_TRUE("Finisher trouvé", Fin != nullptr);
	if (Fin != nullptr)
	{
		BS_NEAR("Finisher : dégâts de la fiche", Fin->Hit.Damage, R.Kit.GetConfig().ComboDamage[2], 1e-4);
		BS_TRUE("Coup physique au rythme du combo", Fin->Hit.DamageType == TEXT("physique") && Fin->Hit.bCadenced && Fin->Hit.bCanCrit);
	}
	BS_TRUE("Le finisher marque la cible", R.Kit.IsMarked(Enemy));
	BS_PASS;
}

BS_TEST(FBSDemain9HeelTest, "BestSlayer.Demain9.Combo.PauseFinisherSchedulesHeelEcho")
{
	FRig R;
	R.World.AddEnemy(FVector(1.6, 0, 0));
	// Clic, clic, puis pause : le Talon n'est prêt qu'une fois la fenêtre de combo du coup 2 refermée
	R.Click();
	R.Settle();
	R.Click();
	R.Settle();
	// Pause : la fenêtre de combo du coup 2 se referme (aperçu = finisher normal tant qu'elle est ouverte)
	R.Step(R.Kit.GetConfig().ComboWindowTicks);
	BS_EQ("Clic, clic, pause : le prochain coup est le Talon", R.Kit.NextStepPreview(), 2);
	R.Click();
	BS_TRUE("Variante pause", R.Kit.IsPauseVariant());
	R.Settle();
	BS_EQ("Écho du talon en attente", R.Kit.PendingEchoes(), 1);
	R.Step(30);
	const FFakeHit* Echo = R.World.LastTag(TEXT("talon_echo"));
	BS_TRUE("L'écho du talon a frappé", Echo != nullptr);
	if (Echo != nullptr)
	{
		BS_NEAR("70 % du finisher", Echo->Hit.Damage, R.Kit.GetConfig().ComboDamage[2] * R.Kit.GetConfig().HeelEchoDamageRatio, 1e-3);
		BS_FALSE("Écho : jamais de critique", Echo->Hit.bCanCrit);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9SkillTest, "BestSlayer.Demain9.Skill.OutboundThenReturnWithMarkBonus")
{
	FRig R;
	// La cible est sur le chemin du retour (entre l'ancre et le point d'arrivée)
	const uint64 Enemy = R.World.AddEnemy(FVector(2.4, 0, 0));
	R.In.bSkillPressed = true;
	R.Step();
	BS_NEAR("Aller : 4,8 m vers le viseur", R.World.HeroPos.X, 4.8, 0.05);
	BS_TRUE("Ancre posée", R.Kit.HasRecast());
	BS_NEAR("Recharge lancée (2,6 s)", R.Kit.GetBody().SkillCooldownLeft(), 2.6, 0.05);
	// Marque posée par une percée n'est pas nécessaire : on marque via un finisher simulé (Paradoxe hors jeu ici)
	R.Step(10);
	R.In.bSkillPressed = true;
	R.Step();
	BS_FALSE("Ancre reprise", R.Kit.HasRecast());
	BS_NEAR("Retour à l'ancre", R.World.HeroPos.X, 0.0, 0.1);
	const FFakeHit* Ret = R.World.LastTag(TEXT("retour"));
	BS_TRUE("Le retour frappe la cible traversée", Ret != nullptr && Ret->Id == Enemy);
	if (Ret != nullptr)
	{
		BS_NEAR("38 × skill_damage_mult", Ret->Hit.Damage, 38.0, 1e-3);
		BS_TRUE("Type faille, coup de compétence, pas de zone", Ret->Hit.DamageType == TEXT("faille") && Ret->Hit.bSkill && !Ret->Hit.bArea);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9MarkedReturnTest, "BestSlayer.Demain9.Skill.MarkedReturnRefundsDashAndCounterTime")
{
	FRig R;
	const uint64 Enemy = R.World.AddEnemy(FVector(1.6, 0, 0));
	// Finisher sur la cible : elle est marquée
	for (int32 I = 0; I < 3; ++I) { R.Click(); R.Settle(); }
	BS_TRUE("Marquée par le finisher", R.Kit.IsMarked(Enemy));
	R.World.Find(Enemy)->bWindingUp = true;
	// Aller vers l'avant à travers la cible (sans « Premier pas », l'aller ne frappe pas), dash plus loin, retour
	R.In.bSkillPressed = true;
	R.Step();
	R.In.MoveDir = FVector(1, 0, 0);
	R.In.bDashPressed = true;
	R.Step(12);
	R.In.MoveDir = FVector(0, 0, 0);
	const float GaugeBefore = R.Kit.GetGauge().Charge;
	R.In.bSkillPressed = true;
	R.Step();
	const FFakeHit* Ret = R.World.LastTag(TEXT("retour_marque"));
	BS_TRUE("Retour marqué", Ret != nullptr);
	if (Ret != nullptr)
	{
		BS_NEAR("38 + 34 de bonus", Ret->Hit.Damage, 72.0, 1e-3);
	}
	BS_FALSE("La marque est consommée", R.Kit.IsMarked(Enemy));
	BS_TRUE("Contre-temps : préparation interrompue", R.World.Find(Enemy)->bInterrupted);
	BS_TRUE("Repère Contre-temps", R.HasCue(EBSDemain9Cue::CounterTime));
	BS_TRUE("Jauge : gain de coup et d'interruption", R.Kit.GetGauge().Charge >= GaugeBefore + R.Kit.GetConfig().UltGainInterrupt - 1e-3);
	BS_PASS;
}

BS_TEST(FBSDemain9ChargeTest, "BestSlayer.Demain9.Charge.FullElanLungesAndEchoes")
{
	FRig R;
	R.World.AddEnemy(FVector(3.0, 0, 0));
	R.In.bAttackPressed = true;
	R.In.bAttackHeld = true;
	R.Step();
	int32 Held = 1;
	while (Held < 200 && !(R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f)) { R.Step(); ++Held; }
	BS_TRUE("Charge pleine", R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f);
	BS_EQ("Son de pleine charge", R.CountEvents(EBSDemain9Event::ChargeFull), 1);
	R.In.bAttackHeld = false;
	R.Step();
	BS_TRUE("Ruée de l'Élan", R.Kit.IsLunging());
	BS_FALSE("L'Élan reste vulnérable", R.Kit.IsInvulnerable());
	R.Settle();
	const FFakeHit* Elan = R.World.LastTag(TEXT("elan"));
	BS_TRUE("L'Élan touche", Elan != nullptr);
	if (Elan != nullptr)
	{
		BS_NEAR("Pleine charge : 54", Elan->Hit.Damage, 54.0, 1e-3);
	}
	BS_TRUE("Élan qui touche : le clic suivant est le finisher", R.HasCue(EBSDemain9Cue::ChargeFollowUp));
	R.Step(40);
	const FFakeHit* Echo = R.World.LastTag(TEXT("elan_echo"));
	BS_TRUE("Écho de l'Élan", Echo != nullptr);
	if (Echo != nullptr)
	{
		BS_NEAR("60 % de l'Élan", Echo->Hit.Damage, 54.0 * 0.6, 1e-3);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9ParadoxTest, "BestSlayer.Demain9.Combo.ReturnThroughPendingEchoFiresParadox")
{
	FRig R;
	R.World.AddEnemy(FVector(2.5, 0, 0));
	// Élan pleine charge vers +X : son écho attend sur le trajet de la ruée
	R.In.bAttackPressed = true;
	R.In.bAttackHeld = true;
	R.Step();
	for (int32 I = 0; I < 120 && !(R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f); ++I) { R.Step(); }
	R.In.bAttackHeld = false;
	R.Step();
	for (int32 I = 0; I < 30 && R.Kit.PendingEchoes() == 0; ++I) { R.Step(); }
	BS_EQ("Écho de l'Élan en attente", R.Kit.PendingEchoes(), 1);
	// Aller sur le côté puis retour à l'ancre, posée au bout de la ruée : le retour traverse l'écho
	R.In.AimYawDeg = 90.f;
	R.In.bSkillPressed = true;
	R.Step();
	R.In.bSkillPressed = true;
	R.Step();
	BS_TRUE("Repère Paradoxe", R.HasCue(EBSDemain9Cue::Paradox));
	BS_EQ("Plus d'écho en attente", R.Kit.PendingEchoes(), 0);
	const FFakeHit* P = R.World.LastTag(TEXT("paradoxe"));
	BS_TRUE("Le Paradoxe frappe", P != nullptr);
	if (P != nullptr)
	{
		BS_NEAR("Dégâts pleins de l'Élan × damage_ratio", P->Hit.Damage, 54.0 * R.Kit.GetConfig().ParadoxDamageRatio, 1e-3);
		BS_TRUE("Le Paradoxe marque", R.Kit.IsMarked(P->Id));
	}
	BS_PASS;
}

BS_TEST(FBSDemain9DashAttackTest, "BestSlayer.Demain9.Rush.DashAttackFollowUpAndMissRecover")
{
	{
		FRig R;
		R.World.AddEnemy(FVector(4.0, 0, 0));
		R.In.MoveDir = FVector(1, 0, 0);
		R.In.bDashPressed = true;
		R.Step(2);
		BS_TRUE("Dash en cours", R.Kit.IsDashing());
		R.In.MoveDir = FVector(0, 0, 0);
		R.Click();
		BS_TRUE("Percée", R.Kit.IsLunging());
		BS_TRUE("La percée est invulnérable", R.Kit.IsInvulnerable());
		R.Settle();
		BS_TRUE("Percée touchée", R.World.CountTag(TEXT("dash_attack")) == 1);
		BS_TRUE("Le clic suivant est le coup 2", R.HasCue(EBSDemain9Cue::DashFollowUp));
		BS_EQ("Aperçu : coup 2", R.Kit.NextStepPreview(), 1);
	}
	{
		FRig R;
		R.In.MoveDir = FVector(1, 0, 0);
		R.In.bDashPressed = true;
		R.Step(2);
		R.In.MoveDir = FVector(0, 0, 0);
		R.Click();
		int32 Strike = 0;
		while (R.Kit.IsLunging() && Strike < 60) { R.Step(); ++Strike; }
		int32 Recover = 0;
		while (R.Kit.IsAttacking() && Recover < 60) { R.Step(); ++Recover; }
		BS_EQ("Percée ratée : récupération punie", Recover, R.Kit.GetConfig().DashAttackMissRecoverTicks);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9DiveTest, "BestSlayer.Demain9.Dive.BouncesWithGrowingDamage")
{
	FRig R;
	R.World.AddEnemy(FVector(2.0, 0, 0));
	R.In.bJumpPressed = true;
	R.Step(6);
	BS_FALSE("En l'air", R.Grounded());
	R.Click();
	BS_TRUE("Piqué", R.Kit.IsDiving());
	for (int32 I = 0; I < 40 && R.Kit.IsDiving(); ++I) { R.Step(); }
	const FFakeHit* Pique = R.World.LastTag(TEXT("pique"));
	BS_TRUE("Le Piqué touche", Pique != nullptr);
	if (Pique != nullptr)
	{
		BS_NEAR("1er Piqué : 18", Pique->Hit.Damage, 18.0, 1e-3);
	}
	BS_EQ("Un rebond", R.Kit.DiveBounces(), 1);
	BS_EQ("Événement de rebond", R.CountEvents(EBSDemain9Event::DiveBounce), 1);
	BS_PASS;
}

BS_TEST(FBSDemain9UltimateTest, "BestSlayer.Demain9.Ultimate.StrikesEchoesAndReturn")
{
	FRig R;
	const uint64 A = R.World.AddEnemy(FVector(3.0, 0, 0));
	const uint64 B = R.World.AddEnemy(FVector(0, 4.0, 0));
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
	R.In.bUltimatePressed = true;
	R.Step();
	BS_TRUE("Préparation", R.Kit.IsUltimateWindup());
	BS_TRUE("Invulnérable pendant la préparation", R.Kit.IsInvulnerable());
	R.Step(40);
	BS_FALSE("Préparation finie", R.Kit.IsUltimateWindup());
	for (int32 I = 0; I < 200 && (R.Kit.IsUltimateTravelling() || R.Kit.PendingUltEchoes() > 0); ++I) { R.Step(); }
	const int32 Strikes = R.World.CountTag(TEXT("appui"));
	BS_EQ("Appuis répartis à tour de rôle (strikes)", Strikes, FMath::Max(R.Kit.GetConfig().UltStrikes, 2));
	BS_EQ("Un écho par appui", R.World.CountTag(TEXT("echo")) >= Strikes, true);
	BS_NEAR("Retour au point d'incantation", (R.World.HeroPos - FVector(0, 0, 0)).Size(), 0.0, 0.2);
	BS_TRUE("Les appuis ne remplissent pas la jauge", R.Kit.GetGauge().Charge < R.Kit.GetGauge().MaxCharge);
	(void)A;
	(void)B;
	BS_PASS;
}

BS_TEST(FBSDemain9RunnerHealTest, "BestSlayer.Demain9.Passive.StolenTimeHealsFromReserve")
{
	FRig R;
	R.World.AddEnemy(FVector(1.6, 0, 0));
	FBSHeroIncomingHit Hit;
	Hit.Damage = 40.f;
	Hit.From = FVector(-1, 0, 0);
	R.Kit.ReceiveHit(Hit);
	const float Hurt = R.Kit.GetBody().GetHealth();
	BS_TRUE("Blessé", Hurt < R.Kit.GetBody().GetMaxHealth());
	R.Step(40);
	const float Reserve = R.Kit.HealReserve();
	R.Click();
	R.Settle();
	BS_TRUE("Soigné par le coup", R.Kit.GetBody().GetHealth() > Hurt);
	BS_TRUE("La réserve a payé le soin", R.Kit.HealReserve() < Reserve + 1.f);
	BS_PASS;
}

BS_TEST(FBSDemain9DashCancelsElanTest, "BestSlayer.Demain9.Rush.DashCancelsElanStrike")
{
	FRig R;
	R.In.bAttackPressed = true;
	R.In.bAttackHeld = true;
	R.Step();
	for (int32 I = 0; I < 60 && !(R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 0.5f); ++I) { R.Step(); }
	R.In.bAttackHeld = false;
	R.Step();
	BS_TRUE("Ruée de l'Élan", R.Kit.IsLunging());
	R.In.MoveDir = FVector(0, 1, 0);
	R.In.bDashPressed = true;
	R.Step();
	BS_FALSE("La ruée est annulée", R.Kit.IsLunging());
	BS_TRUE("Dash parti", R.Kit.IsDashing());
	BS_PASS;
}

#endif
