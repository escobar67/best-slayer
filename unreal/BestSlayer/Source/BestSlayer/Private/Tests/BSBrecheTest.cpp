// Tests du kit de Brèche (Hero/Breche/) sur les VRAIES données du jeu (heroes/breche.json, hero_controller.json,
// feedback.json, stats.json, loot_items.json) et un faux monde (cibles = cylindres, un mur facultatif).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Breche; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh breche

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSHitGeometry.h"
#include "Hero/Breche/BSBrecheConfig.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Hero/Common/BSFlatJson.h"
#include "BSHeroTestData.h"

namespace BSBrecheTestUtil
{
	constexpr float TargetRadius = 0.4f;
	constexpr float TargetHeight = 1.8f;

	struct FTarget
	{
		uint64 Id = 0;
		FVector Feet = FVector(0, 0, 0);
		float Health = 1000.f;
		float StunS = 0.f;
		FVector PulledTo = FVector(0, 0, 0);
		float PullForce = 0.f;
		TArray<float> Damages;
		TArray<FString> Tags;
		TArray<FString> Types;
		TArray<float> Knocks;
		/** Prépare une attaque : le premier coup la coupe. */
		bool bWindup = false;
		float Total() const { float T = 0.f; for (const float D : Damages) { T += D; } return T; }
	};

	/** Faux monde : sol plat en Z = 0, un mur facultatif (plan X = WallX), cibles cylindriques. */
	class FFakeWorld : public IBSBrecheWorld
	{
	public:
		TArray<FTarget> Targets;
		bool bHasWall = false;
		float WallX = 0.f;
		/** Cible dont le mur est la face (cube) ; 0 = mur du décor. */
		uint64 WallOwner = 0;
		int32 BlockedShots = 0;
		int32 BoxCalls = 0;
		/** Contre-coup d'une cible touchée (explosion) : frappe le héros pendant son propre tick. */
		FBSBrecheKit* StrikeBackKit = nullptr;
		float StrikeBackDamage = 0.f;

		uint64 Add(const FVector& Feet, float Health = 1000.f)
		{
			FTarget T;
			T.Id = static_cast<uint64>(Targets.Num() + 1);
			T.Feet = Feet;
			T.Health = Health;
			Targets.Add(T);
			return T.Id;
		}
		FTarget& Get(uint64 Id) { return Targets[static_cast<int32>(Id) - 1]; }

		virtual FVector ClipPath(const FVector& From, const FVector& To) const override
		{
			if (bHasWall && ((From.X < WallX) != (To.X < WallX)) && FMath::Abs(To.X - From.X) > 1e-6)
			{
				const float T = static_cast<float>((WallX - From.X) / (To.X - From.X));
				const FVector Hit = From + (To - From) * T;
				return Hit - (To - From).GetSafeNormal() * 0.08f;
			}
			return To;
		}
		virtual bool HasClearLineTo(const FVector& A, const FVector& B, uint64 TargetId) const override
		{
			return (WallOwner != 0 && WallOwner == TargetId) || HasClearLine(A, B);
		}
		virtual FVector FloorPoint(const FVector& P) const override { return FVector(P.X, P.Y, 0.0); }
		template <typename F> void Collect(TArray<uint64>& Out, F&& Test) const
		{
			for (const FTarget& T : Targets)
			{
				if (T.Health > 0.f && Test(T.Feet))
				{
					Out.Add(T.Id);
				}
			}
		}
		virtual void QueryDisc(const FVector& C, float R, TArray<uint64>& Out) const override
		{
			Collect(Out, [&](const FVector& Feet) { return BSHitGeometry::DiscHits(C, R, 2.4f, Feet, TargetRadius, TargetHeight); });
		}
		virtual void QuerySweep(const FVector& A, const FVector& B, float R, TArray<uint64>& Out) const override
		{
			Collect(Out, [&](const FVector& Feet) { return BSHitGeometry::SweepHits(A, B, R, Feet, TargetRadius, TargetHeight); });
		}
		virtual void QueryWedge(const FVector& O, const FVector& D, float Reach, float Half, TArray<uint64>& Out) const override
		{
			Collect(Out, [&](const FVector& Feet) { return BSHitGeometry::WedgeHits(O, D, Reach, Half, -0.4f, 2.2f, Feet, TargetRadius, TargetHeight); });
		}
		virtual void QueryBox(const FVector& O, const FVector& D, float Length, float HalfWidth, TArray<uint64>& Out) const override
		{
			const FVector F = FVector(D.X, D.Y, 0.0).GetSafeNormal();
			const FVector S(-F.Y, F.X, 0.0);
			Collect(Out, [&](const FVector& Feet)
			{
				const FVector Rel(Feet.X - O.X, Feet.Y - O.Y, 0.0);
				const double Along = FVector::DotProduct(Rel, F);
				const double Across = FVector::DotProduct(Rel, S);
				return Along >= -TargetRadius && Along <= Length + TargetRadius && FMath::Abs(Across) <= HalfWidth + TargetRadius;
			});
		}
		virtual bool TargetFeet(uint64 Id, FVector& Out) const override
		{
			if (Id == 0 || Id > static_cast<uint64>(Targets.Num())) { return false; }
			Out = Targets[static_cast<int32>(Id) - 1].Feet;
			return true;
		}
		virtual bool TargetCenter(uint64 Id, FVector& Out) const override
		{
			if (!TargetFeet(Id, Out)) { return false; }
			Out.Z += TargetHeight * 0.5f;
			return true;
		}
		virtual bool IsAlive(uint64 Id) const override { FVector F; return TargetFeet(Id, F) && Targets[static_cast<int32>(Id) - 1].Health > 0.f; }
		virtual bool IsWindingUp(uint64 Id) const override { return Targets[static_cast<int32>(Id) - 1].bWindup; }
		virtual bool InterruptWindup(uint64) override { return false; }
		virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override
		{
			FBSKitHitResult R;
			FTarget& T = Get(Id);
			if (T.Health <= 0.f) { return R; }
			R.Final = FMath::RoundToInt(Hit.Damage);
			T.Damages.Add(Hit.Damage);
			T.Tags.Add(Hit.Tag);
			T.Types.Add(Hit.DamageType);
			T.Knocks.Add(Hit.Knockback);
			T.Health -= static_cast<float>(R.Final);
			R.bKilled = T.Health <= 0.f;
			R.bInterrupted = T.bWindup && !R.bKilled;
			T.bWindup = false;
			if (StrikeBackKit != nullptr)
			{
				FBSHeroIncomingHit Back;
				Back.Damage = StrikeBackDamage;
				Back.From = T.Feet;
				Back.bInterrupts = true;
				Back.SourceId = Id;
				StrikeBackKit->ReceiveHit(Back);
			}
			return R;
		}
		virtual void Stun(uint64 Id, float Seconds) override { Get(Id).StunS = FMath::Max(Get(Id).StunS, Seconds); }
		virtual void PullToward(uint64 Id, const FVector& C, float S) override { Get(Id).PulledTo = C; Get(Id).PullForce = S; }
		virtual void QueryProjectiles(const FVector&, const FVector&, float, TArray<uint64>&) const override {}
		virtual bool ReflectProjectile(uint64, const FVector&) override { return false; }
		virtual int32 BlockProjectilesInBox(const FVector&, const FVector&, float, float) override { ++BoxCalls; return 0; }
		virtual FVector MoveHero(const FVector& Delta) override { return Delta; }
		virtual float RandomUnit() override { return 0.5f; }
	};

	/** Brèche sur les vraies données, dans un faux monde ; Step intègre la position comme un personnage simple. */
	struct FSim
	{
		FBSFlatJson Hero, Controller, Feedback, Stats, Loot;
		FBSBrecheConfig Config;
		TArray<FString> Errors;
		FFakeWorld World;
		FBSBrecheKit Kit;
		FBSBrecheTickInput In;
		TArray<FBSBrecheEventData> All;

		FSim()
		{
			BSHeroTestData::Load(TEXT("heroes/breche.json"), Hero);
			BSHeroTestData::Load(TEXT("hero_controller.json"), Controller);
			BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
			BSHeroTestData::Load(TEXT("stats.json"), Stats);
			BSHeroTestData::Load(TEXT("loot_items.json"), Loot);
			FBSBrecheConfig::Parse(Hero, Controller, Feedback, Loot, Config, Errors);
			Kit.Configure(Config, Stats, &World);
			In.AimYawDeg = 0.f; // face à +X
		}

