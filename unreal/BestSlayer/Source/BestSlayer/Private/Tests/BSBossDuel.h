#pragma once

// Duel de boss simulé, commun aux bancs BossRiposte et BossExecution : tirage, recharges, patience, coups au sol, jauge de
// déséquilibre, armure du boss final et exécution sont le vrai code sur les vraies données ; la durée active de chaque
// attaque et le jeu du héros sont simplifiés (table Moves). Cloud seulement.

#include "BSBossJsonFixture.h"
#include "BSBossRiposteFixture.h"
#include "BSBossTunedFixture.h"
#include "Bosses/BSBossExecution.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSBossRiposte.h"

#include <string>
#include <vector>

namespace BSBossDuel
{
	constexpr float Step = 1.f / 60.f;
	constexpr float Hero = 38.f;
	inline const FName BossIds[] = {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};

	/** Demi-largeur du corps au sol (m) : presentation.json > models > <boss> > body. */
	inline float Body(const FName& Id) { return Id == BossIds[0] ? 2.55f : Id == BossIds[1] ? 2.2f : Id == BossIds[2] ? 2.6f : 2.2f; }

	inline float Num(const std::string& Key, float Default = 0.f)
	{
		for (const BSBossRiposteFixture::FNum& N : BSBossRiposteFixture::Nums) { if (Key == N.Key) { return N.Value; } }
		return Default;
	}
	inline std::string Of(const FName& Id) { std::string Out; const FString S = Id.ToString(); for (int32 i = 0; i < S.Len(); ++i) { Out += static_cast<char>((*S)[i]); } return Out; }
	inline FName Text(const FName& Boss, const FName& Attack, const char* Key)
	{
		for (const BSBossRiposteFixture::FText& T : BSBossRiposteFixture::Texts)
		{
			if (Of(Boss) == T.Boss && Of(Attack) == T.Attack && std::string(Key) == T.Key) { return FName(T.Value); }
		}
		return NAME_None;
	}

	/**
	 * Attaques d'origine vues par un héros collé : durée active (s), touche-t-elle devant, dans le dos, temps (s) que le
	 * joueur moyen perd à l'esquiver, fenêtre et multiplicateur de dégâts à la fin. Couloirs et disques de bosses.json.
	 */
	struct FMove { const char* Id; float Active; bool bFront; bool bBack; float Lost; float OpenS; float OpenMult; };
	inline const FMove Moves[] = {
		{"hook", 1.6f, false, false, 0.f, 0.f, 1.f}, {"pilon", 1.1f, true, false, 0.8f, 0.f, 1.f}, {"chain", 1.8f, false, false, 0.f, 0.f, 1.f},
		{"furnace", 2.f, true, true, 1.f, 1.5f, 1.5f}, {"ram", 1.1f, false, false, 1.5f, 1.4f, 1.f}, {"leap", 1.f, false, false, 1.5f, 0.f, 1.f},
		{"mortar", 0.f, true, true, 0.6f, 0.f, 1.f}, {"jet", 2.f, true, true, 1.f, 0.f, 1.f}, {"brood", 0.f, false, false, 0.f, 0.f, 1.f},
		{"gulp", 2.f, false, false, 0.f, 0.f, 1.f}, {"pounce", 0.5f, true, true, 1.f, 0.f, 1.f},
		{"claws", 1.05f, true, false, 1.f, 0.f, 1.f}, {"press", 0.f, true, false, 0.8f, 0.f, 1.f}, {"cubes", 0.f, true, true, 0.5f, 0.f, 1.f},
		{"saws", 0.f, false, false, 0.5f, 0.f, 1.f}, {"magnet", 0.f, false, false, 0.8f, 0.f, 1.f}, {"meltdown", 2.f, false, false, 1.2f, 2.5f, 1.5f},
		{"orbits", 5.f, false, false, 0.f, 0.f, 1.f}, {"pendulum", 1.7f, true, true, 0.8f, 0.f, 1.f}, {"alignment", 0.6f, true, true, 0.6f, 0.f, 1.f},
		{"dial", 0.8f, true, true, 0.8f, 0.f, 1.f},
	};
	inline const FMove& MoveOf(const FName& Id)
	{
		for (const FMove& M : Moves) { if (Of(Id) == M.Id) { return M; } }
		static const FMove Riposte{"", 0.f, false, false, 0.f, 0.f, 1.f};
		return Riposte;
	}

	/** bosses.json > execution, réglages Unreal posés. */
	inline const FBSBossExecutionConfig& Execution()
	{
		static const FBSBossExecutionConfig Read = []
		{
			FBSFlatJson Flat;
			for (const BSBossRiposteFixture::FFlat& F : BSBossRiposteFixture::Execution)
			{
				if (F.Text) { Flat.AddText(FString(F.Key), FString(F.Text)); } else { Flat.AddNumber(FString(F.Key), F.Value); }
			}
			TArray<FString> Errors;
			FBSBossExecutionConfig C;
			C.Load(Flat, Errors);
			for (const FString& E : Errors) { std::printf("  réglage manquant : %s\n", *E); }
			return C;
		}();
		return Read;
	}

