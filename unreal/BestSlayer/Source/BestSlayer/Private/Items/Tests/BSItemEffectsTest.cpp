// Tests des effets de comportement des objets (BestSlayer.Items.Effects.*), dans un faux monde sans moteur.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSItemsTestData.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSHeroBody.h"
#include "Items/BSItemFeed.h"
#include "Items/BSItemHurtHook.h"

namespace BSItemEffectsTestUtil
{
	/** Faux monde et faux héros : cibles rondes au sol, morts annoncées tout de suite ou au tick suivant. */
	class FArenaDouble : public IBSHeroWorld, public IBSItemEffectHost
	{
	public:
		struct FFoe { uint64 Id = 0; FVector Feet = FVector(0, 0, 0); float Health = 1000.f; };
		struct FHitLog { uint64 Id = 0; FBSKitHit Hit; };
		struct FDeath { uint64 Id = 0; FVector Feet = FVector(0, 0, 0); FString Tag; };

		BSItemsTestData::FShipped Shipped;
		FBSItemSpecials Specials;
		FBSItemEffects Effects;
		TArray<FFoe> Foes;
		TArray<FHitLog> Log;
		TArray<FDeath> Deaths;
		TArray<FBSItemCue> Cues;
		/** Vrai : les morts attendent FlushDeaths, comme UBSRosterKitComponent. */
		bool bDeferDeaths = false;
		int32 Tick = 0;
		/** Vrai corps du héros ; nul : PV du faux héros. */
		FBSHeroBody* Body = nullptr;
		FVector Feet = FVector(0, 0, 0);
		FVector Aim = FVector(1, 0, 0);
		float Health = 100.f;
		float MaxHealth = 100.f;
		float Armor = 0.f;
		float SkillCut = 0.f;
		float DashCut = 0.f;
		int32 DashResets = 0;
		float Invulnerable = 0.f;
		float Healed = 0.f;

		FArenaDouble() : Effects(*this, Shipped.Data.Effects, Specials) {}

		void Wear(const TCHAR* Special, int32 N = 1) { for (int32 i = 0; i < N; ++i) { Specials.Add(Special); } }
		uint64 AddFoe(double X, double Y, float InHealth = 1000.f)
		{
			FFoe F;
			F.Id = static_cast<uint64>(Foes.Num() + 1);
			F.Feet = FVector(X, Y, 0.0);
			F.Health = InHealth;
			Foes.Add(F);
			return F.Id;
		}
		int32 Hits(const TCHAR* Tag, uint64 Only = 0) const
		{
			int32 N = 0;
			for (const FHitLog& L : Log) { N += L.Hit.Tag == Tag && (Only == 0 || L.Id == Only) ? 1 : 0; }
			return N;
		}
		float DamageOf(const TCHAR* Tag) const
		{
			for (const FHitLog& L : Log) { if (L.Hit.Tag == Tag) { return L.Hit.Damage; } }
			return -1.f;
		}
		int32 CuesOf(const TCHAR* Effect, EBSItemCue Shape) const
		{
			int32 N = 0;
			for (const FBSItemCue& C : Cues) { N += C.Effect == Effect && C.Shape == Shape ? 1 : 0; }
			return N;
		}
		void FlushDeaths()
		{
			while (Deaths.Num() > 0)
			{
				const FDeath D = Deaths[0];
				Deaths.RemoveAt(0);
				Effects.OnKill(D.Id, D.Feet, D.Tag);
			}
		}
		/** Un coup d'ennemi, dans l'ordre demandé par FBSItemEffects. Faux si le Second souffle l'a annulé. */
		bool Hurt(float Damage, uint64 Attacker = 0, bool bSoft = false)
		{
			FBSItemHurt H;
			H.Base = Damage;
			H.Lost = Effects.Absorb(Damage);
			H.HealthBefore = Health;
			H.AttackerId = Attacker;
			H.bSoft = bSoft;
			if (Effects.TrySecondWind(H.Lost)) { return false; }
			Health = FMath::Max(Health - H.Lost, 0.f);
			Effects.OnDamageTaken(H);
			return true;
		}

