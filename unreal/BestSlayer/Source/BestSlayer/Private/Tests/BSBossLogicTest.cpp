// Logique pure des boss : mêmes résultats que boss_rules.gd, boss_phases.gd, boss_attack_selector.gd, boss_stagger.gd.

#include "Bosses/BSBossLogic.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSBossTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FBSBossAttackData Attack(const TCHAR* Id, float Weight, float MinRange = 0.f, float MaxRange = -1.f, int32 MinPhase = 1, float Cooldown = 0.f)
	{
		FBSBossAttackData A;
		A.Id = Id;
		A.Weight = Weight;
		A.MinRange = MinRange;
		A.MaxRange = MaxRange;
		A.MinPhase = MinPhase;
		A.Cooldown = Cooldown;
		return A;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossRulesTest, "BestSlayer.Bosses.Rules", BSBossTest::Flags)
bool FBSBossRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("0,55 s = 33 ticks"), BSBossRules::ToTicks(0.55f), 33);
	TestEqual(TEXT("Plancher du télégraphe de boss (0,5 s)"), BSBossRules::TelegraphTicks(0.2f, 0.5f), 30);
	TestEqual(TEXT("Récupération phase 1"), BSBossRules::RecoverTicks(1.f, 1, 0.8f), 60);
	TestEqual(TEXT("Récupération phase 2 (× 0,8)"), BSBossRules::RecoverTicks(1.f, 2, 0.8f), 48);
	TestTrue(TEXT("Onde : héros au sol dans la bande"), BSBossRules::RingHits(7.2f, 7.f, 0.5f, 0.f, 0.6f));
	TestFalse(TEXT("Onde : héros qui saute"), BSBossRules::RingHits(7.2f, 7.f, 0.5f, 0.8f, 0.6f));
	TestFalse(TEXT("Onde : hors bande"), BSBossRules::RingHits(8.f, 7.f, 0.5f, 0.f, 0.6f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossPhasesTest, "BestSlayer.Bosses.Phases", BSBossTest::Flags)
bool FBSBossPhasesTest::RunTest(const FString& Parameters)
{
	FBSBossPhases P({0.5f});
	TestEqual(TEXT("2 phases"), P.PhaseCount(), 2);
	// 6000 PV, seuil à 3000 : un coup de 500 à 3200 PV ne retire que 200 (pas de saut de phase).
	TestEqual(TEXT("Coup plafonné au seuil"), P.ClampDamage(3200.f, 6000.f, 500.f), 200.f);
	TestTrue(TEXT("Seuil atteint"), P.Reached(3000.f, 6000.f));
	// Seuil atteint pendant l'Étourdi : différé ; en attendant, dégâts jusqu'à 1 PV (dernière phase non jouée).
	P.bPending = true;
	TestEqual(TEXT("En attente : jamais mort avant la phase 2"), P.ClampDamage(3000.f, 6000.f, 5000.f), 2999.f);
	TestEqual(TEXT("Phase 2"), P.Advance(), 2);
	TestFalse(TEXT("Plus d'attente"), P.bPending);
	TestEqual(TEXT("Dernière phase : dégâts entiers"), P.ClampDamage(100.f, 6000.f, 500.f), 500.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossFinalRulesTest, "BestSlayer.Bosses.FinalBossRules", BSBossTest::Flags)
bool FBSBossFinalRulesTest::RunTest(const FString& Parameters)
{
	// Minuteur de phase (boss_phases.gd > time_due) : 75 s = 4500 pas.
	TestTrue(TEXT("Minuteur : phase 2 à 4500 pas"), FBSBossPhases::TimeDue(4500, 1, 4500, 2));
	TestFalse(TEXT("Minuteur : pas avant"), FBSBossPhases::TimeDue(4499, 1, 4500, 2));
	TestFalse(TEXT("Minuteur : jamais en dernière phase"), FBSBossPhases::TimeDue(99999, 2, 4500, 2));

	// Armure : 1000 PV max, seuil 12 % = 120 dégâts sur la fenêtre.
	FBSBossArmor Armor;
	Armor.bEnabled = true;
	Armor.WindowTicks = 300;
	Armor.ThresholdShare = 0.12f;
	Armor.MaxTier = 3;
	Armor.ReductionPerTier = 0.15f;
	Armor.CalmTicks = 180;
	TestFalse(TEXT("Armure : 100 dégâts, sous le seuil"), Armor.Record(100.f, 1000.f));
	Armor.Tick();
	TestTrue(TEXT("Armure : 120 cumulés, palier 1"), Armor.Record(20.f, 1000.f));
	TestEqual(TEXT("Armure : −15 % au palier 1"), Armor.DamageMult(), 0.85f, 1e-5f);
	// La fenêtre repart de zéro après un palier : 119 de plus ne suffisent pas.
	TestFalse(TEXT("Armure : fenêtre vidée au palier"), Armor.Record(119.f, 1000.f));
	// Hors fenêtre : les vieux dégâts ne comptent plus.
	for (int32 i = 0; i < 301; ++i)
	{
		Armor.Tick();
	}
	TestEqual(TEXT("Armure : un palier retombe après le calme"), Armor.Tier, 0);
	TestFalse(TEXT("Armure : vieux dégâts sortis de la fenêtre"), Armor.Record(110.f, 1000.f));
	for (int32 i = 0; i < 6; ++i)
	{
		Armor.Record(200.f, 1000.f);
	}
	TestEqual(TEXT("Armure : plafonnée à MaxTier"), Armor.Tier, 3);
	FBSBossArmor Off;
	Off.Tier = 2;
	TestEqual(TEXT("Armure désactivée : aucun effet"), Off.DamageMult(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossSelectorTest, "BestSlayer.Bosses.AttackSelector", BSBossTest::Flags)
bool FBSBossSelectorTest::RunTest(const FString& Parameters)
{
	TMap<FName, FBSBossAttackData> Attacks;
	Attacks.Add(TEXT("pilon"), BSBossTest::Attack(TEXT("pilon"), 3.f, 0.f, 11.f));
	Attacks.Add(TEXT("hook"), BSBossTest::Attack(TEXT("hook"), 3.f, 5.f, 15.f));
	Attacks.Add(TEXT("leap"), BSBossTest::Attack(TEXT("leap"), 2.f, 5.f, 26.f, 2, 7.f));
	FBSBossAttackSelector Sel(Attacks, 0.5f, 2);

	TestTrue(TEXT("Près (3 m), phase 1 : pilon seul"), Sel.ReadyAttacks(1, 3.f) == TArray<FName>{FName(TEXT("pilon"))});
	TestTrue(TEXT("8 m, phase 1 : hook et pilon (triés)"), Sel.ReadyAttacks(1, 8.f) == TArray<FName>{FName(TEXT("hook")), FName(TEXT("pilon"))});
	TestTrue(TEXT("12 m, phase 2 : hook et leap (pilon hors portée)"), Sel.ReadyAttacks(2, 12.f) == TArray<FName>{FName(TEXT("hook")), FName(TEXT("leap"))});

	// Pas 3 fois de suite la même attaque ; poids × 0,5 juste après.
	Sel.Record(TEXT("pilon"));
	TestEqual(TEXT("Poids réduit après usage"), Sel.WeightOf(TEXT("pilon")), 1.5f);
	Sel.Record(TEXT("pilon"));
	TestEqual(TEXT("Plus de pilon après 2 de suite"), Sel.ReadyAttacks(1, 3.f).Num(), 0);
	FRandomStream Rng(7);
	TestTrue(TEXT("Rien de prêt : NAME_None"), Sel.Choose(Rng, 1, 3.f).IsNone());

	// Recharge de leap : 7 s = 420 ticks.
	Sel.Record(TEXT("leap"));
	TestEqual(TEXT("Recharge en ticks"), Sel.GetCooldownTicks(TEXT("leap")), 420);
	for (int32 i = 0; i < 420; ++i)
	{
		Sel.Tick();
	}
	TestEqual(TEXT("Recharge écoulée"), Sel.GetCooldownTicks(TEXT("leap")), 0);

	// Déterminisme : même graine, même suite.
	FBSBossAttackSelector A(Attacks, 0.5f, 2), B(Attacks, 0.5f, 2);
	FRandomStream RA(42), RB(42);
	for (int32 i = 0; i < 20; ++i)
	{
		TestTrue(TEXT("Même tirage avec la même graine"), A.Choose(RA, 2, 8.f) == B.Choose(RB, 2, 8.f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossStaggerTest, "BestSlayer.Bosses.Stagger", BSBossTest::Flags)
bool FBSBossStaggerTest::RunTest(const FString& Parameters)
{
	// Valeurs réelles de bosses.json > stagger.
	FBSGameData Data;
	TArray<FString> Errors;
	FBSGameDataLoader::LoadAll(UBSGameDataSubsystem::ResolveDataDirectory(), Data, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	FBSBossStagger S(Data.BossCommon, 1, 0.5f);
	const float Threshold = Data.BossCommon.Stagger.FindRef(TEXT("threshold"));
	TestEqual(TEXT("Seuil solo"), S.GetThreshold(), Threshold);
	TestEqual(TEXT("Seuil à 2 héros (+50 %)"), FBSBossStagger::ThresholdFor(100.f, 0.5f, 2), 150.f);
	TestEqual(TEXT("Gain du finisher"), S.GainFor(TEXT("finisher"), false), Data.BossCommon.Stagger.FindRef(TEXT("gain_finisher")));
	TestEqual(TEXT("Lame dans le dos"), S.GainFor(TEXT("blade"), true), Data.BossCommon.Stagger.FindRef(TEXT("gain_blade_back")));
	TestEqual(TEXT("Étiquette d'un autre kit"), S.GainFor(TEXT("remparts"), false), Data.BossCommon.StaggerTagGains.FindRef(TEXT("remparts")));
	TestEqual(TEXT("Étiquette inconnue = normal"), S.GainFor(TEXT("inconnue"), false), Data.BossCommon.Stagger.FindRef(TEXT("gain_normal")));

	bool bStunned = false;
	for (int32 i = 0; i < 100 && !bStunned; ++i)
	{
		bStunned = S.AddHit(TEXT("finisher"));
	}
	TestTrue(TEXT("Jauge pleine → Étourdi"), S.IsStunned());
	TestEqual(TEXT("Dégâts × pendant l'Étourdi"), S.TakenMult(), Data.BossCommon.Stagger.FindRef(TEXT("damage_taken_mult")));
	TestFalse(TEXT("Pas de gain pendant l'Étourdi"), S.AddHit(TEXT("finisher")));
	const int32 StunTicks = BSBossRules::ToTicks(Data.BossCommon.Stagger.FindRef(TEXT("stun_time")));
	bool bEnded = false;
	for (int32 i = 0; i < StunTicks; ++i)
	{
		bEnded = S.Tick();
	}
	TestTrue(TEXT("Fin de l'Étourdi au bon tick"), bEnded);
	TestEqual(TEXT("Jauge vidée"), S.GetValue(), 0.f);

	TestTrue(TEXT("Coup dans le dos"), FBSBossStagger::IsBackHit(FVector(1, 0, 0), FVector::ZeroVector, FVector(-300, 10, 0), 120.f));
	TestFalse(TEXT("Coup de face"), FBSBossStagger::IsBackHit(FVector(1, 0, 0), FVector::ZeroVector, FVector(300, 0, 0), 120.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossDataTest, "BestSlayer.Data.ContremaitreMatchesJson", BSBossTest::Flags)
bool FBSBossDataTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const TSharedPtr<FJsonObject> Raw = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("bosses.json"), Errors);
	if (!TestTrue(TEXT("bosses.json se lit"), Raw.IsValid()))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> C = Raw->GetObjectField(TEXT("contremaitre"));
	FBSBossData Boss;
	TestTrue(TEXT("Lecture complète"), FBSGameDataLoader::ParseBoss(TEXT("contremaitre"), C, Boss, Errors));
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestEqual(TEXT("PV"), Boss.Health, static_cast<float>(C->GetNumberField(TEXT("health"))));
	TestTrue(TEXT("Seuil de phase 2"), Boss.PhaseThresholds.Num() == 1 && Boss.PhaseThresholds[0] == static_cast<float>(C->GetNumberField(TEXT("phase2_at"))));
	const TSharedPtr<FJsonObject> Attacks = C->GetObjectField(TEXT("attacks"));
	TestEqual(TEXT("Nombre d'attaques"), Boss.Attacks.Num(), Attacks->Values.Num());
	const FBSBossAttackData* Pilon = Boss.Attacks.Find(TEXT("pilon"));
	if (TestNotNull(TEXT("Pilon"), Pilon))
	{
		TestEqual(TEXT("Dégâts du pilon"), Pilon->GetNumber(TEXT("damage")), static_cast<float>(Attacks->GetObjectField(TEXT("pilon"))->GetNumberField(TEXT("damage"))));
		TestEqual(TEXT("Préparation du pilon"), Pilon->Windup, static_cast<float>(Attacks->GetObjectField(TEXT("pilon"))->GetNumberField(TEXT("windup"))));
	}
	const FBSBossAttackData* Leap = Boss.Attacks.Find(TEXT("leap"));
	if (TestNotNull(TEXT("Chute de la presse"), Leap))
	{
		TestEqual(TEXT("Phase 2 seulement"), Leap->MinPhase, 2);
	}
	const TSharedPtr<FJsonObject> Timer = C->GetObjectField(TEXT("phase_timer"));
	TestEqual(TEXT("Minuteur de phase lu"), Boss.bPhaseTimer, Timer->GetBoolField(TEXT("enabled")));
	TestEqual(TEXT("Minuteur : secondes"), Boss.PhaseTimerSeconds, static_cast<float>(Timer->GetNumberField(TEXT("seconds"))));
	const TSharedPtr<FJsonObject> ArmorJson = C->GetObjectField(TEXT("armor"));
	TestEqual(TEXT("Armure lue"), Boss.bArmor, ArmorJson->GetBoolField(TEXT("enabled")));
	TestEqual(TEXT("Armure : réduction par palier"), Boss.ArmorReductionPerTier, static_cast<float>(ArmorJson->GetNumberField(TEXT("reduction_per_tier"))));
	TestEqual(TEXT("Armure : fenêtre"), Boss.ArmorWindowTicks, static_cast<int32>(ArmorJson->GetNumberField(TEXT("window_ticks"))));
	TestEqual(TEXT("Entrée en scène"), Boss.IntroTime, static_cast<float>(C->GetNumberField(TEXT("intro_time"))));
	TestTrue(TEXT("Télégraphe rouge du boss (model > telegraph)"), Boss.TelegraphColor.R > Boss.TelegraphColor.G && Boss.TelegraphColor.R > Boss.TelegraphColor.B);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSContremaitreMathTest, "BestSlayer.Bosses.ContremaitreMath", BSBossTest::Flags)
bool FBSContremaitreMathTest::RunTest(const FString& Parameters)
{
	using namespace BSContremaitreMath;
	// Bélier (exemple de contremaitre.gd > ram_length) : centre vers +X, bord 30, sans mur, marge 2,5 → 27,5.
	TestEqual(TEXT("Bélier jusqu'au bord"), RamLength(FVector::ZeroVector, FVector(1, 0, 0), -1.f, 30.f, 40.f, 10.f, 2.5f), 27.5f);
	TestEqual(TEXT("Bélier jusqu'au mur"), RamLength(FVector::ZeroVector, FVector(1, 0, 0), 15.f, 30.f, 40.f, 10.f, 2.5f), 12.5f);
	TestEqual(TEXT("Bélier : jamais sous la longueur minimale"), RamLength(FVector(28, 0, 0), FVector(1, 0, 0), -1.f, 30.f, 40.f, 10.f, 2.5f), 10.f);
	TestEqual(TEXT("Bélier en diagonale : premier bord touché"), RamLength(FVector(20, 0, 0), FVector(0.6f, 0.8f, 0), -1.f, 30.f, 40.f, 10.f, 2.5f), 10.f / 0.6f - 2.5f, 1e-3f);

	// Chute de la presse : sol au départ et à l'arrivée, sommet tenu, au-dessus de la zone au sommet.
	TestEqual(TEXT("Saut : au sol au départ"), LeapHeight(0.f, 7.f), 0.f);
	TestEqual(TEXT("Saut : sommet à la fin de la montée"), LeapHeight(0.4f, 7.f), 7.f, 1e-4f);
	TestEqual(TEXT("Saut : sommet tenu"), LeapHeight(0.55f, 7.f), 7.f);
	TestEqual(TEXT("Saut : au sol au contact"), LeapHeight(1.f, 7.f), 0.f, 1e-4f);
	TestTrue(TEXT("Saut : la chute accélère"), LeapHeight(0.7f, 7.f) - LeapHeight(0.8f, 7.f) < LeapHeight(0.9f, 7.f) - LeapHeight(1.f, 7.f));
	TestEqual(TEXT("Glissé : au-dessus de la zone au milieu du sommet"), LeapGlide(0.5f), 1.f);
	TestEqual(TEXT("Glissé : au départ"), LeapGlide(0.f), 0.f);

	// Zones.
	TestTrue(TEXT("Couronne : dedans"), InAnnulus(FVector(6, 0, 0), FVector::ZeroVector, 4.5f, 10.5f));
	TestFalse(TEXT("Couronne : collé au boss"), InAnnulus(FVector(2, 0, 0), FVector::ZeroVector, 4.5f, 10.5f));
	TestTrue(TEXT("Couloir : dedans"), InCorridor(FVector(5, 0.8f, 0), FVector::ZeroVector, FVector(1, 0, 0), 12.f, 0.9f));
	TestFalse(TEXT("Couloir : derrière l'origine"), InCorridor(FVector(-1, 0, 0), FVector::ZeroVector, FVector(1, 0, 0), 12.f, 0.9f));
	TestFalse(TEXT("Couloir : sur le côté"), InCorridor(FVector(5, 1.f, 0), FVector::ZeroVector, FVector(1, 0, 0), 12.f, 0.9f));
	const TArray<FVector> Star = StarDirs(0.f, 5);
	TestEqual(TEXT("Coulée : 5 couloirs"), Star.Num(), 5);
	TestTrue(TEXT("Coulée : couloirs à 72°"), FMath::IsNearlyEqual(FVector::DotProduct(Star[0], Star[1]), FMath::Cos(UE_TWO_PI / 5.f), 1e-4f));

	// Moulinet : balayage de l'angle entre deux pas, y compris au passage de 2π.
	TestTrue(TEXT("Moulinet : angle balayé"), ChainCrossed(0.5f, 0.4f, 0.6f));
	TestFalse(TEXT("Moulinet : angle pas encore atteint"), ChainCrossed(0.7f, 0.4f, 0.6f));
	TestTrue(TEXT("Moulinet : passage de 2π"), ChainCrossed(0.05f, UE_TWO_PI - 0.1f, UE_TWO_PI + 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossStaggerAddAmountTest, "BestSlayer.Bosses.StaggerAddAmount", BSBossTest::Flags)
bool FBSBossStaggerAddAmountTest::RunTest(const FString& Parameters)
{
	// GDD Boss scriptés F2 / CA-06 : 3 œufs brisés (+20 chacun) + 5 finishers (+8) = 100 → étourdi (solo, seuil 100).
	FBSBossCommonData Common;
	Common.Stagger = {{TEXT("threshold"), 100.f}, {TEXT("gain_finisher"), 8.f}, {TEXT("stun_time"), 3.f}};
	FBSBossStagger S(Common, 1, 0.f);
	TestFalse(TEXT("Gain nul : rien"), S.AddAmount(0.f));
	TestEqual(TEXT("Gain nul : jauge intacte"), S.GetValue(), 0.f);
	for (int32 i = 0; i < 3; ++i)
	{
		TestFalse(TEXT("Œuf brisé : pas encore plein"), S.AddAmount(20.f));
	}
	TestEqual(TEXT("3 œufs = 60"), S.GetValue(), 60.f);
	bool bStunned = false;
	for (int32 i = 0; i < 5; ++i)
	{
		bStunned = S.AddHit(TEXT("finisher"));
	}
	TestTrue(TEXT("60 + 5 × 8 = 100 → Étourdi"), bStunned && S.IsStunned());
	TestFalse(TEXT("Pas de gain direct pendant l'Étourdi"), S.AddAmount(20.f));
	TestEqual(TEXT("Jauge plafonnée au seuil"), S.GetValue(), 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossNestedDataTest, "BestSlayer.Bosses.NestedAttackData", BSBossTest::Flags)
bool FBSBossNestedDataTest::RunTest(const FString& Parameters)
{
	// Objets imbriqués d'une attaque aplatis en « <objet>.<clé> », textes et nombres à la racine du boss (bosses.json).
	TArray<FString> Errors;
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("bosses.json"), Errors);
	const TSharedPtr<FJsonObject>* Obj = nullptr;
	if (!TestTrue(TEXT("bosses.json > mere_crachat"), Json.IsValid() && Json->TryGetObjectField(TEXT("mere_crachat"), Obj) && Obj))
	{
		return false;
	}
	FBSBossData Boss;
	FBSGameDataLoader::ParseBoss(TEXT("mere_crachat"), *Obj, Boss, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	const FBSBossAttackData* Jet = Boss.Attacks.Find(TEXT("jet"));
	const FBSBossAttackData* Brood = Boss.Attacks.Find(TEXT("brood"));
	if (!TestNotNull(TEXT("jet"), Jet) || !TestNotNull(TEXT("brood"), Brood))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> JetJson = (*Obj)->GetObjectField(TEXT("attacks"))->GetObjectField(TEXT("jet"));
	TestEqual(TEXT("beam.wall_ray_height"), Jet->GetNumber(TEXT("beam.wall_ray_height"), -1.f),
		static_cast<float>(JetJson->GetObjectField(TEXT("beam"))->GetNumberField(TEXT("wall_ray_height"))));
	TestEqual(TEXT("reticle.radius_lock"), Jet->GetNumber(TEXT("reticle.radius_lock"), -1.f),
		static_cast<float>(JetJson->GetObjectField(TEXT("reticle"))->GetNumberField(TEXT("radius_lock"))));
	TestTrue(TEXT("beam.color (couleur imbriquée)"), Jet->Colors.Contains(TEXT("beam.color")));
	TestFalse(TEXT("_doc ignoré"), Jet->Strings.Contains(TEXT("beam._doc")) || Jet->Strings.Contains(TEXT("_doc")));
	TestEqual(TEXT("hatch_type (texte)"), Brood->Strings.FindRef(TEXT("hatch_type")),
		(*Obj)->GetObjectField(TEXT("attacks"))->GetObjectField(TEXT("brood"))->GetStringField(TEXT("hatch_type")));
	TestEqual(TEXT("keep_min (racine du boss)"), Boss.GetNumber(TEXT("keep_min"), -1.f), static_cast<float>((*Obj)->GetNumberField(TEXT("keep_min"))));
	TestEqual(TEXT("arrival.land_t (objet de la racine)"), Boss.GetNumber(TEXT("arrival.land_t"), -1.f),
		static_cast<float>((*Obj)->GetObjectField(TEXT("arrival"))->GetNumberField(TEXT("land_t"))));
	TestEqual(TEXT("model.shatter.vanish.after_s (3 niveaux)"), Boss.GetNumber(TEXT("model.shatter.vanish.after_s"), -1.f),
		static_cast<float>((*Obj)->GetObjectField(TEXT("model"))->GetObjectField(TEXT("shatter"))->GetObjectField(TEXT("vanish"))->GetNumberField(TEXT("after_s"))));
	TestFalse(TEXT("Attaques hors de Numbers du boss"), Boss.Numbers.Contains(TEXT("attacks.jet.windup")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossContremaitreDataUnchangedTest, "BestSlayer.Bosses.ContremaitreDataUnchanged", BSBossTest::Flags)
bool FBSBossContremaitreDataUnchangedTest::RunTest(const FString& Parameters)
{
	// Non-régression de la lecture des attaques (ajout des objets imbriqués, 2026-12-21) : pour le Contremaître, qui n'a
	// aucun objet imbriqué, Numbers = exactement les nombres de chaque attaque, Colors = exactement ses « #RRGGBB »
	// (furnace > molten_color), aucun texte. Mêmes clés et mêmes valeurs qu'avant.
	TArray<FString> Errors;
	const TSharedPtr<FJsonObject> Json = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("bosses.json"), Errors);
	const TSharedPtr<FJsonObject>* Obj = nullptr;
	if (!TestTrue(TEXT("bosses.json > contremaitre"), Json.IsValid() && Json->TryGetObjectField(TEXT("contremaitre"), Obj) && Obj))
	{
		return false;
	}
	FBSBossData Boss;
	FBSGameDataLoader::ParseBoss(TEXT("contremaitre"), *Obj, Boss, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	const TSharedPtr<FJsonObject> Attacks = (*Obj)->GetObjectField(TEXT("attacks"));
	int32 Checked = 0;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Attacks->Values)
	{
		const TSharedPtr<FJsonObject>* AttackJson = nullptr;
		if (Pair.Key.StartsWith(TEXT("_")) || !Pair.Value->TryGetObject(AttackJson) || !AttackJson)
		{
			continue;
		}
		const FBSBossAttackData* A = Boss.Attacks.Find(FName(*Pair.Key));
		if (!TestNotNull(*Pair.Key, A))
		{
			continue;
		}
		int32 Numbers = 0;
		int32 Colors = 0;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : (*AttackJson)->Values)
		{
			FString Text;
			if (Field.Key.StartsWith(TEXT("_")))
			{
				continue;
			}
			if (Field.Value->Type == EJson::Number)
			{
				++Numbers;
				TestEqual(*(Pair.Key + TEXT(" > ") + Field.Key), A->GetNumber(FName(*Field.Key), -12345.f), static_cast<float>(Field.Value->AsNumber()));
			}
			else if (Field.Value->Type == EJson::String && Field.Value->TryGetString(Text) && Text.StartsWith(TEXT("#")))
			{
				++Colors;
				TestTrue(*(Pair.Key + TEXT(" > couleur ") + Field.Key), A->Colors.Contains(FName(*Field.Key)));
			}
		}
		TestEqual(*(Pair.Key + TEXT(" : autant de nombres que dans le JSON")), A->Numbers.Num(), Numbers);
		TestEqual(*(Pair.Key + TEXT(" : autant de couleurs que dans le JSON")), A->Colors.Num(), Colors);
		TestEqual(*(Pair.Key + TEXT(" : aucun texte")), A->Strings.Num(), 0);
		++Checked;
	}
	TestEqual(TEXT("6 attaques du Contremaître"), Checked, 6);
	TestTrue(TEXT("furnace > molten_color"), Boss.Attacks.FindChecked(TEXT("furnace")).Colors.Contains(TEXT("molten_color")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