		/** Un tick ; les appuis sont remis à zéro après (le maintien du clic reste). */
		void Step()
		{
			Kit.Tick(In);
			for (const FBSBrecheEventData& E : Kit.GetEvents()) { All.Add(E); }
			const FBSCombatMoveOutput& M = Kit.GetMove();
			FVector V = M.Velocity;
			if (!M.bOverrideZ)
			{
				V.Z = In.bGrounded ? 0.f : In.Velocity.Z - 9.8f * Config.Body.GravityMultiplier / 60.f;
			}
			In.Position = In.Position + V / 60.f;
			if (In.Position.Z <= 0.0)
			{
				In.Position.Z = 0.0;
				In.bGrounded = V.Z <= 0.f;
				if (In.bGrounded) { V.Z = 0.f; }
			}
			else
			{
				In.bGrounded = false;
			}
			In.Velocity = V;
			In.bAttackPressed = In.bDashPressed = In.bJumpPressed = In.bSkillPressed = In.bUltimatePressed = false;
		}
		void Run(int32 N) { for (int32 I = 0; I < N; ++I) { Step(); } }
		int32 Count(EBSBrecheEvent Type) const { int32 N = 0; for (const FBSBrecheEventData& E : All) { N += E.Type == Type ? 1 : 0; } return N; }
		const FBSBrecheEventData* Last(EBSBrecheEvent Type) const
		{
			for (int32 I = All.Num() - 1; I >= 0; --I) { if (All[I].Type == Type) { return &All[I]; } }
			return nullptr;
		}
		void Dash(const FVector& Dir)
		{
			In.MoveDir = Dir;
			In.bDashPressed = true;
			Step();
		}
		void Click() { In.bAttackPressed = true; Step(); }
		/** Coup d'un ennemi placé devant (+X) à 1 m. */
		FBSHeroHurtResult EnemyHit(float Damage, uint64 Source, float FromX = 1.f)
		{
			FBSHeroIncomingHit H;
			H.Damage = Damage;
			H.Knockback = 8.f;
			H.From = In.Position + FVector(FromX, 0, 0);
			H.HeroPosition = In.Position;
			H.bInterrupts = true;
			H.SourceId = Source;
			return Kit.ReceiveHit(H);
		}
	};
}

using namespace BSBrecheTestUtil;

BS_TEST(FBSBrecheConfigTest, "BestSlayer.Breche.Config.ReadsGameData")
{
	FSim S;
	BS_EQ("Aucune clé manquante", S.Errors.Num(), 0);
#ifdef BS_CLOUD_TESTS
	for (const FString& E : S.Errors) { BS_TRUE(*E, false); }
#else
	for (const FString& E : S.Errors) { AddError(E); } // BS_TRUE veut un littéral dans Unreal
#endif
	BS_NEAR("PV (stats.max_health)", S.Config.Body.MaxHealth, 165.0, 1e-4);
	BS_NEAR("Armure de base", S.Config.Armor, 32.0, 1e-4);
	BS_NEAR("Dash du bélier : 19 m/s", S.Config.Body.DashSpeed, 19.0, 1e-4);
	BS_EQ("Dash du bélier : 6 ticks", S.Config.Body.DashDurationTicks, 6);
	BS_NEAR("Coup 3 (Rupture) : 40", S.Config.ComboDamage[2], 40.0, 1e-4);
	BS_NEAR("Convergence 3,1 m", S.Config.Convergence, 3.1, 1e-4);
	BS_NEAR("Garde 1,35 s", S.Config.GuardTime, 1.35, 1e-4);
	BS_NEAR("Poussée : portée max 5 m", S.Config.PushReachMax, 5.0, 1e-4);
	BS_NEAR("Ultime : invulnérabilité par défaut Godot", S.Config.UltInvulnerability, 0.5, 1e-4);
	BS_NEAR("Jauge : plafond 100", S.Kit.GetGauge().MaxCharge, 100.0, 1e-4);
	BS_NEAR("Citadelle inversée : force 16", S.Config.GravityForce, 16.0, 1e-4);
	BS_TRUE("Son du lancer lu dans breche.json > sfx", S.Config.Sfx(TEXT("skill_throw"), TEXT("")) == FString(TEXT("breche_lance")));
	BS_NEAR("Armure de la stat = armure du héros", S.Kit.GetBody().GetArmor(), 32.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSBrecheFormulaTest, "BestSlayer.Breche.Formulas.HeroKit")
{
	BS_NEAR("Acier résonant : 20 points × 0,0034", FBSBrecheKit::ArmorPower(20.f, 0.0034f, 0.4f, 1.f), 0.068, 1e-5);
	BS_NEAR("Acier résonant plafonné", FBSBrecheKit::ArmorPower(500.f, 0.0034f, 0.4f, 1.f), 0.4, 1e-5);
	BS_NEAR("Puissance d'armure × 1,7 (plafond aussi)", FBSBrecheKit::ArmorPower(500.f, 0.0034f, 0.4f, 1.7f), 0.68, 1e-5);
	BS_NEAR("Bonus négatif → 0", FBSBrecheKit::ArmorPower(-5.f, 0.0034f, 0.4f, 1.f), 0.0, 1e-6);
	BS_NEAR("Blindage réactif niveau 0 : rien", FBSBrecheKit::GuardArmorAfter(4.f, 2.f, 20.f, 0.f), 4.0, 1e-6);
	BS_NEAR("Niveau 1 : +2", FBSBrecheKit::GuardArmorAfter(4.f, 2.f, 20.f, 1.f), 6.0, 1e-6);
	BS_NEAR("Plafond × niveau", FBSBrecheKit::GuardArmorAfter(19.f, 2.f, 20.f, 1.f), 20.0, 1e-6);
	BS_TRUE("Parade dans la fenêtre", FBSBrecheKit::IsPerfectGuard(0.1f, 0.15f, false));
	BS_FALSE("Parade trop tard", FBSBrecheKit::IsPerfectGuard(0.2f, 0.15f, false));
	BS_FALSE("Jamais sur un coup doux", FBSBrecheKit::IsPerfectGuard(0.f, 0.15f, true));
	BS_NEAR("Charge sous le minimum", FBSBrecheKit::ChargeRatio(10, 18, 60), -1.0, 1e-6);
	BS_NEAR("Charge à mi-chemin", FBSBrecheKit::ChargeRatio(39, 18, 60), 0.5, 1e-6);
	BS_NEAR("Charge pleine bornée", FBSBrecheKit::ChargeRatio(90, 18, 60), 1.0, 1e-6);
	BS_NEAR("Mur d'acier : source devant", FBSBrecheKit::FrontBlockMultiplier(FVector(0, 0, 0), FVector(1, 0, 0), FVector(3, 1, 0), 70.f, 0.6f), 0.4, 1e-5);
	BS_NEAR("Source derrière : rien", FBSBrecheKit::FrontBlockMultiplier(FVector(0, 0, 0), FVector(1, 0, 0), FVector(-3, 0, 0), 70.f, 0.6f), 1.0, 1e-6);
	BS_NEAR("Dégénéré : rien", FBSBrecheKit::FrontBlockMultiplier(FVector(0, 0, 0), FVector(1, 0, 0), FVector(0, 0, 0), 70.f, 0.6f), 1.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSBrecheComboTest, "BestSlayer.Breche.Combo.RightLeftRupture")
{
	FSim S;
	const uint64 Ahead = S.World.Add(FVector(4.5, 0, 0));
	S.Click();
	BS_EQ("Coup 1 lancé", S.Count(EBSBrecheEvent::SwingStart), 1);
	S.Run(S.Config.Phases[0] + 1);
	const FBSBrecheEventData* L1 = S.Last(EBSBrecheEvent::RempartLaunch);
	BS_TRUE("Rempart lancé à la fin de la préparation", L1 != nullptr);
	BS_EQ("Coup 1 : rempart droit", L1 ? L1->Side : -1, 1);
	S.Run(12);
	BS_EQ("Une touche du coup 1", S.World.Get(Ahead).Damages.Num(), 1);
	BS_NEAR("16 dégâts (combo_damage.0)", S.World.Get(Ahead).Total(), 16.0, 1e-4);
	S.Run(15);
	S.Click();
	BS_EQ("Coup 2 dans la fenêtre", S.Kit.ComboStep(), 1);
	S.Run(S.Config.Phases[0] + 1);
	BS_EQ("Coup 2 : rempart gauche", S.Last(EBSBrecheEvent::RempartLaunch)->Side, 0);
	S.Run(18);
	S.Click();
	BS_EQ("Rupture", S.Kit.ComboStep(), 2);
	const int32 Before = S.Count(EBSBrecheEvent::RempartLaunch);
	S.Run(S.Config.FinisherPhases[0] + 1);
	BS_EQ("Rupture : les deux remparts", S.Count(EBSBrecheEvent::RempartLaunch) - Before, 2);
	S.Run(30);
	BS_EQ("Onde de convergence", S.Count(EBSBrecheEvent::Wave), 1);
	BS_NEAR("Rempart + onde : la volée ne touche qu'une fois (16 + 19 + 40)", S.World.Get(Ahead).Total(), 75.0, 1e-3);
	BS_EQ("Combo refermé après la Rupture", S.Kit.ComboWindowLeft(), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheWallTest, "BestSlayer.Breche.Combo.RempartStopsAtWall")
{
	FSim S;
	S.World.bHasWall = true;
	S.World.WallX = 2.f;
	const uint64 Behind = S.World.Add(FVector(4.0, 0, 0));
	S.Click();
	S.Run(40);
	const FBSBrecheEventData* L = S.Last(EBSBrecheEvent::RempartLaunch);
	BS_TRUE("Le rempart s'arrête au mur", L && L->To.X < 2.0);
	BS_EQ("Rien derrière le mur", S.World.Get(Behind).Damages.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheGuardTest, "BestSlayer.Breche.Guard.ParryStockAndThrow")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(4.0, 0, 0));
	S.In.bSkillPressed = true;
	S.Step();
	BS_TRUE("Garde posée", S.Kit.IsGuarding());
	BS_EQ("Événement de garde", S.Count(EBSBrecheEvent::GuardOpen), 1);
	const FBSHeroHurtResult R = S.EnemyHit(40.f, Enemy);
	BS_TRUE("Encaissé sans réaction", R.bAbsorbed);
	BS_FALSE("Pas d'étourdissement", R.bStaggered);
	BS_NEAR("Base × 0,25 avant l'armure", R.BaseBeforeArmor, 10.0, 1e-4);
	BS_NEAR("Parade : stock plein d'un coup", S.Kit.StoredImpact(), S.Kit.StockCap(), 1e-4);
	BS_NEAR("Attaquant étourdi (parry_stun_s)", S.World.Get(Enemy).StunS, S.Config.ParryStunS, 1e-5);
	S.Run(5);
	BS_EQ("Annonce de parade (au tick suivant)", S.Count(EBSBrecheEvent::ComboCue), 1);
	S.In.bSkillPressed = true;
	S.Step();
	BS_FALSE("Le 2e appui lance la garde", S.Kit.IsGuarding());
	BS_TRUE("Riposte de faille (relance juste après le coup)", S.Last(EBSBrecheEvent::SkillThrow)->bFlag);
	BS_EQ("Relancé par le joueur", S.Last(EBSBrecheEvent::SkillThrow)->Step, 0);
	S.Run(30);
	BS_EQ("Les deux remparts traversants touchent chacun", S.World.Get(Enemy).Damages.Num(), 2);
	BS_TRUE("Étiquette lue par la jauge des boss", S.World.Get(Enemy).Tags[0] == FString(TEXT("remparts_charges")));
	BS_NEAR("42 + stock (40), × skill_damage_mult", S.World.Get(Enemy).Damages[0], 82.0, 1e-3);
	BS_NEAR("Riposte : étourdit", S.World.Get(Enemy).StunS, S.Config.RiposteStunS, 1e-5);
	BS_PASS;
}

BS_TEST(FBSBrecheGuardLeadTest, "BestSlayer.Breche.Guard.PerfectGuardOnlineMatchesSolo")
{
	// Coop : la garde d'un invité arrive en retard ; son âge compte jusqu'à l'impact qu'il voit
	for (const bool bInTime : { true, false })
	{
		FSim S;
		const uint64 Enemy = S.World.Add(FVector(4.0, 0, 0));
		S.In.bSkillPressed = true;
		S.Step();
		S.Kit.SetGuardLead(S.Config.ParryWindowS + (bInTime ? -0.03f : 0.03f));
		S.EnemyHit(40.f, Enemy);
		BS_EQ("parfaite seulement dans la fenêtre vue", S.World.Get(Enemy).StunS > 0.0, bInTime);
		BS_TRUE("le coup reste encaissé", S.Kit.StoredImpact() > 0.f);
	}
	BS_PASS;
}

BS_TEST(FBSBrecheGuardExpiryTest, "BestSlayer.Breche.Guard.AutoThrowAndBlocksClick")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(4.0, 0, 0));
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(20);
	S.EnemyHit(20.f, 0); // source inconnue (piège) : pas de parade, stock = max(base, pris) × 0,6
	BS_TRUE("Stock gagné", S.Kit.StoredImpact() > 0.f);
	S.Click();
	BS_FALSE("Le clic est bloqué en garde", S.Kit.IsAttacking());
	S.Run(FMath::CeilToInt(S.Config.GuardTime * 60.f) + 30);
	BS_EQ("Lancer automatique à expiration", S.Count(EBSBrecheEvent::SkillThrow), 1);
	BS_EQ("Pas une compétence lancée", S.Last(EBSBrecheEvent::SkillThrow)->Step, -1);
	BS_EQ("Volée sans riposte : une touche partagée", S.World.Get(Enemy).Damages.Num(), 1);
	BS_TRUE("Recharge de la compétence en cours", !S.Kit.GetBody().SkillReady());
	BS_PASS;
}

