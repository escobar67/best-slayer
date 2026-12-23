// Tests du kit de Demain-9 en logique pure (Hero/Demain9/) : réglages lus dans les vrais JSON, combo « Contretemps »,
// Talon à retardement, Aller-retour (marques, Contre-temps, Paradoxe), Élan et son écho, percée, Piqué, Temps volé, ultime.
// Les nombres attendus sont ceux du jeu Godot (heroes/demain_9.json) : un écart de portage fait échouer le test.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Demain9; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh demain9

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Demain9/BSDemain9CastCamera.h"
#include "Hero/Demain9/BSDemain9Config.h"
#include "Hero/Demain9/BSDemain9Kit.h"
#include "BSHeroTestData.h"

namespace BSDemain9TestUtil
{
	/** Ennemi de test : cylindre posé au sol. */
	struct FD9FakeEnemy
	{
		uint64 Id = 0;
		FVector Feet = FVector(0, 0, 0);
		float Health = 1000.f;
		bool bAlive = true;
		bool bWindingUp = false;
		bool bInterrupted = false;
	};

	/** Un coup reçu par un ennemi de test. */
	struct FD9FakeHit
	{
		uint64 Id = 0;
		FBSKitHit Hit;
		int32 Final = 0;
	};

	constexpr float D9EnemyRadius = 0.4f;
	constexpr float D9EnemyHeight = 1.8f;

	/** Monde de test : pas de murs, sol plat à Z = 0, aucun critique (le tirage est celui du composant). */
	class FD9FakeWorld : public IBSHeroWorld
	{
	public:
		FVector HeroPos = FVector(0, 0, 0);
		TArray<FD9FakeEnemy> Enemies;
		TArray<FD9FakeHit> Log;
		/** Une orbe ennemie devant le héros (0 = aucune). */
		uint64 OrbId = 0;
		FVector OrbAt = FVector(0, 0, 0);
		int32 Reflected = 0;

