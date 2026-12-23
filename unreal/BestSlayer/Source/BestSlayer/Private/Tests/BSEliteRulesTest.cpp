// Élites en logique pure (GDD IA ennemie, R8 et F3), avec les vraies valeurs de enemies.json.

#include "BSTestMacros.h"
#include "BSWaveTestData.h"
#include "Enemies/Elites/BSEliteRules.h"

namespace
{
	constexpr double EliteStep = 1.0 / 60.0;

	FBSEliteTables EliteTestTables()
	{
		FBSEliteTables T;
		TArray<FString> Errors;
		FBSEliteTables::Build(BSWaveTestData::Load(TEXT("enemies.json")), T, Errors);
		return T;
	}

	FBSEliteAffixPair EliteWorn(const TCHAR* A, const TCHAR* B = TEXT(""))
	{
		FBSEliteAffixPair P;
		P.First = A;
		P.Second = B;
		return P;
	}
}

BS_TEST(FBSEliteDataTest, "BestSlayer.Elites.Data")
{
	const FBSEliteTables T = EliteTestTables();
	BS_EQ("quatre affixes", T.Affixes.Ids.Num(), 4);
	BS_NEAR("F3 : PV × 5", T.HealthMult, 5.0, 1.0e-9);
	BS_NEAR("F3 : dégâts × 1,5", T.DamageMult, 1.5, 1.0e-9);
	BS_EQ("XP × 8", T.XpMult, 8);
	BS_NEAR("taille × 1,6", T.Scale, 1.6, 1.0e-9);
	BS_TRUE("libellé", T.Affixes.LabelOf(TEXT("blinde")) == TEXT("Blindé"));
	BS_FALSE("la flaque n'est pas un éclat", T.Affixes.Pool.IsBurst());
	BS_TRUE("l'éclat en est un", T.Affixes.Burst.IsBurst());
	FBSEliteTables None;
	TArray<FString> Errors;
	BS_FALSE("bloc absent refusé", FBSEliteTables::Build(FBSFlatJson(), None, Errors));
	BS_EQ("avec une erreur", Errors.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSEliteBodyTest, "BestSlayer.Elites.Body")
{
	const FBSEliteTables T = EliteTestTables();
	FBSEliteBody Base;
	Base.Health = 40.0;
	Base.Damage = 8.0;
	Base.KnockbackResist = 0.2;
	Base.Armor = 10.0;
	Base.Speed = 300.0;
	const FBSEliteTypeMods Plain;
	const FBSEliteBody Fast = BSEliteRules::ApplyBody(Base, Plain, EliteWorn(TEXT("rapide")), T);
	BS_NEAR("PV", Fast.Health, 200.0, 1.0e-9);
	BS_NEAR("dégâts", Fast.Damage, 12.0, 1.0e-9);
	BS_NEAR("vitesse Rapide", Fast.Speed, 405.0, 1.0e-9);
	BS_NEAR("armure inchangée", Fast.Armor, 10.0, 1.0e-9);
	BS_NEAR("recul", Fast.KnockbackResist, 0.7, 1.0e-9);
	const FBSEliteBody Armored = BSEliteRules::ApplyBody(Base, Plain, EliteWorn(TEXT("blinde")), T);
	BS_NEAR("armure Blindé", Armored.Armor, 60.0, 1.0e-9);
	BS_NEAR("vitesse normale", Armored.Speed, 300.0, 1.0e-9);
	const FBSEliteBody Reaper = BSEliteRules::ApplyBody(Base, T.ModsOf(TEXT("faucheur")), EliteWorn(TEXT("rapide")), T);
	BS_NEAR("Faucheur Rapide : 300 × 0,85 × 1,35", Reaper.Speed, 344.25, 1.0e-6);
	Base.KnockbackResist = 0.9;
	const FBSEliteBody Both = BSEliteRules::ApplyBody(Base, Plain, EliteWorn(TEXT("incendiaire"), TEXT("rapide")), T);
	BS_NEAR("le second affixe compte", Both.Speed, 405.0, 1.0e-9);
	BS_NEAR("un Tank garde sa résistance", Both.KnockbackResist, 0.9, 1.0e-9);
	BS_PASS;
}

BS_TEST(FBSEliteAffixTest, "BestSlayer.Elites.Affixes")
{
	const FBSEliteTables T = EliteTestTables();
	FBSGameRng Rng(3);
	const uint64 State = Rng.GetState();
	const FBSEliteAffixPair Given = BSEliteRules::ResolveAffixes(TEXT("instable"), TEXT("blinde"), T.Affixes, &Rng);
	BS_TRUE("affixes des vagues gardés", Given.First == TEXT("instable") && Given.Second == TEXT("blinde"));
	BS_TRUE("sans tirage", Rng.GetState() == State);
	BS_TRUE("doublon retiré", BSEliteRules::ResolveAffixes(TEXT("rapide"), TEXT("rapide"), T.Affixes, &Rng).Second.IsEmpty());
	BS_TRUE("second inconnu retiré", BSEliteRules::ResolveAffixes(TEXT("rapide"), TEXT("glace"), T.Affixes, &Rng).Second.IsEmpty());
	BS_TRUE("inconnu : tirage", T.Affixes.Has(BSEliteRules::ResolveAffixes(TEXT("glace"), TEXT(""), T.Affixes, &Rng).First));
	BS_TRUE("sans hasard : aucun", BSEliteRules::ResolveAffixes(TEXT(""), TEXT("rapide"), T.Affixes, nullptr).First.IsEmpty());
	BS_FALSE("aucun affixe ne correspond au vide", FBSEliteAffixPair().Has(TEXT("")));
	BS_PASS;
}

BS_TEST(FBSEliteTuneTest, "BestSlayer.Elites.Tune")
{
	const FBSEliteTables T = EliteTestTables();
	const FBSEliteAffixPair Fast = EliteWorn(TEXT("rapide"));
	const FBSEliteAffixPair Slow = EliteWorn(TEXT("blinde"));

	const FBSEliteTypeMods Mf = T.ModsOf(TEXT("faucheur"));
	FBSFaucheurTuning F;
	F.Windup = 1.f; F.TriggerRange = 100.f; F.HitRadius = 100.f; F.LungeSpeed = 100.f; F.StopDistance = 100.f;
	BSEliteRules::Tune(F, Mf, Fast, T);
	BS_NEAR("Faucheur : préparation", F.Windup, 1.4 * 0.85, 1.0e-5);
	BS_NEAR("Faucheur : portée", F.TriggerRange, 140.0, 1.0e-3);
	BS_NEAR("Faucheur : rayon", F.HitRadius, 160.0, 1.0e-3);
	BS_NEAR("Faucheur : élan", F.LungeSpeed, 110.0, 1.0e-3);
	BS_NEAR("Faucheur : arrêt", F.StopDistance, 160.0, 1.0e-3);

	const FBSEliteTypeMods Mt = T.ModsOf(TEXT("tank"));
	FBSTankTuning K;
	K.Windup = 1.f; K.TriggerRange = 100.f; K.SlamRange = 100.f;
	BSEliteRules::Tune(K, Mt, Slow, T);
	BS_NEAR("Tank : préparation", K.Windup, 1.0, 1.0e-5);
	BS_NEAR("Tank : portée", K.TriggerRange, 160.0, 1.0e-3);
	BS_NEAR("Tank : frappe", K.SlamRange, 160.0, 1.0e-3);

	const FBSEliteTypeMods Mp = T.ModsOf(TEXT("petard"));
	FBSPetardTuning P;
	P.Fuse = 1.f; P.Radius = 100.f;
	BSEliteRules::Tune(P, Mp, Fast, T);
	BS_NEAR("Pétard : mèche", P.Fuse, 0.85, 1.0e-5);
	BS_NEAR("Pétard : rayon", P.Radius, 130.0, 1.0e-3);

	const FBSEliteTypeMods Mr = T.ModsOf(TEXT("tireur"));
	FBSTireurTuning R;
	R.Windup = 1.f;
	BSEliteRules::Tune(R, Mr, Fast, T);
	BS_NEAR("Tireur : préparation", R.Windup, 0.85, 1.0e-5);

	FBSFissureurTuning X;
	X.Burrow = 1.f; X.ZoneLength = 100.f; X.ZoneWidth = 100.f; X.ZoneCount = 1;
	BSEliteRules::Tune(X, T.ModsOf(TEXT("fissureur")), Fast, T);
	BS_NEAR("Fissureur : terrier", X.Burrow, 0.85, 1.0e-5);
	BS_NEAR("Fissureur : longueur", X.ZoneLength, 130.0, 1.0e-3);
	BS_NEAR("Fissureur : largeur", X.ZoneWidth, 130.0, 1.0e-3);
	BS_EQ("Fissureur : une fissure de plus", X.ZoneCount, 2);

	FBSSoigneurTuning S;
	S.Windup = 1.f; S.HealRadius = 100.f; S.MaxTargets = 3;
	BSEliteRules::Tune(S, T.ModsOf(TEXT("soigneur")), Slow, T);
	BS_NEAR("Soigneur : préparation", S.Windup, 1.0, 1.0e-5);
	BS_NEAR("Soigneur : portée du soin", S.HealRadius, 130.0, 1.0e-3);
	BS_EQ("Soigneur : un allié de plus", S.MaxTargets, 4);

	FBSVolantTuning V;
	V.Windup = 1.f; V.HitRadius = 100.f; V.GroundTime = 1.f; V.CenterOffset = 45.f;
	BSEliteRules::Tune(V, T.ModsOf(TEXT("volant")), Fast, T);
	BS_NEAR("Volant : préparation", V.Windup, 1.15 * 0.85, 1.0e-5);
	BS_NEAR("Volant : rayon du piqué", V.HitRadius, 130.0, 1.0e-3);
	BS_NEAR("Volant : temps au sol", V.GroundTime, 0.75, 1.0e-5);
	BS_NEAR("Volant : centre du corps", V.CenterOffset, 72.0, 1.0e-3);
	BS_PASS;
}

BS_TEST(FBSEliteZoneTest, "BestSlayer.Elites.Zones")
{
	const FBSEliteTables T = EliteTestTables();
	FBSEliteZoneClock Pool;
	Pool.Begin(BSEliteRules::AtWave(T.Affixes.Pool, 2.0));
	double First = -1.0;
	double Total = 0.0;
	int32 Hits = 0;
	int32 Steps = 0;
	while (!Pool.IsDone() && Steps < 1000)
	{
		const double Hurt = Pool.Step(EliteStep);
		++Steps;
		Total += Hurt;
		Hits += Hurt > 0.0 ? 1 : 0;
		if (Hurt > 0.0 && First < 0.0) { First = Steps * EliteStep; }
	}
	BS_NEAR("la flaque prévient d'abord", First, T.Affixes.Pool.Warn, EliteStep * 1.5);
	BS_NEAR("elle dure", Steps * EliteStep, T.Affixes.Pool.Warn + T.Affixes.Pool.Duration, EliteStep * 1.5);
	BS_NEAR("un tic vaut dps × tic, à l'échelle de la vague", Total / Hits, T.Affixes.Pool.Dps * T.Affixes.Pool.Tick * 2.0, 1.0e-9);
	BS_EQ("tics en 3 s", Hits, 6);
	FBSEliteZoneClock Cut;
	Cut.Begin(T.Affixes.Burst);
	Cut.Step(EliteStep);
	Cut.Stop();
	BS_TRUE("éteinte en fin de partie", Cut.IsDone() && !Cut.IsWarning());
	BS_NEAR("sans blesser", Cut.Step(5.0), 0.0, 1.0e-12);
	BS_NEAR("finie, elle ne blesse plus", Pool.Step(EliteStep), 0.0, 1.0e-12);

	FBSEliteZoneClock Burst;
	Burst.Begin(T.Affixes.Burst);
	Steps = 0;
	double Hurt = 0.0;
	while (!Burst.IsDone() && Steps < 1000)
	{
		BS_NEAR("télégraphe", Burst.Progress(), FMath::Min(Steps * EliteStep / T.Affixes.Burst.Warn, 1.0), 1.0e-6);
		Hurt += Burst.Step(EliteStep);
		++Steps;
	}
	BS_NEAR("éclat après le délai", Steps * EliteStep, T.Affixes.Burst.Warn, EliteStep * 1.5);
	BS_NEAR("un seul coup", Hurt, T.Affixes.Burst.Burst, 1.0e-9);
	BS_PASS;
}
