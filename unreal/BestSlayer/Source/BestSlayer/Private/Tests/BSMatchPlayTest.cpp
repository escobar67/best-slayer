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
	BS_TRUE("rien à perdre", BSMatchPlay::SuspendLoss(FString(), FString()).IsEmpty());
	BS_TRUE("étal et Faille annoncés", BSMatchPlay::SuspendLoss(TEXT("Marchand Louche"), TEXT("Faille acceptée")).Contains(TEXT("« Marchand Louche » ni « Faille acceptée »")));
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

BS_TEST(FBSMatchPlayTeamTest, "BestSlayer.Match.PlayTeam")
{
	BS_EQ("solo : tout revient au joueur", BSMatchPlay::CreditSlot(0, 1), 1);
	BS_EQ("équipe : à l'allié reconnu", BSMatchPlay::CreditSlot(3, 1), 3);
	BS_TRUE("un achat ne regarde que l'acheteur", BSMatchPlay::IsPersonalNotice(TEXT("bought")));
	BS_FALSE("un événement regarde toute l'équipe", BSMatchPlay::IsPersonalNotice(TEXT("started")));
	BS_FALSE("la Faille aussi", BSMatchPlay::IsPersonalNotice(TEXT("rift_accepted")));

	BS_TRUE("solo : vies restantes", BSMatchPlay::DownText(2.4f, true, 2, 0, 0.f) == FString(TEXT("Retour dans 3 s  ·  Encore 2 vies")));
	BS_TRUE("solo : une vie", BSMatchPlay::DownText(1.f, true, 1, 0, 0.f) == FString(TEXT("Retour dans 1 s  ·  Encore 1 vie")));
	BS_TRUE("solo : dernière", BSMatchPlay::DownText(-1.f, true, 0, 0, 0.f) == FString(TEXT("Dernière vie")));
	BS_TRUE("équipe : aide possible", BSMatchPlay::DownText(9.2f, false, 0, 1, 0.f) == FString(TEXT("Retour dans 10 s  ·  Un allié peut te relever")));
	BS_TRUE("alliés partis : pas de fausse promesse", BSMatchPlay::DownText(9.2f, false, 0, 0, 0.f) == FString(TEXT("Retour dans 10 s")));
	BS_TRUE("relève en cours", BSMatchPlay::DownText(9.2f, false, 0, 1, 0.427f) == FString(TEXT("Un allié te relève : 42 %")));
	BS_PASS;
}

BS_TEST(FBSMatchPlayTextsTest, "BestSlayer.Match.PlayTexts")
{
	BS_EQ("XP d'une Élite tardive", BSMatchPlay::KillXp(2.0, 8, 1.5), 24);
	BS_EQ("arrondie avant l'Élite, comme dans Godot", BSMatchPlay::KillXp(1.0, 8, 1.5), 16);
	BS_EQ("jamais zéro", BSMatchPlay::KillXp(0.0, 1, 1.0), 1);
	BS_TRUE("temps", BSMatchPlay::ClockText(754.9) == FString(TEXT("12:34")));
	BS_TRUE("secondes entamées comptées", BSMatchPlay::EventLine(TEXT("Convoi"), 23.2f) == FString(TEXT("Convoi  ·  24 s")));
	BS_TRUE("jamais sous zéro", BSMatchPlay::EventLine(TEXT("Convoi"), -1.f) == FString(TEXT("Convoi  ·  0 s")));
	BS_FALSE("une anomalie finie n'est pas une occasion ratée", BSMatchPlay::EventEndText(EBSMatchEventType::Anomaly, TEXT("expired")) == BSMatchPlay::EventEndText(EBSMatchEventType::Altar, TEXT("expired")));
	BS_TRUE("retiré par un boss : silence", BSMatchPlay::EventEndText(EBSMatchEventType::Altar, TEXT("boss")).IsEmpty());
	BS_TRUE("zéro devant", BSMatchPlay::ClockText(65.0) == FString(TEXT("1:05")));
	BS_TRUE("jamais négatif", BSMatchPlay::ClockText(-3.0) == FString(TEXT("0:00")));
	BS_TRUE("motif lisible", BSMatchPlay::ReasonText(TEXT("no_lives")) == FString(TEXT("Plus aucune vie")));
	BS_PASS;
}