	/** Le héros du duel : ce que la jauge lui doit, et s'il exécute. */
	struct FHand
	{
		FName Id = TEXT("fantassin");
		/** Déséquilibre par seconde de frappe pleine. */
		float GaugePerS = 12.f;
		/** Règles d'Unreal : étourdissement rare, exécution. */
		bool bRare = false;
		bool bExecutes = false;
		/** Temps qu'il met à frapper une fois le signe montré (s). */
		float ReactS = 0.5f;
	};

	struct FSetup
	{
		FHand Hand;
		/** Armure à paliers du boss final. */
		bool bArmor = false;
		FBSBossCommonData Common;
		FBSBossData Boss;
		TMap<FName, float> Contact;
		float PatienceMult = 1.f;
		float StaggerCap = 0.f;
		bool bChains = false;
		float RecoverMult = 1.f;
		bool bTuned = false;
	};
	inline FSetup Make(const FName& Id, bool bTuned, const char* Difficulty = "normal")
	{
		FSetup S;
		S.bTuned = bTuned;
		S.Common = bTuned ? BSBossTunedFixture::Common() : BSBossJsonFixture::Common();
		if (bTuned) { BSBossTunedFixture::Boss(Id, S.Boss); } else { BSBossJsonFixture::Boss(Id, S.Boss); }
		if (bTuned)
		{
			for (const char* K : {"gap", "patience", "rear_deg", "rear_reach"}) { S.Contact.Add(FName(K), Num(std::string("contact.") + K)); }
			const std::string D = std::string("difficulties.") + Difficulty;
			S.PatienceMult = Num(D + ".boss_patience_mult", 1.f);
			S.StaggerCap = Num(D + ".boss_stagger_cap." + Of(Id), 0.f);
			S.bChains = Num(D + ".boss_chains") > 0.f;
			BSBossRiposteRules::ScaleCooldowns(S.Boss.Attacks, Num(D + ".boss_riposte_cooldown_mult", 1.f));
			S.RecoverMult = Num(D + ".boss_recover_mult", 1.f);
			S.Hand.bRare = S.Hand.bExecutes = true;
			BSBossRiposteRules::ScaleRecovery(S.Boss.Attacks, Num(D + ".boss_recover_mult", 1.f));
		}
		return S;
	}

	struct FDuel
	{
		/** Plus longue et moyenne des durées sans un seul coup sur un héros qui ne bouge pas de la jambe (s). */
		float LongestFree = 0.f;
		float MeanFree = 0.f;
		int32 Ripostes = 0;
		int32 Chains = 0;
		int32 Threats = 0;
		/** Part du temps × dégâts reçus par le boss (1 = un héros qui frappe sans arrêt un boss sans garde). */
		float Efficiency = 0.f;
		float KillS = 0.f;
		/** Étourdissements, temps passé étourdi (s), exécutions et part des PV qu'elles ont prise. */
		float Stuns = 0.f;
		float StunS = 0.f;
		float Executions = 0.f;
		float ExecutionShare = 0.f;
	};