		uint64 AddEnemy(const FVector& Feet)
		{
			FD9FakeEnemy& E = Enemies.AddDefaulted_GetRef();
			E.Id = static_cast<uint64>(Enemies.Num());
			E.Feet = Feet;
			return E.Id;
		}
		FD9FakeEnemy* Find(uint64 Id)
		{
			for (FD9FakeEnemy& E : Enemies) { if (E.Id == Id) { return &E; } }
			return nullptr;
		}
		const FD9FakeEnemy* FindConst(uint64 Id) const
		{
			for (const FD9FakeEnemy& E : Enemies) { if (E.Id == Id) { return &E; } }
			return nullptr;
		}
		int32 CountTag(const FString& Tag) const
		{
			int32 N = 0;
			for (const FD9FakeHit& H : Log) { if (H.Hit.Tag == Tag) { ++N; } }
			return N;
		}
		const FD9FakeHit* LastTag(const FString& Tag) const
		{
			const FD9FakeHit* Found = nullptr;
			for (const FD9FakeHit& H : Log) { if (H.Hit.Tag == Tag) { Found = &H; } }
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
			for (const FD9FakeEnemy& E : Enemies)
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
			Collect(CenterFeet, [&](const FVector& F) { return BSHitGeometry::DiscHits(CenterFeet, Radius, 2.4f, F, D9EnemyRadius, D9EnemyHeight); }, Out);
		}
		virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override
		{
			Collect(From, [&](const FVector& F) { return BSHitGeometry::SweepHits(From, To, Radius, F, D9EnemyRadius, D9EnemyHeight); }, Out);
		}
		virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const override
		{
			Collect(OriginFeet, [&](const FVector& F) { return BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f, F, D9EnemyRadius, D9EnemyHeight); }, Out);
		}
		virtual void QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float PitchDeg,
			float PivotHeight, TArray<uint64>& Out) const override
		{
			Collect(OriginFeet, [&](const FVector& F) { return BSHitGeometry::PitchedWedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f,
				PitchDeg, PivotHeight, F, D9EnemyRadius, D9EnemyHeight); }, Out);
		}
		virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override {}
		virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override
		{
			const FD9FakeEnemy* E = FindConst(Id);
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
			const FD9FakeEnemy* E = FindConst(Id);
			return E != nullptr && E->bAlive;
		}
		virtual bool IsWindingUp(uint64 Id) const override
		{
			const FD9FakeEnemy* E = FindConst(Id);
			return E != nullptr && E->bWindingUp;
		}
		virtual bool InterruptWindup(uint64 Id) override
		{
			FD9FakeEnemy* E = Find(Id);
			if (E == nullptr || !E->bWindingUp) { return false; }
			E->bWindingUp = false;
			E->bInterrupted = true;
			return true;
		}
		virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override
		{
			FBSKitHitResult R;
			FD9FakeEnemy* E = Find(Id);
			if (E == nullptr || !E->bAlive) { return R; }
			R.Final = FMath::Max(1, FMath::RoundToInt(Hit.Damage));
			E->Health -= static_cast<float>(R.Final);
			if (E->Health <= 0.f) { E->bAlive = false; R.bKilled = true; }
			FD9FakeHit& L = Log.AddDefaulted_GetRef();
			L.Id = Id;
			L.Hit = Hit;
			L.Final = R.Final;
			return R;
		}
		virtual void Stun(uint64 Id, float Seconds) override {}
		virtual void PullToward(uint64 Id, const FVector& Center, float Strength) override {}
		virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override {}
		virtual void QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
			TArray<uint64>& Out) const override
		{
			if (OrbId != 0 && BSHitGeometry::WedgeHits(OriginFeet, Dir, Reach, HalfAngleDeg, -0.4f, 2.2f, OrbAt, 0.2f, 0.4f)) { Out.Add(OrbId); }
		}
		virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) override
		{
			const bool bHit = Id != 0 && Id == OrbId;
			if (bHit) { ++Reflected; OrbId = 0; }
			return bHit;
		}
		virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) override { return 0; }
		virtual FVector MoveHero(const FVector& Delta) override
		{
			HeroPos = HeroPos + Delta;
			return HeroPos;
		}
		virtual float RandomUnit() override { return 0.5f; }
	};

	/** Charge les réglages et les stats de Demain-9 depuis les vrais JSON ; faux si un fichier manque. */
	inline bool D9LoadConfig(FBSDemain9Config& Out, FBSHeroStats& Stats, TArray<FString>& Errors)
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
	struct FD9Rig
	{
		FBSDemain9Kit Kit;
		FD9FakeWorld World;
		FBSDemain9Input In;
		FVector Vel = FVector(0, 0, 0);
		TArray<FBSDemain9EventData> AllEvents;
		bool bLoaded = false;

		FD9Rig()
		{
			FBSDemain9Config C;
			TArray<FString> Errors;
			bLoaded = D9LoadConfig(C, Kit.Stats, Errors);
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
		/** Dernier événement de ce type (vide si aucun). */
		FBSDemain9EventData Last(EBSDemain9Event Type) const
		{
			FBSDemain9EventData Found;
			for (const FBSDemain9EventData& E : AllEvents) { if (E.Type == Type) { Found = E; } }
			return Found;
		}
		/** Événements de ce type rendus par le dernier appel au kit (coup reçu, réapparition). */
		int32 Pending(EBSDemain9Event Type) const
		{
			int32 N = 0;
			for (const FBSDemain9EventData& E : Kit.GetEvents()) { if (E.Type == Type) { ++N; } }
			return N;
		}
		/** Coup d'ennemi venu de derrière ; bCut = il coupe l'attaque. */
		FBSHeroHurtResult Hurt(float Damage, bool bCut = true)
		{
			FBSHeroIncomingHit Hit;
			Hit.Damage = Damage;
			Hit.Knockback = 4.f;
			Hit.From = World.HeroPos - FVector(1, 0, 0);
			Hit.HeroPosition = World.HeroPos;
			Hit.bInterrupts = bCut;
			return Kit.ReceiveHit(Hit);
		}
		void Skill() { In.bSkillPressed = true; Step(); }
		/** Garde le clic jusqu'à la pleine charge de l'Élan. */
		void FullCharge()
		{
			In.bAttackPressed = true;
			In.bAttackHeld = true;
			Step();
			for (int32 I = 0; I < 200 && !(Kit.IsCharging() && Kit.ChargeRatio() >= 1.f); ++I) { Step(); }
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
	BS_TRUE("Fichiers lus et clés obligatoires présentes", D9LoadConfig(C, S, Errors));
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
	FD9Rig R;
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
	const FD9FakeHit* Fin = R.World.LastTag(TEXT("finisher"));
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
	FD9Rig R;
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
	const FD9FakeHit* Echo = R.World.LastTag(TEXT("talon_echo"));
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
	FD9Rig R;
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
	const FD9FakeHit* Ret = R.World.LastTag(TEXT("retour"));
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
	FD9Rig R;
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
	const FD9FakeHit* Ret = R.World.LastTag(TEXT("retour_marque"));
	BS_TRUE("Retour marqué", Ret != nullptr);
	const FBSDemain9Feedback& Fb = R.Kit.GetFeedback();
	BS_EQ("Le retour marqué gèle comme un coup lourd", Fb.HitstopMs, R.Kit.GetConfig().HitstopHeavyMs);
	BS_NEAR("Et secoue", Fb.Trauma, R.Kit.GetConfig().ShakeFinisher, 1e-4);
	BS_TRUE("La cible marquée est figée avec le héros", Fb.FrozenTargets.Contains(Enemy) && Fb.KickM > 0.f);
	if (Ret != nullptr)
	{
		BS_NEAR("38 + 34 de bonus", Ret->Hit.Damage, 72.0, 1e-3);
	}
	BS_FALSE("La marque est consommée", R.Kit.IsMarked(Enemy));
	BS_TRUE("Contre-temps : préparation interrompue", R.World.Find(Enemy)->bInterrupted);
	BS_TRUE("Repère Contre-temps", R.HasCue(EBSDemain9Cue::CounterTime));
	BS_TRUE("Jauge : gain de coup et d'interruption", R.Kit.GetGauge().Charge >= GaugeBefore + R.Kit.GetConfig().UltGainInterrupt - 1e-3);
	const float BeforeItem = R.Kit.GetGauge().Charge;
	FBSKitHit Burst;
	Burst.Tag = TEXT("kill_burst");
	FBSKitHitResult Landed;
	Landed.Final = 20;
	R.Kit.CreditItemHit(Burst, Landed, Enemy, R.World);
	BS_NEAR("Un effet d'objet charge l'ultime", R.Kit.GetGauge().Charge, static_cast<double>(FMath::Min(BeforeItem + R.Kit.GetConfig().UltGainHit, R.Kit.GetGauge().MaxCharge)), 1e-3);
	BS_PASS;
}

BS_TEST(FBSDemain9ChargeTest, "BestSlayer.Demain9.Charge.FullElanLungesAndEchoes")
{
	FD9Rig R;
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
	const FD9FakeHit* Elan = R.World.LastTag(TEXT("elan"));
	BS_TRUE("L'Élan touche", Elan != nullptr);
	if (Elan != nullptr)
	{
		BS_NEAR("Pleine charge : 54", Elan->Hit.Damage, 54.0, 1e-3);
	}
	BS_TRUE("Élan qui touche : le clic suivant est le finisher", R.HasCue(EBSDemain9Cue::ChargeFollowUp));
	R.Step(40);
	const FD9FakeHit* Echo = R.World.LastTag(TEXT("elan_echo"));
	BS_TRUE("Écho de l'Élan", Echo != nullptr);
	if (Echo != nullptr)
	{
		BS_NEAR("60 % de l'Élan", Echo->Hit.Damage, 54.0 * 0.6, 1e-3);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9ParadoxTest, "BestSlayer.Demain9.Combo.ReturnThroughPendingEchoFiresParadox")
{
	FD9Rig R;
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
	const FD9FakeHit* P = R.World.LastTag(TEXT("paradoxe"));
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
		FD9Rig R;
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
		FD9Rig R;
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
	FD9Rig R;
	R.World.AddEnemy(FVector(2.0, 0, 0));
	R.In.bJumpPressed = true;
	R.Step(6);
	BS_FALSE("En l'air", R.Grounded());
	R.Click();
	BS_TRUE("Piqué", R.Kit.IsDiving());
	for (int32 I = 0; I < 40 && R.Kit.IsDiving(); ++I) { R.Step(); }
	const FD9FakeHit* Pique = R.World.LastTag(TEXT("pique"));
	BS_TRUE("Le Piqué touche", Pique != nullptr);
	if (Pique != nullptr)
	{
		BS_NEAR("1er Piqué : 18", Pique->Hit.Damage, 18.0, 1e-3);
	}
	BS_EQ("Un rebond", R.Kit.DiveBounces(), 1);
	BS_EQ("Événement de rebond", R.CountEvents(EBSDemain9Event::DiveBounce), 1);
	// Deuxième Piqué dans le même vol, sur la même cible : +4 par rebond
	R.In.AimYawDeg = R.World.HeroPos.X < 2.0 ? 0.f : 180.f;
	for (int32 I = 0; I < 60 && R.World.CountTag(TEXT("pique")) < 2 && !R.Grounded(); ++I)
	{
		if (!R.Kit.IsDiving()) { R.Click(); } else { R.Step(); }
	}
	BS_EQ("Deux Piqués touchés", R.World.CountTag(TEXT("pique")), 2);
	BS_NEAR("2e Piqué : 22", R.World.LastTag(TEXT("pique"))->Hit.Damage, 22.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSDemain9UltimateTest, "BestSlayer.Demain9.Ultimate.StrikesEchoesAndReturn")
{
	FD9Rig R;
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
	FD9Rig R;
	R.World.AddEnemy(FVector(1.6, 0, 0));
	FBSHeroIncomingHit Hit;
	Hit.Damage = 40.f;
	Hit.From = FVector(-1, 0, 0);
	R.Kit.ReceiveHit(Hit);
	const float HurtHp = R.Kit.GetBody().GetHealth();
	BS_TRUE("Blessé", HurtHp < R.Kit.GetBody().GetMaxHealth());
	R.Step(40);
	const float Reserve = R.Kit.HealReserve();
	BS_NEAR("Réserve pleine (8 PV)", Reserve, 8.0, 1e-3);
	R.In.bAttackPressed = true;
	int32 T = 0;
	while (R.World.Log.Num() == 0 && T < 60) { R.Step(); ++T; }
	// 12 % des dégâts directs, payés par la réserve au tick même du coup
	const float Healed = R.Kit.GetBody().GetHealth() - HurtHp;
	BS_NEAR("Soin = 12 % du coup 1", Healed, R.World.Log[0].Final * R.Kit.GetConfig().Omnivamp, 1e-3);
	BS_NEAR("La réserve a payé le soin", R.Kit.HealReserve(), Reserve - Healed, 1e-3);
	BS_PASS;
}

BS_TEST(FBSDemain9DashCancelsElanTest, "BestSlayer.Demain9.Rush.DashCancelsElanStrike")
{
	FD9Rig R;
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

BS_TEST(FBSDemain9CutTest, "BestSlayer.Demain9.Hurt.CutsAreReportedOutsideTheTick")
{
	{
		FD9Rig R;
		R.FullCharge();
		const FBSHeroHurtResult Hurt = R.Hurt(5.f);
		BS_TRUE("Étourdi", Hurt.bStaggered);
		BS_FALSE("Charge perdue", R.Kit.IsCharging());
		BS_EQ("Fin de charge signalée", R.Pending(EBSDemain9Event::ChargeCancel), 1);
	}
	{
		FD9Rig R;
		R.In.bJumpPressed = true;
		R.Step(8);
		R.Click();
		BS_TRUE("Piqué", R.Kit.IsDiving());
		R.Hurt(5.f);
		BS_FALSE("Piqué coupé", R.Kit.IsDiving());
		BS_EQ("Fin de Piqué signalée", R.Pending(EBSDemain9Event::DiveEnd), 1);
	}
	{
		// Mort ancre posée, cible marquée : tout ce qui est affiché s'arrête, sans attendre un tick
		FD9Rig R;
		const uint64 Enemy = R.World.AddEnemy(FVector(1.6, 0, 0));
		for (int32 I = 0; I < 3; ++I) { R.Click(); R.Settle(); }
		BS_TRUE("Marquée", R.Kit.IsMarked(Enemy));
		R.Skill();
		BS_TRUE("Ancre posée", R.Kit.HasRecast());
		const FBSHeroHurtResult Hurt = R.Hurt(1000.f);
		BS_TRUE("Mort", Hurt.bDied && R.Kit.IsDead());
		BS_EQ("Ancre effacée", R.Pending(EBSDemain9Event::AnchorCleared), 1);
		BS_EQ("Marque effacée", R.Pending(EBSDemain9Event::MarkCleared), 1);
		BS_FALSE("Plus de rappel", R.Kit.HasRecast());
		R.Kit.Reset();
		BS_FALSE("Réapparue", R.Kit.IsDead());
		BS_EQ("Rien à effacer deux fois", R.Kit.GetEvents().Num(), 0);
	}
	{
		FD9Rig R;
		R.In.MoveDir = FVector(1, 0, 0);
		R.In.bDashPressed = true;
		R.Step(2);
		R.Kit.Reset();
		BS_EQ("Réapparition en plein dash : fin de dash", R.Pending(EBSDemain9Event::DashEnd), 1);
		BS_FALSE("Dash arrêté", R.Kit.IsDashing());
	}
	BS_PASS;
}

BS_TEST(FBSDemain9StatsTest, "BestSlayer.Demain9.Stats.AugmentsReachTheBody")
{
	const FString Src = TEXT("augment");
	{
		// Vitesse et recharge du dash, vitesse de sortie
		FD9Rig R;
		R.Kit.Stats.AddModifier(TEXT("dash_speed_mult"), EBSStatLayer::Mult, 1.5f, Src);
		R.Kit.Stats.AddModifier(TEXT("move_speed_mult"), EBSStatLayer::Mult, 1.2f, Src);
		R.In.MoveDir = FVector(1, 0, 0);
		R.In.bDashPressed = true;
		R.Step(2);
		BS_NEAR("Dash × 1,5", R.Vel.X, R.Kit.GetConfig().Body.DashSpeed * 1.5, 1e-2);
		int32 I = 0;
		while (R.Kit.IsDashing() && I < 60) { R.Step(); ++I; }
		BS_NEAR("Sortie de dash × 1,2", R.Vel.X, R.Kit.GetConfig().Body.MoveSpeed * 1.2, 1e-2);
		R.Kit.Stats.RemoveSource(Src);
		BS_NEAR("Source retirée", R.Kit.Stats.Get(TEXT("dash_speed_mult")), 1.0, 1e-5);
	}
	{
		// Dégâts subis, PV max, gravité
		FD9Rig R;
		R.Kit.Stats.AddModifier(TEXT("damage_taken_mult"), EBSStatLayer::Mult, 2.f, Src);
		R.Kit.Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 24.f, Src);
		R.Kit.Stats.AddModifier(TEXT("gravity_mult"), EBSStatLayer::Mult, 0.5f, Src);
		R.Kit.RefreshStats();
		BS_NEAR("76 + 24 PV max", R.Kit.GetBody().GetMaxHealth(), 100.0, 1e-3);
		BS_NEAR("Les PV suivent la hausse", R.Kit.GetBody().GetHealth(), 100.0, 1e-3);
		BS_EQ("Dégâts subis × 2", R.Hurt(10.f).Taken, 20);
		BS_NEAR("Gravité × 0,5", R.Kit.GravityScale(), R.Kit.GetConfig().Body.GravityMultiplier * 0.5, 1e-4);
		R.Kit.Stats.RemoveSource(Src);
		R.Kit.RefreshStats();
		BS_NEAR("Retour à 76 PV max", R.Kit.GetBody().GetMaxHealth(), 76.0, 1e-3);
		BS_NEAR("PV bornés au maximum", R.Kit.GetBody().GetHealth(), 76.0, 1e-3);
	}
	{
		FD9Rig R;
		R.Kit.AddSpecial(TEXT("echo_marks"));
		BS_EQ("Légendaire portée", R.Kit.SpecialCount(TEXT("echo_marks")), 1);
		BS_TRUE("Retirée", R.Kit.RemoveSpecial(TEXT("echo_marks")));
		BS_EQ("Plus de légendaire", R.Kit.SpecialCount(TEXT("echo_marks")), 0);
		BS_FALSE("Rien à retirer", R.Kit.RemoveSpecial(TEXT("echo_marks")));
	}
	BS_PASS;
}

BS_TEST(FBSDemain9OutboundTest, "BestSlayer.Demain9.Augments.OutboundMarksHitsAndRefunds")
{
	FD9Rig R;
	const uint64 Enemy = R.World.AddEnemy(FVector(2.4, 0, 0));
	R.Kit.Stats.AddModifier(TEXT("outbound_mark"), EBSStatLayer::Flat, 2.f, TEXT("premier_pas"));
	R.Kit.Stats.AddModifier(TEXT("return_reserve"), EBSStatLayer::Flat, 1.f, TEXT("temps_rendu"));
	R.Skill();
	BS_TRUE("L'aller marque", R.Kit.IsMarked(Enemy));
	BS_EQ("Niveau 2 : l'aller frappe", R.World.CountTag(TEXT("aller")), 1);
	BS_EQ("Durée de la marque portée par l'événement", R.Last(EBSDemain9Event::MarkPlaced).Ticks,
		FMath::RoundToInt(R.Kit.GetConfig().MarkTime * 60.f));
	R.Step(5);
	R.Skill();
	BS_EQ("Retour marqué", R.World.CountTag(TEXT("retour_marque")), 1);
	BS_EQ("Marque consommée, signalée", R.Last(EBSDemain9Event::MarkCleared).Count, 1);
	BS_TRUE("Temps rendu", R.HasCue(EBSDemain9Cue::ReserveRefill));
	BS_PASS;
}

BS_TEST(FBSDemain9LegendaryTest, "BestSlayer.Demain9.Augments.LegendariesOfTheKit")
{
	FD9Rig R;
	const uint64 Enemy = R.World.AddEnemy(FVector(3.0, 0, 0));
	R.Kit.AddSpecial(TEXT("echo_marks"));
	R.Kit.AddSpecial(TEXT("zero_point"));
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
	R.In.bUltimatePressed = true;
	R.Step(40);
	for (int32 I = 0; I < 300 && (R.Kit.IsUltimateTravelling() || R.Kit.PendingUltEchoes() > 0); ++I) { R.Step(); }
	BS_TRUE("Trois temps : les échos marquent", R.Kit.IsMarked(Enemy));
	BS_TRUE("Trois temps : recharge rendue", R.HasCue(EBSDemain9Cue::EchoMarksReset));
	BS_EQ("Point zéro : une explosion", R.CountEvents(EBSDemain9Event::ZeroPoint), 1);
	BS_EQ("Point zéro touche", R.World.CountTag(TEXT("point_zero")), 1);

	FD9Rig B;
	B.World.AddEnemy(FVector(5.5, 0, 0));
	B.Kit.AddSpecial(TEXT("unique_anchor_burst"));
	B.Skill();
	B.Step(3);
	B.Skill();
	BS_EQ("Éclat au point de départ du retour", B.World.CountTag(TEXT("unique_anchor_burst")), 1);
	BS_PASS;
}

BS_TEST(FBSDemain9UltHeightTest, "BestSlayer.Demain9.Ultimate.TargetsInThreeDimensions")
{
	FD9Rig R;
	const uint64 High = R.World.AddEnemy(FVector(3.0, 0, 5.0));
	R.World.AddEnemy(FVector(0, 0, static_cast<double>(R.Kit.GetConfig().UltDistance) + 1.0));
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
	R.In.bUltimatePressed = true;
	R.Step();
	for (int32 I = 0; I < 60 && R.CountEvents(EBSDemain9Event::UltimateRelease) == 0; ++I) { R.Step(); }
	BS_EQ("L'ennemi en hauteur compte, celui hors de portée en 3D non", R.Last(EBSDemain9Event::UltimateRelease).Count, 1);
	(void)High;
	BS_TRUE("Invulnérable après le départ", R.Kit.IsInvulnerable());
	BS_PASS;
}

BS_TEST(FBSDemain9ActionDirTest, "BestSlayer.Demain9.Facing.EventsCarryTheActionDirection")
{
	// Stick tenu à l'opposé : l'action garde sa direction dans l'événement, le corps s'y tourne d'un coup
	FD9Rig R;
	R.In.MoveDir = FVector(0, 1, 0);
	R.Skill();
	BS_NEAR("Aller vers le viseur", R.Last(EBSDemain9Event::AnchorPlaced).Dir.X, 1.0, 1e-4);
	R.Step(2);
	R.Skill();
	BS_TRUE("Retour tourné vers l'ancre", R.Last(EBSDemain9Event::Return).Dir.X < -0.9);

	FD9Rig U;
	U.World.AddEnemy(FVector(-4, 0, 0));
	U.In.MoveDir = FVector(1, 0, 0);
	U.Kit.GetGauge().SetCharge(U.Kit.GetGauge().MaxCharge);
	U.In.bUltimatePressed = true;
	U.Step();
	for (int32 I = 0; I < 80 && U.CountEvents(EBSDemain9Event::UltimateStrike) == 0; ++I) { U.Step(); }
	BS_TRUE("Appui tourné vers sa cible", U.Last(EBSDemain9Event::UltimateStrike).Dir.X < -0.9);
	BS_PASS;
}

BS_TEST(FBSDemain9AnchorCombosTest, "BestSlayer.Demain9.Combo.ReverseElanAnchoredDiveAndExpiry")
{
	{
		// Élan inversé : ancre posée, l'écho part de l'ancre
		FD9Rig R;
		R.Skill();
		R.FullCharge();
		R.In.bAttackHeld = false;
		R.Step();
		R.Settle();
		BS_TRUE("Repère Élan inversé", R.HasCue(EBSDemain9Cue::ReverseElan));
		BS_NEAR("L'écho part de l'ancre", R.Last(EBSDemain9Event::EchoScheduled).From.X, 0.0, 0.05);
		BS_NEAR("Charge relâchée à fond", R.Last(EBSDemain9Event::ChargeRelease).Ratio, 1.0, 1e-4);
	}
	{
		// Ancre plongeante : le temps de l'ancre est suspendu en Piqué
		FD9Rig R;
		R.Skill();
		R.In.bJumpPressed = true;
		R.Step(8);
		const float Before = R.Kit.AnchorRatio();
		R.Click();
		BS_TRUE("Repère Ancre plongeante", R.HasCue(EBSDemain9Cue::AnchoredDive) && R.Kit.IsAnchorHeld());
		BS_NEAR("Temps suspendu", R.Kit.AnchorRatio(), Before, 0.02);
	}
	{
		// Expiration : l'ancre s'efface seule, une fois
		FD9Rig R;
		R.Skill();
		R.Step(FMath::CeilToInt(R.Kit.GetConfig().ReturnTime * 60.f) + 2);
		BS_FALSE("Ancre expirée", R.Kit.HasRecast());
		BS_EQ("Expiration signalée", R.CountEvents(EBSDemain9Event::AnchorCleared), 1);
	}
	BS_PASS;
}

BS_TEST(FBSDemain9HeelRefundTest, "BestSlayer.Demain9.Combo.DashAttackOnMarkedTargetRefundsDash")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(1.6, 0, 0));
	for (int32 I = 0; I < 3; ++I) { R.Click(); R.Settle(); }
	R.Step(30);
	R.In.MoveDir = FVector(1, 0, 0);
	R.In.bDashPressed = true;
	R.Step();
	R.In.MoveDir = FVector(0, 0, 0);
	R.Click();
	R.Settle();
	BS_EQ("Percée touchée", R.World.CountTag(TEXT("dash_attack")), 1);
	BS_TRUE("Talon suspendu", R.HasCue(EBSDemain9Cue::HeelRefund));
	BS_PASS;
}

BS_TEST(FBSDemain9ImpactTest, "BestSlayer.Demain9.Feedback.OneImpactPerSwingAndTiers")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(1.5, 0.1, 0));
	R.World.AddEnemy(FVector(1.5, -0.1, 0));
	R.World.OrbId = 77;
	R.World.OrbAt = FVector(1.2, 0, 0.8);
	R.In.bAttackPressed = true;
	int32 Trauma = 0;
	for (int32 I = 0; I < 40; ++I)
	{
		R.Step();
		if (R.Kit.GetFeedback().HitstopMs == R.Kit.GetConfig().HitstopHitMs) { ++Trauma; }
	}
	BS_EQ("Orbe renvoyée", R.World.Reflected, 1);
	BS_EQ("Deux cibles touchées", R.World.CountTag(TEXT("combo")), 2);
	int32 Grouped = 0;
	for (const FBSDemain9EventData& E : R.AllEvents) { if (E.Type == EBSDemain9Event::Impact) { Grouped += E.Count; } }
	BS_EQ("Les impacts comptent chaque cible une fois", Grouped, 2);
	BS_TRUE("Au plus un son par tick actif", R.CountEvents(EBSDemain9Event::Impact) <= 2);
	BS_TRUE("Gel de coup léger", Trauma > 0);
	BS_PASS;
}