		// --- IBSItemEffectHost
		virtual IBSHeroWorld& ItemWorld() override { return *this; }
		virtual int32 ItemTick() const override { return Tick; }
		virtual FVector HeroFeet() const override { return Feet; }
		virtual FVector HeroAimDir() const override { return Aim; }
		virtual float HeroHealth() const override { return Body ? Body->GetHealth() : Health; }
		virtual float HeroMaxHealth() const override { return Body ? Body->GetMaxHealth() : MaxHealth; }
		virtual float HeroArmor() const override { return Armor; }
		virtual float HealHero(float Amount) override
		{
			if (Body) { return Body->Heal(Amount); }
			const float Before = Health;
			Health = FMath::Min(Health + Amount, MaxHealth);
			Healed += Health - Before;
			return Health - Before;
		}
		virtual void SurviveAtOneHealth(float InvulnSeconds) override
		{
			if (Body) { Body->SurviveLethalHit(1.f, InvulnSeconds); }
			Health = 1.f;
			Invulnerable = InvulnSeconds;
		}
		virtual void CutSkillCooldown(float Seconds) override { SkillCut += Seconds; }
		virtual void CutDashCooldown(float Seconds) override { DashCut += Seconds; }
		virtual void ResetDashCooldown() override { ++DashResets; }
		virtual void ShowItemCue(const FBSItemCue& Cue) override { Cues.Add(Cue); }

		// --- IBSHeroWorld : seul ce que les effets utilisent
		virtual FVector ClipPath(const FVector&, const FVector& To) const override { return To; }
		virtual FVector FloorPoint(const FVector& P) const override { return P; }
		virtual void QueryDisc(const FVector& Center, float Radius, TArray<uint64>& Out) const override
		{
			Collect(Center, Out, [&](const FFoe& F) { return BSHitGeometry::DiscHits(Center, Radius, 2.4f, F.Feet, 0.4f, 1.8f); });
		}
		virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const override
		{
			Collect(From, Out, [&](const FFoe& F) { return BSHitGeometry::SweepHits(From, To, Radius, F.Feet, 0.4f, 1.8f); });
		}
		virtual void QueryWedge(const FVector&, const FVector&, float, float, TArray<uint64>& Out) const override { Out.Reset(); }
		virtual void QueryBox(const FVector& Origin, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const override
		{
			const FVector Side(-Dir.Y, Dir.X, 0.0);
			Collect(Origin, Out, [&](const FFoe& F)
			{
				const FVector D = F.Feet - Origin;
				const double Along = FVector::DotProduct(D, Dir);
				return Along >= -0.4 && Along <= Length + 0.4 && FMath::Abs(FVector::DotProduct(D, Side)) <= HalfWidth + 0.4;
			});
		}
		virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const override
		{
			for (const FFoe& F : Foes) { if (F.Id == Id) { OutFeet = F.Feet; return true; } }
			return false;
		}
		virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const override { return TargetFeet(Id, OutCenter); }
		virtual bool IsAlive(uint64 Id) const override
		{
			for (const FFoe& F : Foes) { if (F.Id == Id) { return F.Health > 0.f; } }
			return false;
		}
		virtual bool IsWindingUp(uint64) const override { return false; }
		virtual bool InterruptWindup(uint64) override { return false; }
		virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) override
		{
			FBSKitHitResult R;
			for (FFoe& F : Foes)
			{
				if (F.Id != Id || F.Health <= 0.f) { continue; }
				FHitLog L;
				L.Id = Id;
				L.Hit = Hit;
				Log.Add(L);
				R.Final = FMath::Max(FMath::RoundToInt(Hit.Damage), 1);
				F.Health -= static_cast<float>(R.Final);
				R.bKilled = F.Health <= 0.f;
				if (R.bKilled)
				{
					FDeath D;
					D.Id = Id;
					D.Feet = F.Feet;
					D.Tag = Hit.Tag;
					Deaths.Add(D);
				}
				break;
			}
			if (R.bKilled && !bDeferDeaths) { FlushDeaths(); }
			return R;
		}
		virtual void Stun(uint64, float) override {}
		virtual void PullToward(uint64, const FVector&, float) override {}
		virtual void QueryProjectiles(const FVector&, const FVector&, float, TArray<uint64>& Out) const override { Out.Reset(); }
		virtual bool ReflectProjectile(uint64, const FVector&) override { return false; }
		virtual int32 BlockProjectilesInBox(const FVector&, const FVector&, float, float) override { return 0; }
		virtual FVector MoveHero(const FVector& Delta) override { return Delta; }
		virtual float RandomUnit() override { return 0.5f; }

	private:
		template <typename TPred>
		void Collect(const FVector& Origin, TArray<uint64>& Out, TPred Pred) const
		{
			struct FNear { uint64 Id = 0; double Dist = 0.0; };
			TArray<FNear> Found;
			for (const FFoe& F : Foes)
			{
				if (F.Health > 0.f && Pred(F))
				{
					FNear N;
					N.Id = F.Id;
					N.Dist = (F.Feet - Origin).SizeSquared();
					Found.Add(N);
				}
			}
			Found.Sort([](const FNear& A, const FNear& B) { return A.Dist != B.Dist ? A.Dist < B.Dist : A.Id < B.Id; });
			Out.Reset();
			for (const FNear& N : Found) { Out.Add(N.Id); }
		}
	};
}