	/**
	 * bGlued : le héros ne quitte jamais la jambe (devant, ou dans le dos), on compte les coups. Sinon le joueur moyen :
	 * il sort des zones et revient, on compte les dégâts qu'il place jusqu'à EffectiveHp (s de frappe pleine).
	 */
	inline FDuel Run(const FSetup& S, bool bGlued, bool bBack, float Seconds, float EffectiveHp, int32 Seed, float BackDeg = 180.f)
	{
		FDuel Out;
		const FName Id = S.Boss.Id;
		FRandomStream Rng(Seed);
		FBSBossAttackSelector Selector(S.Boss.Attacks, S.Common.RepeatWeightMult, S.Common.MaxRepeats);
		FBSBossPatience Patience;
		Patience.Load(S.Contact, S.PatienceMult);
		const float Reach = (Body(Id) + 1.f) * 100.f;
		const FVector Forward = FVector(1.f, 0.f, 0.f);
		const FVector At = BSBossRiposteRules::Turned(Forward, bBack ? BackDeg : 0.f) * Reach;
		const bool bAstra = Id == BossIds[3];
		const bool bMother = Id == BossIds[1];
		float Left = bGlued ? 1.f : EffectiveHp;
		FBSBossStagger Stagger(S.Common, 1, S.Common.CoopStaggerPerHero);
		if (S.Hand.bRare) { Stagger.MakeRare(S.Common, S.StaggerCap); }
		FBSBossArmor Armor;
		Armor.bEnabled = S.bArmor && S.Boss.bArmor;
		Armor.WindowTicks = S.Boss.ArmorWindowTicks;
		Armor.ThresholdShare = S.Boss.ArmorThresholdShare;
		Armor.MaxTier = S.Boss.ArmorMaxTier;
		Armor.ReductionPerTier = S.Boss.ArmorReductionPerTier;
		Armor.CalmTicks = S.Boss.ArmorCalmTicks;
		bool bDown = false; // il vient de tomber à genoux : ce qu'il faisait est coupé
		bool bBusy = false; // il prépare ou frappe : la jauge ne redescend pas
		const auto Take = [&](float Amount) { const float Real = Amount * Armor.DamageMult(); Left -= Real; Armor.Record(Real, EffectiveHp); return Real; };
		float Free = 0.f;
		float FreeSum = 0.f;
		int32 FreeCount = 0;
		float Clock = 0.f;
		FName Queued;
		const auto Hit = [&] { ++Out.Threats; Out.LongestFree = FMath::Max(Out.LongestFree, Free); FreeSum += Free; ++FreeCount; Free = 0.f; };
		while (Clock < Seconds && Left > 0.f)
		{
			const float Share = !bGlued ? Left / EffectiveHp : 1.f - Clock / Seconds;
			int32 Phase = 1;
			for (const float T : S.Boss.PhaseThresholds) { Phase += Share <= T ? 1 : 0; }
			FName Pick = Queued;
			Queued = NAME_None;
			if (Pick.IsNone())
			{
				Pick = BSBossRiposteRules::Pick(Selector, Rng, Phase, Body(Id) + 1.f, S.Boss.Attacks, Patience.IsOut(), [](FName) { return true; },
					[bBack](EBSBossRiposte K) { return K == EBSBossRiposte::Contact || (K == EBSBossRiposte::Rear && bBack); }, [](FName) { return 1.f; });
			}
			else
			{
				Selector.Record(Pick);
				++Out.Chains;
			}
			const auto Pass = [&](float Time, float Hitting, float Mult)
			{
				// Le héros frappe Hitting s sur Time, le boss encaisse × Mult ; la jauge de déséquilibre suit
				for (float T = 0.f; T < Time - 1e-4f && !bDown; T += Step)
				{
					Selector.Tick();
					Patience.Tick(true, Step);
					Clock += Step;
					Free += Step;
					const float Dps = T < Hitting ? Step : 0.f;
					if (bGlued) { continue; }
					Armor.Tick();
					Stagger.Tick(!bBusy);
					Take(Dps * Mult);
					bDown = Stagger.AddAmount(Dps * S.Hand.GaugePerS);
				}
			};
			if (Pick.IsNone()) { Pass(S.Common.RepositionTime, bGlued ? 0.f : S.Common.RepositionTime, bAstra ? 0.1f : 1.f); continue; }
			const FBSBossAttackData& A = S.Boss.Attacks.FindChecked(Pick);
			bBusy = true;
			const FMove& M = MoveOf(Pick);
			const float Windup = FMath::Max(A.Windup, S.Common.MinTelegraph);
			const float Shut = bAstra ? 0.1f : 1.f;
			float Rec = A.Recover * (Phase >= 2 ? S.Common.PhaseRecoverMult : 1.f);
			float Open = 1.f;
			const TArray<FBSBossStrike> Strikes = BSBossRiposteRules::Read(A, FVector::ZeroVector, Pick.IsNone() || BSBossRiposteRules::KindOf(A) == EBSBossRiposte::Rear ? Forward : At.GetSafeNormal());
			if (Strikes.Num() > 0)
			{
				++Out.Ripostes;
				Patience.Reset();
				FBSBossBarrage B(Pick, Strikes, Windup, S.Common.MinTelegraph, true);
				float Last = 0.f;
				bool bTouched = false;
				while (!B.IsDone())
				{
					TArray<int32> Shown;
					TArray<int32> Landed;
					B.Advance(Step, Shown, Landed);
					Pass(Step, 0.f, Shut);
					Last += Step;
					for (const int32 i : Landed) { if (B.Strikes[i].Hits(At, Hero)) { bTouched = true; if (bGlued) { Hit(); } } }
				}
				// Averti dès le début, il frappe encore la moitié de la préparation, sort, et revient au dernier coup
				if (!bGlued)
				{
					Take(Windup * 0.5f * Shut);
					bDown = bDown || Stagger.AddAmount(Windup * 0.5f * S.Hand.GaugePerS);
				}
				(void)Last;
				(void)bTouched;
				if (A.GetNumber(TEXT("exhausted")) > 0.f) { Rec = A.GetNumber(TEXT("exhausted")); Open = 1.5f; }
				if (A.GetNumber(TEXT("exposed")) > 0.f) { Rec = A.GetNumber(TEXT("exposed")); Open = 1.5f; }
			}
			else
			{
				const float Busy = Windup + M.Active;
				Pass(Busy, FMath::Max(Busy - M.Lost, 0.f), Shut * (Pick == TEXT("gulp") ? 1.5f : 1.f));
				if (bGlued && (bBack ? M.bBack : M.bFront)) { Hit(); }
				if (M.OpenS > 0.f) { Rec = M.OpenS * S.RecoverMult; Open = M.OpenMult; }
				const float Echo = Phase >= 2 ? A.GetNumber(TEXT("echo_recover"), 0.f) : 0.f;
				if (Echo > 0.f && S.bTuned) { Rec = Echo; }
			}
			bBusy = false;
			// Mère-Crachat : un des trois œufs brisé avant l'éclosion
			if (!bGlued && !bDown && Pick == TEXT("brood")) { bDown = Stagger.AddAmount(A.GetNumber(TEXT("egg_stagger"), 0.f)); }
			Queued = S.bChains && !bDown ? Text(Id, Pick, "chain_to") : NAME_None;
			// La vraie règle : dorsale si un héros est derrière, sinon contact. Le joueur moyen de l'essai de durée est à son poste
			if (!Queued.IsNone()) { Queued = BSBossRiposteRules::ChainTo(S.Boss.Attacks, Queued, [bBack](EBSBossRiposte K) { return K == EBSBossRiposte::Contact || (K == EBSBossRiposte::Rear && bBack); }); }
			if (!Queued.IsNone()) { continue; }
			// Phase 2 de la Mère : elle bondit au loin, il faut la rejoindre (sauf ses pustules vidées)
			const float Away = bMother && Phase >= 2 && !(Pick == TEXT("pustules")) ? 1.f : 0.f;
			const bool bEcho = bAstra && Phase >= 2 && S.bTuned && A.GetNumber(TEXT("echo_recover"), 0.f) > 0.f;
			Pass(Rec, FMath::Max(Rec - Away - (bEcho ? 0.7f : 0.f), 0.f), Open);
			if (!bDown) { continue; }
			bDown = false;
			Queued = NAME_None;
			Out.Stuns += 1.f;
			const FBSBossExecutionConfig& Rules = Execution();
			FBSBossExecution Blow;
			if (S.Hand.bExecutes) { Blow.StunBegan(Rules); }
			float Seen = 0.f;
			while (Stagger.IsStunned() && Left > 0.f)
			{
				Selector.Tick();
				Armor.Tick();
				Clock += Step;
				Out.StunS += Step;
				if (Blow.Tick() == EBSExecutionBeat::Blow)
				{
					Out.Executions += 1.f;
					Out.ExecutionShare += Take(EffectiveHp * Rules.HealthShare) / EffectiveHp;
				}
				Seen += Blow.IsOffered() ? Step : 0.f;
				if (Blow.IsOffered() && Seen >= S.Hand.ReactS && Blow.Begin(Rules, S.Hand.Id))
				{
					Stagger.HoldStun(Blow.TicksLeft() + BSBossRules::ToTicks(Rules.AfterS));
				}
				if (!Blow.IsPlaying()) { Take(Step * Stagger.TakenMult()); }
				Stagger.Tick(true);
			}
		}
		Out.LongestFree = FMath::Max(Out.LongestFree, Free);
		Out.MeanFree = FreeCount > 0 ? FreeSum / static_cast<float>(FreeCount) : Seconds;
		Out.KillS = Clock;
		Out.Efficiency = Clock > 0.f ? (EffectiveHp - FMath::Max(Left, 0.f)) / Clock : 0.f;
		return Out;
	}

	inline FDuel Average(const FSetup& S, bool bGlued, bool bBack, float Seconds, float Hp, float BackDeg = 180.f, int32 Games = 40)
	{
		FDuel Sum;
		for (int32 i = 0; i < Games; ++i)
		{
			const FDuel D = Run(S, bGlued, bBack, Seconds, Hp, 1000 + i * 77, BackDeg);
			Sum.LongestFree += D.LongestFree / static_cast<float>(Games);
			Sum.MeanFree += D.MeanFree / static_cast<float>(Games);
			Sum.KillS += D.KillS / static_cast<float>(Games);
			Sum.Efficiency += D.Efficiency / static_cast<float>(Games);
			Sum.Stuns += D.Stuns / static_cast<float>(Games);
			Sum.StunS += D.StunS / static_cast<float>(Games);
			Sum.Executions += D.Executions / static_cast<float>(Games);
			Sum.ExecutionShare += D.ExecutionShare / static_cast<float>(Games);
			Sum.Ripostes += D.Ripostes;
			Sum.Chains += D.Chains;
			Sum.Threats += D.Threats;
		}
		return Sum;
	}
}
