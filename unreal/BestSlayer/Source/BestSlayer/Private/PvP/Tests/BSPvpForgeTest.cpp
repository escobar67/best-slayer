// Forge du Débordement : quand elle s'ouvre, ce qu'elle dit quand elle reste fermée, ce qu'un bot achète.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.PvP.Forge; Quit" -unattended -nullrhi
// Cloud : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "../../Hub/Tests/BSForgeTestData.h"
#include "PvP/BSPvpForgeSeat.h"
#include "BSPvpMatchUtil.h"
#include "Core/BSSettingsModel.h"
#ifdef BS_CLOUD_TESTS
#include "BSPvpJsonFixture.h"
#endif

namespace BSPvpForgeTestUtil
{
	inline FBSPvpForgeSeen AtHome()
	{
		FBSPvpForgeSeen Seen;
		Seen.bRunning = true;
		return Seen;
	}
	inline FBSFlatJson Shipped()
	{
		FBSFlatJson J;
#ifdef BS_CLOUD_TESTS
		for (const BSPvpJsonFixture::FEntry& E : BSPvpJsonFixture::Files().at("pvp_forge.json"))
		{
			if (E.Text == nullptr) { J.AddNumber(FString(E.Key), static_cast<float>(E.Number)); }
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/pvp_forge.json")), J, Errors);
#endif
		return J;
	}
	/** Toutes les valeurs d'un héros, pour comparer deux états. */
	inline FString Shape(const FBSHeroStats& Stats)
	{
		FString Out;
		for (const FBSStatValue& V : Stats.All()) { Out = Out + FString::FromInt(FMath::RoundToInt(V.Get() * 1000.f)) + TEXT(" "); }
		return Out;
	}
}

BS_TEST(FBSPvpForgeAccessTest, "BestSlayer.PvP.Forge.Ouverture")
{
	// Arrange
	const FBSFlatJson File = BSPvpForgeTestUtil::Shipped();
	const FBSPvpForgeConfig Cfg = FBSPvpForgeConfig::Load(File);
	BS_TRUE("les deux réglages sont dans le fichier", File.Has(TEXT("calm_s")) && File.Has(TEXT("bot_every_s")) && Cfg.CalmS > 0.f && Cfg.BotEveryS > 0.f);
	const FBSPvpForgeSeen Home = BSPvpForgeTestUtil::AtHome();
	const auto Open = [&Cfg](const FBSPvpForgeSeen& Seen) { return BSPvpForgeRules::Access(Seen, Cfg).IsOpen(); };
	const auto Why = [&Cfg](const FBSPvpForgeSeen& Seen) { return BSPvpForgeRules::WhyClosed(Seen, Cfg); };
	// Act / Assert
	BS_TRUE("ouverte chez soi, sans attendre la fin d'une vague", Open(Home) && Why(Home).IsEmpty());
	FBSPvpForgeSeen Seen = Home;
	Seen.bHome = false;
	BS_TRUE("fermée chez l'adversaire, et c'est dit", !Open(Seen) && Why(Seen) == TEXT("pvp.forge.away"));
	Seen = Home;
	Seen.SinceHurtS = 0.f;
	BS_TRUE("un coup reçu la ferme, et c'est dit", !Open(Seen) && Why(Seen) == TEXT("pvp.forge.hurt"));
	Seen.SinceHurtS = Cfg.CalmS;
	BS_TRUE("elle revient avec le calme", Open(Seen) && Why(Seen).IsEmpty());
	Seen = Home;
	Seen.bAlive = false;
	BS_TRUE("à terre : fermée, le HUD le montre déjà", !Open(Seen) && Why(Seen).IsEmpty());
	Seen = Home;
	Seen.bOver = true;
	BS_TRUE("partie décidée : fermée sans un mot", !Open(Seen) && Why(Seen).IsEmpty());
	BS_TRUE("sans partie : fermée sans un mot", !Open(FBSPvpForgeSeen()) && Why(FBSPvpForgeSeen()).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpForgeBotTest, "BestSlayer.PvP.Forge.AchatsDuBot")
{
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		// Arrange
		BSForgeTestUtil::FForgeRun R(Hero);
		R.Access = BSPvpForgeRules::Access(BSPvpForgeTestUtil::AtHome(), FBSPvpForgeConfig());
		R.Give(0, 0, 0, 0);
		BS_TRUE("bourse vide : il passe son tour", BSPvpForgeRules::NextBuy(R.Build()).IsEmpty());
		R.Give(90000, 900, 900, 20);
		R.Take(TEXT("lame_aiguisee"));
		// Act : il achète comme FBSPvpForge::Step, jusqu'à ne plus rien vouloir
		int32 Track = 0;
		int32 Mutations = 0;
		int32 Enchants = 0;
		int32 Turn = 0;
		for (; Turn < 80; ++Turn)
		{
			const FBSForgeSheet Sheet = R.Build();
			const FString Want = BSPvpForgeRules::NextBuy(Sheet);
			if (Want.IsEmpty()) { break; }
			bool bMutationReady = false;
			for (const FBSForgeSheetRow& Row : Sheet.Rows) { bMutationReady |= Row.Kind == EBSForgeRowKind::Mutation && Row.CanBuy(); }
			const bool bEnchant = Want.Contains(TEXT("|"));
			const bool bTrack = Want.StartsWith(TEXT("track:"));
			BS_TRUE("une mutation passe d'abord", !bMutationReady || (!bEnchant && !bTrack));
			(bEnchant ? Enchants : (bTrack ? Track : Mutations)) += 1;
			BSForgeTestUtil::FTestTill Till(R.Purse);
			const FBSForgeAnswer A = R.Session.Ask(Want, R.Access, R.Stats, Till);
			BS_TRUE("ce qu'il demande lui est accordé et payé", A.bOk && !A.Paid.IsEmpty());
		}
		// Assert
		BS_TRUE("il finit par s'arrêter", Turn < 80);
		const FBSForgeSheet End = R.Build();
		BS_EQ("arme au bout", End.WeaponRank, End.WeaponMax);
		BS_TRUE("rangs, mutation et renfort", Track == End.WeaponMax && Mutations >= 1 && Enchants == 1);
	}
	BS_PASS;
}

BS_TEST(FBSPvpForgeBotFocusTest, "BestSlayer.PvP.Forge.UneVoieDAbord")
{
	// Arrange : de quoi payer trois rangs, un à la fois
	BSForgeTestUtil::FForgeRun R(TEXT("fantassin"));
	R.Access = BSPvpForgeRules::Access(BSPvpForgeTestUtil::AtHome(), FBSPvpForgeConfig());
	R.Give(5000, 90, 90, 0);
	// Act
	const FString First = BSPvpForgeRules::NextBuy(R.Build());
	BSForgeTestUtil::FTestTill Till(R.Purse);
	const FBSForgeAnswer A = R.Session.Ask(First, R.Access, R.Stats, Till);
	const FString Second = BSPvpForgeRules::NextBuy(R.Build());
	// Assert
	BS_TRUE("il pousse la voie commencée", A.bOk && First.StartsWith(TEXT("track:")) && Second == First);
	BS_PASS;
}

namespace BSPvpForgeTestUtil
{
	/** Un combattant de la partie : ce que la progression tient, et sa forge. */
	struct FSeat
	{
		BSItemsTestData::FShipped Shipped;
		FBSHeroStats Stats;
		FBSWallet Purse;
		FBSGameRng Craft;
		TArray<FBSItemDef> Picked;
		FBSForgeSession Session;
		FBSPvpForgeSeat Seat;