BS_TEST(FBSMatchPlayGuideTest, "BestSlayer.Match.PlayGuides")
{
	const auto Way = [](double X, double Y, double Z) { return BSMatchPlay::EdgeWay(FVector(X, Y, Z), 1.f, 1.6f, 0.9f); };
	BS_NEAR("visible : pas de flèche", Way(1000.0, 200.0, 100.0).Size(), 0.0, 1e-6);
	BS_TRUE("hors cadre à droite", Way(500.0, 900.0, 0.0).X > 0.99);
	BS_TRUE("hors cadre à gauche", Way(500.0, -900.0, 0.0).X < -0.99);
	BS_TRUE("au-dessus de l'image : flèche vers le haut", Way(500.0, 0.0, 900.0).Y < -0.99);
	BS_TRUE("dans le dos : flèche vers le bas", Way(-800.0, 0.0, 0.0).Y > 0.99);
	BS_TRUE("dans le dos à droite", Way(-800.0, 800.0, 0.0).X > 0.5 && Way(-800.0, 800.0, 0.0).Y > 0.5);
	BS_NEAR("sur la caméra : direction quand même", Way(0.0, 0.0, 0.0).Size(), 1.0, 1e-6);
	BS_NEAR("rien à l'écran : annonce immédiate", BSMatchPlay::AnnounceAt(50.0, 10.0, 3.6), 50.0, 1e-9);
	BS_NEAR("deux annonces ensemble : l'une après l'autre", BSMatchPlay::AnnounceAt(50.0, 50.0, 3.6), 53.6, 1e-9);
	BS_NEAR("jamais plus de deux annonces d'attente", BSMatchPlay::AnnounceAt(50.0, 90.0, 3.6), 57.2, 1e-9);
	BS_PASS;
}

BS_TEST(FBSMatchPlayWaveLineTest, "BestSlayer.Match.PlayWaveLine")
{
	BS_TRUE("rien entre deux vagues ni à la dernière", BSMatchPlay::WaveLeftText(-1.0).IsEmpty());
	BS_TRUE("quarante-deux secondes", BSMatchPlay::WaveLeftText(41.2) == FString(TEXT("reste 0:42")));
	BS_TRUE("jamais zéro avant la fin", BSMatchPlay::WaveLeftText(0.3) == FString(TEXT("reste 0:01")));
	BS_TRUE("fini", BSMatchPlay::WaveLeftText(0.0) == FString(TEXT("reste 0:00")));
	BS_TRUE("vague ordinaire", BSMatchPlay::WaveText(3, 20, FString()) == FString(TEXT("Vague 3 / 20")));
	BS_TRUE("vague spéciale nommée", BSMatchPlay::WaveText(3, 20, TEXT("HORDE !")) == FString(TEXT("Vague 3 / 20  ·  HORDE !")));
	BS_PASS;
}

