// Réglages du Débordement : aucune clé de pvp.json ne reste sans lecteur, et les règles qui dormaient dans les données
// changent vraiment un duel (armure contre l'élémentaire, PV d'objets, protections, équilibre des quatre héros).

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpSettingsKit.h"

BS_TEST(FBSPvpSettingsReadTest, "BestSlayer.PvP.ReglagesTousLus")
{
	using namespace BSPvpSettingsKit;
	const FSpy Pvp(BSPvpTestData::TunedPvp());
	BSPvpConfig::LoadDebordement(Pvp, BSPvpTestData::Arena());
	BSPvpConfig::LoadEconomy(Pvp, BSPvpTestData::Waves());
	BSPvpConfig::LoadCombat(Pvp);
	BSPvpMatchConfig::Load(Pvp, BSPvpTestData::Waves(), BSPvpTestData::Enemies());

	TArray<FString> All;
	Leaves(BSPvpTestData::TunedPvp(), TEXT("combat"), All);
	Leaves(BSPvpTestData::TunedPvp(), TEXT("modes.debordement"), All);
	BS_TRUE("le fichier est bien parcouru", All.Num() > 400);
	FString Dead;
	TSet<FString> Used;
	for (const FString& Key : All)
	{
		const FWaived* Waiver = WaiverOf(Key);
		if (Waiver) { Used.Add(Waiver->Prefix); }
		if (!Pvp.Asked.Contains(Key) && !Waiver) { Dead = Dead + TEXT(" ") + Key; }
	}
	Tell("sans lecteur", Dead);
	BS_TRUE("aucune clé de pvp.json sans lecteur", Dead.IsEmpty());
	FString Stale;
	for (const FWaived& W : Waived) { if (!Used.Contains(W.Prefix)) { Stale = Stale + TEXT(" ") + W.Prefix; } }
	Tell("dispenses mortes", Stale);
	BS_TRUE("aucune dispense qui ne sert plus", Stale.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpArmorShareTest, "BestSlayer.PvP.ArmureContreElementaire")
{
	const FBSPvpCombatConfig C = BSPvpTestData::Combat();
	// Brèche, 32 d'armure : 100 de feu passaient entiers
	BS_NEAR("coup physique", BSPvpDuel::Incoming(100.f, 32.f, true, 165.f, 0.f, C), 100.0 * (1.0 - 32.0 / 182.0), 1e-3);
	BS_NEAR("feu, foudre, Faille : demi-armure", BSPvpDuel::Incoming(100.f, 32.f, false, 165.f, 0.f, C), 100.0 * (1.0 - 16.0 / 166.0), 1e-3);
	BS_NEAR("sans armure, rien ne change", BSPvpDuel::Incoming(100.f, 0.f, false, 100.f, 0.f, C), 100.0, 1e-4);
	FBSPvpCombatConfig Off = C;
	Off.ArmorNonPhysicalRatio = 0.f;
	BS_NEAR("clé absente : l'élémentaire ignore l'armure", BSPvpDuel::Incoming(100.f, 32.f, false, 165.f, 0.f, Off), 100.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSPvpItemHealthTest, "BestSlayer.PvP.PvObjetsPeses")
{
	const FBSPvpCombatConfig C = BSPvpTestData::Combat();
	BS_NEAR("aucun objet", BSPvpDuel::HealthWeight(100.f, 0.f, C), 1.0, 1e-6);
	// +100 PV d'objets sur 100 : ils valent 60 PV face à un héros, donc 160 PV utiles au lieu de 200
	BS_NEAR("+100 sur 100", 200.0 / BSPvpDuel::HealthWeight(200.f, 100.f, C), 160.0, 1e-2);
	BS_NEAR("+160 sur 100 (plafond des cartes)", 260.0 / BSPvpDuel::HealthWeight(260.f, 160.f, C), 177.42, 1e-1);
	float Before = 100.f;
	for (float Bonus = 20.f; Bonus <= 400.f; Bonus += 20.f)
	{
		const float Useful = (100.f + Bonus) / BSPvpDuel::HealthWeight(100.f + Bonus, Bonus, C);
		BS_TRUE("un objet de vie sert toujours, de moins en moins", Useful > Before && Useful - Before < 20.f);
		Before = Useful;
	}
	// Seules les sources d'objets comptent : PV du héros et niveaux restent entiers
	FBSHeroStats Stats;
	FBSStatDef Health;
	Health.Name = TEXT("max_health");
	Health.Base = 100.f;
	Stats.Define(Health);
	Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 25.f, TEXT("niveau"));
	Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 60.f, TEXT("item:vitalite_super_rare_pvp"));
	BS_NEAR("PV d'objets relevés", BSPvpDuel::ItemHealth(Stats), 60.0, 1e-3);
	BS_PASS;
}

