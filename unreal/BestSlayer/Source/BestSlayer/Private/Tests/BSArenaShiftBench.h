#pragma once

// Une foule autour d'un héros, au milieu des pièges : ce qu'un joueur gagne à attendre au bord, ou à se battre et pousser.
// Lu par BestSlayer.ArenaShift.* et par le banc BestSlayer.Equilibre.*. Sans moteur, sans tirage : même entrée, même sortie.

#include "Match/BSArenaShift.h"

#include <cmath>
#include <vector>

namespace BSArenaShiftBench
{
	enum class EPlay { Wait, Fight };

	struct FPlan
	{
		EPlay Play = EPlay::Wait;
		/** Ennemis debout : chaque mort est remplacé aussitôt par un arrivant du bord. */
		int32 Alive = 14;
		double Seconds = 90.0;
		/** Vies d'ennemi que le héros retire par seconde, sur les trois plus proches (banc Equilibre, vagues 9 à 20 : une à peu près). */
		double Power = 1.0;
		/** Pas (m/s) d'un ennemi, et recul (m) d'un coup qui pousse. */
		double Walk = 3.2, PushM = 1.6;
		/** Part des coups du héros qui poussent vraiment vers le piège (FHands) ; les autres blessent sans déplacer. */
		double PushShare = 0.5;
	};

	/**
	 * Ce que les coups d'un héros déplacent, tiré de son enchaînement (heroes/<id>.json > attack.combo_knockback) et de la
	 * retenue des ennemis (ABSEnemyBase::KnockbackDecayMS2) : à v m/s, un corps glisse de v² / 60 mètres.
	 * Un coup compte s'il déplace d'un quart de mètre ; un sur deux seulement part vers le piège, les compétences et les
	 * objets sans recul prennent le reste.
	 */
	struct FHands { const TCHAR* Hero; double Combo[3]; };
	constexpr FHands Hands[4] = { { TEXT("fantassin"), { 4.0, 4.0, 14.0 } }, { TEXT("severe"), { 3.0, 4.0, 10.0 } },
		{ TEXT("breche"), { 7.0, 9.0, 20.0 } }, { TEXT("demain_9"), { 1.2, 1.8, 5.5 } } };
	constexpr double AimedShare = 0.5;
	inline void Take(FPlan& Plan, const FHands& Of)
	{
		int32 Pushes = 0;
		double Total = 0.0;
		for (const double Speed : Of.Combo)
		{
			const double M = Speed * Speed / 60.0;
			if (M >= 0.25) { ++Pushes; Total += M; }
		}
		Plan.PushShare = AimedShare * Pushes / 3.0;
		Plan.PushM = Pushes > 0 ? Total / Pushes : 0.0;
	}

	struct FYield
	{
		/** Morts par minute : en tout, par les pièges, et ceux qui comptent pour le héros. */
		double Kills = 0.0, ByTrap = 0.0, Mine = 0.0;
		/** Part de vie retirée par les pièges, par ennemi debout et par seconde. */
		double Loss = 0.0;
		/** La même perte, seulement sur les ennemis que le héros venait de pousser. */
		double Shoved = 0.0;
		/** Part de sa propre vie que le héros perd en une minute s'il ne bouge pas. */
		double Pain = 0.0;
		/** Passages de piège par minute qui le visent : autant d'écarts à faire. */
		double Dodges = 0.0;
	};