BS_TEST(FBSMatchPlayGateEdgeTest, "BestSlayer.Match.PlayGateEdge")
{
	for (const float Aspect : {4.f / 3.f, 16.f / 9.f, 21.f / 9.f})
	{
		// Tout le tour du héros : le repère reste dans l'image, hors du bandeau du haut et des jauges du bas
		for (int32 Deg = 0; Deg < 360; Deg += 5)
		{
			const double Angle = FMath::DegreesToRadians(static_cast<double>(Deg));
			FVector2D Way;
			const FVector2D At = BSMatchPlay::GateEdge(FMath::Cos(Angle) * 900.0, FMath::Sin(Angle) * 900.0, Aspect, Way);
			BS_TRUE("dans l'image", At.X > 0.02 && At.X < 0.98 && At.Y >= 110.0 / 720.0 - 1e-6 && At.Y <= 1.0 - 200.0 / 720.0 + 1e-6);
			BS_NEAR("direction unitaire", Way.Size(), 1.0, 1e-6);
		}
		FVector2D Way;
		BS_TRUE("à droite", BSMatchPlay::GateEdge(0.0, 900.0, Aspect, Way).X > 0.85 && Way.X > 0.99);
		BS_TRUE("à gauche", BSMatchPlay::GateEdge(0.0, -900.0, Aspect, Way).X < 0.15 && Way.X < -0.99);
		BS_TRUE("derrière à droite : coin droit", BSMatchPlay::GateEdge(-900.0, 100.0, Aspect, Way).X > 0.85);
		BS_TRUE("derrière à gauche : coin gauche", BSMatchPlay::GateEdge(-900.0, -100.0, Aspect, Way).X < 0.15);
		BS_NEAR("sur la porte : une direction quand même", (BSMatchPlay::GateEdge(0.0, 0.0, Aspect, Way), Way.Size()), 1.0, 1e-6);
	}
	BS_PASS;
}