BS_TEST(FBSItemFxRules, "BestSlayer.Items.Effects.PureRules")
{
	using namespace BSItemEffectRules;
	int32 Counter = 4;
	BS_EQ("6e coup : une onde", Step(Counter, 3, 6), 1);
	BS_EQ("le reste est gardé", Counter, 1);
	BS_TRUE("onde vitale en passant sous le seuil", NovaTriggers(40.f, 30.f, 100.f, 0.35f, 10, 10));
	BS_FALSE("déjà dessous", NovaTriggers(30.f, 20.f, 100.f, 0.35f, 10, 10));
	BS_FALSE("en recharge", NovaTriggers(40.f, 30.f, 100.f, 0.35f, 9, 10));
	BS_FALSE("mort", NovaTriggers(40.f, 0.f, 100.f, 0.35f, 10, 10));
	BS_NEAR("carapace × 2", ThornsDamage(20.f, 0.6f, 6.f, 2), 36.0, 1e-4);
	float Ward = 20.f;
	BS_NEAR("30 contre 20", WardAbsorb(30.f, Ward, 0, 10), 10.0, 1e-5);
	BS_NEAR("bouclier vidé", Ward, 0.0, 1e-5);
	Ward = 20.f;
	BS_NEAR("expiré", WardAbsorb(30.f, Ward, 10, 10), 30.0, 1e-5);
	const TArray<FVector> Fan = FanDirs(FVector(1, 0, 0), 3, 30.f);
	BS_EQ("3 lames", Fan.Num(), 3);
	BS_NEAR("celle du milieu suit la visée", Fan[1].X, 1.0, 1e-6);
	BS_NEAR("symétriques", Fan[0].Y + Fan[2].Y, 0.0, 1e-6);
	BS_NEAR("30°", Fan[2].X, 0.8660254, 1e-5);
	BS_NEAR("riposte plafonnée", RiposteHeal(40.f, 0.6f, 10.f, 100.f), 10.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSItemFxAttack, "BestSlayer.Items.Effects.AttackCounters")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("blade_wave"));
	A.Wear(TEXT("whirl_cleave"));
	A.Wear(TEXT("overcharge_chain"));
	A.Wear(TEXT("hit_mend"));
	A.Health = 50.f;
	const uint64 Near = A.AddFoe(2.0, 0.0);
	const uint64 Far = A.AddFoe(8.0, 0.0);
	A.AddFoe(-6.0, 0.0);
	const FVector At(2.0, 0.0, 0.0);
	A.Effects.OnAttackHits(4, At);
	BS_EQ("rien avant le compte", A.Log.Num(), 0);
	A.Effects.OnAttackHits(2, At);
	BS_EQ("lame-tempête au 6e, devant", A.Hits(TEXT("blade_wave")), 2);
	BS_TRUE("l'onde perce", A.Hits(TEXT("blade_wave"), Near) == 1 && A.Hits(TEXT("blade_wave"), Far) == 1);
	BS_EQ("éclair sur 3 cibles", A.Hits(TEXT("chain")), 3);
	A.Effects.OnAttackHits(4, At);
	BS_EQ("tourbillon au 10e, tout près seulement", A.Hits(TEXT("whirl_cleave")), 1);
	A.Effects.OnAttackHits(5, At, true);
	BS_NEAR("sève au 15e : 3 % des PV max", A.Health, 53.0, 1e-3);
	BS_EQ("une ruée ne charge pas le Gant", A.Effects.GetState().ChainHits, 4);
	A.Effects.OnAttackHits(0, At);
	BS_EQ("un coup dans le vide ne compte pas", A.Effects.GetState().ChainHits, 4);
	BS_EQ("finisher sans l'objet", A.Effects.OnFinisher(At), 0);
	A.Wear(TEXT("finisher_blast"), 2);
	BS_EQ("finisher explosif", A.Effects.OnFinisher(At), 1);
	BS_NEAR("dégâts × exemplaires", A.DamageOf(TEXT("finisher_blast")), 44.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSItemFxSkill, "BestSlayer.Items.Effects.SkillAndDash")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	for (const TCHAR* S : {TEXT("skill_empower"), TEXT("skill_nova"), TEXT("skill_fan"), TEXT("skill_ward"), TEXT("skill_dash_reset"),
		TEXT("dash_landing"), TEXT("dash_strike"), TEXT("dash_through"), TEXT("dash_echo")}) { A.Wear(S); }
	const uint64 Front = A.AddFoe(3.0, 0.0);
	A.Effects.OnSkillUsed();
	BS_EQ("onde de Résonance", A.Hits(TEXT("skill_nova")), 1);
	BS_EQ("une seule des trois lames touche", A.Hits(TEXT("skill_fan"), Front), 1);
	BS_EQ("dash rendu", A.DashResets, 1);
	for (int32 i = 0; i < 4; ++i) { A.Effects.OnAttackHits(1, FVector(3, 0, 0)); }
	BS_EQ("3 attaques catalysées, pas 4", A.Hits(TEXT("skill_empower")), 3);
	A.Hurt(12.f);
	BS_NEAR("l'Égide absorbe", A.Health, 100.0, 1e-4);
	A.Hurt(12.f);
	BS_NEAR("puis cède", A.Health, 96.0, 1e-4);
	BS_EQ("rupture montrée", A.CuesOf(TEXT("skill_ward"), EBSItemCue::Broken), 1);
	A.Effects.OnSkillUsed();
	A.Tick = 240;
	A.Hurt(5.f);
	BS_NEAR("expirée après 4 s", A.Health, 91.0, 1e-4);

	A.Effects.OnDashStart(A.HeroFeet());
	BS_EQ("écho au départ", A.Hits(TEXT("dash_echo")), 1);
	A.Effects.OnDashEnd(FVector(0, 0, 0), FVector(5, 0, 0));
	BS_EQ("traversé", A.Hits(TEXT("dash_through"), Front), 1);
	BS_EQ("éclat sur la cible traversée et à l'arrivée", A.CuesOf(TEXT("dash_through"), EBSItemCue::Pulse), 2);
	BS_EQ("arrivée", A.Hits(TEXT("dash_landing"), Front), 1);
	const int32 Before = A.Hits(TEXT("dash_strike"));
	A.Effects.OnAttackHits(1, FVector(3, 0, 0));
	A.Effects.OnAttackHits(1, FVector(3, 0, 0));
	BS_EQ("une seule frappe armée par dash", A.Hits(TEXT("dash_strike")) - Before, 1);
	for (const BSItemEffectsTestUtil::FArenaDouble::FHitLog& L : A.Log)
	{
		if (L.Hit.Tag == TEXT("dash_through")) { BS_NEAR("étourdit 0,6 s", L.Hit.StunSeconds, 0.6, 1e-5); }
	}
	BS_PASS;
}

