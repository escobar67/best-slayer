#pragma once

// Faux monde et faux héros des tests d'effets d'objets (BSItemEffectsTest.cpp, BSEconomyTest.cpp).

#include "BSItemsTestData.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSHeroBody.h"
#include "Items/BSItemEffects.h"

namespace BSItemEffectsTestUtil
{
	/** Faux monde et faux héros : cibles rondes au sol, morts annoncées tout de suite ou au tick suivant. */
	class FArenaDouble : public IBSHeroWorld, public IBSItemEffectHost
	{
	public:
		struct FFoe { uint64 Id = 0; FVector Feet = FVector(0, 0, 0); float Health = 1000.f; };
		struct FHitLog { uint64 Id = 0; FBSKitHit Hit; };
		struct FDeath { uint64 Id = 0; FVector Feet = FVector(0, 0, 0); FString Tag; };

		const BSItemsTestData::FShipped& Shipped;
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

		/** bTuned : données d'Unreal (Data/reglages), au lieu de celles de Godot. */
		explicit FArenaDouble(bool bTuned = false) : Shipped(BSItemsTestData::FShipped::Once(bTuned)), Effects(*this, Shipped.Data.Effects, Specials) {}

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
		int32 Wave = 0;
		FString HeroName;
		virtual int32 ItemWave() const override { return Wave; }
		virtual FString ItemHero() const override { return HeroName; }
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