	inline FYield Play(FBSArenaShift Shift, const FVector2D& Hero, const FPlan& Plan)
	{
		constexpr double Dt = 1.0 / 30.0, Body = 0.45, Room = 0.95, Contact = 1.35;
		struct FFoe { FVector2D At = FVector2D(0.0, 0.0); double Life = 1.0; double PushedAt = -100.0, HitAt = -100.0; int32 Unit = -1, Turn = -1; };
		std::vector<FFoe> Foes(static_cast<size_t>(Plan.Alive));
		int32 Came = 0;
		const auto Arrive = [&Came, &Hero](FFoe& F)
		{
			// Le bord de l'arène, d'un angle d'or à l'autre : jamais deux au même endroit
			const double A = 2.399963 * ++Came;
			F = FFoe();
			F.At = Hero + FVector2D(std::cos(A), std::sin(A)) * (12.0 + (Came % 5));
		};
		for (FFoe& F : Foes) { Arrive(F); }
		Shift.SetAwake(true);
		FYield Out;
		double Swing = 0.0, Now = 0.0, Due = 0.0;
		int32 LastSet = -1, LastUnit = -1, LastTurn = -1;
		// Une mise en place d'abord : la foule arrive, les cycles se décalent
		const double Lead = 12.0;
		for (; Now < Lead + Plan.Seconds; Now += Dt)
		{
			const bool bCount = Now >= Lead;
			for (FFoe& F : Foes)
			{
				const FVector2D Way = Hero - F.At;
				const double Far = Way.Size();
				FVector2D Step = Far > Contact ? Way * (Plan.Walk * Dt / Far) : FVector2D(0.0, 0.0);
				for (const FFoe& O : Foes)
				{
					const FVector2D Off = F.At - O.At;
					const double Gap = Off.Size();
					if (&O != &F && Gap < Room && Gap > 1.e-6) { Step = Step + Off * ((Room - Gap) * 0.25 / Gap); }
				}
				F.At = F.At + Step;
			}
			TArray<FBSTrapStrike> Hits;
			Shift.Step(Dt, Hits);
			for (const FBSTrapStrike& S : Hits)
			{
				const bool bOnce = S.Kind == EBSArenaTrap::Pylons;
				if (bCount && S.Hits(Hero, 0.4))
				{
					if (S.Set != LastSet || S.Unit != LastUnit || S.Turn != LastTurn) { Out.Dodges += 60.0 / Plan.Seconds; }
					LastSet = S.Set; LastUnit = S.Unit; LastTurn = S.Turn;
					Out.Pain += Shift.DamageOf(S, EBSTrapVictim::Hero, 1.f) * 60.0 / Plan.Seconds;
				}
				for (FFoe& F : Foes)
				{
					if (!S.Hits(F.At, Body) || (bOnce && F.Unit == S.Unit && F.Turn == S.Turn)) { continue; }
					if (bOnce) { F.Unit = S.Unit; F.Turn = S.Turn; }
					const bool bShoved = Now - F.PushedAt <= Shift.PushCreditS;
					const double Hurt = FMath::Min(static_cast<double>(Shift.DamageOf(S, EBSTrapVictim::Foe, 1.f, bShoved)), F.Life);
					F.Life -= Hurt;
					if (bCount) { Out.Loss += Hurt / (Plan.Alive * Plan.Seconds); Out.Shoved += bShoved ? Hurt / (Plan.Alive * Plan.Seconds) : 0.0; }
					if (F.Life > 1.e-6) { continue; }
					if (bCount)
					{
						const double PerMin = 60.0 / Plan.Seconds;
						Out.Kills += PerMin;
						Out.ByTrap += PerMin;
						Out.Mine += bShoved ? PerMin : PerMin * static_cast<double>(Shift.ChaseCredit);
					}
					Arrive(F);
				}
			}
			Swing += Dt;
			if (Plan.Play != EPlay::Fight || Swing < 0.5) { continue; }
			Swing -= 0.5;
			for (int32 Blow = 0; Blow < 3; ++Blow)
			{
				// Le plus proche qui n'a pas encore reçu ce moulinet
				FFoe* Near = nullptr;
				for (FFoe& F : Foes)
				{
					const double Far = FVector2D::Distance(F.At, Hero);
					if (Far < 2.6 && F.HitAt < Now - 0.01 && (!Near || Far < FVector2D::Distance(Near->At, Hero))) { Near = &F; }
				}
				if (!Near) { break; }
				Near->Life -= Plan.Power / 6.0;
				Near->HitAt = Now;
				Due += Plan.PushShare;
				const bool bPush = Due >= 1.0;
				Due -= bPush ? 1.0 : 0.0;
				if (bPush) { Near->PushedAt = Now; }
				// Il pousse vers le piège qui s'annonce ou qui frappe, s'il est à portée ; sinon droit devant
				FVector2D Dir = (Near->At - Hero).GetSafeNormal();
				double Best = 6.0;
				for (const FBSTrapSet& Set : Shift.GetSets())
				{
					for (int32 Unit = 0; Unit < Shift.UnitsOf(Set); ++Unit)
					{
						const FBSTrapBeat Beat = Shift.BeatOf(Set, Unit);
						if (Beat.Phase == EBSTrapPhase::Rest) { continue; }
						const FBSTrapStrike S = Shift.StrikeOf(Set, Unit, Beat.Turn);
						const FVector2D Way = S.To - S.From;
						const double T = Way.SizeSquared() > 1.e-6 ? FMath::Clamp(FVector2D::DotProduct(Near->At - S.From, Way) / Way.SizeSquared(), 0.0, 1.0) : 0.0;
						const FVector2D To = S.From + Way * T - Near->At;
						if (To.Size() < Best && To.Size() > 1.e-6) { Best = To.Size(); Dir = To.GetSafeNormal(); }
					}
				}
				if (bPush) { Near->At = Near->At + Dir * FMath::Min(Plan.PushM, Best); }
				if (Near->Life <= 1.e-6)
				{
					if (bCount) { Out.Kills += 60.0 / Plan.Seconds; Out.Mine += 60.0 / Plan.Seconds; }
					Arrive(*Near);
				}
			}
		}
		return Out;
	}