BS_TEST(FBSDemain9PlainReturnTest, "BestSlayer.Demain9.Feedback.PlainReturnStaysLight")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(1.6, 0, 0));
	R.Skill();
	R.In.MoveDir = FVector(1, 0, 0);
	R.In.bDashPressed = true;
	R.Step(12);
	R.In.MoveDir = FVector(0, 0, 0);
	R.Skill();
	BS_EQ("Retour sans marque", R.World.CountTag(TEXT("retour")), 1);
	BS_EQ("Pas de gel", R.Kit.GetFeedback().HitstopMs, 0);
	BS_NEAR("Pas de secousse", R.Kit.GetFeedback().Trauma, 0.0, 1e-6);
	BS_PASS;
}

namespace BSDemain9TestUtil
{
	/** Ressenti relevé tick par tick pendant tout l'ultime. */
	struct FD9UltFeel
	{
		int32 Freezes = 0, FrozenMs = 0, FinalOnStrike = 0, FinalOnEcho = 0, Light = 0, LightHits = 0;
	};
	/** Joue l'ultime ; KillAfter : tue la cible Victim après ce nombre d'appuis (0 = personne). */
	inline FD9UltFeel D9PlayUltimate(FD9Rig& R, int32 KillAfter, uint64 Victim)
	{
		FD9UltFeel Out;
		R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
		R.In.bUltimatePressed = true;
		for (int32 I = 0; I < 400; ++I)
		{
			R.Step();
			bool bStrike = false, bEcho = false;
			for (const FBSDemain9EventData& E : R.Kit.GetEvents())
			{
				bStrike = bStrike || E.Type == EBSDemain9Event::UltimateStrike;
				bEcho = bEcho || (E.Type == EBSDemain9Event::UltimateEcho && E.Count > 0);
			}
			const FBSDemain9Feedback& Fb = R.Kit.GetFeedback();
			if (Fb.HitstopMs > 0)
			{
				++Out.Freezes;
				Out.FrozenMs = Fb.HitstopMs;
				Out.FinalOnStrike += bStrike ? 1 : 0;
				Out.FinalOnEcho += bEcho ? 1 : 0;
			}
			else if (bStrike || bEcho)
			{
				++Out.LightHits;
				Out.Light += FMath::Abs(Fb.Trauma - R.Kit.GetConfig().ShakeProjectile) < 1e-4f ? 1 : 0;
			}
			if (KillAfter > 0 && R.CountEvents(EBSDemain9Event::UltimateStrike) == KillAfter) { R.World.Find(Victim)->bAlive = false; }
			if (I > 60 && !R.Kit.IsUltimateTravelling() && R.Kit.PendingUltEchoes() == 0) { break; }
		}
		return Out;
	}
}