BS_TEST(FBSItemFxKill, "BestSlayer.Items.Effects.KillsNeverChain")
{
	// Mêmes règles que le moteur annonce la mort tout de suite ou au tick suivant
	for (const bool bDeferred : {false, true})
	{
		BSItemEffectsTestUtil::FArenaDouble A;
		A.bDeferDeaths = bDeferred;
		A.Wear(TEXT("kill_burst"));
		A.Wear(TEXT("kill_shards"));
		A.Wear(TEXT("vampire_kill"));
		A.Wear(TEXT("hourglass"));
		A.Health = 50.f;
		const uint64 Victim = A.AddFoe(5.0, 0.0);
		A.AddFoe(6.0, 0.0, 1.f);
		A.AddFoe(7.0, 0.0, 1.f);
		A.AddFoe(7.5, 1.0, 1.f);
		A.AddFoe(9.0, 0.0);
		A.Foes[0].Health = 0.f;
		A.Effects.OnKill(Victim, FVector(5, 0, 0), TEXT("combo"));
		A.FlushDeaths();
		BS_EQ("2 éclats", A.Hits(TEXT("kill_shards")), 2);
		BS_EQ("une seule explosion montrée", A.CuesOf(TEXT("kill_burst"), EBSItemCue::Burst), 1);
		BS_EQ("la victime n'est pas refrappée", A.Hits(TEXT("kill_burst"), Victim), 0);
		BS_NEAR("vampirisme sur chaque mort", A.Health, 58.0, 1e-4);
		BS_NEAR("Sablier sur chaque mort", A.SkillCut, 2.0, 1e-4);
	}
	BSItemEffectsTestUtil::FArenaDouble B;
	B.Wear(TEXT("kill_pulse"));
	B.Health = 50.f;
	B.AddFoe(1.0, 0.0);
	for (int32 i = 0; i < 5; ++i) { B.Effects.OnKill(99, FVector(4, 0, 0), TEXT("combo")); }
	BS_EQ("onde à la 5e élimination", B.Hits(TEXT("kill_pulse")), 1);
	BS_NEAR("soin de 6 %", B.Health, 56.0, 1e-4);
	B.Health = 0.f;
	B.Wear(TEXT("vampire_kill"));
	B.Effects.OnKill(99, FVector(4, 0, 0), TEXT("combo"));
	BS_NEAR("un héros mort ne se soigne pas", B.Health, 0.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSItemFxHurt, "BestSlayer.Items.Effects.HurtReactions")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	for (const TCHAR* S : {TEXT("thorns"), TEXT("guard_shock"), TEXT("hurt_recharge"), TEXT("bulwark_pulse")}) { A.Wear(S); }
	A.Armor = 40.f;
	A.MaxHealth = 1000.f;
	A.Health = 1000.f;
	const uint64 Close = A.AddFoe(2.0, 0.0);
	const uint64 Archer = A.AddFoe(12.0, 0.0);
	A.Hurt(10.f, Close);
	BS_EQ("carapace", A.Hits(TEXT("thorns"), Close), 1);
	BS_NEAR("0,6 × 10 + 6", A.DamageOf(TEXT("thorns")), 12.0, 1e-4);
	BS_NEAR("Bastion : 18 + 40 × 0,25", A.DamageOf(TEXT("bulwark_pulse")), 28.0, 1e-4);
	BS_NEAR("Contre-courant", A.SkillCut, 1.0, 1e-5);
	A.Hurt(10.f, Archer);
	BS_EQ("le tireur ne se pique pas", A.Hits(TEXT("thorns"), Archer), 0);
	BS_EQ("Bastion en recharge", A.Hits(TEXT("bulwark_pulse")), 1);
	A.Hurt(10.f, Close, true);
	BS_EQ("une brûlure ne réveille rien", A.Hits(TEXT("guard_shock")), 0);
	A.Tick = 90;
	A.Hurt(10.f);
	BS_EQ("plaques au 3e vrai coup", A.Hits(TEXT("guard_shock")), 1);
	BS_EQ("Bastion prêt après 1,5 s", A.Hits(TEXT("bulwark_pulse")), 2);
	BS_NEAR("Contre-courant : 3 s entre deux", A.SkillCut, 1.0, 1e-5);

	BSItemEffectsTestUtil::FArenaDouble B;
	B.Wear(TEXT("blood_nova"));
	B.AddFoe(3.0, 0.0);
	B.Health = 40.f;
	B.Hurt(10.f);
	BS_NEAR("Cœur de titan : 30 + 25", B.Health, 55.0, 1e-4);
	BS_EQ("et repousse", B.Hits(TEXT("blood_nova")), 1);
	B.Hurt(30.f);
	BS_NEAR("pas deux fois en 25 s", B.Health, 25.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSItemFxSecondWind, "BestSlayer.Items.Effects.SecondWind")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("last_breath"));
	A.AddFoe(3.0, 0.0);
	A.Health = 20.f;
	BS_FALSE("coup mortel annulé", A.Hurt(50.f));
	BS_NEAR("1 PV", A.Health, 1.0, 1e-5);
	BS_NEAR("invulnérable 1,5 s", A.Invulnerable, 1.5, 1e-5);
	BS_EQ("onde", A.Hits(TEXT("second_souffle")), 1);
	BS_NEAR("la caméra tremble", A.Cues.Last().Shake, 0.8, 1e-5);
	A.Effects.OnHitDealt(20.f);
	BS_NEAR("riposte : 60 % des dégâts", A.Health, 13.0, 1e-4);
	A.Effects.OnHitDealt(1000.f);
	BS_NEAR("plafond : la moitié des PV max", A.Health, 51.0, 1e-4);
	A.Tick = 240;
	A.Health = 10.f;
	A.Effects.OnHitDealt(20.f);
	BS_NEAR("finie après 4 s", A.Health, 10.0, 1e-5);
	BS_TRUE("cape pas encore réarmée : mort", A.Hurt(50.f) && A.Health <= 0.f);
	A.Health = 10.f;
	for (int32 i = 0; i < 30; ++i) { A.Effects.OnKill(99, FVector(9, 0, 0), TEXT("combo")); }
	BS_EQ("réarmée après 30 éliminations", A.CuesOf(TEXT("last_breath"), EBSItemCue::Ready), 1);
	BS_FALSE("elle sauve de nouveau", A.Hurt(50.f));
	BS_PASS;
}

