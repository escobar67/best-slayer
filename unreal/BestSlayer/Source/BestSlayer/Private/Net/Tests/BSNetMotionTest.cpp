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

BS_TEST(FBSNetShownBodyTest, "BestSlayer.Net.PulledBetweenTicks")
{
	// Même suite d'appels que FBSNetHeroDriver : montré, tiré par un boss, montré encore, puis le tick suivant
	FBSNetShownBody Spot;
	FVector Body(100.0, 0.0, 90.0);
	Spot.Reset(Body);
	double Wall = 1.0e9; // le décor arrête le héros à cette abscisse
	const auto Settle = [&Spot, &Body, &Wall]()
	{
		if (!Spot.bShown) { return; }
		const FVector Push = Spot.Push(Body);
		Body = Spot.Exact + Push;
		Body.X = FMath::Min(Body.X, Wall);
		Spot.Take(Body - Spot.Exact);
		Spot.bShown = false;
	};
	const auto Present = [&Spot, &Body, &Settle](double Alpha)
	{
		Settle();
		Spot.Exact = Body;
		Body = Spot.Between(Alpha);
		Spot.Show(Body);
	};
	const auto Walk = [&Spot, &Body, &Settle](double Dx)
	{
		Settle();
		Spot.Before = Body;
		Body.X += Dx;
		Spot.Exact = Body;
	};
	Walk(10.0);
	Present(0.25);
	BS_NEAR("montré entre les deux ticks", Body.X, 102.5, 1e-9);
	BS_NEAR("sa vraie place ne change pas", Spot.Place(Body).X, 110.0, 1e-9);
	Present(0.75);
	BS_NEAR("deux images sans tick : rien ne dérive", Spot.Place(Body).X, 110.0, 1e-9);

	Body.X += 7.0; // la chaîne le tire pendant l'image
	BS_NEAR("la traction compte tout de suite", Spot.Place(Body).X, 117.0, 1e-9);
	Present(0.9);
	Body.X += 7.0; // et encore à l'image suivante, sans tick entre les deux
	Walk(0.0);
	BS_NEAR("aucune traction perdue", Body.X, 124.0, 1e-9);
	Present(1.0);
	BS_NEAR("montré à sa place", Body.X, 124.0, 1e-9);

	Wall = 130.0;
	Body.X += 20.0;
	Walk(0.0);
	BS_NEAR("un mur arrête la traction", Body.X, 130.0, 1e-9);
	for (int32 I = 0; I < 1000; ++I) { Present(0.3); }
	BS_NEAR("mille images : aucune dérive", Spot.Place(Body).X, 130.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSNetMotionPack, "BestSlayer.Net.Motion.AllyPaceFitsOneNumber")
{
	int32 Index = -1;
	float Value = 0.f;
	for (int32 I = 0; I < 7; ++I)
	{
		for (const float Want : {0.35f, 1.f, 1.125f, 2.5f})
		{
			BS_TRUE("relu", BSNetMotion::Unpack(BSNetMotion::Pack(I, Want), 7, Index, Value));
			BS_EQ("numéro", Index, I);
			BS_NEAR("valeur", Value, Want, 0.0006f);
		}
	}
	BS_FALSE("numéro inconnu refusé", BSNetMotion::Unpack(BSNetMotion::Pack(7, 1.f), 7, Index, Value));
	BS_FALSE("zéro refusé", BSNetMotion::Unpack(0, 7, Index, Value));
	BS_FALSE("négatif refusé", BSNetMotion::Unpack(-100500, 7, Index, Value));
	BS_PASS;
}

#endif
