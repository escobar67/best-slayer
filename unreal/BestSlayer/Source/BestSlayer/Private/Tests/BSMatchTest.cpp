// Partie, réanimation, choix des boss, événements et Faille (BestSlayer.Match.*), sur les vraies données du jeu.

#include "BSMatchTestData.h"
#include "BSTestMacros.h"
#include "Core/BSLangue.h"

#include "Match/BSMatchBlocks.h"
#include "Match/BSMatchEvents.h"
#include "Match/BSMatchRun.h"
#include "Match/BSMatchRules.h"
#include "Match/BSMatchState.h"
#include "Progression/BSGameRng.h"

namespace
{
	FBSMatchConfig MatchTestConfig(const TCHAR* Mode = TEXT("complete"), const TCHAR* Difficulty = TEXT("normal"))
	{
		FBSFlatJson Json;
		FBSMatchConfig Cfg;
		TArray<FString> Errors;
		BSMatchTestData::Load(TEXT("arena_waves.json"), Json);
		Cfg.Load(Json, Mode, Difficulty, Errors);
		return Cfg;
	}

	FBSEventsConfig MatchTestEvents()
	{
		FBSFlatJson Json;
		FBSEventsConfig Cfg;
		TArray<FString> Errors;
		BSMatchTestData::Load(TEXT("events.json"), Json);
		Cfg.Load(Json, Errors);
		return Cfg;
	}

	FBSRiftConfig MatchTestRift()
	{
		FBSFlatJson Json;
		FBSRiftConfig Cfg;
		TArray<FString> Errors;
		BSMatchTestData::Load(TEXT("arena_waves.json"), Json);
		Cfg.Load(Json, Errors);
		return Cfg;
	}

	FBSMatchHero MatchTestHero(int32 Slot, bool bAlive = true, double X = 0.0, double Z = 0.0)
	{
		FBSMatchHero H;
		H.Slot = Slot;
		H.bAlive = bAlive;
		H.Pos = FVector2D(X, Z);
		return H;
	}

	void MatchTestTicks(FBSMatchState& S, const TArray<FBSMatchHero>& Heroes, int32 N)
	{
		for (int32 i = 0; i < N; ++i)
		{
			S.Tick(Heroes);
		}
	}

	int32 MatchTestCount(const TArray<FBSMatchEvent>& Events, EBSMatchEventKind Kind)
	{
		int32 N = 0;
		for (const FBSMatchEvent& E : Events)
		{
			N += E.Kind == Kind ? 1 : 0;
		}
		return N;
	}

	FBSEventHero MatchTestEventHero(int32 Slot, double X, double Z, bool bAlive = true)
	{
		FBSEventHero H;
		H.Slot = Slot;
		H.bAlive = bAlive;
		H.Pos = FVector2D(X, Z);
		return H;
	}

	/** Monde factice : note ce que les événements demandent. */
	class FMatchTestPorts : public IBSMatchEventPorts
	{
	public:
		int32 Gold = 0;
		float Max = 100.f;
		float Base = 100.f;
		bool bFree = true;
		TArray<FString> Offers;
		TArray<FString> Sources;
		TArray<FString> Removed;
		TArray<FString> Given;
		int32 Ambushed = 0;
		int32 DangerWave = 0;

		virtual bool IsFree(const FVector2D& Pos) const override { return bFree; }
		virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) override { Gold += BSResources::Get(Gains, TEXT("gold")); }
		virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const override
		{
			return BSResources::Get(Costs, TEXT("gold")) > Gold ? FString(TEXT("Pas assez d'or")) : FString();
		}
		virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) override
		{
			Gold -= BSResources::Get(Costs, TEXT("gold"));
			return true;
		}
		virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const override
		{
			OutCurrent = Max;
			OutBase = Base;
			return true;
		}
		virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) override
		{
			Sources.Add(Source);
			if (Stat == TEXT("max_health"))
			{
				Max *= Value;
			}
			return true;
		}
		virtual void RemoveModifiers(int32 Slot, const FString& Source) override { Removed.Add(Source); }
		virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) override { Offers.Add(MinRarity); }
		virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng) override
		{
			TArray<FBSItemDef> Out;
			for (int32 i = 0; i < Count; ++i)
			{
				FBSItemDef D;
				D.Id = FString(TEXT("objet_")) + FString::FromInt(i);
				D.Rarity = MinRarity;
				Out.Add(D);
			}
			return Out;
		}
		bool bFull = false;
		virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) override
		{
			if (!bFull) { Given.Add(Item.Id); }
			return !bFull;
		}
		virtual TArray<FBSAmbushEntry> ComposeDanger(int32 Wave, float BudgetMult, FBSGameRng& Rng) override
		{
			DangerWave = Wave;
			TArray<FBSAmbushEntry> Out;
			Out.Add(FBSAmbushEntry());
			Out.Add(FBSAmbushEntry());
			return Out;
		}
		virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) override
		{
			TArray<FBSResourceAmount> Out;
			BSResources::Add(Out, TEXT("gold"), 7);
			return Out;
		}
		virtual void SpawnAmbush(const TArray<FBSAmbushEntry>& Entries, const TArray<FVector2D>& Positions) override
		{
			Ambushed += Entries.Num() == Positions.Num() ? Entries.Num() : -1000;
		}
	};

	/** Directeur d'événements prêt, avec un héros à 100 PV près du bord. */
	struct FMatchTestEventRig
	{
		FBSRngStreams Rng;
		FMatchTestPorts Ports;
		FBSEventDirector Events;
		TArray<FBSEventHero> Heroes;

		explicit FMatchTestEventRig(bool bSolo = true)
		{
			Rng.BeginMatch(42);
			Events.Setup(MatchTestEvents(), TEXT("complete"), bSolo, &Rng, &Ports);
			Heroes.Add(MatchTestEventHero(1, 20.0, 20.0));
		}
		FString LastWhy()
		{
			FString Why;
			for (const FBSEventNotice& N : Events.TakeNotices())
			{
				if (N.What == TEXT("ended"))
				{
					Why = N.Why;
				}
			}
			return Why;
		}
	};
}