BS_TEST(FBSPvpMonsterIframesTest, "BestSlayer.PvP.ProtectionDesMonstres")
{
	FBSPvpCombatConfig C = BSPvpTestData::Combat();
	FBSHeroDuelState S;
	S.bSoloInvulnerable = true; // un monstre vient de le toucher
	const FBSPvpDuelGuard Guard;
	BS_FALSE("un coup de monstre ne protège pas d'un héros", Guard.Blocks(S, 100, C));
	C.bMonsterIframesSeparate = false;
	BS_TRUE("réglage à faux : même protection pour tous", Guard.Blocks(S, 100, C));
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS // sur PC, les tests tournent sans Data/reglages
BS_TEST(FBSPvpDuelBalanceTest, "BestSlayer.PvP.DuelEquilibre")
{
	using namespace BSPvpSettingsKit;
	const FBSPvpCombatConfig Was = BSPvpTestData::Combat();
	FBSPvpCombatConfig Now = BSPvpConfig::LoadCombat(BSPvpTestData::TunedPvp());
	// Les règles seules : kits et correctifs de Godot des deux côtés. Les correctifs d'Unreal : BestSlayer.PvP.DuelQuatreHeros
	Now.HeroDamageDealt = Was.HeroDamageDealt;
	Now.HeroDamageTaken = Was.HeroDamageTaken;
	const FBSPvpMatchConfig M = BSPvpTestData::Match();
	FBuild Mid;
	Mid.Power = 0.5f; Mid.Cadence = 1.35f; Mid.Skill = 1.6f; Mid.Cooldown = 0.75f; Mid.Health = 80.f; Mid.Armor = 40.f; Mid.Crit = 0.15f;
	FBuild Late;
	Late.Power = 0.9f; Late.Cadence = 1.7f; Late.Skill = 2.3f; Late.Cooldown = 0.55f; Late.Health = 160.f; Late.Armor = 80.f; Late.Crit = 0.3f;
	const FBuild Stages[] = {FBuild(), Mid, Late};
	const char* Names[] = {"début", "milieu", "fin"};
	float Low[2] = {99.f, 99.f}, High[2] = {0.f, 0.f};
	for (int32 I = 0; I < 3; ++I)
	{
		float KillWas = 0.f, KillNow = 0.f;
		const float Leads[2] = {BrecheLead(Stages[I], Was, M, true, &KillWas), BrecheLead(Stages[I], Now, M, false, &KillNow)};
		std::printf("        Brèche, %s : avance x%.2f -> x%.2f ; elle tue en %.1f s -> %.1f s\n", Names[I], Leads[0], Leads[1], KillWas, KillNow);
		for (int32 K = 0; K < 2; ++K) { Low[K] = FMath::Min(Low[K], Leads[K]); High[K] = FMath::Max(High[K], Leads[K]); }
		BS_TRUE("Brèche ne s'effondre plus en cours de partie", Leads[1] > 1.05f && Leads[1] < 1.35f);
		BS_TRUE("un duel dure entre 6 et 16 s", KillNow > 6.f && KillNow < 16.f);
	}
	BS_TRUE("son avance varie moins du début à la fin", High[1] / Low[1] < High[0] / Low[0]);
	BS_PASS;
}

BS_TEST(FBSPvpFourDuelTest, "BestSlayer.PvP.DuelQuatreHeros")
{
	// Les quatre kits d'Unreal en duel : des correctifs discrets, et un écart qui se referme (M11)
	using namespace BSPvpSettingsKit;
	const FBSPvpCombatConfig Now = BSPvpConfig::LoadCombat(BSPvpTestData::TunedPvp());
	FBSPvpCombatConfig Was = Now;
	Was.HeroDamageDealt = BSPvpTestData::Combat().HeroDamageDealt;
	Was.HeroDamageTaken = BSPvpTestData::Combat().HeroDamageTaken;
	const FBSPvpMatchConfig M = BSPvpTestData::Match();
	FBuild Mid;
	Mid.Power = 0.5f; Mid.Cadence = 1.35f; Mid.Skill = 1.6f; Mid.Cooldown = 0.75f; Mid.Health = 80.f; Mid.Armor = 40.f; Mid.Crit = 0.15f;
	FBuild Late;
	Late.Power = 0.9f; Late.Cadence = 1.7f; Late.Skill = 2.3f; Late.Cooldown = 0.55f; Late.Health = 160.f; Late.Armor = 80.f; Late.Crit = 0.3f;
	const FBuild Stages[] = {FBuild(), Mid, Late};
	float Low[2] = {99.f, 99.f}, High[2] = {0.f, 0.f};
	for (const char* Id : {"fantassin", "breche", "severe", "demain_9"})
	{
		const FString Name(Id);
		const float Dealt = BSPvpFindNamed(Now.HeroDamageDealt, Name, 1.f), Taken = BSPvpFindNamed(Now.HeroDamageTaken, Name, 1.f);
		BS_TRUE("correctif de dégâts infligés entre 0,85 et 1,25", Dealt > 0.849f && Dealt < 1.251f);
		BS_TRUE("correctif de dégâts subis entre 0,9 et 1,25", Taken > 0.899f && Taken < 1.251f);
		float Lead[2] = {1.f, 1.f}, Walked = 1.f;
		for (const FBuild& S : Stages)
		{
			Lead[0] *= LeadOf(Id, S, Was, M, true);
			Lead[1] *= LeadOf(Id, S, Now, M, true);
			Walked *= LeadOf(Id, S, Now, M, true, true);
		}
		for (int32 K = 0; K < 2; ++K)
		{
			Lead[K] = FMath::Pow(Lead[K], 1.f / 3.f);
			Low[K] = FMath::Min(Low[K], Lead[K]);
			High[K] = FMath::Max(High[K], Lead[K]);
		}
		Walked = FMath::Pow(Walked, 1.f / 3.f);
		std::printf("        %-10s inflige x%.2f, subit x%.2f : avance au contact x%.2f -> x%.2f ; approche comptée x%.2f\n", Id, Dealt, Taken, Lead[0], Lead[1], Walked);
		// Borne choisie : approche comptée, personne ne prend plus de 27 % d'avance ni 30 % de retard
		BS_TRUE("approche comptée, une avance de 1,27 au plus", Walked <= 1.27f && Walked >= 1.f / 1.3f);
	}
	BS_TRUE("l'écart entre le meilleur et le moins bon duelliste baisse d'un tiers", High[1] / Low[1] < 0.67f * High[0] / Low[0]);
	BS_TRUE("aucun héros n'est écrasé", Low[1] > 0.75f && High[1] < 1.5f);
	BS_PASS;
}
#endif

#endif