/** Débordement : la vague ne réarme plus la cape ; l'élimination d'un héros ou 120 s, oui (pvp.json > combat > last_breath_*). */
BS_TEST(FBSItemFxDuelBreath, "BestSlayer.Items.Effects.CapeEnDuel")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("last_breath"));
	const auto Step = [&A](int32 Tick) { A.Tick = Tick; A.Effects.SetDuelBreath(true, 7200); };
	Step(0);
	A.Health = 20.f;
	BS_FALSE("première mort annulée", A.Hurt(50.f));
	Step(600);
	for (int32 i = 0; i < 100; ++i) { A.Effects.OnKill(99, FVector(9, 0, 0), TEXT("combo")); }
	BS_EQ("cent monstres ne la réarment pas", A.CuesOf(TEXT("last_breath"), EBSItemCue::Ready), 0);
	Step(7199);
	BS_EQ("pas encore", A.CuesOf(TEXT("last_breath"), EBSItemCue::Ready), 0);
	Step(7200);
	BS_EQ("120 s : prête, et ça se voit", A.CuesOf(TEXT("last_breath"), EBSItemCue::Ready), 1);
	A.Health = 10.f;
	BS_FALSE("elle sauve de nouveau", A.Hurt(50.f));
	A.Effects.SetDuelBreath(false, 7200);
	Step(20000);
	A.Effects.SetDuelBreath(false, 7200);
	A.Health = 10.f;
	BS_TRUE("last_breath_per_life à 0 : plus de cape", A.Hurt(50.f) && A.Health <= 0.f);
	BS_PASS;
}

