// Musique, voix, plans de caméra des séquences, tutoriel et pertes réseau comparés au jeu Godot : chaque cas de
// BSEcouteGolden.h (règles GODOT sur les vrais JSON, écrites par unreal/tools/cloud-tests/modules/ecoute_golden.golden.gd)
// est refait en C++ et comparé. Un écart = le portage ne joue plus comme le jeu Godot.
// Couvre la musique adaptative (intensité, couches, thèmes tournants des cartes, boss, fin, tempo, Débordement), les
// voix (limites, vol, doublons, ducking, atténuation), les plans d'arrivée, de mort, de réapparition et de relève des
// quatre héros (complet, réduit, coop), la checklist et l'exercice du tutoriel, et les pertes réseau simulées.
// Musique : règles comparées avec les réglages de Godot (audio.json > music), SANS ceux propres à Unreal
// (audio_cues.json > audio_overlay > music_score : partition, tempos, gains, thèmes de fin), qui changent exprès le son.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.EcouteGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh ecoute_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Audio/BSMusicModel.h"
#include "Audio/BSVoiceModel.h"
#include "BSEcouteGolden.h"
#include "../BSHeroTestData.h"
#include "Hero/Control/BSHeroShot.h"
#include "Net/BSNetTime.h"
#include "Tutorial/BSTutorialModel.h"