BS_TEST(FBSDemain9UltimateFeelTest, "BestSlayer.Demain9.Feedback.UltimateFreezesOnceOnItsLastBlow")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(3.0, 0, 0));
	R.World.AddEnemy(FVector(0, 4.0, 0));
	const FD9UltFeel Full = D9PlayUltimate(R, 0, 0);
	BS_EQ("Un seul gel", Full.Freezes, 1);
	BS_EQ("Palier de l'ultime", Full.FrozenMs, R.Kit.GetConfig().HitstopUltimateMs);
	BS_EQ("Sur le dernier appui", Full.FinalOnStrike, 1);
	BS_TRUE("Tous les autres coups secouent un peu, sans gel", Full.LightHits > 3 && Full.Light == Full.LightHits);

	// La cible du dernier appui prévu tombe avant lui : le coup final passe au dernier écho
	FD9Rig Skipped;
	Skipped.World.AddEnemy(FVector(3.0, 0, 0));
	const uint64 Far = Skipped.World.AddEnemy(FVector(0, 4.0, 0));
	const FD9UltFeel Late = D9PlayUltimate(Skipped, 3, Far);
	BS_EQ("Un seul gel aussi", Late.Freezes, 1);
	BS_EQ("Sur un écho", Late.FinalOnEcho, 1);
	BS_EQ("Pas sur un appui", Late.FinalOnStrike, 0);
	BS_PASS;
}

