#pragma once

// Combat type d'un héros devant 1, 3, 6 ou 10 ennemis (BSBalanceSimTest.cpp) : son vrai combo, coup par coup, sa compétence,
// ses dashs, les coups reçus et les éliminations passent tous par FBSItemFeed, comme dans le jeu.

#include "BSItemArenaDouble.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSItemFeed.h"

namespace BSItemFightUtil
{
	struct FPlan
	{
		int32 Foes = 1;
		/** Faux : le combo seul, sans compétence, dash, coup reçu ni élimination. */
		bool bFull = true;
		/** Une élimination toutes les 1,2 s. */
		bool bKills = false;
		float HealthRatio = 0.8f;
		float Armor = 40.f;
		int32 Copies = 1;
		int32 Seconds = 48;
	};
	/** Par seconde. Dégâts : par ennemi présent. */
	struct FYield
	{
		double Combo = 0.0, Effect = 0.0;
		/** PV rendus ou épargnés ; Taken = PV frappés. */
		double Life = 0.0, Taken = 0.0;
		double SkillCut = 0.0, DashCut = 0.0;
		/** Part du temps où un ennemi est figé, et attractions subies par ennemi. */
		double Stunned = 0.0, Pulls = 0.0;
	};

	inline FYield Fight(const FString& Hero, const FBSFlatJson& Kit, const FString& Special, const FPlan& Plan, bool bTuned = true)
	{
		static const FVector Slots[10] = {FVector(2, 0, 0), FVector(2.2, 1.1, 0), FVector(2.2, -1.1, 0), FVector(0.9, 2.1, 0), FVector(0.9, -2.1, 0),
			FVector(-1.7, 0.6, 0), FVector(3.3, 0.5, 0), FVector(3.0, -1.7, 0), FVector(0.1, 2.9, 0), FVector(-0.9, -2.2, 0)};
		constexpr float MaxHealth = 200.f;
		constexpr float Blow = 10.f;
		constexpr double Follow = 6.0 / 60.0; // les ennemis recollent au héros (m par image)
		BSItemEffectsTestUtil::FArenaDouble A(bTuned);
		A.MaxHealth = MaxHealth;
		A.Health = MaxHealth * Plan.HealthRatio;
		A.Armor = Plan.Armor;
		for (int32 I = 0; I < Plan.Foes; ++I) { A.AddFoe(Slots[I].X, Slots[I].Y, 1.0e9f); }
		if (!Special.IsEmpty()) { A.Wear(*Special, Plan.Copies); }
		FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(Hero));
		const auto N = [&Kit](const FString& K, float D) { return Kit.NumberOr(K, D); };
		const bool bMelee = Hero != FString(TEXT("severe")) && Hero != FString(TEXT("breche"));
		const double Reach = static_cast<double>(N(TEXT("attack.range"), 3.f)) + 0.6;
		const float SkillCooldown = N(TEXT("skill.cooldown"), 4.f);
		const float DashCooldown = N(TEXT("stats.dash_cooldown"), 0.8f);
		// Étiquette que pose la compétence, et ses touches (images après l'appui)
		const TCHAR* Tag = Hero == FString(TEXT("fantassin")) ? TEXT("blade") : Hero == FString(TEXT("breche")) ? TEXT("remparts")
			: Hero == FString(TEXT("severe")) ? TEXT("detonation_braise") : TEXT("retour_marque");
		const int32 SkillHits[2] = {Hero == FString(TEXT("fantassin")) ? 14 : 80, Hero == FString(TEXT("fantassin")) ? 45 : -1};
		FYield Out;
		int32 Step = 0, Phase = 0, Left = 0, SkillAt = -1000, DashAt = -1000;
		float SkillLeft = 0.f;
		double DashSign = 1.0;
		const int32 Ticks = Plan.Seconds * 60;
		size_t Seen = 0;
		std::vector<int32> FrozenUntil(static_cast<size_t>(Plan.Foes), 0), RestUntil(static_cast<size_t>(Plan.Foes), 0);
		for (int32 T = 0; T < Ticks; ++T)
		{
			++A.Tick;
			const bool bDashing = T - DashAt < 10;
			if (Plan.bFull && T % 180 == 90) { DashAt = T; DashSign = -DashSign; }
			if (bDashing) { A.Feet.X += 0.4 * DashSign; }
			for (int32 I = 0; I < Plan.Foes; ++I)
			{
				const FVector D = A.Feet + Slots[I] - A.Foes[I].Feet;
				if (T >= FrozenUntil[static_cast<size_t>(I)]) { A.Foes[I].Feet = A.Foes[I].Feet + D.GetSafeNormal() * FMath::Min(Follow, D.Size()); }
			}
			if (Plan.bFull)
			{
				SkillLeft = FMath::Max(SkillLeft - 1.f / 60.f, 0.f);
				if (SkillLeft <= 0.f && T % 180 < 80) { SkillLeft = SkillCooldown; SkillAt = T; }
				for (const int32 At : SkillHits)
				{
					if (At >= 0 && T - SkillAt == At) { for (const auto& F : A.Foes) { Feed.NoteHit(F.Id, F.Feet, Tag, 12, false); } }
				}
				if (T % 90 == 45)
				{
					const float Before = A.Health;
					A.Hurt(Blow, 1);
					Out.Life += FMath::Max(static_cast<double>(Blow - (Before - A.Health)), 0.0);
					Out.Taken += static_cast<double>(Blow);
				}
				if (Plan.bKills && T % 72 == 50) { Feed.NoteKill(9000u + static_cast<uint64>(T), A.Foes[(T / 72) % Plan.Foes].Feet, TEXT("combo")); }
			}
			// Le combo : préparation, frappe, retour ; le dash le coupe
			if (bDashing) { Step = 0; Phase = 0; Left = 0; }
			else if (--Left <= 0)
			{
				const FString Root = Step == 2 ? TEXT("attack.finisher_phases.") : TEXT("attack.phases.");
				if (Phase == 1)
				{
					const double Damage = N(FString(TEXT("attack.combo_damage.")) + FString::FromInt(Step), 0.f);
					if (Step == 2) { Feed.NoteFinisher(A.Feet + FVector(1.6, 0, 0), bMelee); }
					for (const auto& F : A.Foes)
					{
						if ((F.Feet - A.Feet).Size() > Reach) { continue; }
						Feed.NoteHit(F.Id, F.Feet, Step == 2 ? TEXT("finisher") : TEXT("combo"), static_cast<int32>(Damage), false);
						Out.Combo += Damage / Plan.Foes;
					}
				}
				Left = FMath::Max(static_cast<int32>(N(Root + FString::FromInt(Phase), 5.f)), 1);
				Phase = (Phase + 1) % 3;
				if (Phase == 0) { Step = (Step + 1) % 3; }
			}
			FBSItemFeedFrame Frame;
			Frame.Feet = A.Feet;
			Frame.bDashing = bDashing;
			Frame.SkillLeft = SkillLeft;
			const float Before = A.Health;
			Feed.Advance(Frame);
			Out.Life += static_cast<double>(FMath::Max(A.Health - Before, 0.f));
			A.Health = MaxHealth * Plan.HealthRatio;
			for (; Seen < static_cast<size_t>(A.Log.Num()); ++Seen)
			{
				const auto& L = A.Log[static_cast<int32>(Seen)];
				Out.Effect += static_cast<double>(L.Hit.Damage) / Plan.Foes;
				const size_t Foe = static_cast<size_t>(L.Id - 1);
				// Même répit que BSEnemyRules::ItemStun
				if (L.Hit.StunSeconds > 0.f && T >= RestUntil[Foe])
				{
					FrozenUntil[Foe] = T + static_cast<int32>(L.Hit.StunSeconds * 60.f);
					RestUntil[Foe] = FrozenUntil[Foe] + 120;
					Out.Stunned += static_cast<double>(L.Hit.StunSeconds) / Plan.Foes;
				}
				// Une attraction part de derrière la cible, vue du héros
				FVector Feet;
				if (A.TargetFeet(L.Id, Feet) && L.Hit.Knockback >= 6.f && (L.Hit.From - A.Feet).Size() > (Feet - A.Feet).Size() + 0.2) { Out.Pulls += 1.0 / Plan.Foes; }
			}
		}
		const double S = static_cast<double>(Plan.Seconds);
		Out.Combo /= S; Out.Effect /= S; Out.Life /= S; Out.Taken /= S; Out.Stunned /= S; Out.Pulls /= S;
		Out.SkillCut = A.SkillCut / S;
		Out.DashCut = (A.DashCut + static_cast<float>(A.DashResets) * DashCooldown) / S;
		return Out;
	}
}