BS_TEST(FBSBrecheRamTest, "BestSlayer.Breche.Ram.SweepArmAndWave")
{
	FSim S;
	const uint64 OnPath = S.World.Add(FVector(1.2, 0, 0));
	const uint64 Near = S.World.Add(FVector(2.6, 1.8, 0));
	S.In.MoveDir = FVector(1, 0, 0);
	S.In.bDashPressed = true;
	S.Step();
	BS_TRUE("Bélier lancé", S.Kit.IsRamming());
	S.In.MoveDir = FVector(0, 0, 0);
	S.Click();
	BS_TRUE("Clic en dash : bélier armé", S.Kit.IsRamArmed());
	S.Run(8);
	BS_NEAR("Touche du bélier : 16", S.World.Get(OnPath).Damages[0], 16.0, 1e-4);
	BS_EQ("Onde d'arrivée", S.Count(EBSBrecheEvent::Wave), 1);
	S.Run(20);
	BS_NEAR("Onde : 29 sur la cible proche", S.World.Get(Near).Total(), 29.0, 1e-4);
	BS_NEAR("Distance du bélier : 19 m/s × 6 ticks", S.In.Position.X, 19.0 * 6 / 60.0, 0.4);
	BS_PASS;
}

BS_TEST(FBSBrecheArmoredRamTest, "BestSlayer.Breche.Ram.ArmoredCarriesStock")
{
	FSim S;
	const uint64 Near = S.World.Add(FVector(3.0, 1.5, 0));
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(30);
	S.EnemyHit(40.f, 0);
	const float Stock = S.Kit.StoredImpact();
	BS_TRUE("Stock en garde", Stock > 0.f);
	S.In.MoveDir = FVector(1, 0, 0);
	S.In.bDashPressed = true;
	S.Step();
	BS_FALSE("Le dash consomme la garde", S.Kit.IsGuarding());
	BS_TRUE("Bélier blindé armé", S.Kit.IsRamArmed());
	S.Run(30);
	BS_NEAR("Onde : 29 + stock", S.World.Get(Near).Total(), 29.0 + Stock, 1e-3);
	BS_TRUE("Étiquette du bélier blindé", S.World.Get(Near).Tags[0] == FString(TEXT("belier_blinde")));
	BS_PASS;
}