		explicit FSeat(bool bAuto = false)
			: Stats(Shipped.FreshStats()), Purse(BSForgeTestUtil::ForgeData().Wallet), Craft(77),
			  Session(BSForgeTestUtil::ForgeData(), FString(TEXT("fantassin")), BSForgeTestUtil::HeroJson(TEXT("fantassin")), 2.5f),
			  Seat(1, bAuto, Session, FBSPvpForgeConfig::Load(BSPvpForgeTestUtil::Shipped()))
		{
			Seat.See(AtHome());
			for (const TCHAR* Id : {TEXT("gold"), TEXT("ferrite"), TEXT("bones"), TEXT("sap")}) { Purse.SetAmount(Id, 0); }
		}
		FBSPvpForgeSeat::FHand Hand() { return {Picked, Stats, Purse, &Craft}; }
		/** Comme la progression : les stats de l'objet se posent, l'objet entre dans la liste. */
		void Take(const FBSItemDef& Item)
		{
			BSForgeTestUtil::ForgeData().Items.StatMap.Apply(Stats, Item.Stats, FString(TEXT("item:")) + Item.Id);
			Picked.Add(Item);
		}
		/** Objets du catalogue, dans l'ordre, jusqu'à la première transformation gagnée. */
		TArray<FBSItemDef> UntilForm()
		{
			const FBSTransformations& All = BSForgeTestUtil::ForgeData().Items.Transformations;
			TArray<FBSItemDef> Out;
			FBSHeroInventory Trial;
			Trial.Configure(BSForgeTestUtil::ForgeData().Items.StatMap, All, TEXT("fantassin"));
			FBSHeroStats Dry = Shipped.FreshStats();
			for (const FBSItemDef& Item : Shipped.Data.Catalog.Items)
			{
				Out.Add(Item);
				if (Trial.Add(Item, Dry, true).Gained.Num() > 0) { break; }
			}
			return Out;
		}
	};
}

BS_TEST(FBSPvpForgeFormsTest, "BestSlayer.PvP.Forge.Transformations")
{
	// Arrange
	BSPvpForgeTestUtil::FSeat P;
	P.Seat.Follow(P.Hand());
	const TArray<FBSItemDef> Items = P.UntilForm();
	// Act
	int32 Gained = 0;
	for (const FBSItemDef& Item : Items)
	{
		P.Take(Item);
		Gained += P.Seat.Follow(P.Hand()).Forms.Num();
	}
	const FString Before = BSPvpForgeTestUtil::Shape(P.Stats);
	// Assert : gagnée une fois, posée une fois
	BS_TRUE("la transformation arrive avec le dernier objet", Gained >= 1);
	BS_EQ("jamais annoncée deux fois", P.Seat.Follow(P.Hand()).Forms.Num(), 0);
	BS_TRUE("rien ne se repose à chaque pas", BSPvpForgeTestUtil::Shape(P.Stats) == Before);
	// Héros recréé : la partie rejoue ses objets, la forge rend le reste
	FBSHeroStats Fresh = P.Shipped.FreshStats();
	for (const FBSItemDef& Item : Items) { BSForgeTestUtil::ForgeData().Items.StatMap.Apply(Fresh, Item.Stats, FString(TEXT("item:")) + Item.Id); }
	FBSPvpForgeSeat::FHand Again{P.Picked, Fresh, P.Purse, &P.Craft};
	const FBSPvpForgeSeat::FNews News = P.Seat.Follow(Again);
	BS_TRUE("stats reposées sans refaire la fête", News.bStats && News.Forms.Num() == 0);
	BS_TRUE("à l'identique", BSPvpForgeTestUtil::Shape(Fresh) == Before);
	BS_PASS;
}

BS_TEST(FBSPvpForgeSeatTest, "BestSlayer.PvP.Forge.AchatEtFermeture")
{
	// Arrange
	BSPvpForgeTestUtil::FSeat P;
	P.Seat.Follow(P.Hand());
	BS_FALSE("bourse vide : rien à montrer", P.Seat.HasOffer(P.Hand()));
	P.Purse.SetAmount(TEXT("gold"), 5000);
	P.Purse.SetAmount(TEXT("ferrite"), 90);
	P.Purse.SetAmount(TEXT("bones"), 90);
	const int32 Old = P.Seat.Stamp();
	P.Seat.Follow(P.Hand());
	BS_TRUE("l'or ramassé rafraîchit la bande", P.Seat.Stamp() != Old && P.Seat.HasOffer(P.Hand()));
	// Act / Assert : achat, puis coup reçu
	const FString Want = BSPvpForgeRules::NextBuy(P.Seat.Look(P.Hand()));
	BSForgeTestUtil::FTestTill Till(P.Purse);
	const FBSForgeAnswer A = P.Seat.Ask(Want, P.Hand(), Till);
	BS_TRUE("achat accordé", A.bOk && !A.Paid.IsEmpty() && P.Purse.Amount(TEXT("gold")) < 5000);
	P.Seat.NoteHurt();
	BS_TRUE("un coup ferme, et le dit", !P.Seat.Access().IsOpen() && P.Seat.WhyClosed() == TEXT("pvp.forge.hurt"));
	BS_TRUE("le repère reste, en gris", P.Seat.HasOffer(P.Hand()));
	BS_FALSE("un achat en plein coup est refusé", P.Seat.Ask(Want, P.Hand(), Till).bOk);
	FBSPvpForgeSeen Seen = BSPvpForgeTestUtil::AtHome();
	P.Seat.See(Seen);
	BS_FALSE("regarder le combattant n'efface pas le coup", P.Seat.Access().IsOpen());
	P.Seat.Age(2.f);
	BS_TRUE("le calme rouvre", P.Seat.Access().IsOpen());
	Seen.bOver = true;
	P.Seat.See(Seen);
	BS_TRUE("partie décidée : fermée, sans repère", !P.Seat.Access().IsOpen() && !P.Seat.HasOffer(P.Hand()));
	BS_PASS;
}

BS_TEST(FBSPvpForgeBotPaceTest, "BestSlayer.PvP.Forge.RythmeDuBot")
{
	// Arrange
	BSPvpForgeTestUtil::FSeat Bot(true);
	BSPvpForgeTestUtil::FSeat Man(false);
	for (BSPvpForgeTestUtil::FSeat* P : {&Bot, &Man})
	{
		P->Seat.Follow(P->Hand());
		P->Purse.SetAmount(TEXT("gold"), 90000);
		P->Purse.SetAmount(TEXT("ferrite"), 900);
		P->Purse.SetAmount(TEXT("bones"), 900);
	}
	// Act : douze secondes
	int32 Bought = 0;
	int32 Alone = 0;
	for (int32 I = 0; I < 12 * 60; ++I)
	{
		Bought += Bot.Seat.BotWant(1.f / 60.f, Bot.Hand()).IsEmpty() ? 0 : 1;
		Alone += Man.Seat.BotWant(1.f / 60.f, Man.Hand()).IsEmpty() ? 0 : 1;
	}
	// Assert
	BS_TRUE("un achat toutes les quatre secondes environ", Bought >= 2 && Bought <= 3);
	BS_EQ("rien n'est acheté à la place du joueur", Alone, 0);
	Bot.Seat.NoteHurt();
	bool bSpent = false;
	for (int32 I = 0; I < 6 * 60; ++I) { bSpent |= !Bot.Seat.BotWant(1.f / 60.f, Bot.Hand()).IsEmpty(); }
	BS_FALSE("un bot frappé ne forge pas", bSpent);
	BS_PASS;
}

BS_TEST(FBSPvpForgeZoneTest, "BestSlayer.PvP.Forge.ButinDeSaMoitie")
{
	// Arrange : des monstres dans les deux moitiés, mêlés dans la même liste
	BSPvpMatchUtil::FWorld W(BSPvpMatchUtil::Setup());
	W.Run(30.f);
	const TArray<FBSPvpMonster> Seen = W.Match.Monsters();
	int32 Mixed = 0;
	for (int32 I = 0; I + 1 < Seen.Num(); ++I) { Mixed += Seen[I].Zone != Seen[I + 1].Zone ? 1 : 0; }
	BS_TRUE("les deux moitiés se suivent dans la liste", Mixed > 0);
	// Act / Assert : chacun rend sa propre moitié, jamais celle du suivant ; le dernier aussi
	for (const FBSPvpMonster& M : Seen)
	{
		EBSPvpTeam Zone = BSDebordementRules::Other(M.Zone);
		BS_TRUE("mort connu", W.Match.OnMonsterKilled(M.Id, 1, &Zone));
		BS_TRUE("sa moitié", Zone == M.Zone);
		BS_TRUE("une seule fois", !W.Match.OnMonsterKilled(M.Id, 1, &Zone));
	}
	BS_PASS;
}

BS_TEST(FBSPvpForgePayTest, "BestSlayer.PvP.Forge.PrimeDeVague")
{
	// Arrange
	FBSPvpWavePay Pay;
	// Act / Assert
	BS_FALSE("avant la première vague, rien", Pay.Close(EBSPvpTeam::Rouge, 0));
	BS_TRUE("vague 1 nettoyée : payée", Pay.Close(EBSPvpTeam::Rouge, 1));
	BS_FALSE("la vague 2 arrive : pas deux fois", Pay.Close(EBSPvpTeam::Rouge, 1));
	BS_TRUE("l'autre équipe, débordée, est payée aussi", Pay.Close(EBSPvpTeam::Bleu, 1));
	BS_TRUE("vague 2 débordée : payée quand la 3 arrive", Pay.Close(EBSPvpTeam::Rouge, 2));
	BS_FALSE("nettoyée en retard : pas deux fois", Pay.Close(EBSPvpTeam::Rouge, 2));
	const TArray<FBSResourceAmount> Kept = BSPvpForgeRules::Useful({{TEXT("gold"), 5}, {TEXT("ash"), 2}, {TEXT("sap"), 1}, {TEXT("dust"), 3}});
	BS_TRUE("cendre et poussière ne tombent pas", Kept.Num() == 2 && Kept[0].Id == TEXT("gold") && Kept[1].Id == TEXT("sap"));
	BS_PASS;
}

BS_TEST(FBSPvpForgeKeysTest, "BestSlayer.PvP.ForgeTouchesDuHeros")
{
	// Toute action de déplacement, de combat ou de caméra des réglages est laissée au héros, et rien d'autre
	const TArray<const TCHAR*>& Ours = BSPvpForgeRules::HeroActions();
	int32 Known = 0;
	for (const FBSInputActionDef& A : BSSettingsModel::Actions())
	{
		const std::string Id = A.Id;
		const bool bHero = FString(A.Group) == TEXT("Déplacement") || FString(A.Group) == TEXT("Combat") || Id.rfind("look_", 0) == 0;
		bool bListed = false;
		for (const TCHAR* Mine : Ours) { bListed = bListed || BSSaveJson::ToUtf8(Mine) == Id; }
		if (bHero != bListed) { std::printf("        action %s\n", A.Id); }
		BS_EQ("action du héros", bListed, bHero);
		Known += bListed ? 1 : 0;
		// Touches de départ : la forge garde ses flèches, ses chiffres et sa croix
		for (const char* Key : {A.Keyboard, A.Gamepad})
		{
			const std::string K = Key;
			BS_FALSE("la forge garde ses touches de départ", bHero && (K == "Left" || K == "Right" || K == "Up" || K == "Down" || K == "One" || K == "Two" || K == "Three" || K.rfind("Gamepad_DPad", 0) == 0));
		}
	}
	BS_EQ("aucun identifiant perdu", Known, Ours.Num());
	// Les vrais réglages, tels que le jeu les lit : départ, puis un gaucher aux flèches qui frappe avec « & » (AZERTY)
	FBSBindings B = BSSettingsModel::DefaultBindings();
	const auto Free = [&B](const char* Key) { return !BSPvpForgeRules::IsHeroKey(Key, BSSettingsModel::Resolve(B, FBSKeyLayout())); };
	for (const char* Key : {"Left", "Right", "Up", "Down", "One", "Two", "Three", "Four", "Nine", "MiddleMouseButton", "Gamepad_DPad_Left", "Gamepad_DPad_Right"})
	{
		if (!Free(Key)) { std::printf("        touche %s\n", Key); }
		BS_TRUE("au départ, la forge garde sa touche", Free(Key));
	}
	BS_FALSE("un déplacement de départ est au héros", Free("W"));
	B.Keys["move_left"].Of(EBSBindSlot::Keyboard) = "Left";
	B.Keys["move_right"].Of(EBSBindSlot::Keyboard) = "Right";
	B.Keys["move_forward"].Of(EBSBindSlot::Keyboard) = "Up";
	B.Keys["move_back"].Of(EBSBindSlot::Keyboard) = "Down";
	B.Keys["skill"].Of(EBSBindSlot::Keyboard) = "Ampersand";
	B.Keys["ultimate"].Of(EBSBindSlot::Gamepad) = "Gamepad_DPad_Left";
	for (const char* Key : {"Left", "Right", "Up", "Down", "One", "Ampersand", "Gamepad_DPad_Left"})
	{
		if (Free(Key)) { std::printf("        touche %s\n", Key); }
		BS_FALSE("réglée sur le héros, elle lui reste", Free(Key));
	}
	const auto Accept = [&B]() { return BSPvpForgeRules::AcceptKey(BSSettingsModel::Resolve(B, FBSKeyLayout())); };
	BS_TRUE("Entrée valide un envoi", Accept() == "Enter");
	B.Keys["jump"].Of(EBSBindSlot::Keyboard) = "Enter";
	BS_TRUE("Entrée au saut : une autre touche valide", Accept() == "BackSpace");
	B.Keys["dash"].Of(EBSBindSlot::Keyboard) = "BackSpace";
	BS_TRUE("elle aussi prise : la suivante", Accept() == "Insert");
	B.Keys["skill"].Of(EBSBindSlot::Keyboard) = "Insert";
	B.Keys["ultimate"].Of(EBSBindSlot::Keyboard) = "End";
	BS_TRUE("toutes prises : aucune, plutôt qu'une touche du héros", Accept().empty());
	BS_TRUE("les autres restent à la forge", Free("Two") && Free("Gamepad_DPad_Right"));
	BS_PASS;
}

#endif