#ifdef BS_CLOUD_TESTS
#include "BSEcouteJsonFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace BSEcouteGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline bool Starts(const char* A, const char* Prefix) { return std::strncmp(A, Prefix, std::strlen(Prefix)) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }

	/** « a|b » → a et b (b vide sans séparateur). */
	inline void Split(const char* S, FString& A, FString& Bo)
	{
		const char* Bar = std::strchr(S, '|');
		if (Bar == nullptr)
		{
			A = Str(S);
			Bo = FString();
			return;
		}
		const FString All = Str(S);
		const int32 Cut = static_cast<int32>(Bar - S);
		A = All.Mid(0, Cut);
		Bo = All.Mid(Cut + 1, 1 << 20);
	}

	/** « 0.66,0.33 » → nombres. */
	inline TArray<float> Numbers(const char* S)
	{
		TArray<float> Out;
		const char* P = S;
		while (*P)
		{
			char* Next = nullptr;
			const double V = std::strtod(P, &Next);
			if (Next == P)
			{
				break;
			}
			Out.Add(static_cast<float>(V));
			P = *Next == ',' ? Next + 1 : Next;
		}
		return Out;
	}

	inline EBSMusicPhase Phase(double V)
	{
		static const EBSMusicPhase All[] = {EBSMusicPhase::Menu, EBSMusicPhase::Prep, EBSMusicPhase::Wave, EBSMusicPhase::Break,
			EBSMusicPhase::Boss, EBSMusicPhase::Over};
		return All[I(V)];
	}

	inline FString Join(const TArray<FString>& L)
	{
		FString Out;
		for (int32 K = 0; K < L.Num(); ++K)
		{
			Out = K == 0 ? L[K] : Out + TEXT(",") + L[K];
		}
		return Out;
	}

	inline FBSFlatJson Tutorial()
	{
		FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
		for (const BSEcouteJsonFixture::FEntry& E : BSEcouteJsonFixture::Tutorial())
		{
			if (E.Text != nullptr) { Out.AddText(FString(E.Key), FString(E.Text)); }
			else { Out.AddNumber(FString(E.Key), E.Number); }
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(TEXT("tutorial.json"), Out, Errors);
#endif
		return Out;
	}

	/** Plans des quatre héros (feedback.json > sequence_camera, heroes/<id>.json > entrance > camera). */
	struct FShots
	{
		FBSHeroShotConfig Heroes[4];
		FBSHeroShotValues Game;
		bool bLoaded = true;
	};

	inline void LoadShots(FShots& Out)
	{
		static const TCHAR* const Files[4] = {TEXT("heroes/fantassin.json"), TEXT("heroes/severe.json"), TEXT("heroes/demain_9.json"),
			TEXT("heroes/breche.json")};
		FBSFlatJson Feedback, Controller;
		Out.bLoaded = BSHeroTestData::Load(TEXT("feedback.json"), Feedback) && BSHeroTestData::Load(TEXT("hero_controller.json"), Controller);
		for (int32 H = 0; H < 4; ++H)
		{
			FBSFlatJson Hero;
			Out.bLoaded = BSHeroTestData::Load(Files[H], Hero) && Out.bLoaded;
			Out.Heroes[H].Load(Hero, Feedback);
		}
		// Pose de la caméra de jeu dans les termes d'un plan (shot_rules.gd > game_pose), champ de vision 74°
		Out.Game.Yaw = 0.f;
		Out.Game.Elev = -Controller.NumberOr(TEXT("camera.pitch_deg"), -10.f);
		Out.Game.Dist = Controller.NumberOr(TEXT("camera.distance"), 3.9f);
		Out.Game.AimUp = Controller.NumberOr(TEXT("camera.pivot_height"), 1.6f);
		Out.Game.AimFwd = 0.f;
		Out.Game.AimSide = Controller.NumberOr(TEXT("camera.shoulder_offset"), 0.f);
		Out.Game.Follow = 0.f;
		Out.Game.Roll = 0.f;
		Out.Game.Fov = 74.f;
	}

	inline bool Plan(const FShots& Sh, const double* In, FBSHeroShotPlan& Out)
	{
		return Sh.Heroes[I(In[0])].Resolve(static_cast<EBSHeroPhase>(I(In[1])), static_cast<EBSHeroShotMode>(I(In[2])), In[3] > 0.5, Out);
	}

	inline void Put3(const FVector& V, double* Got)
	{
		Got[0] = V.X;
		Got[1] = V.Y;
		Got[2] = V.Z;
	}

	/** Refait une fonction pure en C++ ; faux si la fonction est inconnue. */
	inline bool Run(const BSEcouteGolden::FCase& C, const FBSMusicConfig& Music, const FShots& Shots, double* Got, FString& SGot)
	{
		const double* In = C.In;
		// --- Musique
		if (Is(C.Fn, "music_intensity")) { Got[0] = FBSMusicModel::Intensity(Music, I(In[0]), I(In[1]), In[2], I(In[3])); return true; }
		if (Is(C.Fn, "music_smooth")) { Got[0] = FBSMusicModel::Smooth(Music, In[0], In[1], In[2]); return true; }
		if (Is(C.Fn, "music_layers_for"))
		{
			float L[3];
			FBSMusicModel::LayersFor(Music, In[0], L);
			for (int32 K = 0; K < 3; ++K) { Got[K] = L[K]; }
			return true;
		}
		if (Is(C.Fn, "music_targets"))
		{
			FString Boss, Map;
			Split(C.S, Boss, Map);
			const FBSMusicTarget T = FBSMusicModel::Targets(Music, Phase(In[0]), In[1], Boss, In[2] > 0.5, Map, I(In[3]));
			for (int32 K = 0; K < 3; ++K) { Got[K] = T.Layers[K]; }
			SGot = T.Theme;
			return true;
		}
		if (Is(C.Fn, "music_arena_theme")) { SGot = FBSMusicModel::ArenaThemeOf(Music, Str(C.S), I(In[0]), Phase(In[1])); return true; }
		if (Is(C.Fn, "music_boss_theme")) { SGot = FBSMusicModel::BossTheme(Str(C.S)); return true; }
		if (Is(C.Fn, "music_boss_local"))
		{
			TArray<FString> L;
			FBSMusicModel::BossLocalThemes(Music, Str(C.S), In[0] > 0.5, L);
			SGot = Join(L);
			return true;
		}
		if (Is(C.Fn, "music_step_volume")) { Got[0] = FBSMusicModel::StepVolume(Music, In[0], In[1], In[2], In[3]); return true; }
		if (Is(C.Fn, "music_boss_layers"))
		{
			float L[3];
			FBSMusicModel::BossLayers(Music, In[0] > 0.5, I(In[1]), I(In[2]), In[3] > 0.5, L);
			for (int32 K = 0; K < 3; ++K) { Got[K] = L[K]; }
			return true;
		}
		if (Is(C.Fn, "music_boss_phase"))
		{
			int32 Ph = 0, Count = 0;
			FBSMusicModel::BossPhaseOf(In[0], Numbers(C.S), Ph, Count);
			Got[0] = Ph;
			Got[1] = Count;
			return true;
		}
		if (Is(C.Fn, "music_tempo"))
		{
			float Bpm = 0.f;
			int32 Beats = 0;
			FBSMusicModel::TempoOf(Music, Str(C.S), Bpm, Beats);
			Got[0] = Bpm;
			Got[1] = Beats;
			return true;
		}
		if (Is(C.Fn, "music_gain")) { Got[0] = FBSMusicModel::ThemeGainDb(Music, Str(C.S)); return true; }
		if (Is(C.Fn, "music_next_bar")) { Got[0] = FBSMusicModel::SecondsToNextBar(In[0], In[1], I(In[2])); return true; }
		if (Is(C.Fn, "music_single_volume"))
		{
			const float L[3] = {static_cast<float>(In[0]), static_cast<float>(In[1]), static_cast<float>(In[2])};
			Got[0] = FBSMusicModel::SingleVolume(L);
			return true;
		}
		if (Is(C.Fn, "music_end_theme")) { SGot = FBSMusicModel::EndThemeFor(Music, I(In[0]), In[1] > 0.5); return true; }
		if (Is(C.Fn, "music_pvp_intensity"))
		{
			Got[0] = FBSMusicModel::PvpIntensity(Music, In[0], In[1], In[2] > 0.5, In[3], In[4] > 0.5);
			return true;
		}
		if (Is(C.Fn, "music_pvp_layers"))
		{
			float L[3];
			FBSMusicModel::PvpLayers(Music, In[0], In[1] > 0.5, In[2] > 0.5, L);
			for (int32 K = 0; K < 3; ++K) { Got[K] = L[K]; }
			return true;
		}
		// --- Voix
		if (Is(C.Fn, "voice_pick_variant")) { Got[0] = FBSVoiceModel::PickVariant(I(In[0]), I(In[1]), In[2]); return true; }
		if (Is(C.Fn, "voice_variation"))
		{
			Got[0] = FBSVoiceModel::VariationPitch(In[0], In[2]);
			Got[1] = FBSVoiceModel::VariationVolumeDb(In[1], In[3]);
			return true;
		}
		if (Is(C.Fn, "voice_attenuation")) { Got[0] = FBSVoiceModel::AttenuationDb(In[0], I(In[1]), In[2], In[3], In[4]); return true; }
		// --- Tutoriel et pertes
		if (Is(C.Fn, "tuto_dodged"))
		{
			Got[0] = B(BSTutorial::Dodged(FVector2D(In[0], In[1]), FVector2D(In[2], In[3]), In[4]));
			return true;
		}
		if (Is(C.Fn, "loss_burst_chance")) { Got[0] = FBSNetLossModel::BurstStartChance(In[0], I(In[1]), I(In[2])); return true; }
		// --- Plans de caméra
		if (Is(C.Fn, "shot_plan"))
		{
			FBSHeroShotPlan P;
			const bool bOk = Plan(Shots, In, P);
			Got[0] = B(bOk);
			if (bOk)
			{
				Got[1] = P.LastKeyS();
				Got[2] = P.BlendInS;
				Got[3] = P.DriftDegS;
				Got[4] = B(P.bCameraFrame);
				Got[5] = P.Shake.Num();
			}
			return true;
		}
		if (Is(C.Fn, "shot_sample"))
		{
			FBSHeroShotPlan P;
			if (!Plan(Shots, In, P))
			{
				return false;
			}
			FBSHeroShotValues V = FBSHeroShotRules::Sample(P, In[4], Shots.Game);
			if (static_cast<EBSHeroShotMode>(I(In[2])) == EBSHeroShotMode::Reduced)
			{
				V = FBSHeroShotRules::Reduce(V, Shots.Game, Shots.Heroes[I(In[0])].ReducedAmount);
			}
			const float All[9] = {V.Yaw, V.Elev, V.Dist, V.AimUp, V.AimFwd, V.AimSide, V.Follow, V.Roll, V.Fov};
			for (int32 K = 0; K < 9; ++K) { Got[K] = All[K]; }
			return true;
		}
		if (Is(C.Fn, "shot_shake"))
		{
			FBSHeroShotPlan P;
			if (!Plan(Shots, In, P))
			{
				return false;
			}
			const FVector2D S = FBSHeroShotRules::ShakeOffset(P.Shake, In[4], In[5]);
			Got[0] = S.X;
			Got[1] = S.Y;
			return true;
		}
		if (Is(C.Fn, "shot_aim_point"))
		{
			FBSHeroShotValues V;
			V.AimUp = In[7];
			V.AimFwd = In[8];
			V.AimSide = In[9];
			Put3(FBSHeroShotRules::AimPoint(FVector(In[0], In[1], In[2]), In[6], V, FVector(In[3], In[4], In[5])), Got);
			return true;
		}
		if (Is(C.Fn, "shot_orbit"))
		{
			Put3(FBSHeroShotRules::Orbit(FVector(In[0], In[1], In[2]), In[3], In[4], In[5], In[6]), Got);
			return true;
		}
		if (Is(C.Fn, "shot_advance_blend")) { Got[0] = FBSHeroShotRules::AdvanceBlend(In[0], In[1], In[2], In[3]); return true; }
		if (Is(C.Fn, "shot_ally_clear"))
		{
			Got[0] = FBSHeroShotRules::AllyClearYaw(FVector(In[0], In[1], In[2]), FVector(In[3], In[4], In[5]), In[6], In[7]);
			return true;
		}
		return false;
	}

	/** Modèles à état rejoués pas à pas. */
	struct FModels
	{
		FBSVoiceModel Voice;
		FBSTutorialConfig TutoConfig;
		FBSTutorialModel Tuto;
		FBSTutorialDrill Drill;
		FBSNetLossModel Loss;
	};

	inline bool Step(const BSEcouteGolden::FCase& C, FModels& M, double* Got, FString& SGot)
	{
		const double* In = C.In;
		if (Is(C.Fn, "voice_new")) { M.Voice = FBSVoiceModel(I(In[0]), I(In[1])); return true; }
		if (Is(C.Fn, "voice_request"))
		{
			const FBSVoiceRequest R = M.Voice.Request(Str(C.S), I(In[0]), static_cast<int64>(I(In[1])));
			Got[0] = B(R.bOk);
			Got[1] = R.Id;
			Got[2] = R.Stop.Num();
			Got[3] = R.Stop.Num() > 0 ? R.Stop[0] : -1;
			Got[4] = R.Stop.Num() > 1 ? R.Stop[1] : -1;
			Got[5] = M.Voice.Count();
			return true;
		}
		if (Is(C.Fn, "voice_release"))
		{
			M.Voice.Release(I(In[0]));
			Got[0] = M.Voice.Count();
			Got[1] = B(M.Voice.HasVoice(I(In[0])));
			return true;
		}
		if (Is(C.Fn, "voice_count"))
		{
			Got[0] = M.Voice.Count();
			Got[1] = M.Voice.CountOf(Str(C.S));
			return true;
		}
		if (Is(C.Fn, "voice_dup"))
		{
			Got[0] = B(M.Voice.IsDuplicate(Str(C.S), In[0] > 0.5, FVector(In[1], In[2], In[3]), static_cast<int64>(I(In[4])), I(In[5]), In[6]));
			return true;
		}
		if (Is(C.Fn, "voice_note"))
		{
			M.Voice.NoteStarted(Str(C.S), In[0] > 0.5, FVector(In[1], In[2], In[3]), static_cast<int64>(I(In[4])));
			return true;
		}
		if (Is(C.Fn, "voice_duck_start")) { M.Voice.StartDuck(static_cast<int64>(I(In[0])), static_cast<int64>(I(In[1]))); return true; }
		if (Is(C.Fn, "voice_duck_db")) { Got[0] = M.Voice.DuckDb(static_cast<int64>(I(In[0])), In[1]); return true; }
		if (Is(C.Fn, "tuto_new"))
		{
			M.Tuto.Reset(M.TutoConfig);
			Got[0] = M.Tuto.Num();
			return true;
		}
		if (Is(C.Fn, "tuto_record"))
		{
			Got[0] = B(M.Tuto.Record(Str(C.S), In[0]));
			Got[1] = M.Tuto.NumDone();
			Got[2] = B(M.Tuto.IsComplete());
			const FBSTutorialGoal* Cur = M.Tuto.Current();
			SGot = M.Tuto.GetLastDone() + TEXT("|") + (Cur != nullptr ? Cur->Id : FString());
			return true;
		}
		if (Is(C.Fn, "tuto_drill_new"))
		{
			M.Drill = FBSTutorialDrill();
			M.Drill.Configure(In[0], In[1]);
			return true;
		}
		if (Is(C.Fn, "tuto_drill_step"))
		{
			const FBSTutorialDrill::EStep S = M.Drill.Step(In[0], In[1] > 0.5);
			Got[0] = S == FBSTutorialDrill::EStep::Announce ? 1.0 : S == FBSTutorialDrill::EStep::Strike ? 2.0 : 0.0;
			Got[1] = B(M.Drill.IsWinding());
			return true;
		}
		if (Is(C.Fn, "loss_new"))
		{
			M.Loss = FBSNetLossModel(In[0], In[1] > 0.5, I(In[2]), I(In[3]), static_cast<uint32>(static_cast<int64>(In[4])));
			return true;
		}
		if (Is(C.Fn, "loss_next"))
		{
			Got[0] = B(M.Loss.NextLost());
			Got[1] = M.Loss.Seen;
			Got[2] = M.Loss.Lost;
			Got[3] = M.Loss.Bursts;
			return true;
		}
		return false;
	}

	/** Compare un cas ; écrit le message d'écart dans Buf. */
	inline bool Check(const BSEcouteGolden::FCase& C, bool bKnown, const double* Got, const FString& SGot, char* Buf, size_t Size,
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
#define BS_ECOUTE_UTF8(S) (*(S))
#else
			// Le texte converti vit jusqu'à la fin de l'appel à snprintf, qui le recopie
#define BS_ECOUTE_UTF8(S) TCHAR_TO_UTF8(*(S))
#endif
			std::snprintf(Buf, Size, "#%d %s[%.30s](%g, %g, %g, %g, %g, %g) : C++ [%g, %g, %g, %g, %g, %g] « %.40s » ≠ Godot [%g, %g, %g, %g, %g, %g] « %.40s »%s",
				Index, C.Fn, C.S, C.In[0], C.In[1], C.In[2], C.In[3], C.In[4], C.In[5], Got[0], Got[1], Got[2], Got[3], Got[4], Got[5],
				BS_ECOUTE_UTF8(SGot), C.Out[0], C.Out[1], C.Out[2], C.Out[3], C.Out[4], C.Out[5], C.SOut, bKnown ? "" : " (fonction inconnue)");
#undef BS_ECOUTE_UTF8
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
#define BS_ECOUTE_SCALARS(Prefixes, Failures, Checked) \
	for (const BSEcouteGolden::FCase& C : BSEcouteGolden::Scalars) \
	{ \
		bool bMine = false; \
		for (const char* P : Prefixes) { bMine = bMine || BSEcouteGoldenUtil::Starts(C.Fn, P); } \
		if (!bMine) { continue; } \
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; \
		FString SGot; \
		const bool bKnown = BSEcouteGoldenUtil::Run(C, Music, Shots, Got, SGot); \
		char Buf[600]; \
		if (!BSEcouteGoldenUtil::Check(C, bKnown, Got, SGot, Buf, sizeof(Buf), Checked) && ++Failures <= 40) { BS_GOLDEN_FAIL(Buf); } \
		++Checked; \
	}

BS_TEST(FBSEcouteGoldenSoundTest, "BestSlayer.EcouteGolden.MusicVoicesTutorialAndLossMatchGodot")
{
	using namespace BSEcouteGoldenUtil;
	// Arrange : les réglages de musique avec lesquels Godot a calculé (BSEcouteGolden::GodotMusic), sans les réglages
	// propres à Unreal (audio_cues.json > audio_overlay : partition, tempos, gains et thèmes de fin).
	FBSMusicConfig Music;
	BSEcouteGolden::GodotMusic(Music);
	FShots Shots;

	// Act + Assert
	static const char* const Prefixes[] = {"music_", "voice_", "tuto_", "loss_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_ECOUTE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 2000);
	BS_EQ("aucun écart avec Godot (musique, voix, tutoriel, pertes)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSEcouteGoldenShotsTest, "BestSlayer.EcouteGolden.SequenceShotsMatchGodot")
{
	using namespace BSEcouteGoldenUtil;
	// Arrange : plans des quatre héros lus par FBSHeroShotConfig, caméra de jeu de hero_controller.json.
	const FBSMusicConfig Music;
	FShots Shots;
	LoadShots(Shots);
	BS_TRUE("feedback.json, hero_controller.json et les quatre héros lus", Shots.bLoaded);

	// Act + Assert
	static const char* const Prefixes[] = {"shot_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_ECOUTE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 5000);
	BS_EQ("aucun écart avec Godot (plans de caméra des séquences)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSEcouteGoldenStepsTest, "BestSlayer.EcouteGolden.VoicesTutorialAndLossStepByStepMatchGodot")
{
	using namespace BSEcouteGoldenUtil;
	// Arrange : tutorial.json lu par BSTutorial::Parse, comme la scène du tutoriel.
	FModels M;
	TArray<FString> Errors;
	BS_TRUE("tutorial.json compris", BSTutorial::Parse(Tutorial(), M.TutoConfig, Errors));

	// Act + Assert : chaque pas, dans l'ordre
	int32 Failures = 0;
	int32 Index = 0;
	for (const BSEcouteGolden::FCase& C : BSEcouteGolden::Steps)
	{
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		FString SGot;
		const bool bKnown = Step(C, M, Got, SGot);
		char Buf[600];
		if (!Check(C, bKnown, Got, SGot, Buf, sizeof(Buf), Index) && ++Failures <= 40)
		{
			BS_GOLDEN_FAIL(Buf);
		}
		++Index;
	}
	BS_TRUE("des pas rejoués", Index > 3000);
	BS_EQ("aucun écart avec Godot (voix, tutoriel et pertes pas à pas)", Failures, 0);
	BS_PASS;
}

#undef BS_ECOUTE_SCALARS
#undef BS_GOLDEN_FAIL

#endif
