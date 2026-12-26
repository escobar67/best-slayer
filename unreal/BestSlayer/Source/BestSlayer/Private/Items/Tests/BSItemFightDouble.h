#pragma once

// Combat type d'un héros devant 1, 3, 6 ou 10 ennemis (BSBalanceSimTest.cpp) : son vrai combo, coup par coup, avec l'angle de
// la lame, le vol des croissants et des remparts et la vitesse d'attaque ; sa compétence, ses dashs, les coups reçus et les
// éliminations passent tous par FBSItemFeed, comme dans le jeu.

#include "BSItemArenaDouble.h"
#include "Combat/BSCombatMath.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Hero/Severe/BSSevereConfig.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSItemFeed.h"

#include <algorithm>
#include <vector>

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
		float Haste = 1.f;
		/** Dash dès qu'il est prêt, puis attaque de dash ; le combo remplit les trous. */
		bool bDashSpam = false;
		/** Le bélier et son onde repoussent la foule ; faux : elle est coincée contre un mur, ou trop lourde. */
		bool bRecoil = true;
	};
	/** Par seconde. Dégâts : par ennemi présent. */
	struct FYield
	{
		double Combo = 0.0, Effect = 0.0;
		/** Frappes qui ont touché au moins un ennemi, et départs de l'effet porté. */
		double Blows = 0.0, Fires = 0.0;
		/** PV rendus ou épargnés ; Taken = PV frappés. */
		double Life = 0.0, Taken = 0.0;
		double SkillCut = 0.0, DashCut = 0.0;
		/** Part du temps où un ennemi est figé, et attractions subies par ennemi. */
		double Stunned = 0.0, Pulls = 0.0;
	};

	/** Une frappe en cours : la lame, un croissant, leur écart, un rempart, une onde ou une ruée. */
	struct FBlow
	{
		enum class EKind : uint8 { Blade, Crescent, Split, Rempart, Converge, Wave, Rush };
		EKind Kind = EKind::Blade;
		int32 Number = 0;
		const TCHAR* Tag = TEXT("combo");
		double Damage = 0.0, Side = 1.0, Reach = 0.0, Width = 0.0;
		int32 Age = 0, Life = 1;
		FVector From = FVector(0, 0, 0), Dir = FVector(1, 0, 0);
		std::vector<uint64> Hit;
	};

	inline FVector Bend(const FVector& S, const FVector& C, const FVector& E, double T) { return (S + (C - S) * T) * (1.0 - T) + (C + (E - C) * T) * T; }
	inline double Apart(const FVector& A, const FVector& B, const FVector& P)
	{
		const FVector D = B - A;
		const double T = FMath::Clamp(FVector::DotProduct(P - A, D) / FMath::Max(D.SizeSquared(), 1e-6), 0.0, 1.0);
		return (P - (A + D * T)).Size();
	}

	/** Vrai si la frappe passe sur P pendant cette image (mêmes courses que BSSevereCrescents et BSBrecheKit, à plat). */
	inline bool Touches(const FBlow& B, const FVector& P)
	{
		constexpr double Body = 0.4;
		const FVector Right(-B.Dir.Y, B.Dir.X, 0.0);
		const double T0 = static_cast<double>(B.Age) / B.Life, T1 = static_cast<double>(B.Age + 1) / B.Life;
		using namespace FBSSevereConstants;
		const FVector Parked = B.From + B.Dir * B.Reach;
		switch (B.Kind)
		{
		case FBlow::EKind::Blade:
		{
			const FVector To = P - B.From;
			const double Far = To.Size();
			return Far <= B.Reach + Body && (Far < Body || FMath::Acos(FMath::Clamp(FVector::DotProduct(To, B.Dir) / Far, -1.0, 1.0)) <= FMath::DegreesToRadians(B.Width) + FMath::Asin(FMath::Min(Body / Far, 1.0)));
		}
		case FBlow::EKind::Crescent:
		{
			const FVector Side = Right * B.Side, S = B.From + Side * 0.9, C = B.From + B.Dir * CastControlForward + Side * CastControlLateral, E = Parked + Side * CastSpreadBase;
			return Apart(Bend(S, C, E, T0), Bend(S, C, E, T1), P) <= CrescentSweepRadius + Body;
		}
		case FBlow::EKind::Split:
			for (const double Way : {-1.0, 1.0})
			{
				const FVector Side = Right * Way, S = Parked + Side * CastSpreadBase, C = S + B.Dir * SplitControlForward + Side * SplitControlLateral, E = S + Side * B.Width + B.Dir * SplitForward;
				if (Apart(Bend(S, C, E, T0), Bend(S, C, E, T1), P) <= CrescentSweepRadius + Body) { return true; }
			}
			return false;
		case FBlow::EKind::Rempart:
		{
			const FVector S = B.From + Right * (0.6 * B.Side);
			return Apart(S + B.Dir * (B.Reach * T0), S + B.Dir * (B.Reach * T1), P) <= B.Width + Body;
		}
		case FBlow::EKind::Converge:
			for (const double Way : {-1.0, 1.0})
			{
				const FVector S = B.From + Right * (0.6 * Way), D = Parked - S;
				if (Apart(S + D * T0, S + D * T1, P) <= B.Width + Body) { return true; }
			}
			return false;
		case FBlow::EKind::Wave: return (P - B.From).Size() <= B.Reach * T1 + Body;
		case FBlow::EKind::Rush: return Apart(B.From + B.Dir * (B.Reach * T0), B.From + B.Dir * (B.Reach * T1), P) <= B.Width + Body;
		}
		return false;
	}

	inline FYield Fight(const FString& Hero, const FBSFlatJson& Kit, const FString& Special, const FPlan& Plan, bool bTuned = true)
	{
		// Sévère se tient loin : ses croissants s'écartent au bout de leur course, à 6 m
		FVector Stand(Hero == FString(TEXT("severe")) ? 3.6 : 0.0, 0, 0);
		static const FVector Slots[10] = {FVector(2, 0, 0), FVector(2.2, 1.1, 0), FVector(2.2, -1.1, 0), FVector(0.9, 2.1, 0), FVector(0.9, -2.1, 0),
			FVector(-1.7, 0.6, 0), FVector(3.3, 0.5, 0), FVector(3.0, -1.7, 0), FVector(0.1, 2.9, 0), FVector(-0.9, -2.2, 0)};
		constexpr float MaxHealth = 200.f;
		constexpr float Blow = 10.f;
		constexpr double Follow = 6.0 / 60.0; // les ennemis recollent au héros (m par image)
		BSItemEffectsTestUtil::FArenaDouble A(bTuned);
		A.MaxHealth = MaxHealth;
		A.Health = MaxHealth * Plan.HealthRatio;
		A.Armor = Plan.Armor;
		A.HeroName = Hero;
		for (int32 I = 0; I < Plan.Foes; ++I) { A.AddFoe(Slots[I].X + Stand.X, Slots[I].Y, 1.0e9f); }
		if (!Special.IsEmpty()) { A.Wear(*Special, Plan.Copies); }
		FBSItemFeed Feed(A.Effects, FBSItemFeedRules::ForHero(Hero));
		const auto N = [&Kit](const FString& K, float D) { return Kit.NumberOr(K, D); };
		const bool bMelee = Hero != FString(TEXT("severe")) && Hero != FString(TEXT("breche"));
		const double Reach = static_cast<double>(N(TEXT("attack.range"), 3.f));
		const bool bSevere = Hero == FString(TEXT("severe")), bBreche = Hero == FString(TEXT("breche"));
		const auto TicksOf = [](float S) { return FMath::Max(FMath::CeilToInt(S * 60.f - 1e-3f), 1); };
		// Les croissants suivent la cadence, avec le plancher du jeu (FBSSevereCrescents::SetHaste)
		const float FlightFloor = N(TEXT("attack.flight_haste_floor"), 0.f);
		const float Pace = FlightFloor > 0.f ? FMath::Max(1.f / FMath::Max(Plan.Haste, 1.f), FlightFloor) : 1.f;
		std::vector<FBlow> Flying;
		int32 Swings = 0, Rushes = 0, RushAt = -100000, StrikeLeft = 0, DashReady = 0, CrescentsBack = 0, LastFire = -1;
		FVector DashDir(1, 0, 0), Lunge(0, 0, 0);
		int32 LungeLeft = 0;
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
		const auto Tired = [&](int32 T) { return T - RushAt < static_cast<int32>(N(TEXT("dash_attack.tire_s"), 0.f) * 60.f) ? N(TEXT("dash_attack.tire_mult"), 1.f) : 1.f; };
		size_t Seen = 0;
		// Brèche fonce : un bélier plus court, qui touche au passage, puis l'onde qui repousse la foule (même frappe, même numéro)
		const int32 DashTicks = bBreche ? static_cast<int32>(N(TEXT("dash.ticks"), 6.f)) : 10;
		const double DashStep = bBreche ? static_cast<double>(N(TEXT("dash.speed"), 19.f)) / 60.0 : 0.4;
		std::vector<FVector> Shove(static_cast<size_t>(Plan.Foes), FVector(0, 0, 0));
		std::vector<int32> FrozenUntil(static_cast<size_t>(Plan.Foes), 0), RestUntil(static_cast<size_t>(Plan.Foes), 0);
		for (int32 T = 0; T < Ticks; ++T)
		{
			++A.Tick;
			if (LungeLeft > 0)
			{
				--LungeLeft;
				A.Feet = A.Feet + Lunge;
			}
			else
			{
				A.Aim = (A.Foes[0].Feet - A.Feet).GetSafeNormal();
				if (A.Aim.SizeSquared() < 0.5) { A.Aim = FVector(1, 0, 0); }
			}
			if (Plan.bDashSpam && T >= DashReady && StrikeLeft <= 0)
			{
				// Au travers de la foule, puis retour sur elle avec l'attaque de dash
				DashAt = T;
				DashDir = A.Aim;
				DashReady = T + TicksOf(DashCooldown) + (bBreche ? static_cast<int32>(N(TEXT("dash_attack.recover_ticks"), 9.f)) : 0);
			}
			else if (!Plan.bDashSpam && Plan.bFull && T % 180 == 90) { DashAt = T; DashSign = bSevere ? -1.0 : -DashSign; DashDir = FVector(DashSign, 0, 0); }
			// Sévère recule : la foule la rattrape en trois secondes, elle dashe en arrière et reprend sa distance
			if (bSevere && Plan.bFull) { Stand.X = 3.6 * FMath::Clamp(1.0 - static_cast<double>(T - DashAt) / 180.0, 0.0, 1.0); }
			const bool bDashing = T - DashAt < DashTicks;
			if (bBreche && T == DashAt)
			{
				FBlow B;
				B.Kind = FBlow::EKind::Rush;
				B.Number = -(++Rushes);
				B.Tag = TEXT("breche_belier");
				B.Damage = N(TEXT("dash.damage"), 16.f) * Tired(T);
				B.From = A.Feet;
				B.Dir = DashDir;
				B.Life = DashTicks;
				B.Reach = DashStep * DashTicks;
				B.Width = N(TEXT("dash.hit_radius"), 0.92f);
				Flying.push_back(B);
			}
			if (bDashing) { A.Feet = A.Feet + DashDir * DashStep; }
			if (Plan.bDashSpam && T - DashAt == DashTicks)
			{
				FBlow B;
				B.Number = -(bBreche ? Rushes : ++Rushes);
				B.Tag = TEXT("dash_attack");
				// Martelée, la percée s'essouffle (FBSHeroReflex::RushYield)
				B.Damage = N(TEXT("dash_attack.damage"), 20.f) * Tired(T);
				RushAt = T;
				B.From = A.Feet;
				B.Dir = A.Aim;
				B.Kind = bBreche ? FBlow::EKind::Wave : FBlow::EKind::Rush;
				B.Life = bBreche ? TicksOf(BSBrecheConst::RamWaveS) : static_cast<int32>(N(TEXT("dash_attack.strike_ticks"), 10.f));
				B.Reach = bBreche ? N(TEXT("dash_attack.radius"), 3.f) : N(TEXT("dash_attack.strike_speed"), 26.f) * B.Life / 60.f;
				B.Width = N(TEXT("dash_attack.hit_radius"), 1.f);
				StrikeLeft = (bBreche ? 0 : B.Life) + static_cast<int32>(N(TEXT("dash_attack.recover_ticks"), 8.f));
				if (!bBreche)
				{
					Lunge = B.Dir * (B.Reach / B.Life);
					LungeLeft = B.Life;
				}
				Flying.push_back(B);
			}
			for (int32 I = 0; I < Plan.Foes; ++I)
			{
				const FVector D = A.Feet + Stand + Slots[I] - A.Foes[I].Feet;
				FVector& Push = Shove[static_cast<size_t>(I)];
				if (Push.Size() > 0.05)
				{
					// Le recul retombe de 30 m/s² (BSEnemyBase), l'ennemi ne marche pas pendant ce temps
					A.Foes[I].Feet = A.Foes[I].Feet + Push * (1.0 / 60.0);
					Push = Push.GetSafeNormal() * FMath::Max(Push.Size() - 0.5, 0.0);
				}
				else if (T >= FrozenUntil[static_cast<size_t>(I)]) { A.Foes[I].Feet = A.Foes[I].Feet + D.GetSafeNormal() * FMath::Min(Follow, D.Size()); }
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
			// Le combo : préparation, frappe, retour ; le dash et la ruée le coupent, les tirs déjà partis volent encore
			if (bDashing || StrikeLeft > 0) { Step = 0; Phase = 0; Left = 0; --StrikeLeft; }
			else if (--Left <= 0 && !(Phase == 0 && Step == 0 && T < CrescentsBack))
			{
				const FString Root = Step == 2 ? TEXT("attack.finisher_phases.") : TEXT("attack.phases.");
				if (Phase == 1)
				{
					FBlow B;
					B.Number = ++Swings;
					B.Tag = Step == 2 ? TEXT("finisher") : TEXT("combo");
					B.Damage = N(FString(TEXT("attack.combo_damage.")) + FString::FromInt(Step), 0.f);
					B.From = A.Feet;
					B.Dir = A.Aim;
					B.Reach = Reach;
					B.Side = Step == 0 ? 1.0 : -1.0;
					B.Width = N(TEXT("attack.half_angle_deg"), 60.f);
					B.Life = FMath::Max(BSCombatMath::PhaseTicks(static_cast<int32>(N(Root + TEXT("1"), 3.f)), Plan.Haste), 1);
					if (bSevere)
					{
						B.Kind = Step == 2 ? FBlow::EKind::Split : FBlow::EKind::Crescent;
						B.Life = TicksOf(N(Step == 2 ? TEXT("attack.split_time") : TEXT("attack.outbound_time"), 0.27f) * Pace);
						B.Width = N(TEXT("attack.split_width"), 3.4f);
						if (Step == 2)
						{
							// L'écart attend le dernier croissant ; le combo suivant attend leur retour
							for (const FBlow& F : Flying) { if (F.Kind == FBlow::EKind::Crescent) { B.Age = FMath::Min(B.Age, F.Age - F.Life); } }
							CrescentsBack = T - B.Age + B.Life + TicksOf(N(TEXT("attack.return_time"), 0.25f) * Pace);
						}
					}
					else if (bBreche)
					{
						B.Kind = Step == 2 ? FBlow::EKind::Converge : FBlow::EKind::Rempart;
						B.Life = TicksOf(BSBrecheConst::RempartOutboundS);
						B.Width = BSBrecheConst::ComboSweepRadius;
						if (Step == 2) { B.Reach = N(TEXT("attack.convergence"), 3.1f); }
					}
					Flying.push_back(B);
				}
				Left = FMath::Max(BSCombatMath::PhaseTicks(static_cast<int32>(N(Root + FString::FromInt(Phase), 5.f)), Plan.Haste), 1);
				Phase = (Phase + 1) % 3;
				if (Phase == 0) { Step = (Step + 1) % 3; }
			}
			for (size_t K = 0; K < Flying.size();)
			{
				FBlow& B = Flying[K];
				if (B.Age >= 0)
				{
					// Explosion du finisher : devant la lame, au bouclier, ou sous les croissants qui s'écartent
					if (B.Age == 0 && B.Kind != FBlow::EKind::Wave && FString(B.Tag) == TEXT("finisher")) { Feed.NoteFinisher(B.From + B.Dir * (bSevere ? B.Reach : 1.6), bMelee); }
					for (const auto& F : A.Foes)
					{
						if (std::find(B.Hit.begin(), B.Hit.end(), F.Id) != B.Hit.end() || !Touches(B, F.Feet)) { continue; }
						if (B.Hit.empty()) { Out.Blows += 1.0; }
						B.Hit.push_back(F.Id);
						Feed.NoteHit(F.Id, F.Feet, B.Tag, static_cast<int32>(B.Damage), false, B.Number);
						Out.Combo += B.Damage / Plan.Foes;
						// Un ennemi seul tient lieu de boss : il ne recule pas
						if (bBreche && B.Number < 0 && Plan.Foes > 1 && Plan.bRecoil)
						{
							const bool bWave = B.Kind == FBlow::EKind::Wave;
							const FVector Away = bWave ? (F.Feet - B.From).GetSafeNormal() : B.Dir;
							Shove[static_cast<size_t>(F.Id - 1)] = Away * static_cast<double>(N(bWave ? TEXT("dash_attack.knockback") : TEXT("dash.knockback"), bWave ? 20.f : 8.f));
						}
					}
				}
				if (++B.Age < B.Life) { ++K; continue; }
				if (B.Kind == FBlow::EKind::Converge)
				{
					// Entrechoc : l'onde garde le numéro et les touches de la volée
					B.Kind = FBlow::EKind::Wave;
					B.From = B.From + B.Dir * B.Reach;
					B.Reach = N(TEXT("attack.shock_radius"), 3.9f);
					B.Age = 0;
					B.Life = TicksOf(BSBrecheConst::ConvergenceWaveS);
					++K;
					continue;
				}
				Flying.erase(Flying.begin() + static_cast<std::ptrdiff_t>(K));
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
				if (T != LastFire) { Out.Fires += 1.0; LastFire = T; }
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
		Out.Blows /= S; Out.Fires /= S; Out.Combo /= S; Out.Effect /= S; Out.Life /= S; Out.Taken /= S; Out.Stunned /= S; Out.Pulls /= S;
		Out.SkillCut = A.SkillCut / S;
		Out.DashCut = (A.DashCut + static_cast<float>(A.DashResets) * DashCooldown) / S;
		return Out;
	}
}
