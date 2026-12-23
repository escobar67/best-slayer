// Vitesse, dash, saut et recharges : l'invité doit bouger exactement comme son héros chez l'hôte.

#include "../../Tests/BSTestMacros.h"
#include "Hero/Common/BSHeroStats.h"
#include "Net/BSNetMotion.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetMotionTests
{
	const TCHAR* const Speed = TEXT("move_speed_mult");
	const TCHAR* const Haste = TEXT("skill_cooldown_mult");

	/** Bornes et sortes de stats.json. */
	void Define(FBSHeroStats& Stats)
	{
		FBSStatDef Def;
		Def.Name = FString(Speed);
		Def.Base = 1.f;
		Def.Min = 0.5f;
		Def.Max = 2.5f;
		Stats.Define(Def);
		FBSStatDef Skill;
		Skill.Name = FString(Haste);
		Skill.Base = 1.f;
		Skill.Kind = FString(TEXT("haste"));
		Stats.Define(Skill);
	}

	/** Ce que calcule l'invité : ses objets s'il les relit, puis le facteur reçu. */
	float Guest(const FBSHeroStats& Host, const TCHAR* Stat, bool bKitReadsItems)
	{
		FBSHeroStats Mine;
		Define(Mine);
		if (bKitReadsItems)
		{
			for (const FBSStatValue::FMod& M : Host.Find(FString(Stat))->Mods)
			{
				if (BSNetMotion::IsKitItem(M.Source)) { Mine.AddModifier(FString(Stat), M.Layer, M.Value, M.Source); }
			}
		}
		Mine.AddModifier(FString(Stat), EBSStatLayer::Mult, BSNetMotion::Share(Host, FString(Stat), bKitReadsItems), FString(TEXT("net_motion")));
		return Mine.Get(FString(Stat));
	}
}

BS_TEST(FBSNetMotionTest, "BestSlayer.Net.MotionShare")
{
	using namespace BSNetMotionTests;
	FBSHeroStats Host;
	Define(Host);
	BS_NEAR("rien de posé", BSNetMotion::Share(Host, FString(Speed), true), 1.f, 1.e-5f);
	BS_NEAR("stat inconnue", BSNetMotion::Share(Host, FString(TEXT("absente")), true), 1.f, 1.e-5f);

	Host.AddModifier(FString(Speed), EBSStatLayer::Add, 0.12f, FString(TEXT("item:bottes")));
	BS_NEAR("objets seuls : le kit les a déjà", BSNetMotion::Share(Host, FString(Speed), true), 1.f, 1.e-5f);
	BS_NEAR("les autres kits ne les lisent pas", BSNetMotion::Share(Host, FString(Speed), false), 1.12f, 1.e-5f);

	Host.AddModifier(FString(Speed), EBSStatLayer::Add, 0.2f, FString(TEXT("item:unique:cape")));
	Host.AddModifier(FString(Speed), EBSStatLayer::Mult, 1.15f, FString(TEXT("mutator:elan")));
	Host.AddModifier(FString(Haste), EBSStatLayer::Add, -0.3f, FString(TEXT("item:sablier")));
	Host.AddModifier(FString(Haste), EBSStatLayer::Add, -0.2f, FString(TEXT("event:benediction")));
	for (const bool bKit : { true, false })
	{
		BS_NEAR("vitesse de l'invité = vitesse de l'hôte", Guest(Host, Speed, bKit), Host.Get(FString(Speed)), 1.e-4f);
		BS_NEAR("recharge de l'invité = recharge de l'hôte", Guest(Host, Haste, bKit), Host.Get(FString(Haste)), 1.e-4f);
	}

	Host.AddModifier(FString(Speed), EBSStatLayer::Mult, 4.f, FString(TEXT("event:folie")));
	BS_NEAR("plafond respecté", Guest(Host, Speed, true), 2.5f, 1.e-4f);
	BS_PASS;
}

#endif