// --- Règles -----------------------------------------------------------------------------------------------------------

BS_TEST(FBSMatchConfigTest, "BestSlayer.Match.Config")
{
	FBSFlatJson Json;
	BS_TRUE("arena_waves.json lu", BSMatchTestData::Load(TEXT("arena_waves.json"), Json));
	TArray<FString> Errors;
	FBSMatchConfig Cfg;
	BS_TRUE("défauts valides", Cfg.Load(Json, FString(), FString(), Errors));
	BS_EQ("aucune erreur", Errors.Num(), 0);
	BS_TRUE("mode par défaut", Cfg.Mode.Id == TEXT("complete"));
	BS_EQ("20 vagues", Cfg.Mode.FinalWave, 20);
	BS_EQ("deux boss de mi-parcours", Cfg.Mode.MidBossHealth.Num(), 2);
	BS_EQ("deux vies", Cfg.SoloRespawns, 2);
	BS_EQ("cauchemar : aucune vie", MatchTestConfig(TEXT("complete"), TEXT("cauchemar")).SoloRespawns, 0);
	BS_FALSE("cauchemar coop : relève seulement", MatchTestConfig(TEXT("complete"), TEXT("cauchemar")).bCoopAutoRespawn);
	FBSMatchConfig Bad;
	BS_FALSE("mode inconnu refusé", Bad.Load(Json, TEXT("inconnu"), FString(), Errors));
	BS_TRUE("erreur nommée", Errors.Num() > 0);
	BS_PASS;
}

BS_TEST(FBSMatchRulesTest, "BestSlayer.Match.Rules")
{
	const FBSMatchConfig Cfg = MatchTestConfig();
	BS_NEAR("coop 5 min", BSMatchRules::CoopRespawnSeconds(5.f, Cfg), 7.5, 1e-3);
	BS_NEAR("coop 30 min", BSMatchRules::CoopRespawnSeconds(30.f, Cfg), 20.0, 1e-3);
	BS_NEAR("rage à 1800 s", BSMatchRules::EnrageMultiplier(1800.0, Cfg.Mode), 1.0, 1e-3);
	BS_NEAR("rage à 1980 s", BSMatchRules::EnrageMultiplier(1980.0, Cfg.Mode), 1.3, 1e-3);
	BS_NEAR("rage plafonnée", BSMatchRules::EnrageMultiplier(9000.0, Cfg.Mode), 2.0, 1e-3);
	BS_NEAR("tranche : pas de rage", BSMatchRules::EnrageMultiplier(9000.0, MatchTestConfig(TEXT("tranche")).Mode), 1.0, 1e-6);
	BS_EQ("série neuve", BSMatchRules::NextStreak(0, 0.0, 10.0), 1);
	BS_EQ("série à 4 s", BSMatchRules::NextStreak(5, 10.0, 14.0), 6);
	BS_EQ("série cassée", BSMatchRules::NextStreak(5, 10.0, 14.5), 1);
	BS_NEAR("bonus 9", BSMatchRules::StreakDamageBonus(9), 0.0, 1e-6);
	BS_NEAR("bonus 25", BSMatchRules::StreakDamageBonus(25), 0.02, 1e-6);
	BS_NEAR("bonus plafonné", BSMatchRules::StreakDamageBonus(500), 0.1, 1e-6);
	BS_EQ("délai gelé par une offre", BSMatchRules::AdvanceRespawn(180, true), 180);
	BS_TRUE("victoire avant défaite", BSMatchRules::ResolveTick(true, true) == EBSMatchOutcome::Victory);
	BS_PASS;
}

BS_TEST(FBSMatchSafePointTest, "BestSlayer.Match.SafePoint")
{
	const TArray<FVector2D> Cands = {FVector2D(8.0, 0.0), FVector2D(11.0, 0.0), FVector2D(0.0, 11.0)};
	const TArray<FVector2D> Enemies = {FVector2D(0.0, 0.0)};
	const TArray<FVector2D> None;
	BS_EQ("trop près écarté", BSMatchRules::ChooseSafePoint(Cands, Enemies, None, None), 1);
	BS_EQ("danger écarté", BSMatchRules::ChooseSafePoint(Cands, Enemies, {FVector2D(11.0, 1.0)}, None), 2);
	BS_EQ("près d'un allié", BSMatchRules::ChooseSafePoint(Cands, Enemies, None, {FVector2D(0.0, 14.0)}), 2);
	BS_EQ("aucun valide : le plus loin", BSMatchRules::ChooseSafePoint({FVector2D(3.0, 0.0), FVector2D(5.0, 0.0)}, Enemies, None, None), 1);
	BS_EQ("sans candidat", BSMatchRules::ChooseSafePoint(None, Enemies, None, None), -1);
	BS_EQ("grille carrée", BSMatchRules::RespawnCandidates(MatchTestConfig()).Num() > 0, true);
	BS_PASS;
}

BS_TEST(FBSMatchBossPickTest, "BestSlayer.Match.BossPick")
{
	const FBSMatchConfig Cfg = MatchTestConfig();
	FBSGameRng Rng(7);
	TArray<FString> Used;
	const FBSMidBossPick First = BSMatchRules::MidBossSlot(0, Cfg.Mode, Used, Rng);
	Used.Add(First.Id);
	const FBSMidBossPick Second = BSMatchRules::MidBossSlot(1, Cfg.Mode, Used, Rng);
	BS_FALSE("jamais deux fois le même", First.Id == Second.Id);
	BS_NEAR("PV du premier créneau", First.Health, 11500.0, 0.5);
	BS_NEAR("PV du second créneau", Second.Health, 30500.0, 0.5);
	BS_NEAR("dégâts du second créneau", Second.DamageMult, 1.4, 1e-5);

	BS_TRUE("final fixe", BSMatchRules::FinalBossFor(Cfg.Mode, Cfg.Mode.MidBossPool, 1) == TEXT("grand_recycleur"));
	const FBSMatchModeRules Tranche = MatchTestConfig(TEXT("tranche")).Mode;
	const TArray<FString> Pool = {TEXT("contremaitre"), TEXT("mere_crachat")};
	int32 Crapaud = 0;
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		const FString Id = BSMatchRules::FinalBossFor(Tranche, Pool, Seed);
		BS_TRUE("final stable", Id == BSMatchRules::FinalBossFor(Tranche, Pool, Seed));
		Crapaud += Id == TEXT("mere_crachat") ? 1 : 0;
	}
	BS_TRUE("les deux boss sortent", Crapaud > 5 && Crapaud < 35);
	BS_PASS;
}