BS_TEST(FBSItemFxRealBody, "BestSlayer.Items.Effects.HookedOnRealHeroBody")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	for (const TCHAR* S : {TEXT("skill_ward"), TEXT("thorns"), TEXT("last_breath")}) { A.Wear(S); }
	FBSHeroBodyConfig C;
	C.MaxHealth = 100.f;
	C.Armor = 0.f;
	FBSHeroBody Body;
	Body.Configure(C);
	Body.Reset();
	A.Body = &Body;
	FBSItemHurtHook Hook(A.Effects);
	Body.AddHurtHook(&Hook);
	const uint64 Close = A.AddFoe(2.0, 0.0);
	const auto Blow = [&](float Damage, bool bShot = false)
	{
		FBSHeroIncomingHit H;
		H.Damage = Damage;
		H.SourceId = Close;
		H.bFromProjectile = bShot;
		for (int32 i = 0; i < 180; ++i)   // fin de l'invulnérabilité du coup précédent
		{
			bool bZ = false;
			Body.BeginTick(FVector(0, 0, 0), true, bZ);
		}
		return Body.ReceiveHit(H, FBSHeroHitContext());
	};
	A.Effects.OnSkillUsed();
	Blow(30.f);
	BS_NEAR("l'Égide prend 20 sur 30", Body.GetHealth(), 90.0, 1e-4);
	BS_NEAR("épines sur le coup brut : 0,6 × 30 + 6", A.DamageOf(TEXT("thorns")), 24.0, 1e-4);
	Blow(5.f, true);
	BS_EQ("un tir, même de près, ne pique pas son auteur", A.Hits(TEXT("thorns")), 1);
	BS_TRUE("Second souffle", Blow(500.f).bDeathPrevented);
	BS_NEAR("1 PV", Body.GetHealth(), 1.0, 1e-5);
	BS_TRUE("vivant et invulnérable", !Body.IsDead() && Body.IsInvulnerable());
	BS_EQ("une seule réponse aux épines", A.Hits(TEXT("thorns")), 1);
	Blow(500.f);
	BS_TRUE("cape vide : mort", Body.IsDead());
	Body.RemoveHurtHook(&Hook);
	BS_PASS;
}

BS_TEST(FBSItemFxResume, "BestSlayer.Items.Effects.SuspendResumesOnNewClock")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("skill_ward"));
	A.Wear(TEXT("bulwark_pulse"));
	A.Wear(TEXT("last_breath"));
	A.AddFoe(2.0, 0.0);
	A.Tick = 72000;
	A.Hurt(500.f);
	A.Hurt(0.f);
	A.Effects.OnSkillUsed();
	A.Tick += 60;
	const FBSItemEffectsState Saved = A.Effects.SaveState();
	BS_EQ("bouclier : 3 s restantes", Saved.WardEndTick, 180);

	BSItemEffectsTestUtil::FArenaDouble B;
	B.Wear(TEXT("skill_ward"));
	B.Wear(TEXT("bulwark_pulse"));
	B.Wear(TEXT("last_breath"));
	B.AddFoe(2.0, 0.0);
	B.Tick = 5;
	B.Effects.LoadState(Saved);
	B.Hurt(10.f);
	BS_NEAR("bouclier encore là", B.Health, 100.0, 1e-5);
	BS_EQ("Bastion encore en recharge", B.Hits(TEXT("bulwark_pulse")), 0);
	B.Tick = 5 + 180;
	B.Hurt(10.f);
	BS_NEAR("bouclier expiré à l'heure", B.Health, 90.0, 1e-5);
	BS_EQ("Bastion prêt à l'heure", B.Hits(TEXT("bulwark_pulse")), 1);
	BS_EQ("cape : compte gardé", B.Effects.GetState().BreathKillsLeft, 30);
	BS_PASS;
}