BS_TEST(FBSMatchPlayAboveFeedTest, "BestSlayer.Match.PlayGateAboveFeed")
{
	const FVector2D Min(54.0, 716.0);
	const FVector2D Max(574.0, 782.0);
	const FVector2D Moved = BSMatchPlay::AboveFeed(FVector2D(123.0, 780.0), 66.0, Min, Max);
	BS_NEAR("remontée au-dessus du fil", Moved.Y + 66.0, 716.0, 1e-6);
	BS_NEAR("sans changer de côté", Moved.X, 123.0, 1e-6);
	BS_NEAR("à droite, rien ne bouge", BSMatchPlay::AboveFeed(FVector2D(1797.0, 780.0), 66.0, Min, Max).Y, 780.0, 1e-6);
	BS_NEAR("sans objet ramassé, rien ne bouge", BSMatchPlay::AboveFeed(FVector2D(123.0, 780.0), 66.0, FVector2D(0.0, 0.0), FVector2D(0.0, 0.0)).Y, 780.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSMatchPlayApartTest, "BestSlayer.Match.PlayGatesApart")
{
	TArray<FVector2D> Placed;
	for (int32 I = 0; I < 4; ++I) { Placed.Add(BSMatchPlay::ApartFrom(FVector2D(123.0 + 8.0 * I, 780.0), 51.0, Placed, 90.0)); }
	for (int32 I = 0; I < 4; ++I)
	{
		for (int32 J = 0; J < I; ++J) { BS_TRUE("quatre portes derrière, aucune sur l'autre", (Placed[I] - Placed[J]).Size() >= 101.9); }
	}
	BS_NEAR("la première ne bouge pas", Placed[0].Y, 780.0, 1e-6);
	BS_NEAR("une porte loin des autres non plus", BSMatchPlay::ApartFrom(FVector2D(1797.0, 780.0), 51.0, Placed, 90.0).Y, 780.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSMatchPlayThreatTest, "BestSlayer.Match.PlayThreats")
{
	const auto Threat = [](FBSMatchThreat::EKind Kind, double X, double Y, float Far)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.Way = FVector2D(X, Y);
		T.DistM = Far;
		return T;
	};
	using EKind = FBSMatchThreat::EKind;
	TArray<FBSMatchThreat> List = {Threat(EKind::Foe, 1.0, 0.0, 3.f), Threat(EKind::Windup, 0.0, 1.0, 9.f), Threat(EKind::Foe, 0.0, 1.0, 2.f),
		Threat(EKind::Boss, -1.0, 0.0, 20.f), Threat(EKind::Foe, 0.0, -1.0, 5.f)};
	BSMatchPlay::PickThreats(List, 3);
	BS_EQ("trois flèches au plus", List.Num(), 3);
	BS_TRUE("le boss d'abord", List[0].Kind == EKind::Boss);
	BS_TRUE("puis le coup qui se prépare", List[1].Kind == EKind::Windup);
	BS_NEAR("le proche derrière lui ne double pas sa flèche", List[2].DistM, 3.f, 1e-6);
	BS_NEAR("pleine de près", BSMatchPlay::ThreatAlpha(2.f), 1.f, 1e-6);
	BS_NEAR("mi-portée", BSMatchPlay::ThreatAlpha(16.f), 0.5f, 1e-5);
	BS_NEAR("jamais invisible", BSMatchPlay::ThreatAlpha(26.f), 0.25f, 1e-6);

	FBSMatchCooldown Dash;
	Dash.Update(1.f, 0.1f);
	BS_NEAR("vitesse inconnue : rien", Dash.Left(), 0.f, 1e-6);
	for (int32 i = 1; i <= 10; ++i) { Dash.Update(1.f - 0.025f * static_cast<float>(i), 0.1f); }
	BS_NEAR("recharge de 4 s, une passée", Dash.Left(), 3.f, 0.02f);
	for (int32 i = 0; i < 100; ++i) { Dash.Update(0.75f, 0.f); }
	BS_NEAR("pause au milieu : le temps restant ne bouge pas", Dash.Left(), 3.f, 0.02f);
	Dash.Update(0.f, 0.1f);
	BS_NEAR("prête", Dash.Left(), 0.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSMatchPlayFantassinTest, "BestSlayer.Match.PlayFantassinStats")
{
	FBSCombatConfig Base;
	Base.MaxHealth = 120.f;
	Base.Armor = 10.f;
	Base.MoveSpeed = 6.f;
	Base.DashCooldown = 1.f;
	Base.DashCooldownMultFloor = 0.4f;
	Base.GravityMultiplier = 2.f;
	Base.PlungeDamage = 20.f;
	Base.PlungeStabDamage = 8.f;
	FBSHeroStats Stats;
	const auto Define = [&Stats](const TCHAR* Name, float Value, float Max, const TCHAR* Kind)
	{
		FBSStatDef Def;
		Def.Name = Name;
		Def.Base = Value;
		Def.Min = 0.f;
		Def.Max = Max;
		Def.Kind = Kind;
		Stats.Define(Def);
	};
	Define(TEXT("max_health"), 100.f, 1000.f, TEXT("normal"));
	Define(TEXT("move_speed_mult"), 1.f, 2.5f, TEXT("normal"));
	Define(TEXT("dash_cooldown_mult"), 1.f, 1e30f, TEXT("haste"));
	Define(TEXT("plunge_damage_mult"), 1.f, 2.f, TEXT("normal"));
	BSMatchPlay::SeatFantassin(Stats, Base);

	const FBSCombatConfig Plain = BSMatchPlay::TuneFantassin(Base, Stats);
	BS_NEAR("sans bonus : ses PV, pas ceux du catalogue", Plain.MaxHealth, 120.f, 1e-3f);
	BS_NEAR("sans bonus : armure gardée même hors du catalogue", Plain.Armor, 10.f, 1e-4f);
	BS_NEAR("sans bonus : vitesse", Plain.MoveSpeed, 6.f, 1e-4f);

	Stats.AddModifier(TEXT("max_health"), EBSStatLayer::Flat, 30.f, TEXT("item:a"));
	Stats.AddModifier(TEXT("move_speed_mult"), EBSStatLayer::Add, 0.1f, TEXT("item:a"));
	Stats.AddModifier(TEXT("plunge_damage_mult"), EBSStatLayer::Add, 0.5f, TEXT("item:a"));
	Stats.AddModifier(TEXT("dash_cooldown_mult"), EBSStatLayer::Mult, 0.35f, TEXT("item:b"));
	const FBSCombatConfig Rich = BSMatchPlay::TuneFantassin(Base, Stats);
	BS_NEAR("PV max", Rich.MaxHealth, 150.f, 1e-3f);
	BS_NEAR("vitesse", Rich.MoveSpeed, 6.6f, 1e-3f);
	BS_NEAR("estoc", Rich.PlungeDamage, 30.f, 1e-3f);
	BS_NEAR("pointe de l'estoc", Rich.PlungeStabDamage, 12.f, 1e-3f);
	BS_NEAR("recharge du dash au plancher", Rich.DashCooldown, 0.4f, 1e-3f);
	BS_NEAR("gravité inchangée", Rich.GravityMultiplier, 2.f, 1e-4f);

	Stats.RemoveSource(TEXT("item:a"));
	BS_NEAR("objet retiré", BSMatchPlay::TuneFantassin(Base, Stats).MaxHealth, 120.f, 1e-3f);
	BS_PASS;
}

BS_TEST(FBSMatchPlayLaunchTest, "BestSlayer.Match.PlayLaunch")
{
	BS_FALSE("la Fonderie a un nom", BSMatchPlay::ArenaName(TEXT("fonderie")) == FString(TEXT("fonderie")));
	BS_FALSE("le Radôme a un nom", BSMatchPlay::ArenaName(TEXT("radome")) == FString(TEXT("radome")));
	BS_FALSE("la Cour a un nom", BSMatchPlay::ArenaName(TEXT("cour")) == FString(TEXT("cour")));
	BS_FALSE("la Cour de jour a un nom", BSMatchPlay::ArenaName(TEXT("cour_jour")) == FString(TEXT("cour_jour")));
	BS_TRUE("arène sans nom : son identifiant", BSMatchPlay::ArenaName(TEXT("autre")) == FString(TEXT("autre")));

	FBSMatchLaunch Launch;
	Launch.Hero = TEXT("severe");
	BS_TRUE("les choix vides ne s'écrivent pas",
		BSMatchPlay::LaunchOptions(Launch) == FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode?BSHero=severe")));
	Launch.Boss = TEXT("astrarique");
	Launch.Mode = TEXT("tranche");
	Launch.Map = TEXT("radome");
	Launch.Difficulty = TEXT("normal");
	Launch.Seed = 12;
	BS_TRUE("tous les choix gardés à la relance", BSMatchPlay::LaunchOptions(Launch)
		== FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode?BSHero=severe?BSBoss=astrarique?BSMode=tranche?BSMap=radome?BSDifficulty=normal?BSSeed=12")));

	BS_TRUE("l'auteur debout signe son coup", BSMatchPlay::StrikerOf(FName(TEXT("faucheur")), FName(TEXT("faucheur")), FName(TEXT("hazard"))) == FString(TEXT("faucheur")));
	BS_TRUE("la zone d'un tireur mort reste la sienne, pas celle du décor", BSMatchPlay::StrikerOf(FName(), FName(TEXT("tireur")), FName(TEXT("hazard"))) == FString(TEXT("tireur")));
	BS_TRUE("un tir de boss mort garde son nom", BSMatchPlay::StrikerOf(FName(), FName(TEXT("astrarique")), FName(TEXT("projectile"))) == FString(TEXT("astrarique")));
	BS_TRUE("tir orphelin sans note : un Tireur", BSMatchPlay::StrikerOf(FName(), FName(), FName(TEXT("projectile"))) == FString(TEXT("tireur")));
	BS_TRUE("un piège reste le décor", BSMatchPlay::StrikerOf(FName(), FName(), FName(TEXT("hazard"))).IsEmpty());

	BS_TRUE("finisher", BSMatchPlay::HitTag(EBSHitTag::Finisher) == FString(TEXT("finisher")));
	BS_TRUE("estoc plongeant et son onde sous la même étiquette",
		BSMatchPlay::HitTag(EBSHitTag::PlungeStab) == BSMatchPlay::HitTag(EBSHitTag::PlungeWave));
	BS_PASS;
}