// --- État de partie ---------------------------------------------------------------------------------------------------

BS_TEST(FBSMatchStagesTest, "BestSlayer.Match.Stages")
{
	FBSMatchState S;
	S.Start(MatchTestConfig(), EBSTeamMode::Solo);
	BS_FALSE("pas de boss en préparation", S.SetStage(EBSMatchStage::Boss));
	BS_TRUE("vague", S.SetStage(EBSMatchStage::Wave));
	BS_FALSE("Over interdit à la main", S.SetStage(EBSMatchStage::Over));
	BS_TRUE("boss", S.SetStage(EBSMatchStage::Boss));
	BS_FALSE("boss vers vague interdit", S.SetStage(EBSMatchStage::Wave));
	S.NoteBossSpawned();
	const TArray<FBSMatchHero> Heroes = {MatchTestHero(1)};
	MatchTestTicks(S, Heroes, 120);
	S.NoteBossKilled(1, true);
	BS_TRUE("victoire", S.GetOutcome() == EBSMatchOutcome::Victory);
	S.Lose(TEXT("time"));
	BS_TRUE("premier résultat gardé", S.GetOutcome() == EBSMatchOutcome::Victory && S.GetReason().IsEmpty());
	BS_NEAR("temps du boss", S.GetRunStats().BestBossTime, 2.0, 1e-6);
	BS_EQ("élimination comptée", S.PlayerStats(1).Kills, 1);
	S.Tick(Heroes);
	BS_EQ("horloge arrêtée", S.GetTick(), 120);
	BS_EQ("une seule fin", MatchTestCount(S.TakeEvents(), EBSMatchEventKind::Ended), 1);
	BS_PASS;
}

BS_TEST(FBSMatchSoloLivesTest, "BestSlayer.Match.SoloLives")
{
	FBSMatchState S;
	const FBSMatchConfig Cfg = MatchTestConfig();
	S.Start(Cfg, EBSTeamMode::Solo);
	const TArray<FBSMatchHero> Dead = {MatchTestHero(1, false)};
	const int32 Delay = BSMatchRules::ToTicks(Cfg.RespawnDelay);
	S.NoteHeroDied(1, FVector2D(1.0, 2.0));
	S.NoteHeroDied(1, FVector2D(1.0, 2.0));
	BS_EQ("une mort = une vie", S.RespawnsLeft(), 1);
	S.SetOfferOpen(true);
	MatchTestTicks(S, Dead, 100);
	BS_NEAR("délai gelé par l'offre", S.SecondsToRespawn(1), Cfg.RespawnDelay, 1e-3);
	S.SetOfferOpen(false);
	S.TakeEvents();
	MatchTestTicks(S, Dead, Delay - 1);
	BS_EQ("pas encore", MatchTestCount(S.TakeEvents(), EBSMatchEventKind::HeroRespawn), 0);
	S.Tick(Dead);
	BS_EQ("retour au tick juste", MatchTestCount(S.TakeEvents(), EBSMatchEventKind::HeroRespawn), 1);
	S.NoteHeroDied(1, FVector2D(0.0, 0.0));
	BS_FALSE("dernière vie en cours", S.IsOver());
	MatchTestTicks(S, Dead, Delay);
	S.NoteHeroDied(1, FVector2D(0.0, 0.0));
	BS_TRUE("défaite sans vie", S.GetOutcome() == EBSMatchOutcome::Defeat && S.GetReason() == TEXT("no_lives"));
	BS_PASS;
}

BS_TEST(FBSMatchStreakCapTest, "BestSlayer.Match.StreakAndCap")
{
	FBSMatchState S;
	S.Start(MatchTestConfig(), EBSTeamMode::Solo);
	const TArray<FBSMatchHero> Heroes = {MatchTestHero(1)};
	for (int32 i = 0; i < 12; ++i)
	{
		S.NoteKill(1);
	}
	BS_EQ("série", S.GetStreak(), 12);
	MatchTestTicks(S, Heroes, 4 * 60);
	BS_EQ("tenue à 4 s", S.GetStreak(), 12);
	S.Tick(Heroes);
	BS_EQ("perdue après 4 s", S.GetStreak(), 0);
	const TArray<FBSMatchEvent> Events = S.TakeEvents();
	BS_NEAR("bonus retiré", Events.Last().Value, 0.0, 1e-6);
	BS_EQ("meilleure série", S.GetRunStats().MaxStreak, 12);
	S.NoteBreakBonusTick();
	MatchTestTicks(S, Heroes, 2400 * 60 - S.GetTick());
	BS_FALSE("tick de pause coop déduit", S.IsOver());
	S.Tick(Heroes);
	BS_TRUE("limite de temps", S.GetReason() == TEXT("time"));
	BS_PASS;
}