BS_TEST(FBSDemain9CastCameraTest, "BestSlayer.Demain9.Ultimate.CastCameraZoomsSnapsAndReturns")
{
	FD9Rig R;
	const FBSDemain9Config& C = R.Kit.GetConfig();
	BS_TRUE("Plan d'ultime dans la fiche", C.bHasUltCamera);
	FBSDemain9CastCamera Cam;
	Cam.Begin(C.UltWindup, C);
	Cam.Step(C.UltWindup);
	BS_NEAR("Resserrée : champ de vision", Cam.Offset().X, C.UltCamZoomFovDeg, 1e-3);
	BS_NEAR("Resserrée : distance", Cam.Offset().Y, C.UltCamZoomDistanceM, 1e-3);
	Cam.Release();
	BS_NEAR("L'éjection part du plan resserré", Cam.Offset().X, C.UltCamZoomFovDeg, 1e-3);
	Cam.Step(C.UltCamSnapS);
	BS_NEAR("Éjectée", Cam.Offset().X, C.UltCamSnapFovDeg, 0.05);
	Cam.Step(C.UltCamSettleS + 0.01f);
	BS_NEAR("Revenue", Cam.Offset().X, 0.0, 1e-6);
	BS_TRUE("Inactive", Cam.Phase == FBSDemain9CastCamera::EPhase::Idle);
	BS_PASS;
}

