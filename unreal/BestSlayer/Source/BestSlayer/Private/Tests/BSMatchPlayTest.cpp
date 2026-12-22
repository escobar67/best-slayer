// Règles de la partie jouable (BestSlayer.Match.Play*) : noms en ligne de commande, report des stats, textes.

#include "BSTestMacros.h"

#include "Match/BSMatchPlay.h"

namespace
{
	FBSMatchStatMod MatchPlayMod(const TCHAR* Stat, float Value, const TCHAR* Source)
	{
		FBSMatchStatMod M;
		M.Stat = Stat;
		M.Value = Value;
		M.Source = Source;
		return M;
	}
}

BS_TEST(FBSMatchPlayNamesTest, "BestSlayer.Match.PlayNames")
{
	BS_TRUE("Sévère", BSMatchPlay::HeroIdOf(TEXT("SEVERE")) == FString(TEXT("severe")));
	BS_TRUE("Demain-9", BSMatchPlay::HeroIdOf(TEXT("Demain-9")) == FString(TEXT("demain_9")));
	BS_TRUE("identifiant du jeu", BSMatchPlay::HeroIdOf(TEXT("demain_9")) == FString(TEXT("demain_9")));
	BS_TRUE("Brèche", BSMatchPlay::HeroIdOf(TEXT("breche")) == FString(TEXT("breche")));
	BS_TRUE("héros inconnu", BSMatchPlay::HeroIdOf(TEXT("autre")).IsEmpty());
	BS_TRUE("Crapaud", BSMatchPlay::BossIdOf(TEXT("Crapaud")) == FString(TEXT("mere_crachat")));
	BS_TRUE("Recycleur", BSMatchPlay::BossIdOf(TEXT("grand_recycleur")) == FString(TEXT("grand_recycleur")));
	BS_TRUE("boss inconnu", BSMatchPlay::BossIdOf(TEXT("")).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMatchPlayChoiceTest, "BestSlayer.Match.PlayChoice")
{
	const TArray<FString> All = BSMatchPlay::Heroes();
	BS_EQ("quatre héros", All.Num(), 4);
	BS_TRUE("boucle après le dernier", BSMatchPlay::Cycle(All, All[3], 1) == All[0]);
	BS_TRUE("boucle avant le premier", BSMatchPlay::Cycle(All, All[0], -1) == All[3]);
	BS_TRUE("inconnu : le premier", BSMatchPlay::Cycle(All, TEXT("autre"), 1) == All[0]);
	for (const FString& Id : All)
	{
		BS_TRUE("héros accepté en ligne de commande", BSMatchPlay::HeroIdOf(Id) == Id);
		BS_FALSE("nom affichable", BSMatchPlay::HeroName(Id) == Id);
	}
	for (const FString& Id : BSMatchPlay::Bosses())
	{
		BS_TRUE("boss accepté en ligne de commande", BSMatchPlay::BossIdOf(Id) == Id);
		BS_FALSE("nom affichable", BSMatchPlay::BossLabel(Id) == Id);
	}
	BS_TRUE("refus traduit", BSMatchPlay::RefusalText(TEXT("already_open")) == FString(TEXT("Déjà ouverte")));
	BS_TRUE("phrase gardée", BSMatchPlay::RefusalText(TEXT("Déjà vendu")) == FString(TEXT("Déjà vendu")));
	BS_PASS;
}

BS_TEST(FBSMatchPlayStatsTest, "BestSlayer.Match.PlayStatPlan")
{
	TArray<FBSMatchStatMod> Before;
	Before.Add(MatchPlayMod(TEXT("max_health"), 10.f, TEXT("level")));
	Before.Add(MatchPlayMod(TEXT("damage"), 0.1f, TEXT("item:a")));

	BS_TRUE("rien à faire", BSMatchPlay::PlanStats(Before, Before).IsEmpty());

	// Un niveau de plus complète la source sans la retirer : les PV max ne baissent jamais au passage
	TArray<FBSMatchStatMod> Grown = Before;
	Grown.Add(MatchPlayMod(TEXT("max_health"), 10.f, TEXT("level")));
	const FBSMatchStatPlan Level = BSMatchPlay::PlanStats(Before, Grown);
	BS_EQ("aucune source retirée", Level.Remove.Num(), 0);
	BS_EQ("un seul ajout", Level.Add.Num(), 1);

	// Un objet remplacé : l'ancien part, le nouveau arrive, le niveau ne bouge pas
	TArray<FBSMatchStatMod> Swapped;
	Swapped.Add(Before[0]);
	Swapped.Add(MatchPlayMod(TEXT("damage"), 0.2f, TEXT("item:b")));
	const FBSMatchStatPlan Swap = BSMatchPlay::PlanStats(Before, Swapped);
	BS_EQ("une source retirée", Swap.Remove.Num(), 1);
	BS_TRUE("celle de l'ancien objet", Swap.Remove[0] == FString(TEXT("item:a")));
	BS_EQ("un ajout", Swap.Add.Num(), 1);

	// Une valeur qui change repose toute la source
	TArray<FBSMatchStatMod> Changed = Before;
	Changed[1].Value = 0.3f;
	const FBSMatchStatPlan Change = BSMatchPlay::PlanStats(Before, Changed);
	BS_EQ("source reposée", Change.Remove.Num(), 1);
	BS_EQ("avec sa nouvelle valeur", Change.Add.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSMatchPlayTextsTest, "BestSlayer.Match.PlayTexts")
{
	BS_EQ("XP d'une Élite tardive", BSMatchPlay::KillXp(2.0, 8, 1.5), 24);
	BS_EQ("jamais zéro", BSMatchPlay::KillXp(0.0, 1, 1.0), 1);
	BS_TRUE("temps", BSMatchPlay::ClockText(754.9) == FString(TEXT("12:34")));
	BS_TRUE("zéro devant", BSMatchPlay::ClockText(65.0) == FString(TEXT("1:05")));
	BS_TRUE("jamais négatif", BSMatchPlay::ClockText(-3.0) == FString(TEXT("0:00")));
	BS_TRUE("motif lisible", BSMatchPlay::ReasonText(TEXT("no_lives")) == FString(TEXT("Plus aucune vie")));
	BS_PASS;
}