BS_TEST(FBSMatchCoopTest, "BestSlayer.Match.CoopRevive")
{
	FBSMatchState S;
	const FBSMatchConfig Cfg = MatchTestConfig(TEXT("complete"), TEXT("cauchemar"));
	S.Start(Cfg, EBSTeamMode::Coop);
	const TArray<FBSMatchHero> Near = {MatchTestHero(1, false), MatchTestHero(2, true, 1.0, 0.0)};
	S.NoteHeroDied(1, FVector2D(0.0, 0.0));
	BS_NEAR("sans retour automatique", S.SecondsToRespawn(1), -1.0, 1e-6);
	MatchTestTicks(S, Near, 60);
	BS_NEAR("1 s sur 3", S.ReviveRatio(1), 1.0 / 3.0, 1e-3);
	S.NoteHeroHurt(2, 5, true);
	S.Tick(Near);
	BS_NEAR("la brûlure ne coupe pas", S.ReviveRatio(1), 61.0 / 180.0, 1e-3);
	S.NoteHeroHurt(2, 5, false);
	MatchTestTicks(S, Near, 30);
	BS_NEAR("un coup suspend 0,5 s", S.ReviveRatio(1), 61.0 / 180.0, 1e-3);
	S.LockRevives();
	MatchTestTicks(S, Near, 90);
	BS_NEAR("changement de phase : gelé 1,5 s", S.ReviveRatio(1), 61.0 / 180.0, 1e-3);
	S.TakeEvents();
	MatchTestTicks(S, Near, 119);
	const TArray<FBSMatchEvent> Events = S.TakeEvents();
	BS_EQ("relevé", MatchTestCount(Events, EBSMatchEventKind::HeroRevived), 1);
	BS_TRUE("le bilan crédite le sauveteur, pas le sauvé", S.RevivesGivenBy(2) == 1 && S.RevivesGivenBy(1) == 0 && S.FallsOf(1) == 1 && S.FallsOf(2) == 0);
	BS_NEAR("à 50 % des PV", Events.Last().HealthRatio, 0.5, 1e-5);
	BS_EQ("par le joueur 2", Events.Last().Other, 2);
	BS_NEAR("plus long la fois d'après", BSReviveRules::DurationSeconds(Cfg.Revive, 1), 4.5, 1e-5);
	BS_NEAR("6 s au plus", BSReviveRules::DurationSeconds(Cfg.Revive, 9), 6.0, 1e-5);

	S.NoteHeroDied(1, FVector2D(0.0, 0.0));
	S.NoteHeroDied(2, FVector2D(9.0, 0.0));
	FBSMatchHero Gone = MatchTestHero(3, true);
	Gone.bConnected = false;
	S.Tick({MatchTestHero(1, false), MatchTestHero(2, false), Gone});
	BS_TRUE("équipe à terre, joueur coupé ignoré", S.GetReason() == TEXT("team_wiped"));
	BS_PASS;
}

// --- Événements -------------------------------------------------------------------------------------------------------

BS_TEST(FBSMatchEventsConfigTest, "BestSlayer.Match.Events.Config")
{
	FBSFlatJson Json;
	BSMatchTestData::Load(TEXT("events.json"), Json);
	TArray<FString> Errors;
	FBSEventsConfig Cfg;
	BS_TRUE("events.json complet", Cfg.Load(Json, Errors));
	BS_EQ("aucune erreur", Errors.Num(), 0);
	BS_EQ("six événements", Cfg.Events.Num(), 6);
	BS_TRUE("triés", Cfg.Events[0].Id == TEXT("anomalie_apesanteur"));
	const FBSEventDef* M = Cfg.Find(TEXT("marchand_louche"));
	BS_TRUE("marchand trouvé", M != nullptr);
	BS_EQ("trois malédictions", M->Curses.Num(), 3);
	BS_EQ("six boniments", M->Pitches.Num(), 6);
	BS_TRUE("fenêtre après la vague 3", BSEventRules::IsWindow(3, Cfg, TEXT("complete")));
	BS_FALSE("pas après la vague 4", BSEventRules::IsWindow(4, Cfg, TEXT("complete")));
	BS_FALSE("pas en débordement", BSEventRules::IsWindow(3, Cfg, TEXT("debordement")));
	BS_PASS;
}

BS_TEST(FBSMatchEventsConvoyModelTest, "BestSlayer.Match.Events.ConvoyModel")
{
	// Arrange / Act : events.json du jeu
	const FBSEventsConfig Cfg = MatchTestEvents();
	// Assert : l'épave modélisée du convoi est lue (repère ABSMatchMarker), les autres événements n'en ont pas
	const FBSEventDef* Convoy = Cfg.Find(TEXT("convoi_ecrase"));
	const FBSEventDef* Altar = Cfg.Find(TEXT("autel_pacte"));
	BS_TRUE("convoi et autel lus", Convoy && Altar);
	if (!Convoy || !Altar) { BS_PASS; }
	BS_TRUE("épave du convoi", Convoy->Model == TEXT("res://assets/models/props/prp_convoi_epave.glb"));
	BS_TRUE("autel sans modèle", Altar->Model.IsEmpty());
	BS_PASS;
}

namespace
{
	/** Distance (cm) du centre du repère au premier point libre pour un héros, en approchant par l'avant (+X). */
	float MatchFirstFreeFront(const TArray<FBSMarkerBlock>& Blocks, float HeroRadiusCm)
	{
		for (float D = 0.f; D <= 400.f; D += 2.f)
		{
			bool bFree = true;
			for (const FBSMarkerBlock& B : Blocks)
			{
				// cercle du héros contre le rectangle de la boîte, vus d'en haut
				const float Dx = FMath::Max(FMath::Abs(D - B.Center.X) - B.Extent.X, 0.f);
				const float Dy = FMath::Max(FMath::Abs(0.f - B.Center.Y) - B.Extent.Y, 0.f);
				bFree &= Dx * Dx + Dy * Dy >= HeroRadiusCm * HeroRadiusCm;
			}
			if (bFree)
			{
				return D;
			}
		}
		return 1.e6f;
	}
}

BS_TEST(FBSMatchModelBlocksTest, "BestSlayer.Match.Events.ModelBlocks")
{
	// Arrange : capsule de héros un peu large (42 cm) ; portées d'interaction du jeu
	using BSMatchBlocks::EModel;
	const float Hero = 42.f;
	const float Poi = static_cast<float>(FBSMatchRun::PoiRadius) * 100.f;
	const float Chest = static_cast<float>(FBSMatchRun::ChestRadius) * 100.f;
	// Act + Assert : chaque modèle a des boîtes, posées au sol, et l'interaction reste à portée par l'avant
	BS_EQ("aucune boîte sans modèle", BSMatchBlocks::Of(EModel::None).Num(), 0);
	for (const EModel M : {EModel::Altar, EModel::Merchant, EModel::Chest, EModel::Convoy})
	{
		const TArray<FBSMarkerBlock> Blocks = BSMatchBlocks::Of(M);
		BS_TRUE("le modèle arrête le héros", Blocks.Num() > 0);
		for (const FBSMarkerBlock& B : Blocks)
		{
			BS_TRUE("boîte posée au sol", FMath::Abs(B.Center.Z - B.Extent.Z) < 1.f);
			BS_TRUE("boîte non vide", B.Extent.X > 0.f && B.Extent.Y > 0.f && B.Extent.Z > 0.f);
		}
		const float Reach = M == EModel::Chest ? Chest : Poi;
		BS_TRUE("interaction à portée par l'avant", MatchFirstFreeFront(Blocks, Hero) < Reach - 10.f);
	}
	BS_PASS;
}

