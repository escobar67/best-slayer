// Tests du HUD de combat : barre de vie (F1, perte en deux temps), compteur de vague, bannière, cartes d'amélioration.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Hud; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh
// Valeurs attendues = celles de src/ui/combat_hud_model.gd et levelup_model.gd (réglages par défaut de hud.json).

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "UI/BSHudModels.h"
#include "UI/BSOfferModels.h"

namespace
{
	constexpr float HudTestFrame = 1.f / 60.f;

	FBSOfferCard Card(const TCHAR* Id, EBSRarity Rarity, std::initializer_list<const TCHAR*> Tokens)
	{
		FBSOfferCard C;
		C.Id = Id;
		C.Name = Id;
		C.Rarity = Rarity;
		for (const TCHAR* T : Tokens)
		{
			C.Tokens.Add(FString(T));
		}
		return C;
	}
}

// --- Vie ---------------------------------------------------------------------------------------------------------

BS_TEST(FBSHudHpBandTest, "BestSlayer.Hud.Health.BandsAndAlert")
{
	BS_TRUE("70 % = haute", BSHudMath::HpBand(0.7f, 0.3f, 0.6f) == EBSHpBand::High);
	BS_TRUE("60 % pile = mi-vie", BSHudMath::HpBand(0.6f, 0.3f, 0.6f) == EBSHpBand::Mid);
	BS_TRUE("30 % pile = basse", BSHudMath::HpBand(0.3f, 0.3f, 0.6f) == EBSHpBand::Low);
	BS_TRUE("Alerte à 30 %", BSHudMath::LowHealthAlert(0.3f, 0.3f));
	BS_FALSE("Pas d'alerte mort", BSHudMath::LowHealthAlert(0.f, 0.3f));
	BS_EQ("0,4 PV affiche 1", BSHudMath::HpShown(0.4f), 1);
	BS_EQ("54 PV affiche 54", BSHudMath::HpShown(54.f), 54);
	BS_EQ("Négatif affiche 0", BSHudMath::HpShown(-3.f), 0);
	BS_PASS;
}

BS_TEST(FBSHudTrailTest, "BestSlayer.Hud.Health.TrailHoldsThenFades")
{
	FBSHudTuning T;
	FBSHealthBarModel M;
	M.Configure(T);
	M.Update(100.f, 100.f, HudTestFrame);
	BS_FALSE("Pas de traînée à l'apparition", M.HasTrail());
	M.Update(60.f, 100.f, HudTestFrame);
	BS_NEAR("Vie à 60 %", M.Ratio(), 0.6, 1e-5);
	BS_NEAR("La traînée garde 100 %", M.TrailRatio(), 1.0, 1e-5);
	BS_NEAR("Éclat du coup plein", M.HitFlash(), 1.0 - HudTestFrame / (T.TrailHold + T.TrailFade), 1e-4);
	// Pendant la tenue (0,15 s) la traînée ne bouge pas
	for (int32 I = 0; I < 7; ++I) M.Update(60.f, 100.f, HudTestFrame);
	BS_NEAR("Tenue", M.TrailRatio(), 1.0, 1e-5);
	// Puis elle fond à vitesse écart / fondu : 0,4 en 0,4 s → rejoint la vie
	for (int32 I = 0; I < 13; ++I) M.Update(60.f, 100.f, HudTestFrame);  // ≈ 0,2 s de fonte : à mi-chemin
	BS_NEAR("Fond à vitesse écart / fondu", M.TrailRatio(), 0.8, 0.02);
	for (int32 I = 0; I < 14; ++I) M.Update(60.f, 100.f, HudTestFrame);
	BS_FALSE("Rejoint la vie", M.HasTrail());
	BS_PASS;
}

BS_TEST(FBSHudTrailStackTest, "BestSlayer.Hud.Health.SecondHitKeepsHighestTrail")
{
	FBSHealthBarModel M;
	M.Configure(FBSHudTuning());
	M.Update(100.f, 100.f, HudTestFrame);
	M.Update(80.f, 100.f, HudTestFrame);
	M.Update(50.f, 100.f, HudTestFrame);
	BS_NEAR("Deux coups : la traînée part du haut", M.TrailRatio(), 1.0, 1e-5);
	// Un soin fait briller la barre ; la traînée encore au-dessus finit de fondre au lieu de disparaître d'un coup
	M.Update(70.f, 100.f, HudTestFrame);
	BS_TRUE("Éclat de soin", M.HealFlash() > 0.9f);
	BS_TRUE("Traînée au-dessus du soin gardée", M.HasTrail());
	for (int32 I = 0; I < 60; ++I) M.Update(70.f, 100.f, HudTestFrame);
	BS_FALSE("Puis fondue", M.HasTrail());
	BS_PASS;
}