BS_TEST(FBSDemain9StaggeredElanTest, "BestSlayer.Demain9.Hurt.StaggerStopsTheElanRush")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(4.0, 0, 0));
	R.FullCharge();
	R.In.bAttackHeld = false;
	R.Step(2);
	BS_TRUE("Ruée de l'Élan", R.Kit.IsLunging());
	BS_TRUE("Étourdi", R.Hurt(5.f).bStaggered);
	BS_FALSE("La ruée s'arrête", R.Kit.IsLunging());
	BS_EQ("Attaque coupée signalée", R.Pending(EBSDemain9Event::AttackCancelled), 1);
	R.Step(20);
	BS_EQ("L'Élan ne frappe plus", R.World.CountTag(TEXT("elan")), 0);
	BS_PASS;
}

BS_TEST(FBSDemain9DashPairTest, "BestSlayer.Demain9.Rush.EveryDashStartHasItsEnd")
{
	FD9Rig R;
	R.In.MoveDir = FVector(1, 0, 0);
	R.In.bDashPressed = true;
	R.Step(3);
	R.Click(); // percée pendant le dash
	BS_TRUE("Percée", R.Kit.IsLunging());
	BS_EQ("Dash fermé par la percée", R.CountEvents(EBSDemain9Event::DashEnd), 1);
	R.Settle();
	R.Step(60);
	R.In.bDashPressed = true;
	R.Step(30);
	BS_EQ("Deux dashs", R.CountEvents(EBSDemain9Event::DashStart), 2);
	BS_EQ("Deux fins", R.CountEvents(EBSDemain9Event::DashEnd), 2);
	BS_PASS;
}

