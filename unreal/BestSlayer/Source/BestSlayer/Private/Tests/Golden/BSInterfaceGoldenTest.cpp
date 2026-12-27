// Modèles d'interface comparés au jeu Godot : chaque cas de BSInterfaceGolden.h (règles GODOT, écrites par
// unreal/tools/cloud-tests/modules/interface_golden.golden.gd) est refait en C++ et comparé. Un écart = le HUD d'Unreal
// ne montre plus ce que montre le jeu Godot.
// Couvre le HUD de combat (bande et chiffres de vie, traînée, pulsation, éclats, secondes de recharge, réglages bornés),
// la barre de boss (marques de phase, remplissage d'entrée, chiffres romains), les cartes (rareté, verrou anti-clic,
// stick dans la bande), le HUD du Débordement (horloge, prochain envoi, part du boss, curseur, motifs de refus, ligne
// de débordement, pastilles des joueurs, repères des héros), l'écran de fin (titre qui tombe, flash d'or) et
// l'indicateur de sauvegarde (icône, messages à la suite).
// Hors comparaison, exprès : le placement des chiffres de dégâts (Unreal choisit au moindre coût, écart AAA V99) et
// les textes traduits.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.InterfaceGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh interface_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSInterfaceGolden.h"
#include "Core/BSSaveNotice.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpMatch.h"
#include "PvP/BSPvpMatchState.h"
#include "UI/BSHudModels.h"
#include "UI/BSOfferModels.h"
#include "UI/Menus/BSMenuEnd.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace BSInterfaceGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline FString Str(const std::string& S) { return Str(S.c_str()); }
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline bool Starts(const char* A, const char* Prefix) { return std::strncmp(A, Prefix, std::strlen(Prefix)) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }

	/** « a,b,c » → morceaux (vide → aucun). */
	inline std::vector<std::string> Parts(const char* S, char Sep)
	{
		std::vector<std::string> Out;
		if (*S == '\0')
		{
			return Out;
		}
		std::string Cur;
		for (const char* P = S; *P; ++P)
		{
			if (*P == Sep)
			{
				Out.push_back(Cur);
				Cur.clear();
			}
			else
			{
				Cur += *P;
			}
		}
		Out.push_back(Cur);
		return Out;
	}

	inline TArray<float> Numbers(const char* S)
	{
		TArray<float> Out;
		for (const std::string& P : Parts(S, ','))
		{
			Out.Add(static_cast<float>(std::strtod(P.c_str(), nullptr)));
		}
		return Out;
	}

	/** Motif de refus écrit comme dans Godot (pvp_hud_model.gd > REASONS) ; tout autre mot : Unknown, comme Godot. */
	inline EBSPvpRefusal Refusal(const std::string& R)
	{
		struct FName2 { const char* Id; EBSPvpRefusal V; };
		static const FName2 All[] = {{"", EBSPvpRefusal::None}, {"unknown", EBSPvpRefusal::Unknown}, {"locked", EBSPvpRefusal::Locked},
			{"cap", EBSPvpRefusal::Cap}, {"full", EBSPvpRefusal::Full}, {"funds", EBSPvpRefusal::Funds}, {"cooldown", EBSPvpRefusal::Cooldown},
			{"active", EBSPvpRefusal::Active}, {"pending", EBSPvpRefusal::Pending}, {"confirm", EBSPvpRefusal::Confirm},
			{"unconfirmed", EBSPvpRefusal::Unconfirmed}, {"self", EBSPvpRefusal::Self}, {"nothing", EBSPvpRefusal::Nothing}};
		for (const FName2& N : All)
		{
			if (R == N.Id)
			{
				return N.V;
			}
		}
		return EBSPvpRefusal::Unknown;
	}

	/** « motif:prix:genre:ouverture;… » → entrées du menu d'envois. */
	inline TArray<FBSPvpMenuEntry> Entries(const char* S)
	{
		TArray<FBSPvpMenuEntry> Out;
		for (const std::string& E : Parts(S, ';'))
		{
			const std::vector<std::string> F = Parts(E.c_str(), ':');
			FBSPvpMenuEntry Entry;
			Entry.Reason = Refusal(F[0]);
			Entry.bOk = Entry.Reason == EBSPvpRefusal::None;
			Entry.Price = std::atoi(F[1].c_str());
			Entry.Kind = Str(F[2]);
			Entry.UnlockS = static_cast<float>(std::strtod(F[3].c_str(), nullptr));
			Out.Add(Entry);
		}
		return Out;
	}

	/** Une fonction pure ; faux si Fn est inconnue. */
	inline bool Run(const BSInterfaceGolden::FCase& C, double* Got, FString& SGot)
	{
		const double* In = C.In;
		// --- HUD de combat
		if (Is(C.Fn, "hud_band")) { Got[0] = static_cast<double>(static_cast<int32>(BSHudMath::HpBand(In[0], In[1], In[2]))); return true; }
		if (Is(C.Fn, "hud_low_alert")) { Got[0] = B(BSHudMath::LowHealthAlert(In[0], In[1])); return true; }
		if (Is(C.Fn, "hud_hp_shown"))
		{
			Got[0] = BSHudMath::HpShown(In[0]);
			Got[1] = BSHudMath::HpShown(In[1]);
			return true;
		}
		if (Is(C.Fn, "hud_trail")) { Got[0] = BSHudMath::TrailStep(In[0], In[1], In[2], In[3], In[4], In[5], In[6]); return true; }
		if (Is(C.Fn, "hud_pulse")) { Got[0] = BSHudMath::PulseAlpha(In[0], In[1], In[2], In[3]); return true; }
		if (Is(C.Fn, "hud_flash")) { Got[0] = BSHudMath::FlashAlpha(In[0], In[1]); return true; }
		if (Is(C.Fn, "hud_cooldown")) { Got[0] = BSHudMath::CooldownSeconds(In[0], In[1]); return true; }
		if (Is(C.Fn, "hud_clamp")) { Got[0] = BSHudMath::ClampSetting(In[0], In[1], In[2]); return true; }
		// --- Barre de boss
		if (Is(C.Fn, "boss_anchors"))
		{
			const TArray<float> A = FBSBossBarModel::PhaseAnchors(Numbers(C.S));
			Got[0] = A.Num();
			for (int32 K = 0; K < A.Num() && K < 9; ++K)
			{
				Got[K + 1] = A[K];
			}
			return true;
		}
		if (Is(C.Fn, "boss_markers")) { Got[0] = FBSBossBarModel::MarkersPassed(In[0], FBSBossBarModel::PhaseAnchors(Numbers(C.S))); return true; }
		if (Is(C.Fn, "boss_fill")) { Got[0] = FBSBossBarModel::FillRatio(In[0], In[1]); return true; }
		if (Is(C.Fn, "boss_roman")) { SGot = FString(FBSBossBarModel::Roman(I(In[0]))); return true; }
		// --- Cartes
		if (Is(C.Fn, "offer_rank")) { Got[0] = BSOfferMath::RarityRank(BSOfferMath::RarityFromId(Str(C.S))); return true; }
		if (Is(C.Fn, "offer_best"))
		{
			TArray<FBSOfferCard> Cards;
			for (const std::string& R : Parts(C.S, ','))
			{
				FBSOfferCard Card;
				Card.Rarity = BSOfferMath::RarityFromId(Str(R));
				Cards.Add(Card);
			}
			Got[0] = BSOfferMath::RarityRank(BSOfferMath::BestRarity(Cards));
			return true;
		}
		// Godot compte en millisecondes entières, le widget Unreal en secondes réelles
		if (Is(C.Fn, "offer_unlocked")) { Got[0] = B(BSOfferMath::OfferUnlocked(In[0] / 1000.0, In[1] / 1000.0, In[2], In[3], In[4])); return true; }
		// --- HUD du Débordement
		if (Is(C.Fn, "pvp_clock")) { SGot = BSPvpHudModel::ClockText(In[0]); return true; }
		if (Is(C.Fn, "pvp_next"))
		{
			const BSPvpHudModel::FNext N = BSPvpHudModel::NextCost(Entries(C.S), In[0]);
			Got[0] = B(N.bValid);
			Got[1] = N.Price;
			Got[2] = N.WaitS;
			Got[3] = N.UnlockS;
			Got[4] = BSPvpHudModel::WaitRatio(N);
			SGot = N.Kind;
			return true;
		}
		if (Is(C.Fn, "pvp_share")) { Got[0] = BSPvpHudModel::BossShare(In[0], In[1]); return true; }
		if (Is(C.Fn, "pvp_cycle")) { Got[0] = BSPvpHudModel::Cycle(I(In[0]), I(In[1]), I(In[2])); return true; }
		if (Is(C.Fn, "pvp_reason") || Is(C.Fn, "pvp_reason_tag")) { SGot = BSPvpHudModel::ReasonId(Refusal(C.S)); return true; }
		if (Is(C.Fn, "pvp_reason_wait"))
		{
			FBSPvpMenuEntry E;
			E.Reason = Refusal(C.S);
			E.UnlockS = In[1];
			E.CooldownLeft = In[2];
			Got[0] = BSPvpHudModel::ReasonWait(E, In[0]);
			return true;
		}
		if (Is(C.Fn, "pvp_overflow")) { Got[0] = B(BSPvpHudModel::OverflowLineDue(In[0] > 0.5, In[1] > 0.5, In[2], In[3], In[4])); return true; }
		if (Is(C.Fn, "pvp_layout"))
		{
			const FBSMenuRect R{static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2]), static_cast<float>(In[3])};
			const TArray<FBSMenuRect> Out = BSPvpHudModel::PlayersLayout(Numbers(C.S), R, In[4] > 0.5, In[5]);
			Got[0] = Out.Num();
			for (int32 K = 0; K < Out.Num() && K < 4; ++K)
			{
				Got[1 + 2 * K] = Out[K].X;
				Got[2 + 2 * K] = Out[K].W;
			}
			return true;
		}
		if (Is(C.Fn, "pvp_marker_left")) { Got[0] = BSPvpHudModel::MarkerLeft(In[0], In[1], In[2], In[3]); return true; }
		if (Is(C.Fn, "pvp_marker_y")) { Got[0] = BSPvpHudModel::MarkerY(In[0], In[1], In[2], In[3], In[4]); return true; }
		// --- Écran de fin
		if (Is(C.Fn, "end_slam")) { Got[0] = BSMenuEndModel::Slam(In[0], In[1], In[2], In[3]); return true; }
		if (Is(C.Fn, "end_flash")) { Got[0] = BSMenuEndModel::Flash(In[0], In[1], In[2]); return true; }
		return false;
	}

	/** Modèles rejoués pas à pas. */
	struct FModels
	{
		FBSHudTuning Tuning;
		FBSStickStepper Stick;
		FBSSaveNotice Save;
	};

	inline bool Step(const BSInterfaceGolden::FCase& C, FModels& M, double* Got, FString& SGot)
	{
		const double* In = C.In;
		if (Is(C.Fn, "stick_new"))
		{
			M.Tuning.StickDeadzone = In[0];
			M.Tuning.StickRearm = In[1];
			M.Tuning.StickRepeatDelay = In[2];
			M.Tuning.StickRepeatEvery = In[3];
			M.Stick = FBSStickStepper();
			return true;
		}
		if (Is(C.Fn, "stick_step")) { Got[0] = M.Stick.Step(In[0], In[1], M.Tuning); return true; }
		if (Is(C.Fn, "save_new")) { M.Save = FBSSaveNotice(); return true; }
		if (Starts(C.Fn, "save_"))
		{
			if (Is(C.Fn, "save_saved")) { M.Save.NoteSaved(); }
			else if (Is(C.Fn, "save_say")) { M.Save.Say(Str(C.S)); }
			else if (Is(C.Fn, "save_tick")) { M.Save.Tick(In[0]); }
			else { return false; }
			Got[0] = M.Save.GetIconAlpha();
			Got[1] = M.Save.GetMessageAlpha();
			SGot = M.Save.GetMessage();
			return true;
		}
		return false;
	}

	/** Compare un cas ; écrit le message d'écart dans Buf. */
	inline bool Check(const BSInterfaceGolden::FCase& C, bool bKnown, const double* Got, const FString& SGot, char* Buf, size_t Size,
		int32 Index)
	{
		bool bSame = bKnown && SGot == Str(C.SOut);
		for (int32 K = 0; bSame && K < C.NOut; ++K)
		{
			bSame = Same(Got[K], C.Out[K]);
		}
		if (!bSame)
		{
#ifdef BS_CLOUD_TESTS
#define BS_INTERFACE_UTF8(S) (*(S))
#else
			// Le texte converti vit jusqu'à la fin de l'appel à snprintf, qui le recopie
#define BS_INTERFACE_UTF8(S) TCHAR_TO_UTF8(*(S))
#endif
			std::snprintf(Buf, Size, "#%d %s[%.40s](%g, %g, %g, %g, %g, %g) : C++ [%g, %g, %g, %g, %g, %g] « %.40s » ≠ Godot [%g, %g, %g, %g, %g, %g] « %.40s »%s",
				Index, C.Fn, C.S, C.In[0], C.In[1], C.In[2], C.In[3], C.In[4], C.In[5], Got[0], Got[1], Got[2], Got[3], Got[4], Got[5],
				BS_INTERFACE_UTF8(SGot), C.Out[0], C.Out[1], C.Out[2], C.Out[3], C.Out[4], C.Out[5], C.SOut, bKnown ? "" : " (fonction inconnue)");
#undef BS_INTERFACE_UTF8
		}
		return bSame;
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

/** Fonctions pures dont le nom commence par l'un des préfixes : nombre d'écarts (au plus 40 détaillés). */
#define BS_INTERFACE_SCALARS(Prefixes, Failures, Checked) \
	for (const BSInterfaceGolden::FCase& C : BSInterfaceGolden::Scalars) \
	{ \
		bool bMine = false; \
		for (const char* P : Prefixes) { bMine = bMine || BSInterfaceGoldenUtil::Starts(C.Fn, P); } \
		if (!bMine) { continue; } \
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; \
		FString SGot; \
		const bool bKnown = BSInterfaceGoldenUtil::Run(C, Got, SGot); \
		char Buf[700]; \
		if (!BSInterfaceGoldenUtil::Check(C, bKnown, Got, SGot, Buf, sizeof(Buf), Checked) && ++Failures <= 40) { BS_GOLDEN_FAIL(Buf); } \
		++Checked; \
	}

BS_TEST(FBSInterfaceGoldenCombatHudTest, "BestSlayer.InterfaceGolden.CombatHudBossBarAndCardsMatchGodot")
{
	// Arrange : rien à charger, chaque cas porte ses réglages (seuils, durées, raretés).
	// Act + Assert
	static const char* const Prefixes[] = {"hud_", "boss_", "offer_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_INTERFACE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 3000);
	BS_EQ("aucun écart avec Godot (HUD de combat, barre de boss, cartes)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSInterfaceGoldenPvpEndTest, "BestSlayer.InterfaceGolden.OverflowHudAndEndScreenMatchGodot")
{
	// Arrange : menus d'envois, rectangles et horloges écrits dans chaque cas.
	// Act + Assert
	static const char* const Prefixes[] = {"pvp_", "end_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_INTERFACE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 2000);
	BS_EQ("aucun écart avec Godot (HUD du Débordement, écran de fin)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSInterfaceGoldenStepsTest, "BestSlayer.InterfaceGolden.CardStickAndSaveNoticeStepByStepMatchGodot")
{
	using namespace BSInterfaceGoldenUtil;
	// Arrange : stick et indicateur de sauvegarde neufs, réglages par défaut de hud.json comme dans Godot.
	FModels M;

	// Act + Assert : chaque pas, dans l'ordre
	int32 Failures = 0;
	int32 Index = 0;
	for (const BSInterfaceGolden::FCase& C : BSInterfaceGolden::Steps)
	{
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		FString SGot;
		const bool bKnown = Step(C, M, Got, SGot);
		char Buf[700];
		if (!Check(C, bKnown, Got, SGot, Buf, sizeof(Buf), Index) && ++Failures <= 40)
		{
			BS_GOLDEN_FAIL(Buf);
		}
		++Index;
	}
	BS_TRUE("des pas rejoués", Index > 1500);
	BS_EQ("aucun écart avec Godot (stick des cartes, indicateur de sauvegarde)", Failures, 0);
	BS_PASS;
}

#undef BS_INTERFACE_SCALARS
#undef BS_GOLDEN_FAIL

#endif