BS_TEST(FBSHudMaxChangeTest, "BestSlayer.Hud.Health.MaxChangeIsNotAHit")
{
	FBSHealthBarModel M;
	M.Configure(FBSHudTuning());
	M.Update(54.f, 100.f, HudTestFrame);
	M.Update(54.f, 120.f, HudTestFrame);  // carte « +20 PV max » : le ratio baisse mais aucun PV n'est perdu
	BS_FALSE("Pas de traînée", M.HasTrail());
	BS_NEAR("Pas d'éclat", M.HitFlash(), 0.0, 1e-6);
	BS_EQ("Aucun coup compté", M.HitSerial(), 0);
	BS_EQ("54 / 120", M.ShownMax(), 120);
	// Un coup reçu juste après se lit sur la nouvelle échelle
	M.Update(30.f, 120.f, HudTestFrame);
	BS_NEAR("Traînée à l'ancienne vie", M.TrailRatio(), 54.0 / 120.0, 1e-4);
	BS_EQ("Un coup", M.HitSerial(), 1);
	BS_NEAR("24 PV perdus", M.LastHitAmount(), 24.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSHudBurnTest, "BestSlayer.Hud.Health.SmallTicksDoNotFlicker")
{
	FBSHealthBarModel M;
	M.Configure(FBSHudTuning());
	M.Update(100.f, 100.f, HudTestFrame);
	// Brûlure : 0,05 PV par image (3 PV / s) : petites pertes additionnées, un éclat tous les 2 PV, pas à chaque image
	float Hp = 100.f;
	int32 Flashes = 0;
	int32 Last = 0;
	for (int32 I = 0; I < 120; ++I)
	{
		Hp -= 0.05f;
		M.Update(Hp, 100.f, HudTestFrame);
		if (M.HitSerial() != Last)
		{
			++Flashes;
			Last = M.HitSerial();
		}
	}
	BS_TRUE("2 s de brûlure : 2 à 3 éclats, pas 120", Flashes >= 2 && Flashes <= 3);
	BS_TRUE("La traînée suit sans rester bloquée en haut", M.TrailRatio() < 0.99f);
	BS_PASS;
}

BS_TEST(FBSHudLowPulseTest, "BestSlayer.Hud.Health.LowPulseStartsAtTrough")
{
	FBSHudTuning T;
	FBSHealthBarModel M;
	M.Configure(T);
	M.Update(100.f, 100.f, HudTestFrame);
	BS_NEAR("Pas de bord rouge à 100 %", M.LowPulse(), 0.0, 1e-6);
	M.Update(20.f, 100.f, HudTestFrame);
	BS_TRUE("Vie basse", M.IsLow());
	BS_NEAR("Bord rouge au creux en entrant", M.LowPulse(), T.PulseMin, 0.01);
	for (int32 I = 0; I < 26; ++I) M.Update(20.f, 100.f, HudTestFrame);  // ≈ demi-période 0,45 s
	BS_NEAR("Sommet à la demi-période", M.LowPulse(), T.PulseMax, 0.02);
	M.Update(0.f, 100.f, HudTestFrame);
	BS_NEAR("Mort : plus de bord", M.LowPulse(), 0.0, 1e-6);
	BS_TRUE("Mort", M.IsDead());
	BS_PASS;
}

BS_TEST(FBSHudCooldownTextTest, "BestSlayer.Hud.Abilities.CooldownSeconds")
{
	BS_EQ("3,2 s → 4", BSHudMath::CooldownSeconds(3.2f, 1.f), 4);
	BS_EQ("3 s pile → 3", BSHudMath::CooldownSeconds(3.f, 1.f), 3);
	BS_EQ("Sous le seuil : rien", BSHudMath::CooldownSeconds(0.8f, 1.f), -1);
	BS_NEAR("Flash fini", BSHudMath::FlashAlpha(0.31f, 0.3f), 0.0, 1e-6);
	BS_PASS;
}

// --- Vague -------------------------------------------------------------------------------------------------------

BS_TEST(FBSHudWaveLineTest, "BestSlayer.Hud.Wave.LineFollowsPhases")
{
	using K = EBSWaveLineKind;
	BS_TRUE("Préparation", FBSWaveHudModel::MakeLine(EBSHudPhase::Prep, 0, 3, 4.2f) == (FBSWaveLine{K::Prepare, 0, 3, 5}));
	BS_TRUE("Vague 2 / 3", FBSWaveHudModel::MakeLine(EBSHudPhase::Wave, 2, 3, -1.f) == (FBSWaveLine{K::Wave, 2, 3, -1}));
	BS_TRUE("Pause entre vagues", FBSWaveHudModel::MakeLine(EBSHudPhase::Break, 1, 3, 7.2f) == (FBSWaveLine{K::BreakNext, 1, 3, 8}));
	BS_TRUE("Pause avant le boss", FBSWaveHudModel::MakeLine(EBSHudPhase::Break, 3, 3, 2.f) == (FBSWaveLine{K::BreakFinal, 3, 3, 2}));
	BS_TRUE("Boss final", FBSWaveHudModel::MakeLine(EBSHudPhase::Boss, 3, 3, -1.f).Kind == K::Boss);
	BS_TRUE("Victoire : ligne cachée", FBSWaveHudModel::MakeLine(EBSHudPhase::Victory, 3, 3, -1.f).Kind == K::Hidden);
	BS_PASS;
}

BS_TEST(FBSHudWaveBannerTest, "BestSlayer.Hud.Wave.BannerOnEachWaveAndBoss")
{
	FBSHudTuning T;
	FBSWaveHudModel M;
	M.Configure(T);
	M.Update(EBSHudPhase::Prep, 0, 3, 3.f, HudTestFrame);
	BS_TRUE("Pas de bannière en préparation", M.Banner().Kind == EBSBannerKind::None);
	M.Update(EBSHudPhase::Wave, 1, 3, -1.f, HudTestFrame);
	BS_TRUE("VAGUE 1", M.Banner().Kind == EBSBannerKind::WaveStart && M.Banner().Wave == 1);
	BS_TRUE("Apparition avec grossissement", M.Banner().Scale > 1.f);
	BS_TRUE("La ligne brille au changement", M.LineFlash() > 0.9f);
	for (int32 I = 0; I < 30; ++I) M.Update(EBSHudPhase::Wave, 1, 3, -1.f, HudTestFrame);
	BS_NEAR("Pleine après le pop", M.Banner().Alpha, 1.0, 1e-4);
	BS_NEAR("Taille normale après le pop", M.Banner().Scale, 1.0, 1e-4);
	for (int32 I = 0; I < 120; ++I) M.Update(EBSHudPhase::Wave, 1, 3, -1.f, HudTestFrame);
	BS_TRUE("Disparue après 2 s", M.Banner().Kind == EBSBannerKind::None);
	M.Update(EBSHudPhase::Break, 1, 3, 8.f, HudTestFrame);
	M.Update(EBSHudPhase::Wave, 3, 3, -1.f, HudTestFrame);
	BS_TRUE("Dernière vague annoncée", M.Banner().Kind == EBSBannerKind::LastWave);
	M.Update(EBSHudPhase::Boss, 3, 3, -1.f, HudTestFrame);
	BS_TRUE("Boss annoncé", M.Banner().Kind == EBSBannerKind::BossIncoming);
	for (int32 I = 0; I < 150; ++I) M.Update(EBSHudPhase::Boss, 3, 3, -1.f, HudTestFrame);
	BS_TRUE("Bannière du boss : 3 s", M.Banner().Kind == EBSBannerKind::BossIncoming);
	M.Update(EBSHudPhase::Victory, 3, 3, -1.f, HudTestFrame);
	for (int32 I = 0; I < 600; ++I) M.Update(EBSHudPhase::Victory, 3, 3, -1.f, HudTestFrame);
	BS_TRUE("Victoire : la bannière reste", M.Banner().Kind == EBSBannerKind::Victory && M.Banner().Alpha > 0.99f);
	BS_PASS;
}

BS_TEST(FBSHudFadeTest, "BestSlayer.Hud.Wave.HudFadesUnderCards")
{
	FBSHudTuning T;
	FBSHudFadeModel F;
	F.Configure(T);
	for (int32 I = 0; I < 9; ++I) F.Update(true, HudTestFrame);   // 0,15 s
	BS_NEAR("Effacé en 0,15 s", F.Alpha(), 0.0, 1e-4);
	for (int32 I = 0; I < 15; ++I) F.Update(false, HudTestFrame);  // 0,25 s
	BS_NEAR("Revenu en 0,25 s", F.Alpha(), 1.0, 1e-4);
	BS_PASS;
}

// --- Cartes ------------------------------------------------------------------------------------------------------

BS_TEST(FBSOfferTagsTest, "BestSlayer.Hud.Offer.TagsFollowRules")
{
	const FBSOfferCard Crit = Card(TEXT("oeil"), EBSRarity::Rare, {TEXT("crit"), TEXT("chance"), TEXT("damage"), TEXT("mult")});
	const TArray<EBSCardTag> Tags = BSOfferMath::TagsFor(Crit);
	BS_EQ("Deux étiquettes", Tags.Num(), 2);
	BS_TRUE("Critique avant Attaque (ordre des règles)", Tags.Num() == 2 && Tags[0] == EBSCardTag::Crit && Tags[1] == EBSCardTag::Attack);
	const FBSOfferCard Many = Card(TEXT("tout"), EBSRarity::Epique,
		{TEXT("burn"), TEXT("shock"), TEXT("rift"), TEXT("skill"), TEXT("armor")});
	BS_EQ("Au plus 3", BSOfferMath::TagsFor(Many).Num(), 3);
	FBSOfferCard Kit = Card(TEXT("tranche"), EBSRarity::Epique, {TEXT("recall"), TEXT("cut")});
	Kit.bHeroAugment = true;
	Kit.KitPiece = TEXT("skill");
	const TArray<EBSCardTag> KitTags = BSOfferMath::TagsFor(Kit);
	BS_TRUE("Augment : sa pièce seule", KitTags.Num() == 1 && KitTags[0] == EBSCardTag::KitSkill);
	BS_TRUE("Rareté lue", BSOfferMath::RarityFromId(FString(TEXT("super_rare"))) == EBSRarity::SuperRare);
	BS_TRUE("Inconnue = commun", BSOfferMath::RarityFromId(FString(TEXT("??"))) == EBSRarity::Commun);
	BS_PASS;
}

BS_TEST(FBSOfferLockTest, "BestSlayer.Hud.Offer.LockAgainstMisclicks")
{
	// 0,5 s minimum ; puis 0,35 s de calme ; jamais plus de 1,5 s
	BS_FALSE("Fermé à 0,4 s", BSOfferMath::OfferUnlocked(0.4f, 10.f, 0.5f, 0.35f, 1.5f));
	BS_TRUE("Ouvert à 0,6 s sans clic", BSOfferMath::OfferUnlocked(0.6f, 10.f, 0.5f, 0.35f, 1.5f));
	BS_FALSE("Fermé si on mitraille", BSOfferMath::OfferUnlocked(1.0f, 0.1f, 0.5f, 0.35f, 1.5f));
	BS_TRUE("Ouvert à 1,5 s quoi qu'il arrive", BSOfferMath::OfferUnlocked(1.5f, 0.f, 0.5f, 0.35f, 1.5f));
	BS_PASS;
}

BS_TEST(FBSOfferLatchTest, "BestSlayer.Hud.Offer.UnlockIsLatched")
{
	FBSOfferQueue Q;
	Q.Configure(FBSHudTuning());
	Q.Enqueue(EBSOfferKind::Level, 2);
	Q.OpenNext();
	Q.Tick(0.4f);
	BS_NEAR("Sans cartes, pas de verrou qui avance", Q.LockProgress(), 0.0, 1e-6);
	TArray<FBSOfferCard> Cards;
	Cards.Add(Card(TEXT("a"), EBSRarity::Commun, {}));
	Cards.Add(Card(TEXT("b"), EBSRarity::Rare, {}));
	Q.SetCards(Cards);
	BS_NEAR("Le verrou compte depuis l'arrivée des cartes", Q.SinceOpen(), 0.0, 1e-6);
	BS_TRUE("Délai de secours : l'ouverture compte toujours", Q.SinceOpened() > 0.39f);
	Q.Tick(0.3f);
	BS_FALSE("Aucun appui : pas d'aide « arrête de cliquer »", Q.PressedWhileLocked());
	Q.NotePress();
	BS_TRUE("Appui pendant le verrou", Q.PressedWhileLocked());
	BS_TRUE("Jauge partielle", Q.LockProgress() > 0.f && Q.LockProgress() < 1.f);
	Q.Tick(0.4f);
	BS_TRUE("Ouvert après 0,35 s de calme", Q.IsUnlocked());
	Q.NotePress();
	Q.Tick(HudTestFrame);
	BS_TRUE("Un appui après l'ouverture ne referme pas", Q.IsUnlocked());
	BS_NEAR("Jauge pleine", Q.LockProgress(), 1.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSOfferRetitleTest, "BestSlayer.Hud.Offer.TitleFollowsTheCards")
{
	// Refus de l'hôte avec deux offres : la file a rouvert « boss » au-dessus des cartes de niveau (U108)
	FBSOfferQueue Q;
	Q.Configure(FBSHudTuning());
	Q.Retitle(EBSOfferKind::Boss, 0);
	BS_FALSE("rien d'ouvert, rien à nommer", Q.IsOpen());
	Q.Enqueue(EBSOfferKind::Level, 4);
	Q.Enqueue(EBSOfferKind::Boss);
	BS_TRUE("ouverte", Q.OpenNext() && Q.CurrentKind() == EBSOfferKind::Boss);
	Q.Retitle(EBSOfferKind::Level, 4);
	BS_TRUE("le titre dit les cartes montrées", Q.CurrentKind() == EBSOfferKind::Level && Q.CurrentLevel() == 4);
	BS_EQ("la file n'a pas bougé", Q.PendingCount(), 1);
	BS_EQ("ni le rang", Q.BatchIndex(), 1);
	BS_PASS;
}

BS_TEST(FBSOfferQueueTest, "BestSlayer.Hud.Offer.QueueSelectionAndChoice")
{
	FBSOfferQueue Q;
	Q.Configure(FBSHudTuning());
	Q.Enqueue(EBSOfferKind::Level, 2);
	Q.Enqueue(EBSOfferKind::Level, 3);
	Q.Enqueue(EBSOfferKind::Boss);
	BS_TRUE("Ouvre", Q.OpenNext());
	BS_TRUE("Le boss passe devant", Q.CurrentKind() == EBSOfferKind::Boss);
	BS_EQ("(1/3)", Q.BatchIndex(), 1);
	BS_EQ("Série de 3", Q.BatchTotal(), 3);
	TArray<FBSOfferCard> Cards;
	Cards.Add(Card(TEXT("a"), EBSRarity::Commun, {}));
	Cards.Add(Card(TEXT("b"), EBSRarity::Legendaire, {}));
	Cards.Add(Card(TEXT("c"), EBSRarity::Rare, {}));
	Q.SetCards(Cards);
	BS_TRUE("Meilleure rareté", BSOfferMath::BestRarity(Q.GetCards()) == EBSRarity::Legendaire);
	BS_EQ("Choix refusé pendant le verrou", Q.Choose(1), -1);
	BS_EQ("Gauche bornée", Q.MoveSelection(-1), 0);
	BS_EQ("Droite", Q.MoveSelection(+1), 1);
	BS_EQ("Droite bornée", (Q.MoveSelection(+1), Q.MoveSelection(+1)), 2);
	for (int32 I = 0; I < 40; ++I) Q.Tick(HudTestFrame);  // 0,67 s
	BS_TRUE("Déverrouillé", Q.IsUnlocked());
	BS_EQ("Choix accepté", Q.Choose(1), 1);
	BS_FALSE("Fermée après le choix", Q.IsOpen());
	BS_TRUE("Suivante", Q.OpenNext());
	BS_EQ("Niveau 2", Q.CurrentLevel(), 2);
	BS_EQ("(2/3)", Q.BatchIndex(), 2);
	Q.SetCards(Cards);
	Q.Tick(1.6f);
	Q.Choose(0);
	Q.OpenNext();
	Q.SetCards(Cards);
	Q.Tick(1.6f);
	Q.Choose(2);
	BS_EQ("Série finie : compteur remis à zéro", Q.BatchTotal(), 0);
	BS_NEAR("Durée moyenne des décisions", Q.AverageDecisionSeconds(), (40 * HudTestFrame + 1.6 + 1.6) / 3.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSOfferStickTest, "BestSlayer.Hud.Offer.StickStepsAndRepeats")
{
	FBSHudTuning T;
	FBSStickStepper S;
	BS_EQ("Geste à droite", S.Step(0.8f, HudTestFrame, T), 1);
	int32 Moves = 0;
	for (int32 I = 0; I < 23; ++I) Moves += S.Step(0.8f, HudTestFrame, T);  // 0,38 s : pas encore de répétition
	BS_EQ("Pas de répétition avant 0,4 s", Moves, 0);
	for (int32 I = 0; I < 2; ++I) Moves += S.Step(0.8f, HudTestFrame, T);
	BS_EQ("Répétition à 0,4 s", Moves, 1);
	BS_EQ("Relâché sous le réarmement", S.Step(0.1f, HudTestFrame, T), 0);
	BS_EQ("Nouveau geste à gauche", S.Step(-0.9f, HudTestFrame, T), -1);
	BS_PASS;
}


BS_TEST(FBSBossBarGuardTest, "BestSlayer.Hud.Boss.GuardVeilsThenFlashesOpen")
{
	FBSBossBarModel M;
	M.Configure(FBSHudTuning());
	M.Start({0.5f}, 0.f);
	M.SetGuard(true, 0.1f);
	M.Update(100.f, 100.f, 0.1f);
	BS_NEAR("voile à mi-fondu", M.Guard(), 0.5f, 1.0e-4f);
	M.Update(100.f, 100.f, 0.2f);
	BS_NEAR("fermée", M.Guard(), 1.f, 1.0e-4f);
	BS_TRUE("part des dégâts à la française", M.GuardLabel() == FString(TEXT("PROTÉGÉE · DÉGÂTS ×0,1")));
	M.SetGuard(false, 0.1f);
	M.Update(100.f, 100.f, 0.2f);
	BS_NEAR("voile levé", M.Guard(), 0.f, 1.0e-4f);
	BS_NEAR("éclat plein", M.OpenFlash(), 1.f, 1.0e-4f);
	BS_TRUE("dit de frapper", M.GuardLabel() == FString(TEXT("OUVERTE ! FRAPPE")));
	M.Update(100.f, 100.f, 1.f);
	BS_NEAR("éclat fini", M.OpenFlash(), 0.f, 1.0e-4f);
	BS_TRUE("plus de texte", M.GuardLabel().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSBossBarTest, "BestSlayer.Hud.Boss.BarFillsTrailsAndPhases")
{
	FBSHudTuning T;
	FBSBossBarModel M;
	M.Configure(T);
	TArray<float> Th;
	Th.Add(0.5f);
	Th.Add(1.0f);  // hors de ]0, 1[ : ignoré
	M.Start(Th, 2.0f);
	BS_EQ("Une marque", M.Anchors().Num(), 1);
	BS_NEAR("Vide à l'entrée", M.Shown(), 0.0, 1e-6);
	M.Update(1000.f, 1000.f, 0.9f);
	BS_TRUE("Se remplit", M.IsFilling() && M.Shown() > 0.5f && M.Shown() < 1.f);
	M.Update(1000.f, 1000.f, 1.0f);
	BS_NEAR("Pleine après 0,9 × 2 s", M.Shown(), 1.0, 1e-4);
	M.Update(700.f, 1000.f, HudTestFrame);
	BS_NEAR("Traînée tenue", M.TrailRatio(), 1.0, 1e-4);
	BS_TRUE("Éclat de coup", M.HitFlash() > 0.8f);
	for (int32 I = 0; I < 27; ++I) M.Update(700.f, 1000.f, HudTestFrame);  // 0,45 s de tenue
	for (int32 I = 0; I < 40; ++I) M.Update(700.f, 1000.f, HudTestFrame);  // 0,3 de barre à 0,55 / s ≈ 0,55 s
	BS_NEAR("Traînée descendue", M.TrailRatio(), 0.7, 0.01);
	BS_EQ("Phase I", M.Phase(), 1);
	M.Update(480.f, 1000.f, HudTestFrame);
	BS_EQ("Marque franchie : phase II", M.Phase(), 2);
	BS_TRUE("La marque éclate", M.MarkerBurst(0) > 0.9f);
	BS_TRUE("« II »", FString(FBSBossBarModel::Roman(2)) == FString(TEXT("II")));
	M.Update(200.f, 1000.f, HudTestFrame);
	BS_TRUE("Vie basse du boss sous 25 %", M.IsLow());
	BS_EQ("20 %", M.Percent(), 20);
	BS_PASS;
}

BS_TEST(FBSBossRevealTest, "BestSlayer.Hud.Boss.HiddenUntilRevealThenStaggerAndPhaseCard")
{
	FBSHudTuning T;
	FBSBossBarModel M;
	M.Configure(T);
	// Entrée imposée par la partie (2,5 s), barre cachée 55 % du temps puis remplie sur 0,9 × le reste
	M.Start(TArray<float>(), 2.5f, 2.5f * T.BossRevealShare);
	M.Update(1000.f, 1000.f, 1.0f);
	BS_FALSE("Cachée pendant la sortie du boss", M.IsRevealed());
	BS_NEAR("Vide tant qu'elle est cachée", M.Shown(), 0.0, 1e-6);
	M.Update(1000.f, 1000.f, 0.5f);
	BS_TRUE("Apparue et en remplissage", M.IsRevealed() && M.IsFilling());
	M.Update(1000.f, 1000.f, 1.2f);
	BS_FALSE("Pleine avant la fin de l'entrée", M.IsFilling());
	BS_NEAR("Pleine", M.Shown(), 1.0, 1e-4);

	M.SetStagger(30.f, 120.f);
	BS_NEAR("Déséquilibre au quart", M.StaggerRatio(), 0.25, 1e-4);
	M.SetStunned();
	M.SetStagger(120.f, 120.f);
	BS_TRUE("Étourdi : jauge pleine en blanc", M.IsStunned() && M.StaggerRatio() > 0.999f);
	M.SetStagger(60.f, 120.f);
	BS_NEAR("Elle se vide avec le temps qu'il reste", M.StaggerRatio(), 0.5, 1e-4);
	BS_TRUE("Reste étourdi tant que la jauge n'est pas vide", M.IsStunned());
	M.Update(990.f, 1000.f, 0.01f);
	BS_TRUE("Un petit coup ne fait pas briller le morceau perdu", M.HeavyFlash() <= 0.f);
	M.Update(940.f, 1000.f, 0.01f);
	BS_TRUE("L'exécution, si", M.HeavyFlash() > 0.9f);
	for (int32 I = 0; I < 54; ++I) { M.Update(940.f, 1000.f, 1.f / 60.f); }
	BS_TRUE("Et il attend d'être vu", M.TrailRatio() > 0.985f);
	M.SetStagger(0.f, 120.f);
	BS_FALSE("Fin de l'étourdissement à 0", M.IsStunned());

	FBSWaveHudModel W;
	W.Configure(T);
	W.Update(EBSHudPhase::Boss, 5, 5, -1.f, HudTestFrame);
	W.ShowBossPhase(2);
	BS_TRUE("Carte « PHASE II »", W.Banner().Kind == EBSBannerKind::BossPhase && W.Banner().Wave == 2);
	for (int32 I = 0; I < 140; ++I) W.Update(EBSHudPhase::Boss, 5, 5, -1.f, HudTestFrame);
	BS_TRUE("Partie après phase_card_seconds", W.Banner().Kind == EBSBannerKind::None);
	BS_PASS;
}

BS_TEST(FBSDangerPaletteTest, "BestSlayer.Hud.Colorblind.AdaptsDangerColorsOnly")
{
	const FBSDangerPalette P;
	const FBSRgb Red{224.f / 255.f, 51.f / 255.f, 31.f / 255.f};
	const FBSRgb Pro = P.Adapt(Red, EBSColorblindMode::Protanopia);
	BS_NEAR("Rouge danger → ambre (protanopie) R", Pro.R, 1.0, 1e-3);
	BS_NEAR("Rouge danger → ambre (protanopie) G", Pro.G, 176.0 / 255.0, 1e-3);
	const FBSRgb Same = P.Adapt(Red, EBSColorblindMode::None);
	BS_NEAR("Sans mode : inchangé", Same.G, Red.G, 1e-6);
	const FBSRgb Gold{1.f, 201.f / 255.f, 60.f / 255.f};
	BS_NEAR("L'or des récompenses ne change pas", P.Adapt(Gold, EBSColorblindMode::Deuteranopia).B, Gold.B, 1e-6);
	BS_EQ("Rôle du vert acide", P.RoleOf(FBSRgb{108.f / 255.f, 1.f, 79.f / 255.f}), 1);
	BS_PASS;
}

#endif