BS_TEST(FBSDemain9RespawnTest, "BestSlayer.Demain9.Life.RespawnGivesHealthShareAndIframes")
{
	FD9Rig R;
	R.Hurt(1000.f);
	BS_TRUE("Mort", R.Kit.IsDead());
	R.Kit.Respawn(1.5f, 0.5f);
	BS_NEAR("Moitié des PV", R.Kit.GetBody().GetHealth(), 38.0, 1e-3);
	BS_NEAR("PV max intacts", R.Kit.GetBody().GetMaxHealth(), 76.0, 1e-3);
	BS_EQ("Protégé", R.Hurt(10.f).Taken, 0);
	BS_EQ("90 ticks à montrer", R.Kit.VisibleIframesLeft(), 90);
	R.Step(91);
	BS_TRUE("Protection finie", R.Hurt(10.f).Taken > 0);
	BS_PASS;
}

BS_TEST(FBSDemain9SignalsTest, "BestSlayer.Demain9.Events.EchoIdsAndUltimateReady")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(3.0, 0, 0));
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge - 0.5f);
	R.FullCharge();
	R.In.bAttackHeld = false;
	R.Step(60);
	BS_TRUE("Écho numéroté", R.Last(EBSDemain9Event::EchoScheduled).EchoId > 0);
	BS_EQ("Même numéro à la frappe", R.Last(EBSDemain9Event::EchoFired).EchoId, R.Last(EBSDemain9Event::EchoScheduled).EchoId);
	BS_EQ("Ultime prêt signalé une fois", R.CountEvents(EBSDemain9Event::UltimateReady), 1);
	BS_PASS;
}