BS_TEST(FBSItemFxCoverage, "BestSlayer.Items.Effects.EveryGenericSpecialIsHandled")
{
	// Un effet générique du catalogue ou d'une transformation sans comportement ici serait un objet qui ne fait rien
	const BSItemsTestData::FShipped S;
	TArray<FString> Specials;
	for (const FBSItemDef& Item : S.Data.Catalog.Items)
	{
		if (!Item.Special.IsEmpty() && FBSItemCatalog::TextOf(S.Data.Catalog.SpecialHeroes, Item.Special, FString()).IsEmpty()) { Specials.Add(Item.Special); }
	}
	for (const FBSTransformationDef& T : S.Data.Transformations.Families) { if (!T.Special.IsEmpty()) { Specials.Add(T.Special); } }
	BS_TRUE("effets trouvés", Specials.Num() > 15);
	for (const FString& Special : Specials)
	{
		BSItemEffectsTestUtil::FArenaDouble A;
		A.Wear(*Special);
		A.AddFoe(1.5, 0.0);
		A.Health = 40.f;
		A.Effects.OnDashStart(A.HeroFeet());
		A.Effects.OnDashEnd(FVector(0, 0, 0), FVector(2, 0, 0));
		A.Effects.OnSkillUsed();
		A.Effects.OnFinisher(FVector(1, 0, 0));
		A.Effects.OnAttackHits(15, FVector(1, 0, 0));
		for (int32 i = 0; i < 5; ++i) { A.Effects.OnKill(99, FVector(1, 0, 0), TEXT("combo")); }
		for (int32 i = 0; i < 3; ++i) { A.Hurt(4.f, 1); }
		A.Hurt(500.f, 1);
		BS_TRUE("l'effet fait quelque chose", A.Log.Num() > 0 || A.Healed > 0.f || A.SkillCut > 0.f || A.DashResets > 0 || A.Effects.GetState().WardEndTick > 0);
	}
	BS_PASS;
}

BS_TEST(FBSItemFxToldDeath, "BestSlayer.Items.Effects.ToldDeaths")
{
	// Copie d'un héros en ligne : l'hôte tient sa vie
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("last_breath"));
	A.AddFoe(3.0, 0.0);
	FBSItemHurtHook Hook(A.Effects);
	FBSHeroHurtView Blow;
	Blow.Damage = 500.f;
	Hook.bToldDeaths = true;
	BS_FALSE("sa mort n'est jamais annulée ici", Hook.PreventHeroDeath(Blow));
	BS_EQ("et rien ne se montre", A.Cues.Num(), 0);
	A.Effects.Breathe();
	BS_NEAR("sauvetage annoncé : 1 PV", A.Health, 1.0, 1e-5);
	BS_EQ("avec son onde", A.CuesOf(TEXT("last_breath"), EBSItemCue::Burst), 1);
	BS_EQ("compté pour l'annonce", A.Effects.GetBreaths(), 1);
	A.Health = 20.f;
	Hook.bToldDeaths = false;
	A.Effects.Reset();
	BS_TRUE("chez l'hôte, la cape décide", Hook.PreventHeroDeath(Blow) && A.Effects.GetBreaths() == 2);
	BS_PASS;
}

BS_TEST(FBSItemFeedToldKill, "BestSlayer.Items.Feed.ToldKill")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("kill_burst"));
	const uint64 Dead = A.AddFoe(0.0, 0.0);
	A.AddFoe(1.0, 0.0);
	FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(TEXT("severe")));
	const FBSItemFeedFrame Still;
	Feed.NoteKill(Dead, FVector(0, 0, 0), TEXT(""));
	Feed.Advance(Still);
	BS_EQ("la mort annoncée souffle les voisins", A.Hits(TEXT("kill_burst")), 1);
	Feed.Advance(Still);
	BS_EQ("une seule fois", A.Hits(TEXT("kill_burst")), 1);
	Feed.NoteKill(Dead, FVector(0, 0, 0), TEXT("kill_burst"));
	Feed.Advance(Still);
	BS_EQ("tué par un effet : pas de chaîne", A.Hits(TEXT("kill_burst")), 1);
	BS_PASS;
}