BS_TEST(FBSBrecheChargeTest, "BestSlayer.Breche.Charge.WallPushAndChargedRupture")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(3.0, 0, 0), 5000.f);
	S.In.bAttackHeld = true;
	S.Click();
	S.Run(S.Config.ChargeHoldTicks + 10);
	BS_TRUE("Mur d'acier", S.Kit.IsCharging());
	const FBSHeroHurtResult R = S.EnemyHit(30.f, Enemy);
	BS_TRUE("Coup de face bloqué sans réaction", R.bAbsorbed);
	BS_TRUE("Toujours en charge", S.Kit.IsCharging());
	S.Run(S.Config.ChargeFullTicks + 5);
	BS_EQ("Charge pleine annoncée", S.Count(EBSBrecheEvent::ChargeFull), 1);
	const float Before = S.World.Get(Enemy).Total();
	S.In.bAttackHeld = false;
	S.Step();
	BS_EQ("Poussée", S.Count(EBSBrecheEvent::Push), 1);
	BS_NEAR("Poussée pleine : 64", S.World.Get(Enemy).Total() - Before, 64.0, 1e-3);
	BS_EQ("Récupération de la Poussée", S.Kit.RecoverLeft(), S.Config.PushRecoverTicks);
	S.Run(3);
	S.Click();
	BS_EQ("Rupture chargée : coup 3 tout de suite", S.Kit.ComboStep(), 2);
	BS_PASS;
}

BS_TEST(FBSBrechePlungeTest, "BestSlayer.Breche.Plunge.CircleAndRiftLine")
{
	FSim S;
	const uint64 Close = S.World.Add(FVector(2.0, 0, 0));
	const uint64 Far = S.World.Add(FVector(6.5, 0, 0));
	S.In.Position = FVector(0, 0, 3.0);
	S.In.bGrounded = false;
	S.Run(6);
	S.Click();
	BS_TRUE("Chute du rempart", S.Kit.IsPlunging());
	S.Run(20);
	BS_FALSE("Réception", S.Kit.IsPlunging());
	BS_NEAR("Cercle : 35", S.World.Get(Close).Total(), 35.0, 1e-3);
	BS_NEAR("Faille en ligne : 26", S.World.Get(Far).Total(), 26.0, 1e-3);
	BS_EQ("La chute qui touche ouvre le coup 2", S.Kit.ComboStep(), 1);
	BS_TRUE("Fenêtre ouverte", S.Kit.ComboWindowLeft() > 0);
	BS_PASS;
}