	/** Tous les endroits où se tenir, au mètre près, jusqu'à 12 m du centre : le meilleur et la moyenne. */
	struct FSpots
	{
		FYield Best, Mean;
		FVector2D At = FVector2D(0.0, 0.0);
	};
	inline FSpots Everywhere(const FBSArenaShift& Shift, const FPlan& Plan, double StepM = 1.5)
	{
		FSpots Out;
		int32 Seen = 0;
		for (double X = -12.0; X <= 12.0; X += StepM)
		{
			for (double Y = -12.0; Y <= 12.0; Y += StepM)
			{
				const FVector2D Hero(X, Y);
				if (Hero.Size() > 12.0 || FVector2D::Distance(Shift.Clear(Hero, 0.4), Hero) > 1.e-6) { continue; }
				const FYield Y2 = Play(Shift, Hero, Plan);
				++Seen;
				Out.Mean.Kills += Y2.Kills; Out.Mean.ByTrap += Y2.ByTrap; Out.Mean.Mine += Y2.Mine; Out.Mean.Loss += Y2.Loss; Out.Mean.Shoved += Y2.Shoved; Out.Mean.Pain += Y2.Pain; Out.Mean.Dodges += Y2.Dodges;
				if (Y2.Kills > Out.Best.Kills) { Out.Best = Y2; Out.At = Hero; }
			}
		}
		const double N = FMath::Max(Seen, 1);
		Out.Mean.Kills /= N; Out.Mean.ByTrap /= N; Out.Mean.Mine /= N; Out.Mean.Loss /= N; Out.Mean.Shoved /= N; Out.Mean.Pain /= N; Out.Mean.Dodges /= N;
		return Out;
	}

	/** Pire cas d'un boss planté là où tous les pièges frappent : part de sa vie perdue en Seconds, plafond compris ou non. */
	inline double BossLoss(FBSArenaShift Shift, const FVector2D& At, double BodyM, double Seconds, bool bCap)
	{
		constexpr double Dt = 1.0 / 60.0;
		constexpr float Whole = 100000.f;
		Shift.SetAwake(true);
		double Taken = 0.0;
		int32 LastUnit = -1, LastTurn = -1;
		for (double Now = 0.0; Now < Seconds; Now += Dt)
		{
			TArray<FBSTrapStrike> Hits;
			Shift.Step(Dt, Hits);
			for (const FBSTrapStrike& S : Hits)
			{
				if (!S.Hits(At, BodyM) || (S.Kind == EBSArenaTrap::Pylons && S.Unit == LastUnit && S.Turn == LastTurn)) { continue; }
				if (S.Kind == EBSArenaTrap::Pylons) { LastUnit = S.Unit; LastTurn = S.Turn; }
				const float Hurt = Shift.DamageOf(S, EBSTrapVictim::Boss, Whole);
				Taken += static_cast<double>(bCap ? Shift.BossRoom(Hurt, Whole, static_cast<float>(Taken)) : Hurt);
			}
		}
		return Taken / static_cast<double>(Whole);
	}
}
