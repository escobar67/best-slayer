// Une transformation qui gagne un geste visible n'en devient pas plus forte : ce que le geste ajoute est payé par des valeurs
// retirées (points du GDD Objets F3 : 15 % de dégâts = 1 point). Le geste est mesuré au combat type, héros par héros. Au cloud seulement.

#include "../../Tests/BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSTunedJsonFixture.h"
#include "BSItemFightDouble.h"
#include "BSItemsTestData.h"

#include <cstdio>
#include <cstdlib>

namespace BSFormsValueUtil
{
	/** Points des valeurs d'une transformation (loot_items.json > budget.unit). */
	inline double StatPoints(const FBSTransformationDef& D, const FBSFlatJson& Loot)
	{
		double Sum = 0.0;
		for (const FBSItemStat& E : D.Stats)
		{
			const double Unit = Loot.NumberOr(FString(TEXT("budget.unit.")) + E.Key, 0.f);
			Sum += Unit != 0.0 ? static_cast<double>(E.Value) / Unit : 0.0;
		}
		return Sum;
	}
	/** Points d'un geste au moment où une transformation arrive (vague 8) : sa part du combo, moyenne devant 1, 3 et 6 ennemis. */
	inline double GesturePoints(const FString& Hero, const FString& Special, const FBSFlatJson& Kit, float Growth)
	{
		if (Special.IsEmpty()) { return 0.0; }
		double Share = 0.0;
		for (const int32 Foes : {1, 3, 6})
		{
			BSItemFightUtil::FPlan Plan;
			Plan.Foes = Foes;
			const BSItemFightUtil::FYield Y = BSItemFightUtil::Fight(Hero, Kit, Special, Plan);
			Share += Y.Effect / FMath::Max(Y.Combo, 0.1) / 3.0;
		}
		return Share * (1.0 + 7.0 * static_cast<double>(Growth)) / 0.15;
	}
}

BS_TEST(FBSFormsValue, "BestSlayer.Formes.ValeurConservee")
{
	using namespace BSFormsValueUtil;
	const auto& Old = BSItemsTestData::FShipped::Once(false);
	const auto& Now = BSItemsTestData::FShipped::Once(true);
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")})
	{
		FBSFlatJson Kit;
		for (const auto& E : BSTunedJsonFixture::Files().at("heroes/" + std::string(*FString(Hero)) + ".json"))
		{
			if (E.Text) { Kit.AddText(E.Key, E.Text); } else { Kit.AddNumber(E.Key, E.Number); }
		}
		for (const FBSTransformationDef* D : {Now.Data.Transformations.AwakeningDef(Hero), Now.Data.Transformations.FamilyDef(TEXT("canalisation"))})
		{
			const FBSTransformationDef* Was = D ? Old.Data.Transformations.Find(D->Id) : nullptr;
			BS_TRUE("la transformation existe avant et après", Was != nullptr);
			if (!Was) { continue; }
			const double Before = StatPoints(*Was, Old.Loot), Stats = StatPoints(*D, Now.Loot), Move = GesturePoints(Hero, D->Special, Kit, Now.Data.Effects.GestureGrowth);
			if (std::getenv("BS_FORMES")) { std::printf("%-10s %-20s avant %.2f, après %.2f + geste %.2f = %.2f\n", *FString(Hero), *D->Id, Before, Stats, Move, Stats + Move); }
			BS_TRUE("elle a un geste visible", !D->Special.IsEmpty() && Move > 0.3);
			BS_TRUE("elle n'est pas plus forte qu'avant", Stats + Move <= Before * 1.05);
			BS_TRUE("elle ne perd pas plus d'un quart", Stats + Move >= Before * 0.75);
		}
	}
	BS_PASS;
}

#endif
