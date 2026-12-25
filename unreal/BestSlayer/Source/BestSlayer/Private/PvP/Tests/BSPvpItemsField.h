#pragma once

// Duel simulé AVEC distance, dash, foule et ultimes : chaque héros garde sa portée, court, traverse, tue des monstres et en
// subit. Modèle simple et sans hasard : il range les objets entre eux, il ne prédit pas un vrai joueur.

#include "BSPvpItemsKit.h"

namespace BSPvpItemsField
{
	using namespace BSPvpSettingsKit;

	/** Ce que donne un duel : avance du porteur (au-dessus de 1, il tue avant d'être tué), or, et PV rendus par minute. */
	struct FScore
	{
		float Lead = 1.f, GoldPerMin = 0.f, HealPerMin = 0.f;
	};

	struct FBody
	{
		const char* Id = "";
		float Move = 7.f, DashM = 4.f, Reach = 2.8f, SkillReach = 5.f, Factor = 0.6f, Max = 100.f, Left = 100.f, Armor = 0.f;
		int32 DashEvery = 60, DashAt = 90, DashLeft = 0, StunUntil = 0, UltAt = 720, Clock = 0, Next = 0, Kills = 0;
		FVector2D DashDir = FVector2D::ZeroVector;
		TArray<FBlow> Blows;
		FBSPvpDuelVictim Victim;
	};

	inline FBody Make(const char* Id)
	{
		const IBSPvpNumbers& N = BSPvpTestData::Hero(Id);
		FBody B;
		B.Id = Id;
		B.Move = Num(N, TEXT("stats.move_speed"));
		B.DashM = Num(N, TEXT("dash.speed"), 24.f) * Num(N, TEXT("dash.ticks"), 9.f) / 60.f;
		B.Reach = Num(N, TEXT("attack.range"));
		B.SkillReach = FMath::Max(Num(N, TEXT("skill.range")), B.Reach);
		B.Factor = Num(N, TEXT("attack.move_factor"));
		B.Max = B.Left = Num(N, TEXT("stats.max_health"));
		B.Armor = Num(N, TEXT("stats.armor"));
		B.Blows = Rotation(Id, FBuild());
		return B;
	}