BS_TEST(FBSMatchEventsUnrealModelsTest, "BestSlayer.Match.Events.UnrealModels")
{
	// Arrange : events.json du jeu et une table match_models.json (autel, marchand, coffre, plus deux clés à ignorer)
	const FBSEventsConfig Cfg = MatchTestEvents();
	FBSFlatJson Json;
	Json.AddText(TEXT("events.autel_pacte"), TEXT("res://assets/models/props/prp_autel_pacte.glb"));
	Json.AddText(TEXT("events.marchand_louche"), TEXT("res://assets/models/props/prp_marchand_louche.glb"));
	Json.AddText(TEXT("events.convoi_ecrase"), TEXT("res://autre.glb"));
	Json.AddText(TEXT("gate"), TEXT("res://assets/models/props/prp_porte_vague.glb"));
	Json.AddText(TEXT("breach_chest"), TEXT("res://assets/models/props/prp_coffre_faille.glb"));
	Json.AddNumber(TEXT("events.faille_instable"), 1.f);
	Json.AddText(TEXT("events.anomalie_rage.sub"), TEXT("res://x.glb"));
	// Act
	const FBSMatchModels Models = FBSMatchModels::Read(Json);
	const FBSEventDef* Altar = Cfg.Find(TEXT("autel_pacte"));
	const FBSEventDef* Convoy = Cfg.Find(TEXT("convoi_ecrase"));
	const FBSEventDef* Rage = Cfg.Find(TEXT("anomalie_rage"));
	BS_TRUE("événements lus", Altar && Convoy && Rage);
	if (!Altar || !Convoy || !Rage) { BS_PASS; }
	// Assert : l'autel prend le modèle d'Unreal, le convoi garde celui de events.json, le reste n'a rien
	BS_TRUE("autel", Models.ForEvent(*Altar) == TEXT("res://assets/models/props/prp_autel_pacte.glb"));
	BS_TRUE("convoi : events.json d'abord", Models.ForEvent(*Convoy) == TEXT("res://assets/models/props/prp_convoi_epave.glb"));
	BS_TRUE("anomalie sans modèle", Models.ForEvent(*Rage).IsEmpty());
	BS_TRUE("porte", Models.Gate == TEXT("res://assets/models/props/prp_porte_vague.glb"));
	BS_TRUE("coffre", Models.BreachChest == TEXT("res://assets/models/props/prp_coffre_faille.glb"));
	BS_EQ("clés numériques et imbriquées ignorées", Models.Events.Num(), 3);
	BS_TRUE("table vide : formes simples", FBSMatchModels::Read(FBSFlatJson()).BreachChest.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMatchEventsFormulaTest, "BestSlayer.Match.Events.Formulas")
{
	const FBSEventsConfig Cfg = MatchTestEvents();
	const FBSEventDef& Altar = *Cfg.Find(TEXT("autel_pacte"));
	BS_NEAR("pacte 1", BSEventRules::PactCost(0, Altar), 0.1, 1e-5);
	BS_NEAR("pacte 2", BSEventRules::PactCost(1, Altar), 0.2, 1e-5);
	BS_NEAR("pacte 5 plafonné", BSEventRules::PactCost(4, Altar), 0.3, 1e-5);
	BS_FALSE("plancher", BSEventRules::PactAllowed(60.f, 100.f, 0.2f, Altar));
	BS_TRUE("plancher atteint pile", BSEventRules::PactAllowed(100.f, 100.f, 0.5f, Altar));
	const FBSEventDef& Convoy = *Cfg.Find(TEXT("convoi_ecrase"));
	BS_EQ("or, vague 3", BSEventRules::ConvoyLootGold(3, Convoy), 32);
	BS_EQ("escorte double", BSEventRules::ConvoyEscortGold(3, Convoy), 64);
	BS_EQ("embuscade, vague 3", BSEventRules::ConvoyAmbushCount(3, Convoy), 3);
	BS_EQ("embuscade plafonnée", BSEventRules::ConvoyAmbushCount(18, Convoy), 6);
	const FBSEventDef& Breach = *Cfg.Find(TEXT("faille_instable"));
	BS_EQ("coffres, vague 10", BSEventRules::BreachChestCount(10, Breach), 5);
	BS_EQ("coffres plafonnés", BSEventRules::BreachChestCount(90, Breach), 8);
	for (uint64 Seed = 1; Seed <= 60; ++Seed)
	{
		FBSGameRng Rng(Seed);
		const FBSEventDef* Coop = BSEventRules::Draw(Cfg, 18, false, Rng);
		BS_FALSE("solo_only absent en coop", Coop->bSoloOnly);
		const FBSEventDef* Early = BSEventRules::Draw(Cfg, 3, true, Rng);
		BS_TRUE("débloqué", Early->MinWave <= 3);
	}
	BS_PASS;
}

BS_TEST(FBSMatchPactTest, "BestSlayer.Match.Events.Pact")
{
	FMatchTestEventRig T;
	BS_TRUE("posé", T.Events.StartEvent(TEXT("autel_pacte"), 3, T.Heroes));
	const double R = T.Events.PoiPos().Size();
	BS_TRUE("dans l'anneau", R >= 5.0 && R <= 12.0);
	BS_TRUE("invite", BSLangue::Show(T.Events.Prompt(T.Heroes[0])).Contains(TEXT("10 %")));
	BS_TRUE("le pacte attend une touche", T.Events.PromptActs(T.Heroes[0]));
	BS_TRUE("mort refusé", T.Events.Interact(MatchTestEventHero(1, 0.0, 0.0, false)) == TEXT("dead"));
	BS_TRUE("pacte 1", T.Events.Interact(T.Heroes[0]).IsEmpty());
	BS_TRUE("pacte 2", T.Events.Interact(T.Heroes[0]).IsEmpty());
	BS_NEAR("PV max 100 → 72", T.Ports.Max, 72.0, 1e-3);
	BS_TRUE("pacte 3 au plancher", T.Events.Interact(T.Heroes[0]).IsEmpty());
	BS_FALSE("au plancher : l'invite informe seulement", T.Events.PromptActs(T.Heroes[0]));
	BS_TRUE("pacte 4 refusé", T.Events.Interact(T.Heroes[0]) == TEXT("floor"));
	BS_EQ("offres épiques", T.Ports.Offers.Num(), 3);
	BS_TRUE("source par pacte", T.Ports.Sources[1] == TEXT("event:autel_pacte:1"));
	BS_TRUE("l'autel reste", T.Events.IsActive());
	T.Events.Tick(61.f, T.Heroes);
	BS_TRUE("expire", !T.Events.IsActive() && T.LastWhy() == TEXT("expired"));
	BS_PASS;
}

BS_TEST(FBSMatchMerchantTest, "BestSlayer.Match.Events.Merchant")
{
	FMatchTestEventRig T;
	T.Events.StartEvent(TEXT("marchand_louche"), 3, T.Heroes);
	const FBSMerchantStall* Stall = T.Events.StallOf(1);
	BS_TRUE("étal", Stall != nullptr && Stall->Entries.Num() == 3);
	const int32 Price = Stall->Entries[0].Price;
	BS_TRUE("remise", Stall->Entries[0].Discount >= 0.3 && Stall->Entries[0].Discount < 0.6 && Price > 0);
	BS_TRUE("sans or", T.Events.Buy(T.Heroes[0], 0) == TEXT("Pas assez d'or"));
	T.Ports.Gold = Price;
	T.Ports.bFull = true;
	BS_TRUE("objet au maximum : refusé", T.Events.Buy(T.Heroes[0], 0) == TEXT("Tu en portes déjà le maximum"));
	BS_EQ("et l'or reste", T.Ports.Gold, Price);
	T.Ports.bFull = false;
	BS_TRUE("acheté", T.Events.Buy(T.Heroes[0], 0).IsEmpty());
	BS_EQ("payé", T.Ports.Gold, 0);
	BS_TRUE("reçu", T.Ports.Given.Contains(TEXT("objet_0")));
	BS_TRUE("une seule fois", T.Events.Buy(T.Heroes[0], 0) == TEXT("Déjà vendu"));
	BS_TRUE("indice inconnu", T.Events.Buy(T.Heroes[0], 9) == TEXT("Objet introuvable"));
	T.Events.Clear(TEXT("boss"));
	BS_TRUE("parti", T.Events.Buy(T.Heroes[0], 1) == TEXT("Le marchand est parti"));

	FMatchTestEventRig Coop(false);
	Coop.Heroes.Add(MatchTestEventHero(2, -20.0, 0.0));
	Coop.Events.StartEvent(TEXT("marchand_louche"), 3, Coop.Heroes);
	BS_TRUE("un étal par joueur", Coop.Events.StallOf(1) && Coop.Events.StallOf(2));

	// Une malédiction s'ajoute aux stats de l'objet et se lit avant l'achat
	const FBSEventsConfig Cfg = MatchTestEvents();
	FBSEventDef Cursed = *Cfg.Find(TEXT("marchand_louche"));
	Cursed.CurseChance = 1.0;
	FBSItemDef Item;
	Item.Rarity = TEXT("rare");
	FBSGameRng Rng(3);
	const TArray<FBSMerchantEntry> Stock = BSEventRules::MerchantStock({Item}, Cursed, Rng);
	BS_TRUE("malédiction affichée", !Stock[0].Curse.IsEmpty());
	BS_EQ("stat de malédiction", Stock[0].Item.Stats.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSMatchConvoyTest, "BestSlayer.Match.Events.Convoy")
{
	FMatchTestEventRig T;
	T.Events.StartEvent(TEXT("convoi_ecrase"), 6, T.Heroes);
	BS_NEAR("trajet de 14 m", (T.Events.ConvoyTarget() - T.Events.PoiPos()).Size(), 14.0, 1e-3);
	const FVector2D Start = T.Events.PoiPos();
	T.Events.Tick(1.f, T.Heroes);
	BS_NEAR("seul, il n'avance pas", (T.Events.PoiPos() - Start).Size(), 0.0, 1e-9);
	for (int32 i = 0; i < 28 * 60 + 2 && T.Events.IsActive(); ++i)
	{
		T.Heroes[0].Pos = T.Events.PoiPos();
		T.Events.Tick(1.f / 60.f, T.Heroes);
	}
	BS_TRUE("escorté", T.LastWhy() == TEXT("escorted"));
	BS_EQ("or double", T.Ports.Gold, 88);
	BS_EQ("offre", T.Ports.Offers.Num(), 1);
	BS_TRUE("épique ou mieux", T.Ports.Offers.Num() == 1 && T.Ports.Offers[0] == TEXT("epique"));

	FMatchTestEventRig Loot;
	Loot.Events.StartEvent(TEXT("convoi_ecrase"), 6, Loot.Heroes);
	BS_TRUE("pillé", Loot.Events.Interact(Loot.Heroes[0]).IsEmpty());
	BS_EQ("or simple", Loot.Ports.Gold, 44);
	BS_EQ("embuscade", Loot.Ports.Ambushed, 4);
	BS_FALSE("disparu", Loot.Events.IsActive());
	BS_PASS;
}

BS_TEST(FBSMatchBreachTest, "BestSlayer.Match.Events.Breach")
{
	FMatchTestEventRig T;
	T.Events.StartEvent(TEXT("faille_instable"), 10, T.Heroes);
	BS_EQ("aucun coffre avant l'ouverture", T.Events.Chests().Num(), 0);
	BS_TRUE("ouverte", T.Events.Interact(T.Heroes[0]).IsEmpty());
	BS_FALSE("coffres : l'invite informe seulement", T.Events.PromptActs(T.Heroes[0]));
	BS_TRUE("une seule fois", T.Events.Interact(T.Heroes[0]) == TEXT("already_open"));
	BS_EQ("cinq coffres", T.Events.Chests().Num(), 5);
	BS_EQ("danger de la vague 10", T.Ports.DangerWave, 10);
	BS_EQ("ennemis sortis", T.Ports.Ambushed, 2);
	BS_NEAR("25 s", T.Events.TimeLeft(), 25.0, 1e-4);
	for (const FBSBreachChest& C : T.Events.Chests())
	{
		const double R = (C.Pos - T.Events.PoiPos()).Size();
		BS_TRUE("coffre dans l'anneau", R >= 2.99 && R <= 7.01);
	}
	while (!T.Events.Chests().IsEmpty())
	{
		const int32 Id = T.Events.Chests()[0].Id;
		BS_EQ("gain", BSResources::Get(T.Events.OpenChest(Id, T.Heroes[0]), TEXT("gold")), 7);
		BS_EQ("déjà pris", T.Events.OpenChest(Id, T.Heroes[0]).Num(), 0);
	}
	BS_EQ("or total", T.Ports.Gold, 35);
	BS_TRUE("vidée", T.LastWhy() == TEXT("emptied"));
	T.Events.StartEvent(TEXT("faille_instable"), 6, T.Heroes);
	T.Events.Interact(T.Heroes[0]);
	T.Events.Tick(25.1f, T.Heroes);
	BS_TRUE("refermée", T.LastWhy() == TEXT("closed"));
	BS_FALSE("la suivante repart fermée", T.Events.IsBreachOpen());
	BS_PASS;
}

BS_TEST(FBSMatchAnomalyTest, "BestSlayer.Match.Events.AnomalyAndWindow")
{
	FMatchTestEventRig T;
	T.Events.StartEvent(TEXT("anomalie_rage"), 6, T.Heroes);
	BS_FALSE("sans point d'intérêt", T.Events.HasPoi());
	BS_EQ("deux modificateurs", T.Ports.Sources.Num(), 2);
	T.Events.Clear(TEXT("boss"));
	BS_TRUE("retirés par leur source", T.Ports.Removed.Num() == 1 && T.Ports.Removed[0] == TEXT("event:anomalie_rage"));

	FMatchTestEventRig W;
	BS_TRUE("rien avant un boss", W.Events.OnWaveCleared(3, true, W.Heroes).IsEmpty());
	BS_TRUE("rien hors fenêtre", W.Events.OnWaveCleared(4, false, W.Heroes).IsEmpty());
	const FString First = W.Events.OnWaveCleared(3, false, W.Heroes);
	BS_FALSE("un événement", First.IsEmpty());
	BS_TRUE("un seul à la fois", W.Events.OnWaveCleared(6, false, W.Heroes).IsEmpty());
	FMatchTestEventRig Same;
	BS_TRUE("même graine, même événement, même place", Same.Events.OnWaveCleared(3, false, Same.Heroes) == First
		&& (Same.Events.PoiPos() - W.Events.PoiPos()).Size() < 1e-9);
	BS_PASS;
}

BS_TEST(FBSMatchPactRestoreTest, "BestSlayer.Match.Events.PactRestore")
{
	FMatchTestEventRig T;
	T.Events.StartEvent(TEXT("autel_pacte"), 3, T.Heroes);
	T.Events.Interact(T.Heroes[0]);
	T.Events.Interact(T.Heroes[0]);
	FMatchTestEventRig Resumed;
	Resumed.Events.RestorePacts(T.Events.Pacts());
	BS_NEAR("mêmes PV max", Resumed.Ports.Max, T.Ports.Max, 1e-4);
	BS_EQ("même compte", Resumed.Events.PactsOf(1), 2);
	BS_PASS;
}

// --- La Faille --------------------------------------------------------------------------------------------------------

BS_TEST(FBSMatchRiftTest, "BestSlayer.Match.Rift")
{
	const FBSRiftConfig Cfg = MatchTestRift();
	BS_EQ("or", BSResources::Get(Cfg.Reward, TEXT("gold")), 40);
	BS_EQ("poussière", BSResources::Get(Cfg.Reward, TEXT("rift_dust")), 1);
	FBSRiftCounters None;
	BS_FALSE("pas à la vague 1", BSRiftRules::Eligible(Cfg, TEXT("complete"), 1, false, false, None));
	BS_FALSE("pas avant un boss", BSRiftRules::Eligible(Cfg, TEXT("complete"), 3, true, false, None));
	BS_FALSE("pas avec un événement", BSRiftRules::Eligible(Cfg, TEXT("complete"), 3, false, true, None));
	for (uint64 Seed = 1; Seed <= 30; ++Seed)
	{
		FBSGameRng Rng(Seed);
		FBSRiftCounters State;
		int32 Last = -10;
		int32 Dry = 0;
		for (int32 W = 2; W <= 19; ++W)
		{
			const bool bCan = BSRiftRules::Eligible(Cfg, TEXT("complete"), W, false, false, State);
			const bool bOpen = BSRiftRules::ShouldOpen(Cfg, TEXT("complete"), W, false, false, State, Rng);
			Dry = bOpen ? 0 : Dry + (bCan ? 1 : 0);
			BS_TRUE("garantie après 3 pauses", Dry <= 3);
			BS_TRUE("jamais deux de suite", !bOpen || W - Last > 1);
			Last = bOpen ? W : Last;
		}
		BS_TRUE("5 au plus", State.Opened <= 5);
	}

	FBSRngStreams Rng;
	Rng.BeginMatch(5);
	FMatchTestPorts Ports;
	FBSRiftDirector Rift;
	Rift.Setup(Cfg, MatchTestEvents().Placement, TEXT("complete"), &Rng, &Ports);
	FBSRiftCounters Pity;
	Pity.Dry = 3;
	Rift.RestoreCounters(Pity);
	const TArray<FBSEventHero> Heroes = {MatchTestEventHero(1, 20.0, 20.0), MatchTestEventHero(2, 0.0, 20.0, false)};
	BS_TRUE("portail garanti", Rift.OnBreakStarted(4, false, false, Heroes));
	BS_NEAR("pause de 12 s", Rift.BreakTime(8.f), 12.0, 1e-4);
	BS_TRUE("mort refusé", Rift.Interact(Heroes[1]) == TEXT("dead"));
	BS_TRUE("accepté", Rift.Interact(Heroes[0]).IsEmpty());
	BS_NEAR("décision prise : pause normale", Rift.BreakTime(8.f), 8.0, 1e-4);
	BS_TRUE("déjà pris", Rift.Interact(Heroes[0]) == TEXT("no_portal"));
	BS_TRUE("vague de Faille", Rift.OnWaveStarting());
	BS_EQ("seul le vivant est payé", Rift.OnWaveCleared(Heroes), 1);
	BS_EQ("40 or", Ports.Gold, 40);
	BS_TRUE("offre rare", Ports.Offers.Num() == 1 && Ports.Offers[0] == TEXT("rare"));
	BS_FALSE("ignorée : vague normale", Rift.OnWaveStarting());
	BS_PASS;
}

// --- Comparaison au vrai jeu ------------------------------------------------------------------------------------------

/** Sorties de Godot 4.7.2 (event_rules.gd, rift_rules.gd, boss_rules.gd, rng.gd) : même graine, mêmes tirages. */
BS_TEST(FBSMatchGoldenTest, "BestSlayer.Match.GodotParity")
{
	struct FStock { int32 Price; double Discount; const TCHAR* Curse; const TCHAR* Pitch; };
	struct FGolden { uint64 Seed; const TCHAR* Draws[6]; FStock Stock[3]; int32 Rift[19]; const TCHAR* Mid; double RingX; double RingZ; };
	const FGolden Goldens[] = {
		{1, {TEXT("convoi_ecrase"), TEXT("marchand_louche"), TEXT("anomalie_apesanteur"), TEXT("autel_pacte"), TEXT("convoi_ecrase"), TEXT("anomalie_rage")},
			{{29, 0.424195031, TEXT(""), TEXT("Il appartenait à ma grand-mère. Elle va très bien.")},
				{70, 0.361656054, TEXT(""), TEXT("Il appartenait à ma grand-mère. Elle va très bien.")},
				{80, 0.501358832, TEXT(""), TEXT("Tombé d'un convoi. Personne n'a rien vu.")}},
			{0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0}, TEXT("contremaitre"), 1.985682059, 4.856740870},
		{42, {TEXT("marchand_louche"), TEXT("convoi_ecrase"), TEXT("autel_pacte"), TEXT("anomalie_rage"), TEXT("anomalie_apesanteur"), TEXT("convoi_ecrase")},
			{{28, 0.443824270, TEXT(""), TEXT("À ce prix-là, c'est moi qui perds de l'argent.")},
				{64, 0.419508702, TEXT("Vitesse de déplacement −10 %"), TEXT("Il appartenait à ma grand-mère. Elle va très bien.")},
				{100, 0.376960758, TEXT(""), TEXT("Le précédent propriétaire n'a jamais réclamé.")}},
			{0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}, TEXT("mere_crachat"), 1.913216474, 2.865207336},
		{20261222, {TEXT("anomalie_apesanteur"), TEXT("autel_pacte"), TEXT("anomalie_apesanteur"), TEXT("anomalie_apesanteur"), TEXT("autel_pacte"), TEXT("autel_pacte")},
			{{32, 0.367972318, TEXT("Vitesse de déplacement −10 %"), TEXT("Il appartenait à ma grand-mère. Elle va très bien.")},
				{70, 0.360903512, TEXT("−20 PV max"), TEXT("Le précédent propriétaire n'a jamais réclamé.")},
				{80, 0.498092847, TEXT(""), TEXT("Garanti sans malédiction. Enfin, presque.")}},
			{0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0}, TEXT("mere_crachat"), 1.030934211, 1.920010656},
	};
	const FBSEventsConfig Cfg = MatchTestEvents();
	const FBSRiftConfig Rift = MatchTestRift();
	const TCHAR* Rarities[] = {TEXT("rare"), TEXT("epique"), TEXT("legendaire")};
	FMatchTestPorts Ports;
	for (const FGolden& G : Goldens)
	{
		FBSRngStreams Rng;
		Rng.BeginMatch(G.Seed);
		FBSGameRng& Events = *Rng.Stream(TEXT("events"));
		for (int32 i = 0; i < 6; ++i)
		{
			BS_TRUE("événement tiré", BSEventRules::Draw(Cfg, 3 + 3 * i, true, Events)->Id == G.Draws[i]);
		}
		TArray<FBSItemDef> Items;
		for (const TCHAR* Rarity : Rarities)
		{
			FBSItemDef Item;
			Item.Rarity = Rarity;
			Items.Add(Item);
		}
		const TArray<FBSMerchantEntry> Stock = BSEventRules::MerchantStock(Items, *Cfg.Find(TEXT("marchand_louche")), Events);
		for (int32 i = 0; i < 3; ++i)
		{
			BS_EQ("prix", Stock[i].Price, G.Stock[i].Price);
			BS_NEAR("remise", Stock[i].Discount, G.Stock[i].Discount, 1e-8);
			BS_TRUE("malédiction", Stock[i].Curse == G.Stock[i].Curse);
			BS_TRUE("boniment", Stock[i].Pitch == G.Stock[i].Pitch);
		}
		FBSRiftCounters State;
		for (int32 W = 1; W < 20; ++W)
		{
			BS_EQ("Faille", BSRiftRules::ShouldOpen(Rift, TEXT("complete"), W, W == 8 || W == 16, false, State, *Rng.Stream(TEXT("rift"))) ? 1 : 0, G.Rift[W - 1]);
		}
		BS_TRUE("boss", BSMatchRules::PickMidBoss({TEXT("contremaitre"), TEXT("mere_crachat")}, TArray<FString>(), *Rng.Stream(TEXT("boss"))) == G.Mid);
		const FVector2D P = BSEventRules::PlaceInRing(FVector2D(2.0, -1.0), 1, 4, 3.0, 7.0, 20, Ports, Events);
		BS_NEAR("X", P.X, G.RingX, 1e-6);
		BS_NEAR("Z", P.Y, G.RingZ, 1e-6);
	}
	BS_PASS;
}