BS_TEST(FBSItemFeedMelee, "BestSlayer.Items.Feed.MeleeAndRanged")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("overcharge_chain"));
	A.Wear(TEXT("finisher_blast"));
	const uint64 Foe = A.AddFoe(2.0, 0.0);
	const uint64 Side = A.AddFoe(2.0, 1.0);
	const FVector At(2.0, 0.0, 0.0);
	const FBSItemFeedFrame Still;
	{
		FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(TEXT("fantassin")));
		Feed.NoteHit(Foe, At, TEXT("combo"), 10, false);
		Feed.NoteHit(Side, At, TEXT("combo"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("plunge"), 10, false);
		Feed.Advance(Still);
		BS_EQ("deux touches du combo, pas la plongée", A.Effects.GetState().ChainHits, 2);
		Feed.Advance(Still);
		BS_EQ("comptées une seule fois", A.Effects.GetState().ChainHits, 2);
		Feed.NoteHit(Foe, At, TEXT("dash_attack"), 10, false);
		Feed.Advance(Still);
		BS_EQ("une percée ne charge pas le Gant", A.Effects.GetState().ChainHits, 2);
		Feed.NoteFinisher(At, true);
		Feed.Advance(Still);
		BS_EQ("l'explosion du finisher touche les deux", A.Hits(TEXT("finisher_blast")), 2);
		BS_EQ("et compte dans le coup", A.Effects.GetState().ChainHits, 4);
		Feed.NoteHit(Foe, At, TEXT("finisher_blast"), 22, false);
		Feed.NoteHit(Foe, At, TEXT("chain"), 15, false);
		Feed.Advance(Still);
		BS_EQ("un coup d'effet n'est pas une attaque", A.Effects.GetState().ChainHits, 4);
	}
	A.Effects.Reset();
	{
		FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(TEXT("breche")));
		Feed.NoteHit(Foe, At, TEXT("dash_attack"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("poussee"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("remparts"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("citadelle"), 10, false);
		Feed.Advance(Still);
		BS_EQ("Brèche : le bélier compte ; poussée, compétence et ultime non", A.Effects.GetState().ChainHits, 1);
	}
	A.Effects.Reset();
	{
		FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(TEXT("demain_9")));
		Feed.NoteHit(Foe, At, TEXT("pique"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("retour"), 10, false);
		Feed.NoteHit(Foe, At, TEXT("elan"), 10, false);
		Feed.Advance(Still);
		BS_EQ("Demain-9 : ni plongée, ni compétence, ni Élan dans le Gant", A.Effects.GetState().ChainHits, 0);
		Feed.NoteHit(Foe, At, TEXT("combo"), 10, false);
		Feed.Advance(Still);
		BS_EQ("le combo, oui", A.Effects.GetState().ChainHits, 1);
	}
	BS_PASS;
}

BS_TEST(FBSItemFeedMoves, "BestSlayer.Items.Feed.SkillDashAndKills")
{
	BSItemEffectsTestUtil::FArenaDouble A;
	A.Wear(TEXT("skill_dash_reset"));
	A.Wear(TEXT("dash_through"));
	A.Wear(TEXT("vampire_kill"));
	const uint64 Foe = A.AddFoe(3.0, 0.0);
	FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(TEXT("severe")));
	FBSItemFeedFrame F;
	F.SkillLeft = 5.f;
	Feed.Advance(F);
	BS_EQ("recharge déjà en cours au branchement : pas une compétence", A.DashResets, 0);
	F.SkillLeft = 0.f;
	Feed.Advance(F);
	F.SkillLeft = 6.f;
	Feed.Advance(F);
	F.SkillLeft = 5.9f;
	Feed.Advance(F);
	BS_EQ("une compétence, un effet", A.DashResets, 1);
	Feed.NoteSkillRecast();
	Feed.Advance(F);
	BS_EQ("le rappel compte aussi", A.DashResets, 2);

	F.bDashing = true;
	F.Feet = FVector(1.0, 0.0, 0.0);
	Feed.Advance(F);
	F.bDashing = false;
	F.Feet = FVector(5.0, 0.0, 0.0);
	Feed.Advance(F);
	BS_EQ("traversé du point de départ à l'arrivée", A.Hits(TEXT("dash_through"), Foe), 1);
	F.bDashing = true;
	Feed.Advance(F);
	F.bDashing = false;
	F.bLunging = true;
	F.Feet = FVector(0.0, 0.0, 0.0);
	Feed.Advance(F);
	F.bLunging = false;
	Feed.Advance(F);
	BS_EQ("dash devenu percée : pas de fin de dash", A.Hits(TEXT("dash_through"), Foe), 1);

	A.Health = 50.f;
	Feed.NoteHit(Foe, FVector(3.0, 0.0, 0.0), TEXT("combo"), 40, true);
	F.bDead = true;
	Feed.Advance(F);
	BS_NEAR("un héros mort ne vole plus rien", A.Health, 50.0, 1e-4);
	F.bDead = false;
	Feed.NoteHit(Foe, FVector(3.0, 0.0, 0.0), TEXT("braise"), 40, true);
	Feed.Advance(F);
	BS_NEAR("toute élimination soigne, quelle que soit l'attaque", A.Health, 52.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSItemFeedDashCut, "BestSlayer.Items.Feed.DashCutFloor")
{
	using namespace BSItemFeedRules;
	BS_EQ("coupe simple", DashTicksAfterCut(120, 0.5f, 9, 0.25f, 60), 90);
	BS_EQ("plancher au départ : 9 + 15 ticks", DashTicksAfterCut(40, 0.5f, 9, 0.25f, 0), 24);
	BS_EQ("plancher passé", DashTicksAfterCut(20, 0.5f, 9, 0.25f, 30), 0);
	BS_EQ("ne rallonge jamais", DashTicksAfterCut(10, 0.5f, 9, 0.25f, 0), 10);
	BS_PASS;
}

#endif