	/** Un temps de mise à terre : Dying perd ses PV, l'autre garde toujours la moitié des siens. */
	inline float Fall(const char* Mine, const char* Theirs, const TCHAR* Item, int32 Dying, float StartM, int32 Miss, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M, FScore& Out)
	{
		constexpr int32 DashTicks = 9, Stun = 14, Limit = 5400;
		BSPvpItemsKit::FStage S;
		if (Item) { S.Items.Take(1, Item); }
		FBody F[2] = {Make(Mine), Make(Theirs)};
		for (int32 I = 0; I < 2; ++I)
		{
			FBSPvpItemBody& B = S.Of(I + 1);
			B.MaxHealth = B.Health = F[I].Max;
			B.BaseSpeedMS = F[I].Move;
			B.DashM = F[I].DashM;
			B.At = FVector2D(I == 0 ? 0.0 : static_cast<double>(StartM), 0.0);
		}
		S.Of(3).At = FVector2D(4.0, 4.0);
		S.Run(1);
		S.Items.OnBreachOpened();
		const TCHAR* const SkillTag = *S.Skill;
		int32 T = 0;
		const auto Hurt = [&](int32 To, float Damage)
		{
			const float Passed = S.Items.Absorb(To + 1, Damage);
			F[To].Left -= Passed;
			if (To != Dying) { F[To].Left = FMath::Max(F[To].Left, F[To].Max * 0.5f); }
			S.Of(To + 1).Health = FMath::Max(F[To].Left, 0.f);
			S.Items.OnHurt(To + 1, Damage, FMath::Max(F[To].Left, 0.f), false);
		};
		const auto Strike = [&](int32 From, float Base, bool bPhysical, const TCHAR* Tag, const TCHAR* ItemTag, bool bUlt)
		{
			const int32 To = 1 - From;
			FBSPvpDuelHit Hit;
			Hit.AttackerSlot = From + 1;
			Hit.AttackerHero = FString(F[From].Id);
			Hit.VictimHero = FString(F[To].Id);
			Hit.Tag = Tag;
			Hit.bUltimate = bUlt;
			Hit.BaseStaggerTicks = Stun;
			Hit.PveDamage = BSPvpDuel::Incoming(Base * S.Host.Of(To + 1, TEXT("damage_taken_mult")), F[To].Armor * S.Host.Of(To + 1, TEXT("armor")), bPhysical, F[To].Max, 0.f, C);
			Hit.PveDamage *= S.Items.DuelFactor(From + 1, To + 1);
			const FBSPvpDuelOutcome R = F[To].Victim.Take(Hit, F[To].Max, T, 60, C, M);
			if (R.Damage <= 0.f) { return; }
			if (R.bInterrupt) { F[To].StunUntil = FMath::Max(F[To].StunUntil, T + R.StaggerTicks); }
			S.Items.OnDuel(From + 1, To + 1);
			Hurt(To, R.Damage);
			S.Items.OnHit(From + 1, static_cast<uint64>(To + 1), EBSPvpPrey::Hero, ItemTag, bUlt, R.Damage, F[To].Left / F[To].Max);
		};
		for (; T < Limit; ++T)
		{
			if (T == 600) { S.Items.OnHeroDown(3); }
			for (int32 I = 0; I < 2; ++I)
			{
				FBody& Me = F[I];
				FBSPvpItemBody& B = S.Of(I + 1);
				const FVector2D Foe = S.Of(2 - I).At;
				const double Dist = FVector2D::Distance(B.At, Foe);
				const FVector2D To = Dist > 0.01 ? (Foe - B.At) * (1.0 / Dist) : FVector2D(1.0, 0.0);
				const bool bStunned = T < Me.StunUntil;
				const bool bNear = Dist <= static_cast<double>(Me.Reach);
				// Dash : combler l'écart, sinon traverser l'adversaire toutes les trois secondes
				if (Me.DashLeft == 0 && !bStunned && T >= Me.DashAt && (Dist > static_cast<double>(Me.Reach) + 1.0 || bNear))
				{
					Me.DashLeft = DashTicks;
					Me.DashAt = T + (bNear ? 180 : Me.DashEvery);
					Me.DashDir = To;
				}
				B.bDashing = Me.DashLeft > 0;
				if (B.bDashing)
				{
					--Me.DashLeft;
					B.At = B.At + Me.DashDir * static_cast<double>(Me.DashM * S.Host.Of(I + 1, TEXT("dash_speed_mult")) / static_cast<float>(DashTicks));
					B.SpeedMS = 0.f;
				}
				else if (!bStunned)
				{
					// Marche : chacun tient les huit dixièmes de sa portée ; le plus long bras recule devant l'autre
					const double Want = static_cast<double>(Me.Reach) * 0.8;
					const bool bKites = Me.Reach > F[1 - I].Reach + 1.f && Dist < Want * 0.7;
					const float Speed = Me.Move * S.Host.Of(I + 1, TEXT("move_speed_mult")) * (bNear ? Me.Factor : 1.f);
					const double Go = Dist > Want ? 1.0 : (bKites ? -1.0 : 0.0);
					B.At = B.At + To * (Go * static_cast<double>(Speed) / 60.0);
					// L'arène a un bord : reculer sans fin n'est pas possible
					if (B.At.Size() > 13.0) { B.At = B.At * (13.0 / B.At.Size()); }
					B.SpeedMS = Go != 0.0 ? Speed : 0.f;
				}
				else { B.SpeedMS = 0.f; }
				const bool bSwings = !bStunned && !B.bDashing && Dist <= static_cast<double>(Me.SkillReach);
				B.bActing = bSwings && bNear;
				if (bSwings)
				{
					++Me.Clock;
					for (; Me.Next < Me.Blows.Num() && Me.Blows[Me.Next].Tick <= Me.Clock; ++Me.Next)
					{
						const FBlow& Blow = Me.Blows[Me.Next];
						const bool bSkill = FString(Blow.Tag) == FString(TEXT("skill"));
						const int32 Turn = (Me.Next + Miss) % 5;
						if (Dist > static_cast<double>(bSkill ? Me.SkillReach : Me.Reach)) { continue; }
						if (Turn != 1 && Turn != 3) { Strike(I, Blow.Base, Blow.bPhysical, Blow.Tag, bSkill ? SkillTag : Blow.Tag, false); }
						else if (bSkill)
						{
							// La compétence manque le héros et touche le monstre d'à côté : le rebond, lui, trouve le héros
							const int32 Was = S.Host.Bounces;
							S.Items.OnHit(I + 1, 500, EBSPvpPrey::Monster, SkillTag, false, Blow.Base, 0.5f);
							S.BounceNext = Was;
						}
					}
				}
				if (T >= Me.UltAt && bSwings)
				{
					// Ultime : le héros et deux monstres
					Me.UltAt = T + 1500;
					const IBSPvpNumbers& N = BSPvpTestData::Hero(Me.Id);
					const float Hits = FString(Me.Id) == FString(TEXT("fantassin")) || FString(Me.Id) == FString(TEXT("demain_9")) ? 3.f : 1.f;
					Strike(I, Num(N, TEXT("ultimate.damage")) * Hits, false, TEXT("ult"), TEXT("ult"), true);
					for (uint64 K = 600; K < 602; ++K) { S.Items.OnHit(I + 1, K, EBSPvpPrey::Monster, TEXT("ult"), true, 30.f, 0.5f); }
				}
				// Foule : un monstre tué toutes les 2 s, trois coups chacun, à la portée du héros ; un coup reçu toutes les 2,5 s
				if ((T + I * 17) % 40 == 20) { S.Items.OnHit(I + 1, 700, EBSPvpPrey::Monster, TEXT("combo"), false, 14.f, 0.5f); }
				if ((T + I * 17) % 120 == 60)
				{
					++Me.Kills;
					S.Items.OnKill(I + 1, Me.Kills % 10 == 0 ? EBSPvpPrey::Elite : EBSPvpPrey::Monster, B.At + FVector2D(0.0, static_cast<double>(Me.Reach) * 0.8), 6, Me.Kills % 2 == 0);
				}
				if ((T + I * 31) % 150 == 100) { Hurt(I, 0.04f * Me.Max); }
			}
			const float HealedWas[2] = {S.Host.Healed[1], S.Host.Healed[2]};
			const int32 BouncesWas = S.Host.Bounces;
			S.Run(1);
			// Un rebond sur deux part vers le héros : l'autre finit sur un monstre
			if (S.BounceNext >= 0 && S.Host.Bounces > BouncesWas) { Strike(0, S.Host.LastBounce, false, TEXT("pvp_voisine"), TEXT("pvp_voisine"), false); }
			S.BounceNext = -1;
			for (const BSPvpItemsKit::FHost::FBroken& X : S.Host.Broken)
			{
				FBody& Me = F[X.Slot - 1];
				Me.StunUntil = FMath::Max(Me.StunUntil, T + Me.Victim.Control(Stun, T, 60, C));
				Hurt(X.Slot - 1, X.Damage);
				FBSPvpItemBody& B = S.Of(X.Slot);
				const FVector2D Away = B.At - X.From;
				const double L = FMath::Max(Away.Size(), 0.01);
				B.At = B.At + Away * (1.8 / L);
			}
			S.Host.Broken.Reset();
			for (int32 I = 0; I < 2; ++I)
			{
				F[I].Left = FMath::Min(F[I].Left + S.Host.Healed[I + 1] - HealedWas[I], F[I].Max);
				S.Of(I + 1).Health = FMath::Max(F[I].Left, 0.f);
			}
			if (S.Host.ReapedHero == Dying + 1) { F[Dying].Left = 0.f; }
			S.Host.ReapedHero = 0;
			if (F[Dying].Left <= 0.f) { break; }
		}
		const float Minutes = static_cast<float>(T + 1) / 3600.f;
		Out.GoldPerMin += static_cast<float>(S.Host.Gold) / Minutes;
		Out.HealPerMin += S.Host.Healed[1] / Minutes;
		return static_cast<float>(T + 1) / 60.f;
	}

