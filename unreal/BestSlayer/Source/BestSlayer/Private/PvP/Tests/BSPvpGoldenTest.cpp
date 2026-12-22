// Débordement : chaque cas de BSPvpGodotGolden.h (règles GODOT sur les vrais JSON, unreal/tools/pvp_golden.gd) refait
// en C++ sur les mêmes données, et comparé. Un écart = le portage ne joue plus comme le jeu Godot.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.PvP; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpGodotGolden.h"
#include "BSPvpTestData.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSDebordementSends.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpEconomy.h"

#include <cstdio>
#include <cstring>

namespace BSPvpGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline EBSPvpTeam Team(const char* S) { return std::strcmp(S, "rouge") == 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu; }
	inline double Winner(EBSPvpWinner W) { return W == EBSPvpWinner::Nul ? 0.0 : (W == EBSPvpWinner::Rouge ? 1.0 : 2.0); }
	inline double B(bool V) { return V ? 1.0 : 0.0; }

	/** Rejoue un cas ; faux si la fonction est inconnue. Out reçoit autant de valeurs que le cas en attend. */
	inline bool Run(const BSPvpGodotGolden::FCase& C, const FBSDebordementConfig& Deb, const FBSPvpEconomyConfig& Eco,
		const FBSPvpCombatConfig& Cmb, double (&Out)[6])
	{
		const FString Fn = Str(C.Fn);
		const FString S1 = Str(C.S1);
		const FString S2 = Str(C.S2);
		const double* In = C.In;
		const float Half = BSPvpGodotGolden::Half;
		auto Is = [&Fn](const char* Name) { return Fn == Str(Name); };
		auto Pt = [&Out](const FVector2D& P) { Out[0] = P.X; Out[1] = P.Y; };

		if (Is("ZoneOf")) { Out[0] = static_cast<double>(BSDebordementRules::ZoneOf(FVector2D(In[0], In[1]), Deb)); }
		else if (Is("Fold")) { Pt(BSDebordementRules::Fold(FVector2D(In[0], In[1]), Team(C.S1), Deb, Half)); }
		else if (Is("FanalPos")) { Pt(BSDebordementRules::FanalPos(Team(C.S1), Deb)); }
		else if (Is("FacingWallYaw")) { Out[0] = BSDebordementRules::FacingWallYaw(Team(C.S1)); }
		else if (Is("SpawnPoints"))
		{
			const TArray<FVector2D> Pts = BSDebordementRules::SpawnPoints(Team(C.S1), static_cast<int32>(In[0]), Deb);
			for (int32 I = 0; I < Pts.Num() && I < 3; ++I) { Out[I * 2] = Pts[I].X; Out[I * 2 + 1] = Pts[I].Y; }
		}
		else if (Is("FanalReach")) { Out[0] = BSDebordementRules::FanalReach(Deb); }
		else if (Is("BreachState"))
		{
			const FBSBreachState S = BSDebordementRules::BreachState(static_cast<float>(In[0]), Deb);
			Out[0] = B(S.bOpen); Out[1] = S.Index; Out[2] = S.OpensAt; Out[3] = S.ClosesAt; Out[4] = S.NextOpen; Out[5] = B(S.bWarn);
		}
		else if (Is("OverflowThreshold")) { Out[0] = BSDebordementRules::OverflowThreshold(static_cast<float>(In[0]), Deb); }
		else if (Is("OverflowCapPerS")) { Out[0] = BSDebordementRules::OverflowCapPerS(In[0] != 0.0, Deb); }
		else if (Is("SuddenDrainPerS")) { Out[0] = BSDebordementRules::SuddenDrainPerS(In[0] != 0.0, Deb); }
		else if (Is("OverflowLossPerS")) { Out[0] = BSDebordementRules::OverflowLossPerS(static_cast<float>(In[0]), In[1] != 0.0, Deb, static_cast<float>(In[2])); }
		else if (Is("Pressure")) { Out[0] = BSDebordementRules::Pressure(static_cast<float>(In[0]), static_cast<float>(In[1])); }
		else if (Is("OverflowWeight")) { Out[0] = BSDebordementRules::OverflowWeight(In[0] != 0.0, In[1] != 0.0, Deb); }
		else if (Is("HeroHitLoss")) { Out[0] = BSDebordementRules::HeroHitLoss(In[0] != 0.0, Deb); }
		else if (Is("ApplyLoss")) { Out[0] = BSDebordementRules::ApplyLoss(static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), static_cast<float>(In[3]), Deb); }
		else if (Is("WinnerOnTimeout")) { Out[0] = Winner(BSDebordementRules::WinnerOnTimeout(static_cast<float>(In[0]), static_cast<float>(In[1]))); }
		else if (Is("WinnerOnFall")) { Out[0] = Winner(BSDebordementRules::WinnerOnFall(In[0] != 0.0, In[1] != 0.0)); }
		else if (Is("FallVerdict"))
		{
			const FBSFallVerdict V = BSDebordementRules::FallVerdict(static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), Deb);
			Out[0] = B(V.bDecided); Out[1] = Winner(V.Winner);
		}
		else if (Is("RespawnMult")) { Out[0] = BSDebordementRules::RespawnMult(In[0] != 0.0, In[1] != 0.0, Deb); }
		else if (Is("PressureNotches"))
		{
			const FBSPressureNotches N = BSDebordementRules::PressureNotches(static_cast<float>(In[0]), static_cast<float>(In[1]), Deb);
			Out[0] = N.Total; Out[1] = N.Limit; Out[2] = N.Filled; Out[3] = N.Over; Out[4] = B(N.bOverflowing); Out[5] = N.Count;
		}
		else if (Is("CentreBossSlot")) { Out[0] = BSDebordementRules::CentreBossSlot(static_cast<float>(In[0]), Deb); }
		else if (Is("CentreBossHp")) { Out[0] = BSDebordementRules::CentreBossHp(static_cast<float>(In[0]), Deb); }
		else if (Is("CentreBossWinner"))
		{
			const EBSPvpWinner Last = In[2] == 1.0 ? EBSPvpWinner::Rouge : (In[2] == 2.0 ? EBSPvpWinner::Bleu : EBSPvpWinner::Nul);
			Out[0] = Winner(BSDebordementRules::CentreBossWinner(static_cast<float>(In[0]), static_cast<float>(In[1]), Last, Deb));
		}
		else if (Is("CentreBossReward"))
		{
			const FBSCentreBossReward R = BSDebordementRules::CentreBossReward(static_cast<float>(In[0]), static_cast<int32>(In[1]), static_cast<float>(In[2]), Deb);
			Out[0] = R.Rancune; Out[1] = R.Repair;
		}
		else if (Is("CentreBossPartial")) { Out[0] = BSDebordementRules::CentreBossPartial(static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), Deb); }
		else if (Is("SendIsMiniboss")) { Out[0] = B(BSDebordementSends::SendIsMiniboss(S1, Deb)); }
		else if (Is("SendArriveDelay")) { Out[0] = BSDebordementSends::SendArriveDelay(S1, Deb); }
		else if (Is("SendCooldownS")) { Out[0] = BSDebordementSends::SendCooldownS(S1, Deb); }
		else if (Is("SendNature"))
		{
			const EBSPvpSendNature N = BSDebordementSends::SendNature(S1, Deb);
			Out[0] = N == EBSPvpSendNature::Monsters ? 1.0 : (N == EBSPvpSendNature::Curse ? 2.0 : (N == EBSPvpSendNature::Gift ? 3.0 : 0.0));
		}
		else if (Is("CurseDuration")) { Out[0] = BSDebordementSends::CurseDuration(S1, Deb); }
		else if (Is("SendAffixCount")) { Out[0] = BSDebordementSends::SendAffixes(S1, Deb).Num(); }
		else if (Is("SendAffix"))
		{
			const TArray<FString> Allowed = BSDebordementSends::SendAffixes(S1, Deb);
			const FString Chosen = BSDebordementSends::SendAffix(S1, S2, Deb);
			Out[0] = -1.0;
			for (int32 I = 0; I < Allowed.Num(); ++I) { if (!Chosen.IsEmpty() && Allowed[I] == Chosen) { Out[0] = I; break; } }
		}
		else if (Is("SendEntries"))
		{
			const TArray<FBSPvpSendEntry> E = BSDebordementSends::SendEntries(S1, static_cast<int32>(In[0]), Deb, Str("incendiaire"));
			Out[0] = E.Num();
			if (E.Num() > 0)
			{
				if (!(E[0].Type == S2)) { Out[0] = -100.0; }
				Out[1] = B(E[0].bElite); Out[2] = B(E[0].bMiniboss); Out[3] = E[0].MinibossHp; Out[4] = E[0].MinibossScale; Out[5] = E[0].MarkerTime;
			}
			else { Out[3] = 1.0; Out[4] = 1.0; Out[5] = -1.0; }
		}
		else if (Is("SendArrivalFor")) { Pt(BSDebordementSends::SendArrivalFor(S1, Team(C.S2), static_cast<int32>(In[0]), Deb, Half)); }
		else if (Is("SendReadyIn")) { Out[0] = BSDebordementSends::SendReadyIn(S1, static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), Deb); }
		else if (Is("SendNeedsConfirm")) { Out[0] = B(BSDebordementSends::SendNeedsConfirm(static_cast<float>(In[0]), static_cast<int32>(In[1]), Deb)); }
		else if (Is("ConfirmOpen")) { Out[0] = B(BSDebordementSends::ConfirmOpen(static_cast<float>(In[0]), static_cast<float>(In[1]), Deb)); }
		else if (Is("GiftOutcome"))
		{
			const FBSPvpGiftOutcome G = BSDebordementSends::GiftOutcome(static_cast<float>(In[0]), static_cast<float>(In[1]), Deb);
			Out[0] = B(G.bGold); Out[1] = G.Gold; Out[2] = G.Petards;
		}
		else if (Is("GiftDrop")) { Pt(BSDebordementSends::GiftDrop(Team(C.S1), static_cast<int32>(In[0]), Deb, Half)); }
		else if (Is("ClearOfFanal")) { Pt(BSDebordementSends::ClearOfFanal(FVector2D(In[0], In[1]), Team(C.S1), Deb, Half)); }
		else if (Is("Scale")) { Out[0] = BSPvpEconomy::Scale(static_cast<int32>(In[0]), Eco); }
		else if (Is("SendPrice")) { Out[0] = BSPvpEconomy::SendPrice(S1, static_cast<int32>(In[0]), Eco); }
		else if (Is("SendUnits")) { Out[0] = BSPvpEconomy::SendUnits(S1, static_cast<int32>(In[0]), Eco); }
		else if (Is("SendUnlocked")) { Out[0] = B(BSPvpEconomy::SendUnlocked(S1, static_cast<float>(In[0]), Eco)); }
		else if (Is("KillRancune")) { Out[0] = BSPvpEconomy::KillRancune(static_cast<float>(In[0]), In[1] != 0.0, static_cast<float>(In[2]), Eco); }
		else if (Is("CleanWaveBonus")) { Out[0] = BSPvpEconomy::CleanWaveBonus(static_cast<float>(In[0]), static_cast<float>(In[1]), Eco); }
		else if (Is("SendAllowed"))
		{
			// mêmes envois récents que pvp_golden.gd (+ un envoi à 65 s pour le cas à 69 s)
			TArray<float> Recent = {10.f, 20.f, 30.f, 40.f, 50.f, 55.f, 58.f};
			if (In[0] == 69.0) { Recent.Add(65.f); }
			Out[0] = B(BSPvpEconomy::SendAllowed(Recent, static_cast<float>(In[0]), static_cast<int32>(In[1]), Eco));
		}
		else if (Is("LeadIndex")) { Out[0] = BSPvpEconomy::LeadIndex(static_cast<float>(In[0] * 100.0), static_cast<float>(In[1] * 100.0), static_cast<float>(In[2]), static_cast<float>(In[3]), Eco); }
		else if (Is("LeadTier")) { Out[0] = BSPvpEconomy::LeadTier(static_cast<float>(In[0]), static_cast<int32>(In[1]), Eco); }
		else if (Is("Bounty")) { Out[0] = BSPvpEconomy::Bounty(static_cast<int32>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), static_cast<float>(In[3]), Eco); }
		else if (Is("ArmorReduction")) { Out[0] = BSPvpCombatRules::ArmorReduction(static_cast<float>(In[0]), Cmb); }
		else if (Is("ScaleDamage")) { Out[0] = BSPvpCombatRules::ScaleDamage(static_cast<float>(In[0]), S1, S2, static_cast<float>(In[1]), Cmb); }
		else if (Is("Power")) { Out[0] = BSPvpCombatRules::Power(static_cast<float>(In[0]), Cmb); }
		else if (Is("Soften")) { Out[0] = BSPvpCombatRules::Soften(static_cast<float>(In[0]), static_cast<float>(In[1]), In[2] != 0.0, Cmb); }
		else if (Is("ControlsInWindow"))
		{
			const TArray<int32> Kept = BSPvpCombatRules::ControlsInWindow({0, 100, 170, 250}, static_cast<int32>(In[0]), static_cast<int32>(In[1]), Cmb);
			Out[0] = Kept.Num();
			for (int32 I = 0; I < Kept.Num() && I < 5; ++I) { Out[I + 1] = Kept[I]; }
		}
		else if (Is("TenacityFactor")) { Out[0] = BSPvpCombatRules::TenacityFactor(static_cast<int32>(In[0]), Cmb); }
		else if (Is("TenacityTicks")) { Out[0] = BSPvpCombatRules::TenacityTicks(static_cast<int32>(In[0]), static_cast<int32>(In[1]), Cmb); }
		else if (Is("IsHeavy")) { Out[0] = B(BSPvpCombatRules::IsHeavy(static_cast<float>(In[0]), static_cast<float>(In[1]), Cmb)); }
		else if (Is("Knockback")) { Out[0] = BSPvpCombatRules::Knockback(static_cast<float>(In[0]), Cmb); }
		else if (Is("DashInvulnerable")) { Out[0] = B(BSPvpCombatRules::DashInvulnerable(static_cast<int32>(In[0]), Cmb)); }
		else if (Is("UltInvulnTicks"))
		{
			const FBSPvpUltInvuln U = BSPvpCombatRules::UltInvulnTicks(static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<int32>(In[2]), Cmb);
			Out[0] = U.BeforeTicks; Out[1] = U.AfterTicks;
		}
		else if (Is("PowerFactor")) { Out[0] = BSPvpCombatRules::PowerFactor(static_cast<float>(In[0]), static_cast<float>(In[1]), Cmb); }
		else if (Is("ExecutionFactor")) { Out[0] = BSPvpCombatRules::ExecutionFactor(In[0] != 0.0, In[1] != 0.0, Cmb); }
		else if (Is("CritKeepChance")) { Out[0] = BSPvpCombatRules::CritKeepChance(static_cast<float>(In[0]), Cmb); }
		else if (Is("UltPoints")) { Out[0] = BSPvpCombatRules::UltPoints(static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2])); }
		else { return false; }
		return true;
	}
}