BS_TEST(FBSBrecheUltimateTest, "BestSlayer.Breche.Ultimate.CitadelAndBastion")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(5.0, 0, 0), 5000.f);
	S.Kit.GetGauge().SetCharge(S.Kit.GetGauge().MaxCharge);
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(20);
	S.EnemyHit(200.f, 0);
	const float Stock = S.Kit.StoredImpact();
	BS_TRUE("Stock ≥ min_stock du Bastion", Stock >= S.Config.BastionMinStock);
	S.In.bUltimatePressed = true;
	S.Step();
	BS_TRUE("Préparation", S.Kit.IsCastingUltimate());
	const FBSHeroHurtResult R = S.EnemyHit(50.f, Enemy);
	BS_TRUE("Invulnérable en préparation", R.bEvaded);
	S.Run(static_cast<int32>(S.Config.UltWindup * 60.f) + 1);
	BS_EQ("Citadelle", S.Count(EBSBrecheEvent::UltRelease), 1);
	BS_EQ("Bastion levé (garde + stock)", S.Kit.BastionWalls(), S.Config.BastionWalls);
	S.Run(40);
	BS_NEAR("90 + stock × stock_ratio", S.World.Get(Enemy).Total(), 90.0 + Stock * S.Config.UltStockRatio, 1e-2);
	BS_EQ("Un événement par mur, à son pied", S.Count(EBSBrecheEvent::BastionRaise), S.Config.BastionWalls);
	BS_TRUE("Les murs bloquent les orbes", S.World.BoxCalls > 0);
	BS_NEAR("La jauge ne se remplit pas sur l'ultime", S.Kit.GetGauge().Charge, 0.0, 1e-4);
	S.Run(FMath::CeilToInt(S.Config.BastionDurationS * 60.f));
	BS_EQ("Bastion tombé", S.Kit.BastionWalls(), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheAugmentTest, "BestSlayer.Breche.Augments.StatsAndLegendaries")
{
	FSim S;
	TArray<FString> Keys;
	TArray<float> Values;
	Keys.Add(TEXT("ram_damage_mult"));
	Values.Add(0.2f);
	Keys.Add(TEXT("rempart_range_mult"));
	Values.Add(0.2f);
	S.Kit.ApplyItemStats(S.Stats, Keys, Values, TEXT("belier_de_siege"));
	BS_NEAR("ram_damage_mult 1,2", S.Kit.GetStats().Get(TEXT("ram_damage_mult")), 1.2, 1e-4);
	const uint64 OnPath = S.World.Add(FVector(1.2, 0, 0));
	S.In.MoveDir = FVector(1, 0, 0);
	S.In.bDashPressed = true;
	S.Step();
	S.Run(8);
	BS_NEAR("Bélier : 16 × 1,2", S.World.Get(OnPath).Damages[0], 19.2, 1e-3);

	FSim G;
	G.Kit.SetSpecial(TEXT("citadel_gravity"), 1);
	const uint64 Outer = G.World.Add(FVector(10.0, 0, 0));
	G.Kit.GetGauge().SetCharge(G.Kit.GetGauge().MaxCharge);
	G.In.bUltimatePressed = true;
	G.Step();
	G.Run(static_cast<int32>(G.Config.UltWindup * 60.f) + 1);
	BS_NEAR("Citadelle inversée : attire au-delà du rayon (× 1,5)", G.World.Get(Outer).PullForce, G.Config.GravityForce, 1e-4);
	BS_EQ("Attraction annoncée", G.Count(EBSBrecheEvent::CitadelPull), 1);

	FSim B;
	B.Kit.SetSpecial(TEXT("unique_guard_burst"), 1);
	const uint64 Nearby = B.World.Add(FVector(2.0, 0, 0));
	B.In.bSkillPressed = true;
	B.Step();
	B.Run(20);
	B.EnemyHit(20.f, 0);
	B.Run(40);
	B.EnemyHit(20.f, 0);
	B.Run(1);
	BS_EQ("Sursaut de garde : une fois par garde", B.Count(EBSBrecheEvent::GuardBurst), 1);
	BS_NEAR("24 × skill_damage_mult", B.World.Get(Nearby).Total(), 24.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSBrecheHurtTest, "BestSlayer.Breche.Hurt.StaggerCancelsAndDeathClears")
{
	FSim S;
	S.Click();
	S.Run(2);
	const FBSHeroHurtResult R = S.EnemyHit(30.f, 1);
	BS_TRUE("Coup franc : étourdi", R.bStaggered);
	BS_FALSE("Coup coupé", S.Kit.IsAttacking());
	BS_TRUE("La jauge se remplit des dégâts subis", S.Kit.GetGauge().Charge > 0.f);
	S.Run(40);
	S.In.bSkillPressed = true;
	S.Step();
	S.EnemyHit(5000.f, 1);
	BS_TRUE("Mort", S.Kit.GetBody().IsDead());
	BS_FALSE("Garde effacée", S.Kit.IsGuarding());
	S.Kit.Reset();
	BS_FALSE("Réapparition", S.Kit.GetBody().IsDead());
	BS_PASS;
}

BS_TEST(FBSBrecheStockTest, "BestSlayer.Breche.Guard.StockFromRawHitsAndRapidFire")
{
	FSim S;
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(20); // hors fenêtre de parade
	S.EnemyHit(20.f, 0);
	BS_NEAR("Stock = coup brut 20 × 0,6 (ni garde ni armure)", S.Kit.StoredImpact(), 12.0, 1e-3);
	S.Run(1);
	S.EnemyHit(10.f, 0);
	S.EnemyHit(10.f, 0);
	BS_NEAR("Rafale : chaque coup compte, pas d'invulnérabilité en garde", S.Kit.StoredImpact(), 24.0, 1e-3);
	S.EnemyHit(500.f, 0);
	BS_NEAR("Plafond impact_cap", S.Kit.StoredImpact(), S.Config.ImpactCap, 1e-3);
	BS_PASS;
}

BS_TEST(FBSBrecheOrbParryTest, "BestSlayer.Breche.Guard.OrbParryStunsNobody")
{
	FSim S;
	const uint64 Shooter = S.World.Add(FVector(8.0, 0, 0));
	S.In.bSkillPressed = true;
	S.Step();
	FBSHeroIncomingHit Orb;
	Orb.Damage = 10.f;
	Orb.From = FVector(1, 0, 0);
	Orb.SourceId = Shooter;
	Orb.bFromProjectile = true;
	S.Kit.ReceiveHit(Orb);
	BS_NEAR("Orbe parée : stock plein", S.Kit.StoredImpact(), S.Kit.StockCap(), 1e-4);
	BS_NEAR("Le Tireur n'est pas étourdi", S.World.Get(Shooter).StunS, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSBrecheRamInputTest, "BestSlayer.Breche.Ram.InputsCooldownAndExit")
{
	// Clic et dash dans la même image : le clic arme le bélier, sans coup du combo
	FSim S;
	S.In.bAttackPressed = true;
	S.Dash(FVector(1, 0, 0));
	BS_TRUE("Bélier armé dès le départ", S.Kit.IsRamArmed());
	BS_EQ("Aucun coup du combo", S.Count(EBSBrecheEvent::SwingStart), 0);
	S.In.MoveDir = FVector(0, 0, 0);
	S.Run(S.Config.RamTicks + 1);
	BS_EQ("Onde d'arrivée", S.Count(EBSBrecheEvent::Wave), 1);
	// Recharge pleine + récupération, à partir de l'arrivée : prêt au tick où elle finit, pas avant
	const int32 Left = S.Kit.GetBody().GetDash().CooldownTicksLeft;
	const int32 Full = FMath::RoundToInt(S.Config.Body.DashCooldown * 60.f) + S.Config.RamWaveRecoverTicks;
	BS_TRUE("Recharge complète après l'onde", Left >= Full - 3 && Left <= Full);

	// Bélier simple : sort à la vitesse de course, sans onde
	FSim P;
	P.Dash(FVector(1, 0, 0));
	P.Run(P.Config.RamTicks);
	BS_FALSE("Bélier fini", P.Kit.IsRamming());
	BS_EQ("Pas d'onde sans clic", P.Count(EBSBrecheEvent::Wave), 0);
	BS_NEAR("Élan gardé à la vitesse de course", P.In.Velocity.X, P.Config.Body.MoveSpeed, 0.6);

	// Saut pendant un bélier non armé : l'élan retombe aussi à la vitesse de course
	FSim J;
	J.Dash(FVector(1, 0, 0));
	J.Run(2);
	J.In.bJumpPressed = true;
	J.Step();
	BS_FALSE("Le saut coupe le bélier", J.Kit.IsRamming());
	BS_EQ("Saut simple, pas de Bond", J.Count(EBSBrecheEvent::Leap), 0);
	BS_TRUE("Pas de saut à 19 m/s", J.In.Velocity.X <= J.Config.Body.MoveSpeed + 0.6);

	// Bélier en garde sans stock : garde fermée, pas d'onde gratuite
	FSim G;
	G.In.bSkillPressed = true;
	G.Step();
	G.Run(20);
	G.Dash(FVector(1, 0, 0));
	BS_FALSE("Garde fermée", G.Kit.IsGuarding());
	BS_FALSE("Sans stock, pas armé", G.Kit.IsRamArmed());
	BS_PASS;
}

BS_TEST(FBSBrecheLostClickTest, "BestSlayer.Breche.Combo.RefusedClickIsLost")
{
	FSim S;
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(FMath::CeilToInt(S.Config.GuardTime * 60.f) - 4);
	S.Click(); // refusé : garde encore posée
	S.Run(20);
	BS_FALSE("La garde a expiré", S.Kit.IsGuarding());
	BS_EQ("Le clic refusé ne part pas en retard", S.Count(EBSBrecheEvent::SwingStart), 0);
	BS_PASS;
}

BS_TEST(FBSBrechePlungeMotionTest, "BestSlayer.Breche.Plunge.SteeringAndDashCut")
{
	FSim S;
	S.In.Position = FVector(0, 0, 8.0);
	S.In.bGrounded = false;
	S.In.Velocity = FVector(5.0, 0, 0);
	S.In.MoveDir = FVector(1, 0, 0);
	S.Run(6);
	S.Click();
	BS_TRUE("Chute", S.Kit.IsPlunging());
	BS_NEAR("Tombe à fall_speed", S.In.Velocity.Z, -S.Config.PlungeFallSpeed, 1e-3);
	const double Start = S.In.Velocity.X;
	BS_TRUE("Vitesse à plat × 0,3 au départ", Start < 3.0);
	S.Run(4);
	BS_TRUE("Puis le joueur dirige sa chute (pas de × 0,3 à chaque tick)", S.In.Velocity.X > Start);
	S.Dash(FVector(1, 0, 0));
	BS_FALSE("Le bélier coupe la chute", S.Kit.IsPlunging());
	BS_TRUE("Bélier en l'air", S.Kit.IsRamming());
	BS_EQ("Pas de réception", S.Count(EBSBrecheEvent::PlungeLand), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheLineTest, "BestSlayer.Breche.Plunge.LineStartsPastCircle")
{
	FSim S;
	// Dans l'axe mais dans le disque à plat et trop haut pour lui : ni cercle, ni ligne
	const uint64 Above = S.World.Add(FVector(2.0, 0, 5.0));
	const uint64 Far = S.World.Add(FVector(6.5, 0, 0));
	S.In.Position = FVector(0, 0, 3.0);
	S.In.bGrounded = false;
	S.Run(6);
	S.Click();
	S.Run(20);
	BS_EQ("Rien au-dessus du cercle", S.World.Get(Above).Damages.Num(), 0);
	BS_EQ("La faille part du bord du cercle", S.World.Get(Far).Damages.Num(), 1);
	BS_TRUE("Chute et faille en ligne : dégâts physiques", S.World.Get(Far).Types[0] == FString(TEXT("physique")));
	BS_PASS;
}

BS_TEST(FBSBrecheAimPitchTest, "BestSlayer.Breche.Combo.RempartFollowsReticleHeight")
{
	FSim Up;
	Up.In.AimPitchDeg = 30.f;
	Up.Click();
	Up.Run(Up.Config.Phases[0] + 1);
	FSim Flat;
	Flat.Click();
	Flat.Run(Flat.Config.Phases[0] + 1);
	const FBSBrecheEventData* A = Up.Last(EBSBrecheEvent::RempartLaunch);
	const FBSBrecheEventData* B = Flat.Last(EBSBrecheEvent::RempartLaunch);
	BS_TRUE("Deux remparts lancés", A != nullptr && B != nullptr);
	BS_TRUE("Visée haute : le rempart monte", A && B && A->To.Z > B->To.Z + 2.0);
	BS_PASS;
}

BS_TEST(FBSBrecheInterruptTest, "BestSlayer.Breche.Ultimate.GaugeGainsOnInterrupt")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(4.0, 0, 0));
	S.World.Get(Enemy).bWindup = true;
	S.Click();
	S.Run(20);
	const float Cut = S.Kit.GetGauge().Charge;
	FSim N;
	N.World.Add(FVector(4.0, 0, 0));
	N.Click();
	N.Run(20);
	BS_NEAR("Préparation coupée : + gain_interrupt (10)", Cut - N.Kit.GetGauge().Charge, 10.0, 1e-3);
	BS_TRUE("Remparts : dégâts de faille", S.World.Get(Enemy).Types[0] == FString(TEXT("faille")));
	BS_PASS;
}

BS_TEST(FBSBrecheLeapTest, "BestSlayer.Breche.Jump.LeapStartsAtTheFeet")
{
	FSim S;
	S.In.Position = FVector(3, 2, 0);
	S.Click();
	S.Run(2);
	const FVector Feet = S.In.Position;
	S.In.bJumpPressed = true;
	S.Step();
	const FBSBrecheEventData* Leap = S.Last(EBSBrecheEvent::Leap);
	BS_TRUE("Le saut coupe le coup : Bond du bélier", Leap != nullptr);
	if (!Leap)
	{
		BS_PASS;
	}
	BS_EQ("Une seule onde", S.Count(EBSBrecheEvent::Leap), 1);
	BS_NEAR("Part des pieds", (Leap->From - Feet).Size(), 0.0, 1e-3);
	BS_NEAR("Vers le viseur sans direction tenue", Leap->Dir.X, 1.0, 1e-4);
	// Comme `player.gd > _process_movement` : le tick du saut freine encore à l'accélération du sol
	BS_NEAR("Élan du Bond", S.In.Velocity.X, S.Config.LeapSpeed - S.Config.Body.Acceleration / 60.f, 1e-3);
	BS_PASS;
}

BS_TEST(FBSBrechePulseTest, "BestSlayer.Breche.Charge.PulsesEveryTwelveTicks")
{
	FSim S;
	S.In.bAttackHeld = true;
	S.Click();
	TArray<int32> At;
	TArray<float> Ratios;
	int32 Tick = 0;
	int32 Full = 0;
	for (int32 I = 0; I < 200 && Tick < 84; ++I)
	{
		const bool bWasCharging = S.Kit.IsCharging();
		S.Step();
		Tick += bWasCharging ? 1 : 0;
		for (const FBSBrecheEventData& E : S.Kit.GetEvents())
		{
			if (E.Type == EBSBrecheEvent::ChargePulse) { At.Add(Tick); Ratios.Add(E.Ratio); }
			if (E.Type == EBSBrecheEvent::ChargeFull) { Full = Tick; }
		}
	}
	BS_EQ("12, 24, 36, 48, puis 72 et 84 : la pleine charge tient lieu de battement", At.Num(), 6);
	if (At.Num() != 6)
	{
		BS_PASS;
	}
	BS_EQ("Premier battement au 12e tick", At[0], 12);
	for (int32 I = 1; I < 4; ++I)
	{
		BS_EQ("Cadence régulière", At[I] - At[I - 1], 12);
		BS_TRUE("La charge monte", Ratios[I] > Ratios[I - 1]);
	}
	BS_EQ("La pleine charge tombe en cadence", Full - At[3], 12);
	BS_NEAR("Sous le minimum : ratio 0", Ratios[0], 0.0, 1e-6);
	BS_NEAR("Tenue pleine : ratio 1", Ratios[5], 1.0, 1e-6);
	S.In.bAttackHeld = false;
	S.Run(30);
	BS_EQ("Plus de battement une fois relâchée", S.Count(EBSBrecheEvent::ChargePulse), 6);
	BS_PASS;
}

BS_TEST(FBSBrecheAbandonTest, "BestSlayer.Breche.Charge.AbandonDropsItWithoutAPush")
{
	FSim S;
	S.In.bAttackHeld = true;
	S.Click();
	S.Run(S.Config.ChargeHoldTicks + S.Config.ChargeFullTicks);
	BS_TRUE("En charge", S.Kit.IsCharging());
	S.Kit.AbandonCharge();
	S.Run(30); // clic encore tenu : elle ne repart pas
	S.In.bAttackHeld = false;
	S.Run(30);
	BS_FALSE("Charge perdue", S.Kit.IsCharging());
	BS_EQ("Annulation annoncée", S.Count(EBSBrecheEvent::ChargeCancel), 1);
	BS_EQ("Aucune poussée", S.Count(EBSBrecheEvent::Push), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheFrontBlockTest, "BestSlayer.Breche.Charge.FrontBlockIsAnnounced")
{
	FSim S;
	S.In.bAttackHeld = true;
	S.Click();
	S.Run(S.Config.ChargeHoldTicks + 10);
	const uint64 Enemy = S.World.Add(FVector(1.0, 0, 0));
	S.EnemyHit(30.f, Enemy);
	S.Run(1);
	BS_EQ("Éclat de blocage au tick suivant", S.Count(EBSBrecheEvent::FrontBlock), 1);
	S.Run(40);
	const FBSHeroHurtResult Back = S.EnemyHit(30.f, Enemy, -1.f);
	BS_FALSE("Dans le dos : pas bloqué", Back.bAbsorbed);
	BS_FALSE("La charge tombe", S.Kit.IsCharging());
	BS_PASS;
}

BS_TEST(FBSBrecheStrikeBackTest, "BestSlayer.Breche.Hurt.DeathInsideOwnHitIsSafe")
{
	FSim S;
	for (int32 I = 0; I < 6; ++I) { S.World.Add(FVector(4.0, -1.0 + 0.4 * I, 0)); }
	S.World.StrikeBackKit = &S.Kit;
	S.World.StrikeBackDamage = 9000.f;
	S.Click();
	S.Run(20);
	BS_TRUE("Tué par le contre-coup de sa cible", S.Kit.GetBody().IsDead());
	BS_EQ("Remparts effacés à la fin du tick", S.Kit.ActiveVolleys(), 0);
	S.World.StrikeBackKit = nullptr;
	S.Kit.Reset();
	S.Click();
	BS_TRUE("Rejoue après réapparition", S.Kit.IsAttacking());
	BS_PASS;
}

BS_TEST(FBSBrecheItemBodyTest, "BestSlayer.Breche.Augments.BodyFollowsStats")
{
	FSim S;
	BS_NEAR("Résistance au recul de base", S.Kit.GetStats().Get(TEXT("knockback_resist")), 0.4, 1e-4);
	TArray<FString> Keys;
	TArray<float> Values;
	Keys.Add(TEXT("max_health_add"));
	Values.Add(20.f);
	Keys.Add(TEXT("knockback_resist"));
	Values.Add(0.2f);
	Keys.Add(TEXT("armor"));
	Values.Add(8.f);
	BS_FALSE("Carte : stat inconnue refusée", S.Kit.AddStatModifier(TEXT("stat_inconnue"), EBSStatLayer::Flat, 1.f, TEXT("carte")));
	BS_TRUE("Carte : stat connue", S.Kit.AddStatModifier(TEXT("armor"), EBSStatLayer::Flat, 5.f, TEXT("carte")));
	BS_NEAR("Carte : armure 37 sur le corps", S.Kit.GetBody().GetArmor(), 37.0, 1e-3);
	S.Kit.RemoveItem(TEXT("carte"));
	BS_NEAR("Carte retirée : armure 32", S.Kit.GetBody().GetArmor(), 32.0, 1e-3);
	S.Kit.ApplyItemStats(S.Stats, Keys, Values, TEXT("test"));
	BS_NEAR("PV max 165 + 20", S.Kit.GetBody().GetMaxHealth(), 185.0, 1e-3);
	BS_NEAR("Les PV suivent la hausse", S.Kit.GetBody().GetHealth(), 185.0, 1e-3);
	BS_NEAR("Résistance 0,6", S.Kit.GetBody().GetConfig().KnockbackResist, 0.6, 1e-4);
	BS_NEAR("Armure 40", S.Kit.GetBody().GetArmor(), 40.0, 1e-3);
	S.Kit.RemoveItem(TEXT("test"));
	BS_NEAR("Objet retiré : PV max rendus", S.Kit.GetBody().GetMaxHealth(), 165.0, 1e-3);
	BS_NEAR("PV bornés", S.Kit.GetBody().GetHealth(), 165.0, 1e-3);
	BS_NEAR("Armure rendue", S.Kit.GetBody().GetArmor(), 32.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSBrecheResetTest, "BestSlayer.Breche.Hurt.ResetClosesWhatIsVisible")
{
	FSim S;
	S.In.bSkillPressed = true;
	S.Step();
	S.Kit.Reset();
	S.All.Reset();
	S.Step();
	BS_EQ("Relance en garde : bouclier refermé", S.Count(EBSBrecheEvent::GuardClose), 1);
	S.In.bAttackHeld = true;
	S.Click();
	S.Run(S.Config.ChargeHoldTicks + 5);
	BS_TRUE("En charge", S.Kit.IsCharging());
	S.In.bAttackHeld = false;
	S.Kit.Reset();
	S.All.Reset();
	S.Step();
	BS_EQ("Charge refermée", S.Count(EBSBrecheEvent::ChargeCancel), 1);
	S.All.Reset();
	S.Run(5);
	BS_EQ("Une seule fois", S.Count(EBSBrecheEvent::ChargeCancel) + S.Count(EBSBrecheEvent::GuardClose), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheFreezeTest, "BestSlayer.Breche.Feel.OnlyTheRightBodiesFreeze")
{
	// Chute dans une meute : seul le héros se fige
	FSim S;
	S.World.Add(FVector(2.0, 0, 0));
	S.World.Add(FVector(-2.0, 0, 0));
	S.In.Position = FVector(0, 0, 3.0);
	S.In.bGrounded = false;
	S.Run(6);
	S.Click();
	int32 Frozen = 0;
	int32 Ms = 0;
	for (int32 I = 0; I < 20; ++I)
	{
		S.Step();
		Ms = FMath::Max(Ms, S.Kit.GetFeedback().HitstopMs);
		Frozen += S.Kit.GetFreezeTargets().Num();
	}
	BS_EQ("Arrêt lourd", Ms, S.Config.HitstopHeavyMs);
	BS_EQ("Aucune cible figée", Frozen, 0);

	// Citadelle : la première cible de l'onde seulement
	FSim U;
	U.World.Add(FVector(3.0, 0, 0), 5000.f);
	U.World.Add(FVector(0, 5.0, 0), 5000.f);
	U.Kit.GetGauge().SetCharge(U.Kit.GetGauge().MaxCharge);
	U.In.bUltimatePressed = true;
	U.Step();
	BS_NEAR("Télégraphe vers le viseur", U.Last(EBSBrecheEvent::UltWindup)->Dir.X, 1.0, 1e-4);
	int32 WaveFrozen = 0;
	for (int32 I = 0; I < 70; ++I) { U.Step(); WaveFrozen += U.Kit.GetFreezeTargets().Num(); }
	BS_EQ("Une cible figée", WaveFrozen, 1);
	BS_EQ("Les deux touchées", U.World.Get(2).Damages.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSBrecheWallPoseTest, "BestSlayer.Breche.Feel.HeldRempartsSwingAndGuard")
{
	FSim S;
	const FVector Ahead(1, 0, 0);
	const FVector Rest = S.Kit.RempartPose(1, S.In.Position, Ahead, 1.f).Position;
	BS_TRUE("Au repos : à droite, un peu en arrière", Rest.Y > 0.6 && Rest.X < 0.0);

	// Coup 1 : le bras porte le bouclier vers l'avant, le rempart part de là
	S.Click();
	S.Run(S.Config.Phases[0] + 2);
	const FBSBrecheEventData* L = S.Last(EBSBrecheEvent::RempartLaunch);
	BS_TRUE("Rempart lancé", L != nullptr);
	if (L)
	{
		BS_TRUE("Il part de devant l'épaule", L->From.X - S.In.Position.X > 0.3);
		BS_TRUE("Et plus écarté qu'au repos", L->From.Y > Rest.Y + 0.05);
	}
	S.Run(90);
	BS_NEAR("Le bouclier revient à l'épaule", S.Kit.RempartPose(1, S.In.Position, Ahead, 1.f).Position.X - S.In.Position.X, Rest.X, 0.02);

	// Garde : il glisse devant sans saut
	S.In.bSkillPressed = true;
	double Before = S.Kit.RempartPose(1, S.In.Position, Ahead, 1.f).Position.X;
	double Largest = 0.0;
	for (int32 I = 0; I < 30; ++I)
	{
		S.Step();
		const double Now = S.Kit.RempartPose(1, S.In.Position, Ahead, 1.f).Position.X;
		Largest = FMath::Max(Largest, FMath::Abs(Now - Before));
		Before = Now;
	}
	BS_TRUE("Devant en garde", Before - S.In.Position.X > 0.4);
	BS_TRUE("Aucun saut de plus de 20 cm par tick", Largest < 0.2);
	BS_PASS;
}

BS_TEST(FBSBrecheCancelTest, "BestSlayer.Breche.Hurt.EveryStateIsClosed")
{
	// Chute coupée par la relance
	FSim S;
	S.In.Position = FVector(0, 0, 12.0);
	S.In.bGrounded = false;
	S.Run(6);
	S.Click();
	BS_TRUE("En chute", S.Kit.IsPlunging());
	S.Kit.Reset();
	S.Step();
	BS_EQ("Chute refermée", S.Count(EBSBrecheEvent::PlungeCancel), 1);

	// Ultime coupé pendant sa préparation ; la zone annoncée est la vraie
	FSim U;
	U.Kit.GetGauge().SetCharge(U.Kit.GetGauge().MaxCharge);
	U.In.bUltimatePressed = true;
	U.Step();
	BS_NEAR("Rayon annoncé", U.Last(EBSBrecheEvent::UltWindup)->Radius, U.Config.UltDistance, 1e-4);
	U.Kit.Reset();
	U.Step();
	BS_EQ("Ultime refermé", U.Count(EBSBrecheEvent::UltCancel), 1);

	// Poussée : le cône annoncé porte son angle
	FSim P;
	P.In.bAttackHeld = true;
	P.Click();
	P.Run(P.Config.ChargeHoldTicks + P.Config.ChargeFullTicks + 20);
	P.In.bAttackHeld = false;
	P.Run(2);
	const FBSBrecheEventData* Push = P.Last(EBSBrecheEvent::Push);
	BS_TRUE("Demi-angle de la Poussée", Push && Push->HalfAngleDeg == P.Config.PushHalfAngleDeg);
	BS_PASS;
}

BS_TEST(FBSBrechePierceTest, "BestSlayer.Breche.Guard.ThrowHitsEveryBodyInLine")
{
	// Mêmes distances que le test en vrai monde (BSBrecheWorldTest)
	FSim S;
	const uint64 Near = S.World.Add(FVector(3.0, 0, 0), 5000.f);
	const uint64 Far = S.World.Add(FVector(4.5, 0, 0), 5000.f);
	S.In.bSkillPressed = true;
	S.Run(2);
	S.In.bSkillPressed = true;
	S.Run(40);
	BS_EQ("Devant : une fois par lancer (registre commun hors riposte)", S.World.Get(Near).Damages.Num(), 1);
	BS_EQ("Derrière : touché aussi", S.World.Get(Far).Damages.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSBrecheRespawnTest, "BestSlayer.Breche.Hurt.RespawnKeepsEndingsAndProtects")
{
	// Mort en garde, puis relance dans l'annonce de la mort : la garde est quand même refermée
	FSim S;
	S.Kit.SetFacing(FVector(0, 1, 0));
	S.In.bSkillPressed = true;
	S.Step();
	const FBSHeroHurtResult R = S.EnemyHit(100000.f, 7);
	BS_TRUE("Mort", R.bDied);
	S.Kit.Reset(1.f, 0.5f);
	S.All.Reset();
	S.Step();
	BS_EQ("Garde refermée une fois", S.Count(EBSBrecheEvent::GuardClose), 1);
	BS_NEAR("Relevé à moitié", S.Kit.GetBody().GetHealth(), S.Kit.GetBody().GetMaxHealth() * 0.5f, 1e-3);
	BS_TRUE("Protégé à l'arrivée", S.EnemyHit(20.f, 7).Taken <= 0);
	S.Run(61);
	BS_TRUE("Puis vulnérable", S.EnemyHit(20.f, 7).Taken > 0);
	BS_NEAR("Face d'apparition gardée", S.Kit.Facing().Y, 1.0, 1e-4);

	// Bélier sans direction : devant le corps
	S.Run(60);
	S.Dash(FVector(0, 0, 0));
	BS_TRUE("Bélier devant le corps", S.Last(EBSBrecheEvent::RamStart) && S.Last(EBSBrecheEvent::RamStart)->Dir.Y > 0.99);
	BS_PASS;
}

BS_TEST(FBSBrecheCubeTest, "BestSlayer.Breche.Combo.RempartDamagesTheCubeItHits")
{
	FSim S;
	const uint64 Cube = S.World.Add(FVector(2.4, 0, 0), 5000.f);
	const uint64 Behind = S.World.Add(FVector(4.0, 0, 0), 5000.f);
	S.World.bHasWall = true;
	S.World.WallX = 2.f;
	S.World.WallOwner = Cube;
	S.Click();
	S.Run(40);
	BS_EQ("Le cube visé est abîmé", S.World.Get(Cube).Damages.Num(), 1);
	BS_EQ("Il protège ce qui est derrière", S.World.Get(Behind).Damages.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBrecheHurtHookTest, "BestSlayer.Breche.Hurt.HooksShieldGuardAndPreventDeath")
{
	/** Bouclier réglable, puis mort annulée si demandé. */
	struct FBrecheTestWard : public IBSHeroHurtHook
	{
		FBSBrecheKit* Kit = nullptr;
		float Left = 0.f;
		bool bSaves = false;
		int32 Hurts = 0;
		virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			const float Passed = FMath::Max(Hurt.Damage - Left, 0.f);
			Left = FMath::Max(Left - Hurt.Damage, 0.f);
			return Passed;
		}
		virtual bool PreventHeroDeath(const FBSHeroHurtView&) override
		{
			if (bSaves) { Kit->GetBody().SurviveLethalHit(1.f, 1.f); }
			return bSaves;
		}
		virtual void OnHeroHurt(const FBSHeroHurtView&) override { ++Hurts; }
	};

	// Garde sous bouclier : PV et jauge intacts, le rempart se remplit quand même du coup brut
	FBrecheTestWard Ward;
	Ward.Left = 1000.f;
	FSim S;
	S.Kit.GetBody().AddHurtHook(&Ward);
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(20);
	const float Full = S.Kit.GetBody().GetHealth();
	const float Charge = S.Kit.GetGauge().Charge;
	const FBSHeroHurtResult Shielded = S.EnemyHit(50.f, 0);
	BS_TRUE("Tout absorbé, mais le coup touche", Shielded.bLanded && Shielded.AfterArmor > 0 && Shielded.Taken == 0);
	BS_NEAR("PV intacts", S.Kit.GetBody().GetHealth(), Full, 0.0);
	BS_NEAR("Jauge inchangée", S.Kit.GetGauge().Charge, Charge, 0.0);
	BS_NEAR("Stock du coup brut 50 × 0,6", S.Kit.StoredImpact(), 30.0, 1e-3);

	// Mur d'acier sous bouclier : le blocage s'annonce, la charge continue
	FSim M;
	M.Kit.GetBody().AddHurtHook(&Ward);
	M.In.bAttackPressed = true;
	M.In.bAttackHeld = true;
	M.Run(60);
	BS_TRUE("Mur d'acier tenu", M.Kit.IsCharging());
	M.EnemyHit(30.f, 7);
	M.Step();
	BS_EQ("Blocage annoncé", M.Count(EBSBrecheEvent::FrontBlock), 1);
	BS_TRUE("Charge gardée", M.Kit.IsCharging());

	// Coup mortel annulé en garde : 1 PV, protégé, ni stock ni fermeture de garde
	FBrecheTestWard Cape;
	Cape.bSaves = true;
	FSim D;
	Cape.Kit = &D.Kit;
	D.Kit.GetBody().AddHurtHook(&Cape);
	D.In.bSkillPressed = true;
	D.Step();
	D.Run(20);
	const FBSHeroHurtResult Saved = D.EnemyHit(5000.f, 0);
	BS_TRUE("Mort annulée", Saved.bDeathPrevented && !Saved.bDied && !D.Kit.GetBody().IsDead());
	BS_NEAR("1 PV", D.Kit.GetBody().GetHealth(), 1.0, 1e-4);
	BS_NEAR("Aucun stock sur ce coup", D.Kit.StoredImpact(), 0.0, 1e-6);
	BS_TRUE("Garde toujours ouverte", D.Kit.IsGuarding());
	BS_TRUE("La jauge compte le coup, comme Godot", D.Kit.GetGauge().Charge > 0.f);
	BS_EQ("Aucune étape après la mort annulée", Cape.Hurts, 0);
	BS_TRUE("Protégée ensuite", D.EnemyHit(5000.f, 0).bEvaded);

	// Le modificateur reste après une réapparition, et part quand on le retire
	Cape.bSaves = false;
	D.Kit.Reset(0.f, 1.f);
	D.EnemyHit(10.f, 0);
	BS_EQ("Gardé après la réapparition", Cape.Hurts, 1);
	D.Kit.GetBody().RemoveHurtHook(&Cape);
	D.Kit.Reset(0.f, 1.f);
	D.EnemyHit(10.f, 0);
	BS_EQ("Retiré", Cape.Hurts, 1);
	BS_PASS;
}

BS_TEST(FBSBrecheNestedDeathTest, "BestSlayer.Breche.Hurt.NestedLethalHitStopsTheFirst")
{
	// Épines : l'ennemi frappé répond par un coup mortel avant la fin du premier. Une seule mort, garde vidée, aucun stock
	struct FBrecheTestThorns : public IBSHeroHurtHook
	{
		FSim* Sim = nullptr;
		virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
		{
			if (Hurt.RawDamage < 1000.f) { Sim->EnemyHit(9000.f, 0); }
		}
	};
	FBrecheTestThorns Thorns;
	FSim S;
	Thorns.Sim = &S;
	S.Kit.GetBody().AddHurtHook(&Thorns);
	S.In.bSkillPressed = true;
	S.Step();
	S.Run(20);
	const FBSHeroHurtResult First = S.EnemyHit(20.f, 0);
	BS_TRUE("Morte par la riposte", S.Kit.GetBody().IsDead() && !First.bDied);
	BS_NEAR("Aucun stock après la mort", S.Kit.StoredImpact(), 0.0, 1e-6);
	S.Run(2);
	BS_EQ("Garde refermée une fois", S.Count(EBSBrecheEvent::GuardClose), 1);
	BS_PASS;
}

// --- Le jeu relâche le clic à la place du joueur : cartes, pause, fin de partie --------------------------------------

BS_TEST(FBSBrecheAbandonRechargeTest, "BestSlayer.Breche.Charge.AbandonThenRecharge")
{
	for (const bool bStillHeld : {false, true})
	{
		FSim S;
		S.World.Add(FVector(3.0, 0, 0), 5000.f);
		S.In.bAttackHeld = true;
		S.Click();
		S.Run(S.Config.ChargeHoldTicks + S.Config.ChargeFullTicks + 20);
		BS_TRUE("Charge pleine", S.Kit.IsCharging() && S.Count(EBSBrecheEvent::ChargeFull) == 1);
		S.Kit.AbandonCharge();
		S.In.bAttackHeld = bStillHeld; // clic lâché par le jeu, ou encore tenu au retour du menu
		S.Run(90);
		BS_FALSE("Charge perdue, et le clic tenu ne la relance pas", S.Kit.IsCharging());
		BS_EQ("Annulation annoncée", S.Count(EBSBrecheEvent::ChargeCancel), 1);
		S.In.bAttackHeld = false;
		S.Run(30);
		BS_EQ("Aucune Poussée", S.Count(EBSBrecheEvent::Push), 0);
		S.In.bAttackHeld = true;
		S.Click();
		S.Run(S.Config.ChargeHoldTicks + S.Config.ChargeFullTicks + 20);
		BS_TRUE("La charge suivante se remplit", S.Kit.IsCharging());
		S.In.bAttackHeld = false;
		S.Step();
		BS_EQ("Et part", S.Count(EBSBrecheEvent::Push), 1);
	}
	BS_PASS;
}

BS_TEST(FBSBrecheStandDownTest, "BestSlayer.Breche.MatchEnd.NothingFires")
{
	FSim S;
	const uint64 Enemy = S.World.Add(FVector(5.0, 0, 0), 5000.f);
	S.Kit.GetGauge().SetCharge(S.Kit.GetGauge().MaxCharge);
	S.In.bUltimatePressed = true;
	S.Run(5);
	BS_TRUE("Ultime en préparation", S.Kit.IsCastingUltimate());
	S.Kit.StandDown();
	S.Run(180);
	BS_EQ("La Citadelle ne part pas", S.Count(EBSBrecheEvent::UltRelease), 0);
	BS_NEAR("Aucun dégât", S.World.Get(Enemy).Total(), 0.0, 1e-6);
	S.Kit.GetGauge().SetCharge(S.Kit.GetGauge().MaxCharge);
	S.In.bUltimatePressed = true;
	S.Run(static_cast<int32>(S.Config.UltWindup * 60.f) + 2);
	BS_EQ("Partie suivante : l'ultime marche", S.Count(EBSBrecheEvent::UltRelease), 1);
	FSim L;
	const uint64 Near = L.World.Add(FVector(3.0, 0, 0), 5000.f);
	L.In.bAttackHeld = true;
	L.Click();
	L.Run(L.Config.ChargeHoldTicks + L.Config.ChargeFullTicks + 20);
	const float Before = L.World.Get(Near).Total();
	L.In.bAttackHeld = false;
	L.Kit.StandDown();
	L.Run(60);
	BS_EQ("La Poussée ne part pas", L.Count(EBSBrecheEvent::Push), 0);
	BS_NEAR("Aucun dégât de plus", L.World.Get(Near).Total(), Before, 1e-6);
	BS_PASS;
}

#endif