	/** Moyenne de six départs : deux distances et trois suites de coups manqués. */
	inline FScore Play(const char* Mine, const char* Theirs, const TCHAR* Item, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M)
	{
		FScore Out;
		float Product = 1.f;
		for (const float Start : {7.f, 12.f})
		{
			for (int32 Miss = 0; Miss < 3; ++Miss)
			{
				const float Killed = Fall(Mine, Theirs, Item, 0, Start, Miss, C, M, Out);
				Product *= Killed / Fall(Mine, Theirs, Item, 1, Start, Miss, C, M, Out);
			}
		}
		Out.Lead = FMath::Pow(Product, 1.f / 6.f);
		Out.GoldPerMin /= 12.f;
		Out.HealPerMin /= 12.f;
		return Out;
	}

	/** Poursuite et fuite en ligne droite : celui de devant ne fait que courir et dasher, l'autre frappe dès qu'il est à portée. */
	struct FRun
	{
		/** Temps avant que le poursuivant soit à portée, et temps de vie du fuyard ; Limit s'il s'en sort. */
		float ReachedS = 0.f, LivedS = 0.f;
		static constexpr float Limit = 10.f;
	};

	/** Item va au poursuivant (bFlees faux) ou au fuyard. GapM : avance du fuyard ; Health : part des PV du porteur au départ. */
	inline FRun Race(const char* Bearer, const char* Other, const TCHAR* Item, bool bFlees, float GapM, float Health, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M)
	{
		BSPvpItemsKit::FStage S;
		if (Item) { S.Items.Take(1, Item); }
		const int32 Prey = bFlees ? 0 : 1, Hunter = 1 - Prey;
		FBody F[2] = {Make(Bearer), Make(Other)};
		for (int32 I = 0; I < 2; ++I)
		{
			FBSPvpItemBody& B = S.Of(I + 1);
			B.MaxHealth = B.Health = F[I].Max;
			B.BaseSpeedMS = F[I].Move;
			B.DashM = F[I].DashM;
			B.At = FVector2D(I == Prey ? static_cast<double>(GapM) : 0.0, 0.0);
			F[I].DashEvery = FMath::RoundToInt(60.f * Num(BSPvpTestData::Hero(F[I].Id), TEXT("stats.dash_cooldown")));
			F[I].DashAt = 30;
		}
		F[0].Left = S.Of(1).Health = F[0].Max * Health;
		FRun Out;
		Out.ReachedS = Out.LivedS = FRun::Limit;
		S.Run(1);
		bool bReached = false;
		for (int32 T = 0; T < static_cast<int32>(FRun::Limit * 60.f); ++T)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				FBody& Me = F[I];
				FBSPvpItemBody& B = S.Of(I + 1);
				const float Gap = static_cast<float>(S.Of(Prey + 1).At.X - S.Of(Hunter + 1).At.X);
				const bool bNear = I == Hunter && Gap <= Me.Reach;
				B.bActing = bNear;
				if (T < Me.StunUntil) { B.SpeedMS = 0.f; B.bDashing = false; continue; }
				if (Me.DashLeft == 0 && T >= Me.DashAt && !bNear) { Me.DashLeft = 9; Me.DashAt = T + 9 + Me.DashEvery; }
				B.bDashing = Me.DashLeft > 0;
				B.SpeedMS = Me.Move * S.Host.Of(I + 1, TEXT("move_speed_mult")) * (bNear ? Me.Factor : 1.f);
				float Go = B.SpeedMS / 60.f;
				if (B.bDashing) { --Me.DashLeft; Go = Me.DashM * S.Host.Of(I + 1, TEXT("dash_speed_mult")) / 9.f; }
				if (I == Hunter) { Go = FMath::Min(Go, FMath::Max(Gap - Me.Reach * 0.6f, 0.f)); }
				B.At.X += static_cast<double>(Go);
				if (!bNear) { continue; }
				if (!bReached) { bReached = true; Out.ReachedS = static_cast<float>(T) / 60.f; }
				++Me.Clock;
				for (; Me.Next < Me.Blows.Num() && Me.Blows[Me.Next].Tick <= Me.Clock; ++Me.Next)
				{
					const FBlow& Blow = Me.Blows[Me.Next];
					if (Me.Next % 5 == 1 || Me.Next % 5 == 3) { continue; }
					FBSPvpDuelHit Hit;
					Hit.AttackerSlot = Hunter + 1;
					Hit.AttackerHero = FString(Me.Id);
					Hit.VictimHero = FString(F[Prey].Id);
					Hit.Tag = Blow.Tag;
					Hit.BaseStaggerTicks = 14;
					Hit.PveDamage = BSPvpDuel::Incoming(Blow.Base * S.Host.Of(Prey + 1, TEXT("damage_taken_mult")), F[Prey].Armor * S.Host.Of(Prey + 1, TEXT("armor")), Blow.bPhysical, F[Prey].Max, 0.f, C);
					Hit.PveDamage *= S.Items.DuelFactor(Hunter + 1, Prey + 1);
					const FBSPvpDuelOutcome R = F[Prey].Victim.Take(Hit, F[Prey].Max, T, 60, C, M);
					if (R.Damage <= 0.f) { continue; }
					if (R.bInterrupt) { F[Prey].StunUntil = FMath::Max(F[Prey].StunUntil, T + R.StaggerTicks); }
					S.Items.OnDuel(Hunter + 1, Prey + 1);
					F[Prey].Left -= S.Items.Absorb(Prey + 1, R.Damage);
					S.Of(Prey + 1).Health = FMath::Max(F[Prey].Left, 0.f);
					S.Items.OnHurt(Prey + 1, R.Damage, S.Of(Prey + 1).Health, false);
				}
			}
			if (F[Prey].Left <= 0.f) { Out.LivedS = static_cast<float>(T) / 60.f; break; }
			S.Run(1);
		}
		return Out;
	}
}