BS_TEST(FBSPvpGodotGoldenTest, "BestSlayer.PvP.GodotGolden")
{
	using namespace BSPvpGoldenUtil;
	// Arrange : les vraies données, lues par le lecteur du portage
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const FBSPvpEconomyConfig Eco = BSPvpTestData::Economy();
	const FBSPvpCombatConfig Cmb = BSPvpTestData::Combat();
	BS_NEAR("demi-côté de la cour = celui de Godot", BSPvpTestData::Half(), BSPvpGodotGolden::Half, 1e-4);
	// Objets à état (salve, plafond par seconde, plafond de coups du Fanal) : rejoués dans l'ordre, comme Godot
	FBSPvpSalvoTracker Salvos[2];
	FBSPvpBurstWindow Burst;
	FBSFanalHitLimiter Limiter;
	int32 Failures = 0;
	int32 Checked = 0;
	for (const BSPvpGodotGolden::FCase& C : BSPvpGodotGolden::Cases)
	{
		double Got[6] = {0, 0, 0, 0, 0, 0};
		bool bKnown = true;
		// Act
		if (std::strcmp(C.Fn, "Salvo") == 0)
		{
			Got[0] = Salvos[C.In[2] != 0.0 ? 1 : 0].Add(static_cast<float>(C.In[0]), static_cast<float>(C.In[1]), C.In[2] != 0.0, Cmb);
		}
		else if (std::strcmp(C.Fn, "Burst") == 0)
		{
			Got[0] = Burst.Admit(static_cast<float>(C.In[0]), static_cast<int32>(C.In[1]), static_cast<float>(C.In[2]), Cmb);
		}
		else if (std::strcmp(C.Fn, "HitLimiter") == 0)
		{
			Got[0] = B(Limiter.Admit(static_cast<int32>(C.In[0]), static_cast<float>(C.In[1]), static_cast<int32>(C.In[2])));
		}
		else
		{
			bKnown = Run(C, Deb, Eco, Cmb, Got);
		}
		// Assert : même résultat que Godot, à la précision des flottants près
		bool bSame = bKnown;
		for (int32 I = 0; bSame && I < C.NOut; ++I)
		{
			const double Tol = 1e-3 + 1e-4 * (C.Out[I] < 0 ? -C.Out[I] : C.Out[I]);
			bSame = (Got[I] - C.Out[I] <= Tol) && (C.Out[I] - Got[I] <= Tol);
		}
		++Checked;
		if (!bSame)
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "%s(%s, %s ; %g, %g, %g, %g) : C++ [%g, %g, %g, %g, %g, %g] ≠ Godot [%g, %g, %g, %g, %g, %g]%s",
				C.Fn, C.S1, C.S2, C.In[0], C.In[1], C.In[2], C.In[3], Got[0], Got[1], Got[2], Got[3], Got[4], Got[5],
				C.Out[0], C.Out[1], C.Out[2], C.Out[3], C.Out[4], C.Out[5], bKnown ? "" : " (fonction inconnue)");
#ifdef BS_CLOUD_TESTS
			BSCloud::Fail("cas Godot", Buf);
#else
			AddError(FString(UTF8_TO_TCHAR(Buf)));
#endif
		}
	}
	BS_EQ("tous les cas Godot rejoués", Checked, BSPvpGodotGolden::Count);
	BS_EQ("aucun écart avec Godot", Failures, 0);
	BS_PASS;
}

#endif