// --- Le jeu relâche le clic à la place du joueur : cartes, pause, fin de partie --------------------------------------

namespace
{
	/** Garde le clic jusqu'à la charge pleine de l'Élan ; vrai si elle y arrive. */
	bool D9ChargeFully(FD9Rig& R)
	{
		R.In.bAttackPressed = true;
		R.In.bAttackHeld = true;
		for (int32 I = 0; I < 300 && !(R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f); ++I) { R.Step(); }
		return R.Kit.IsCharging() && R.Kit.ChargeRatio() >= 1.f;
	}
}

BS_TEST(FBSDemain9AbandonTest, "BestSlayer.Demain9.Charge.AbandonThrowsNothing")
{
	for (const bool bStillHeld : {false, true})
	{
		FD9Rig R;
		R.World.AddEnemy(FVector(3.0, 0, 0));
		BS_TRUE("Charge pleine", D9ChargeFully(R));
		R.Kit.AbandonCharge();
		R.In.bAttackHeld = bStillHeld; // clic lâché par le jeu, ou encore tenu au retour du menu
		R.Step(90);
		BS_FALSE("Charge perdue, et le clic tenu ne la relance pas", R.Kit.IsCharging());
		BS_EQ("Annulation annoncée", R.CountEvents(EBSDemain9Event::ChargeCancel), 1);
		R.In.bAttackHeld = false;
		R.Step(60);
		BS_EQ("Aucun Élan", R.World.CountTag(TEXT("elan")), 0);
		BS_TRUE("La charge suivante se remplit", D9ChargeFully(R));
		R.In.bAttackHeld = false;
		R.Step();
		BS_TRUE("Et part", R.Kit.IsLunging());
	}
	BS_PASS;
}

BS_TEST(FBSDemain9StandDownTest, "BestSlayer.Demain9.MatchEnd.NothingFires")
{
	FD9Rig R;
	R.World.AddEnemy(FVector(3.0, 0, 0));
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
	R.In.bUltimatePressed = true;
	R.Step(5);
	BS_TRUE("Ultime en préparation", R.Kit.IsUltimateWindup());
	R.Kit.StandDown();
	R.Step(240);
	BS_FALSE("Plus d'ultime", R.Kit.IsCasting());
	BS_EQ("Aucun appui", R.World.CountTag(TEXT("appui")), 0);
	BS_EQ("Aucun écho", R.World.CountTag(TEXT("echo")), 0);
	R.Kit.GetGauge().SetCharge(R.Kit.GetGauge().MaxCharge);
	R.In.bUltimatePressed = true;
	R.Step(120);
	BS_TRUE("Partie suivante : l'ultime marche", R.World.CountTag(TEXT("appui")) > 0);
	FD9Rig L;
	L.World.AddEnemy(FVector(3.0, 0, 0));
	BS_TRUE("Charge pleine", D9ChargeFully(L));
	L.In.bAttackHeld = false;
	L.Kit.StandDown();
	L.Step(90);
	BS_EQ("L'Élan ne part pas", L.World.CountTag(TEXT("elan")), 0);
	// Piqué coupé au tick même où il touche le sol
	FD9Rig P;
	P.World.HeroPos = FVector(0, 0, 3.0);
	P.Step(3);
	P.Click();
	for (int32 I = 0; I < 120 && !(P.Kit.IsDiving() && P.Grounded()); ++I) { P.Step(); }
	BS_TRUE("Piqué au ras du sol", P.Kit.IsDiving());
	P.Kit.StandDown();
	P.Step(30);
	BS_EQ("Aucune réception", P.CountEvents(EBSDemain9Event::DiveLand), 0);
	BS_FALSE("Plus de Piqué", P.Kit.IsDiving());
	BS_PASS;
}

#endif
