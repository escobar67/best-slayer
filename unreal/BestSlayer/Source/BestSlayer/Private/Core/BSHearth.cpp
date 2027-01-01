#include "Core/BSHearth.h"
#include "Core/BSLangue.h"

#include <algorithm>

namespace BSHearthDetail
{
	const char* const Key = "foyer";
	const char* const Candle = "bougie";

	/** Bloc du profil, complété sans toucher au profil. */
	FBSSaveValue Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Texte du fichier (écrit en français), dans la langue du joueur. */
	std::string Spoken(const std::string& French) { return BSSaveJson::ToUtf8(BSLangue::Tr(BSSaveJson::FromUtf8(French))); }

	int32 Whole(const FBSSaveValue& V, int32 Fallback = 0)
	{
		return static_cast<int32>(std::clamp<int64>(V.AsInt(Fallback), -2147483647LL, 2147483647LL));
	}

	const FBSSaveValue& WorkOf(const std::string& Genre, const FBSSaveValue& Cfg)
	{
		static const FBSSaveValue None;
		const FBSSaveValue& All = Cfg["ouvrages"];
		for (int32 I = 0; I < All.Num(); ++I)
		{
			if (All.At(I)["id"].AsText() == Genre) { return All.At(I); }
		}
		return None;
	}

	FBSHearthPiece PieceAt(const FBSSaveValue& List, int32 Index, const std::string& Genre)
	{
		FBSHearthPiece Out;
		const FBSSaveValue& P = List.At(Index);
		if (P.IsObject())
		{
			Out.Genre = Genre;
			Out.Index = Index;
			Out.Kind = P["type"].AsText();
			Out.Target = P["cible"].AsText();
			Out.Name = P["nom"].AsText();
			Out.Short = P["court"].AsText();
		}
		return Out;
	}

	/** Premier palier pas encore ouvert ; invalide si l'ouvrage est terminé. */
	FBSHearthPiece NextIn(const std::string& Genre, const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		const FBSSaveValue& List = WorkOf(Genre, Cfg)["paliers"];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			const FBSHearthPiece P = PieceAt(List, I, Genre);
			if (!Hearth["ouvert"].ContainsText(P.Id())) { return P; }
		}
		return FBSHearthPiece();
	}

	bool WinsOnly(const std::string& Genre, const FBSSaveValue& Cfg) { return WorkOf(Genre, Cfg)["victoires_seules"].AsBool(); }

	/** Où en est un ouvrage une fois comptés les paliers déjà payés qui attendent leur tour (paliers_par_partie). */
	struct FAhead
	{
		int32 Ripe = 0;
		int32 Have = 0;
		int32 Cost = 0;
		/** Il reste un palier à payer. */
		bool bRoom = false;
	};

	FAhead Ahead(const std::string& Genre, const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		FAhead Out;
		const FBSSaveValue& List = WorkOf(Genre, Cfg)["paliers"];
		int32 Left = 0;
		for (int32 I = 0; I < List.Num(); ++I) { Left += Hearth["ouvert"].ContainsText(PieceAt(List, I, Genre).Id()) ? 0 : 1; }
		const int32 Paid = Whole(Hearth["payes"][Genre]);
		Out.Have = Whole(Hearth["braises"][Genre]);
		Out.Cost = BSHearth::Cost(Genre, Paid, Cfg);
		while (Out.Ripe < Left && Out.Have >= Out.Cost)
		{
			Out.Have -= Out.Cost;
			Out.Cost = BSHearth::Cost(Genre, Paid + ++Out.Ripe, Cfg);
		}
		Out.bRoom = Out.Ripe < Left;
		return Out;
	}

	/** Ouvrage à qui il manque le moins de braises pour son prochain palier, hors ceux que seule une victoire chauffe. */
	std::string Nearest(const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		std::string Out;
		int32 Least = 0;
		const FBSSaveValue& All = Cfg["ouvrages"];
		for (int32 I = 0; I < All.Num(); ++I)
		{
			const std::string Genre = All.At(I)["id"].AsText();
			const FAhead A = Ahead(Genre, Hearth, Cfg);
			if (!WinsOnly(Genre, Cfg) && A.bRoom && (Out.empty() || A.Cost - A.Have < Least))
			{
				Out = Genre;
				Least = A.Cost - A.Have;
			}
		}
		return Out;
	}

	/** Ouvrage que le joueur attise ; terminé ou non choisi : le plus proche ; vide : tous sont payés. */
	std::string Stoked(const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		const std::string Wanted = Hearth["attise"].AsText();
		return !Wanted.empty() && !WinsOnly(Wanted, Cfg) && Ahead(Wanted, Hearth, Cfg).bRoom ? Wanted : Nearest(Hearth, Cfg);
	}

	/** Ouvre un palier : première lueur et premier voile portés d'office. Settle range les titres. */
	void Open(FBSSaveValue& Hearth, const FBSHearthPiece& P)
	{
		Hearth.EditArray("ouvert").Add(FBSSaveValue(P.Id()));
		if ((P.Kind == "lueur" || P.Kind == "voile") && !Hearth["porte"].Has(P.Kind)) { Hearth.Edit("porte").Set(P.Kind, P.Target); }
	}

	/** Une braise de trop allume la Couronne : chaque bougie garde la partie qui l'a allumée. */
	void Wax(FBSSaveValue& Hearth, const FBSSaveValue& Cfg, FBSHearthReport& Out)
	{
		const int32 Total = Whole(Cfg["bougies"]["nombre"]);
		const int32 Have = Whole(Hearth["cire"]) + 1;
		if (Have < Whole(Cfg["bougies"]["prix"], 1))
		{
			Hearth.Set("cire", Have);
			return;
		}
		Hearth.Set("cire", 0);
		// Les vingt-quatre d'hier ont brûlé toute la nuit : la première de la suivante les remplace
		if (Hearth["bougies"].Num() >= Total) { Hearth.Set("bougies", FBSSaveValue::Array()); }
		const FBSSaveValue& L = Hearth["derniere"];
		FBSSaveValue Sign = FBSSaveValue::Object();
		Sign.Set("heros", L["heros"].AsText());
		Sign.Set("tueur", L["killer"].AsText());
		Sign.Set("gagne", L["result"].AsText() == "won");
		Sign.Set("vague", Whole(L["wave"]));
		Hearth.EditArray("bougies").Add(Sign);
		++Out.Candles;
		if (Hearth["bougies"].Num() >= Total)
		{
			Hearth.Set("nuits", Whole(Hearth["nuits"]) + 1);
			Out.bNight = true;
		}
	}

	/** Pose Count braises. Un ouvrage terminé les laisse passer vers l'ouvrage attisé, puis vers les bougies. */
	void Give(FBSSaveValue& Hearth, const std::string& Wanted, const char* Why, int32 Count, const FBSSaveValue& Cfg, FBSHearthReport& Out)
	{
		for (int32 N = 0; N < Count; ++N)
		{
			std::string Genre = !Wanted.empty() && Ahead(Wanted, Hearth, Cfg).bRoom ? Wanted : Stoked(Hearth, Cfg);
			if (Genre.empty())
			{
				if (Whole(Cfg["bougies"]["nombre"]) <= 0) { return; }
				Genre = Candle;
			}
			FBSHearthEmber* Same = nullptr;
			for (FBSHearthEmber& E : Out.Embers) { if (E.Genre == Genre && E.Why == Why) { Same = &E; } }
			if (Same) { ++Same->Count; }
			else { Out.Embers.push_back(FBSHearthEmber{Genre, Why, 1}); }
			if (Genre == Candle)
			{
				Wax(Hearth, Cfg, Out);
				continue;
			}
			Hearth.Edit("braises").Set(Genre, Whole(Hearth["braises"][Genre]) + 1);
		}
	}

	/** Ouvre les paliers payés, Max au plus : ceux que la partie vient de chauffer d'abord, un par ouvrage à chaque tour. */
	void Kindle(FBSSaveValue& Hearth, const FBSSaveValue& Cfg, int32 Max, FBSHearthReport& Out)
	{
		std::vector<std::string> Order;
		for (const FBSHearthEmber& E : Out.Embers) { Order.push_back(E.Genre); }
		for (int32 I = 0; I < Cfg["ouvrages"].Num(); ++I) { Order.push_back(Cfg["ouvrages"].At(I)["id"].AsText()); }
		for (size_t I = 1; I < Order.size();)
		{
			if (std::find(Order.begin(), Order.begin() + static_cast<std::ptrdiff_t>(I), Order[I]) != Order.begin() + static_cast<std::ptrdiff_t>(I)) { Order.erase(Order.begin() + static_cast<std::ptrdiff_t>(I)); }
			else { ++I; }
		}
		int32 Done = 0;
		for (bool bAny = true; bAny && Done < Max;)
		{
			bAny = false;
			for (const std::string& Genre : Order)
			{
				const FBSHearthPiece P = Genre == Candle ? FBSHearthPiece() : NextIn(Genre, Hearth, Cfg);
				const int32 Paid = Whole(Hearth["payes"][Genre]);
				const int32 Price = BSHearth::Cost(Genre, Paid, Cfg);
				const int32 Have = Whole(Hearth["braises"][Genre]);
				if (Done >= Max || !P.IsValid() || Have < Price) { continue; }
				Hearth.Edit("braises").Set(Genre, Have - Price);
				Hearth.Edit("payes").Set(Genre, Paid + 1);
				Open(Hearth, P);
				Out.Lit.push_back(P);
				++Done;
				bAny = true;
			}
		}
		for (const std::string& Genre : Order) { Out.Waiting += Genre == Candle ? 0 : Ahead(Genre, Hearth, Cfg).Ripe; }
	}

	/** Ce qui est encore « Nouveau » après cette partie : ni essayé, ni trop vieux. */
	void Age(FBSSaveValue& Hearth, const std::vector<std::string>& Tried, bool bPlayed)
	{
		FBSSaveValue Kept = FBSSaveValue::Object();
		const FBSSaveValue& All = Hearth["neuf"];
		for (int32 I = 0; I < All.Num(); ++I)
		{
			const int32 Left = Whole(All.At(I)) - (bPlayed ? 1 : 0);
			if (Left > 0 && std::find(Tried.begin(), Tried.end(), All.KeyAt(I)) == Tried.end()) { Kept.Set(All.KeyAt(I), Left); }
		}
		Hearth.Set("neuf", Kept);
	}

	/** Braises d'or d'une victoire : une partie longue en vaut plus qu'une courte. */
	int32 Gold(int32 Wave, const FBSSaveValue& Cfg)
	{
		int32 Out = 1;
		const FBSSaveValue& Steps = Cfg["or_victoire"];
		for (int32 I = 0; I < Steps.Num(); ++I) { if (Wave >= Whole(Steps.At(I)["vague"])) { Out = Whole(Steps.At(I)["braises"], 1); } }
		return Out;
	}

	/** Paliers renommés depuis : le joueur les garde sous leur nouveau nom, et porte encore ce qu'il portait. */
	void Renamed(FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		if (Hearth["trempe"].IsNumber() && !Hearth.Has("banc")) { Hearth.Set("banc", Whole(Hearth["trempe"])); }
		const FBSSaveValue& Names = Cfg["anciens_noms"];
		FBSSaveValue Kept = FBSSaveValue::Array();
		bool bMoved = false;
		for (int32 I = 0; I < Hearth["ouvert"].Num(); ++I)
		{
			const std::string Id = Hearth["ouvert"].At(I).AsText();
			bMoved |= Names.Has(Id);
			const std::string Now = Names.Has(Id) ? Names[Id].AsText() : Id;
			if (!Kept.ContainsText(Now)) { Kept.Add(FBSSaveValue(Now)); }
		}
		if (!bMoved) { return; }
		Hearth.Set("ouvert", Kept);
		for (const char* Kind : {"lueur", "voile"})
		{
			const std::string Worn = std::string(Kind) + ":" + Hearth["porte"][Kind].AsText();
			if (Names.Has(Worn)) { Hearth.Edit("porte").Set(Kind, Names[Worn].AsText().substr(std::string(Kind).size() + 1)); }
		}
	}

	std::vector<std::string> Split(const std::string& Text)
	{
		std::vector<std::string> Out;
		size_t From = 0;
		while (From < Text.size())
		{
			const size_t Comma = std::min(Text.find(',', From), Text.size());
			if (Comma > From) { Out.push_back(Text.substr(From, Comma - From)); }
			From = Comma + 1;
		}
		return Out;
	}

	void Swap(std::string& Text, const std::string& From, const std::string& To)
	{
		for (size_t At = Text.find(From); At != std::string::npos; At = Text.find(From, At + To.size())) { Text.replace(At, From.size(), To); }
	}

	/** « un Tireur » → « Un Tireur » : les noms commencent par une lettre simple. */
	std::string Raised(std::string Text)
	{
		if (!Text.empty() && Text[0] >= 'a' && Text[0] <= 'z') { Text[0] = static_cast<char>(Text[0] - 'a' + 'A'); }
		return Text;
	}

	/** Sujets dont la Veilleuse peut parler, du plus rare au plus courant. */
	std::vector<std::string> Subjects(const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		const FBSSaveValue& L = Hearth["derniere"];
		const std::string Result = L["result"].AsText();
		const std::string Killer = L["killer"].AsText();
		const int32 Wave = Whole(L["wave"]);
		std::vector<std::string> Out;
		if (Result.empty()) { return {"premier"}; }
		if (Result == "abandoned") { return {"abandon"}; }
		if (L["nuit"].AsBool()) { Out.push_back("nuit"); }
		Out.push_back("partie_" + std::to_string(Whole(Hearth["parties"])));
		if (Result == "won")
		{
			if (L["premiere"].AsBool()) { Out.insert(Out.begin(), "premiere_victoire"); }
			if (Whole(L["banc"]) > 0) { Out.push_back("banc"); }
		}
		if (L["complet"].AsBool()) { Out.push_back("complet"); }
		if (!L["neuf"].AsText().empty()) { Out.push_back("neuf_boss"); }
		if (Result == "won")
		{
			Out.push_back("victoire");
			return Out;
		}
		if (L["secours"].AsBool()) { Out.insert(Out.begin(), "secours"); }
		if (Whole(Hearth["serie_tueur"]) >= 2) { Out.push_back("meme"); }
		// Un sujet sur deux parties : la même mort ne monopolise pas la parole
		const bool bTurn = Whole(Hearth["parties"]) % 2 == 0;
		std::vector<std::string> Often;
		if (L["froide"].AsBool()) { Often.push_back("sans_braise"); }
		if (Whole(L["bougies"]) > 0) { Often.push_back("bougie"); }
		Often.push_back("mort." + Killer);
		if (L["record"].AsBool() && Wave > Whole(Cfg["tot"])) { Often.push_back("record"); }
		if (Wave >= Whole(Cfg["loin"], 7)) { Often.push_back("loin"); }
		if (Wave <= Whole(Cfg["tot"])) { Often.push_back("tot"); }
		if (!L["bosses"].AsText().empty()) { Often.push_back("boss_vaincu"); }
		if (Whole(Hearth["defaites"]) >= 3) { Often.push_back("serie"); }
		if (Whole(L["allumes"]) > 0) { Often.push_back("allume"); }
		if (bTurn) { std::reverse(Often.begin(), Often.end()); }
		if (Whole(Hearth["parties"]) % 3 == 0) { Often.insert(Often.begin(), "general"); }
		Out.insert(Out.end(), Often.begin(), Often.end());
		Out.push_back("general");
		return Out;
	}

	/** Choisit la phrase et la retient : même phrase jusqu'à la partie suivante, et pas de redite avant longtemps. */
	void Speak(FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		const FBSSaveValue& All = Cfg["paroles"];
		FBSSaveValue& Said = Hearth.EditArray("dites");
		int32 Chosen = -1;
		for (const std::string& About : Subjects(Hearth, Cfg))
		{
			std::vector<int32> Fresh;
			for (int32 I = 0; I < All.Num(); ++I)
			{
				bool bSaid = All.At(I)["si"].AsText() != About;
				for (int32 S = 0; S < Said.Num() && !bSaid; ++S) { bSaid = Whole(Said.At(S), -1) == I; }
				if (!bSaid) { Fresh.push_back(I); }
			}
			if (!Fresh.empty())
			{
				Chosen = Fresh[static_cast<size_t>(Whole(Hearth["parties"])) * 7u % Fresh.size()];
				break;
			}
		}
		if (Chosen < 0) { Chosen = Said.Num() > 0 ? Whole(Said.At(0)) : 0; } // tout est dit : la plus ancienne revient
		Said.Add(FBSSaveValue(Chosen));
		while (Said.Num() > std::max(Whole(Cfg["paroles_gardees"], 30), 1)) { Said.RemoveAt(0); }
		Hearth.Set("parole", Chosen);
	}
}

bool BSHearth::IsOn(const FBSSaveValue& Cfg) { return Cfg["ouvrages"].Num() > 0; }

int32 BSHearth::Cost(const std::string& Genre, int32 Paid, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& Own = BSHearthDetail::WorkOf(Genre, Cfg)["couts"];
	const FBSSaveValue& Costs = Own.Num() > 0 ? Own : Cfg["couts"];
	return Costs.Num() == 0 ? 1 : std::max(BSHearthDetail::Whole(Costs.At(std::clamp(Paid, 0, Costs.Num() - 1)), 1), 1);
}

int32 BSHearth::Path(int32 Waves, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& Way = Cfg["chemin"];
	const int32 Late = BSHearthDetail::Whole(Way["tard"], 8);
	int32 Sum = 0;
	for (int32 W = BSHearthDetail::Whole(Way["sans"]) + 1; W <= std::min(Waves, 999); ++W)
	{
		Sum += BSHearthDetail::Whole(W > Late ? Way["points_tard"] : Way["points"], 1);
	}
	return Sum;
}

int32 BSHearth::BenchCount(int32 Taken, int32 Wave, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& Short = Cfg["banc_court"];
	return Wave < BSHearthDetail::Whole(Short["vague"]) ? std::min(Taken, BSHearthDetail::Whole(Short["poincons"])) : Taken;
}

int32 BSHearth::PathPerEmber(const FBSSaveValue& Cfg) { return std::max(BSHearthDetail::Whole(Cfg["chemin"]["par_braise"], 1), 1); }

std::string BSHearth::GenreOf(const std::string& Killer, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& All = Cfg["tueurs"];
	return All[All.Has(Killer) ? Killer : std::string()]["genre"].AsText();
}

FBSSaveValue BSHearthDetail::Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	FBSSaveValue Hearth = Profile[Key];
	const bool bNew = !Hearth.IsObject();
	if (bNew) { Hearth = FBSSaveValue::Object(); }
	Renamed(Hearth, Cfg);
	for (const char* Name : {"braises", "payes", "derniere", "porte", "neuf"}) { Hearth.Edit(Name); }
	for (const char* Name : {"ouvert", "boss", "dites", "graines", "bougies"}) { Hearth.EditArray(Name); }
	for (const char* Name : {"parties", "victoires", "vague_max", "banc", "defaites", "serie_tueur", "chemin", "cire", "nuits"})
	{
		if (!Hearth[Name].IsNumber()) { Hearth.Set(Name, 0); }
	}
	for (const char* Name : {"attise", "chaud", "tueur"})
	{
		if (!Hearth[Name].IsText()) { Hearth.Set(Name, ""); }
	}
	const FBSSaveValue& Stats = Profile["stats"];
	const bool bPlayed = Stats["played"].AsInt() > 0 || Profile["meta"]["pm"].AsInt() > 0 || !Profile["last_multi_match_id"].AsText().empty();
	if (!bNew || !bPlayed || !BSHearth::IsOn(Cfg)) { return Hearth; }

	// Joueur d'avant le Foyer : ce qu'il avait reste à lui, ses victoires passées chauffent déjà la Couronne
	const FBSSaveValue& All = Cfg["ouvrages"];
	for (int32 W = 0; W < All.Num(); ++W)
	{
		const FBSSaveValue& List = All.At(W)["paliers"];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			const FBSHearthPiece P = PieceAt(List, I, All.At(W)["id"].AsText());
			if (P.Kind == "carte" || P.Kind == "arene" || (P.Kind == "mutateur" && Cfg["mutateurs_anciens"].ContainsText(P.Target)))
			{
				Hearth.EditArray("ouvert").Add(FBSSaveValue(P.Id()));
			}
		}
	}
	const int32 Won = Whole(Stats["won"]);
	Hearth.Set("victoires", Won);
	FBSHearthReport Past;
	Give(Hearth, "or", "victoire", std::min(Won, Whole(Cfg["or_repris"])), Cfg, Past);
	Kindle(Hearth, Cfg, 99, Past);
	return Hearth;
}

void BSHearth::Settle(FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	if (!IsOn(Cfg)) { return; }
	const FBSSaveValue Hearth = BSHearthDetail::Block(Profile, Cfg);
	const std::string Title = "titre:";
	for (int32 I = 0; I < Hearth["ouvert"].Num(); ++I)
	{
		const std::string Id = Hearth["ouvert"].At(I).AsText();
		if (Id.compare(0, Title.size(), Title) != 0) { continue; }
		const std::string Name = Id.substr(Title.size());
		if (!Profile["titles"].ContainsText(Name)) { Profile.EditArray("titles").Add(FBSSaveValue(Name)); }
	}
	Profile.Set(BSHearthDetail::Key, Hearth);
}

FBSHearthReport BSHearth::Apply(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	FBSHearthReport Out;
	const std::string Killer = Run["killer"].AsText();
	if (!IsOn(Cfg) || Killer == "duel") { return Out; }
	Settle(Profile, Cfg);
	FBSSaveValue Hearth = Profile[Key];
	const std::string Result = Run["result"].AsText();
	const bool bWon = Result == "won";
	const int32 Wave = Whole(Run["wave"]);
	const std::vector<std::string> Bosses = Split(Run["bosses"].AsText());

	FBSSaveValue Last = FBSSaveValue::Object();
	Last.Set("result", Result);
	Last.Set("wave", Wave);
	Last.Set("heros", Run["hero"].AsText());
	Last.Set("bosses", Run["bosses"].AsText());
	Last.Set("killer", bWon ? std::string() : Killer);
	const int32 Stamps = bWon ? BenchCount(Whole(Run["banc"]), Wave, Cfg) : 0;
	Last.Set("banc", Stamps);
	for (const std::string& Id : Bosses)
	{
		// Trophée : gardé même si la partie est quittée ensuite
		if (!Hearth["boss"].ContainsText(Id))
		{
			Hearth.EditArray("boss").Add(FBSSaveValue(Id));
			Last.Set("neuf", Id);
		}
	}
	Age(Hearth, Split(Run["essais"].AsText()), Result != "abandoned");
	if (Result == "abandoned")
	{
		Hearth.Set("derniere", Last);
		Speak(Hearth, Cfg);
		Profile.Set(Key, Hearth);
		return Out;
	}

	Out.bValid = true;
	Hearth.Set("parties", Whole(Hearth["parties"]) + 1);
	const bool bRecord = Wave > Whole(Hearth["vague_max"]);
	if (bRecord) { Hearth.Set("vague_max", Wave); }
	Last.Set("record", bRecord);

	// Graine déjà jouée : le joueur connaît la partie d'avance, elle paie moitié moins
	const FBSSaveValue Seed = FBSSaveValue(Run["seed"].AsInt());
	for (int32 I = 0; I < Hearth["graines"].Num(); ++I) { Out.bReplayed |= Seed.AsInt() != 0 && Hearth["graines"].At(I).AsInt() == Seed.AsInt(); }
	if (!Out.bReplayed && Seed.AsInt() != 0) { Hearth.EditArray("graines").Add(Seed); }
	while (Hearth["graines"].Num() > Whole(Cfg["graines_gardees"], 50)) { Hearth.EditArray("graines").RemoveAt(0); }
	const int32 Share = Out.bReplayed ? 2 : 1;

	// Chemin : les vagues terminées. Celle où l'on tombe ne compte pas ; ce qui reste sert à la partie suivante
	const int32 Per = PathPerEmber(Cfg);
	const int32 Way = Whole(Hearth["chemin"]) + Path(bWon ? Wave : Wave - 1, Cfg) / Share;
	int32 Walked = Way / Per;
	Hearth.Set("chemin", Way % Per);
	// Les toutes premières chutes prennent toujours : un débutant voit la forge répondre
	if (!bWon && Walked == 0 && Whole(Hearth["parties"]) <= Whole(Cfg["premieres_parties"])) { Walked = 1; }
	Hearth.Set("derniere", Last);

	if (bWon)
	{
		Last.Set("premiere", Whole(Hearth["victoires"]) == 0);
		Hearth.Set("victoires", Whole(Hearth["victoires"]) + 1);
		Hearth.Set("defaites", 0);
		Hearth.Set("serie_tueur", 0);
		Hearth.Set("tueur", "");
		Hearth.Set("chaud", "");
		Give(Hearth, "or", "victoire", (Gold(Wave, Cfg) + Share - 1) / Share, Cfg, Out);
		Give(Hearth, "", "chemin", Walked, Cfg, Out);
	}
	else
	{
		Out.KillerName = Cfg["tueurs"][Cfg["tueurs"].Has(Killer) ? Killer : std::string()]["nom"].AsText();
		Hearth.Set("defaites", Whole(Hearth["defaites"]) + 1);
		Hearth.Set("serie_tueur", !Killer.empty() && Hearth["tueur"].AsText() == Killer ? Whole(Hearth["serie_tueur"]) + 1 : 1);
		Hearth.Set("tueur", Killer);
		const std::string Genre = GenreOf(Killer, Cfg);
		if (Walked > 0)
		{
			const bool bHot = Hearth["chaud"].AsText() == Genre;
			// Une fois sur deux seulement : celui qui tombe toujours pareil voit aussi les autres ouvrages se rallumer
			Hearth.Set("chaud", bHot ? std::string() : Genre);
			Give(Hearth, bHot ? std::string() : Genre, bHot ? "deja_chaud" : "chute", 1, Cfg, Out);
			Give(Hearth, "", "chemin", Walked - 1, Cfg, Out);
		}
	}
	if (!Out.bReplayed)
	{
		Give(Hearth, "", "boss", std::min(static_cast<int32>(Bosses.size()), Whole(Cfg["max_boss"], 3)) * Whole(Cfg["braises_par_boss"], 1), Cfg, Out);
		Give(Hearth, "", "record", bRecord ? 1 : 0, Cfg, Out);
	}
	// La carte de survie tendue après trois chutes de suite : celui qui n'a jamais gagné ne l'attend pas à la Couronne
	const FBSSaveValue& Relief = Cfg["secours"];
	for (int32 I = 0; !bWon && I < Relief.Num(); ++I)
	{
		const FBSHearthPiece Gift = PieceAt(Relief, I, Relief.At(I)["genre"].AsText());
		if (Whole(Hearth["defaites"]) < Whole(Relief.At(I)["defaites"], 3) || Hearth["ouvert"].ContainsText(Gift.Id())) { continue; }
		Open(Hearth, Gift);
		Out.Lit.push_back(Gift);
		Last.Set("secours", true);
		// Tendue par la Veilleuse : elle doit être là, sous ses yeux, à la première offre de la partie suivante
		if (Gift.Kind == "carte" && Relief.At(I)["promise"].AsBool()) { Hearth.Set("promis", Gift.Target); }
	}
	Kindle(Hearth, Cfg, std::max(Whole(Cfg["paliers_par_partie"], 99) - static_cast<int32>(Out.Lit.size()), 0), Out);
	if (Out.Embers.empty())
	{
		Out.WavesShort = 1;
		while (Out.WavesShort < 99 && Whole(Hearth["chemin"]) + Path(Out.WavesShort, Cfg) < Per) { ++Out.WavesShort; }
	}
	Last.Set("froide", Out.Embers.empty());
	Last.Set("bougies", Out.Candles);
	Last.Set("nuit", Out.bNight);

	bool bComplete = false;
	for (const FBSHearthPiece& P : Out.Lit) { bComplete |= !NextIn(P.Genre, Hearth, Cfg).IsValid(); }
	Last.Set("complet", bComplete);
	if (Stamps > Whole(Hearth["banc"]))
	{
		Hearth.Set("banc", Stamps);
		std::vector<int32> Needs;
		const std::vector<FBSHearthPiece> Steps = BenchSteps(Cfg, Needs);
		for (size_t I = 0; I < Steps.size(); ++I)
		{
			if (Needs[I] <= Whole(Hearth["banc"]) && !Hearth["ouvert"].ContainsText(Steps[I].Id()))
			{
				Open(Hearth, Steps[I]);
				Out.Lit.push_back(Steps[I]);
			}
		}
	}
	Last.Set("allumes", static_cast<int32>(Out.Lit.size()));
	for (const FBSHearthPiece& P : Out.Lit)
	{
		if (P.Kind == "carte" || P.Kind == "mutateur" || P.Kind == "arene") { Hearth.Edit("neuf").Set(P.Id(), Whole(Cfg["neuf_parties"], 8)); }
	}

	// Le prochain : d'abord celui qui est déjà payé et attend la partie suivante, sinon le plus proche
	int32 Gap = 0;
	for (int32 W = 0; W < Cfg["ouvrages"].Num(); ++W)
	{
		const std::string Genre = Cfg["ouvrages"].At(W)["id"].AsText();
		const FBSHearthPiece P = NextIn(Genre, Hearth, Cfg);
		const int32 Have = Whole(Hearth["braises"][Genre]);
		const int32 Price = Cost(Genre, Whole(Hearth["payes"][Genre]), Cfg);
		if (!P.IsValid()) { continue; }
		// À manque égal, l'ouvrage attisé passe devant : c'est celui que le joueur choisit
		const int32 Miss = (Price - Have) * 2 - (Genre == Stoked(Hearth, Cfg) ? 1 : 0);
		if (!Out.Next.IsValid() || Miss < Gap)
		{
			Out.Next = P;
			Out.NextHave = Have;
			Out.NextCost = Price;
			Gap = Miss;
		}
	}
	Hearth.Set("derniere", Last);
	Speak(Hearth, Cfg);
	Profile.Set(Key, Hearth);
	Settle(Profile, Cfg); // les titres ouverts rejoignent ceux du joueur
	return Out;
}

FBSHearthCrown BSHearth::Crown(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	FBSHearthCrown Out;
	const FBSSaveValue& Hearth = Profile[Key];
	const FBSSaveValue& List = Hearth["bougies"];
	Out.Total = Whole(Cfg["bougies"]["nombre"]);
	Out.Cost = Whole(Cfg["bougies"]["prix"], 1);
	Out.Have = Whole(Hearth["cire"]);
	Out.Nights = Whole(Hearth["nuits"]);
	const FBSSaveValue& Foes = Cfg["tueurs"];
	for (int32 I = 0; I < List.Num(); ++I)
	{
		const std::string Killer = List.At(I)["tueur"].AsText();
		Out.Lit.push_back(FBSHearthCandle{List.At(I)["heros"].AsText(), List.At(I)["gagne"].AsBool() ? std::string() : Foes[Foes.Has(Killer) ? Killer : std::string()]["nom"].AsText(), Whole(List.At(I)["vague"])});
	}
	Out.bOpen = Out.Total > 0 && (Out.Nights > 0 || Out.Have > 0 || !Out.Lit.empty() || Stoked(Hearth, Cfg).empty());
	return Out;
}

std::vector<FBSHearthWork> BSHearth::Works(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	std::vector<FBSHearthWork> Out;
	const FBSSaveValue& Hearth = Profile[Key];
	const FBSSaveValue& All = Cfg["ouvrages"];
	const std::string Hot = Stoked(Hearth, Cfg);
	for (int32 W = 0; W < All.Num(); ++W)
	{
		const FBSSaveValue& Src = All.At(W);
		FBSHearthWork Work;
		Work.Genre = Src["id"].AsText();
		Work.Label = Src["nom"].AsText();
		Work.Name = Src["ouvrage"].AsText();
		Work.Color = Src["couleur"].AsText();
		Work.How = Src["lu"].AsText();
		Work.Total = Src["paliers"].Num();
		for (int32 I = 0; I < Work.Total; ++I)
		{
			Work.Pieces.push_back(PieceAt(Src["paliers"], I, Work.Genre));
			Work.Owned.push_back(Hearth["ouvert"].ContainsText(Work.Pieces.back().Id()));
			Work.Lit += Work.Owned.back() ? 1 : 0;
		}
		Work.Have = Whole(Hearth["braises"][Work.Genre]);
		Work.bWinsOnly = WinsOnly(Work.Genre, Cfg);
		Work.Cost = Work.Lit < Work.Total ? Cost(Work.Genre, Whole(Hearth["payes"][Work.Genre]), Cfg) : 0;
		Work.bStoked = Work.Genre == Hot;
		Out.push_back(Work);
	}
	return Out;
}

std::vector<FBSHearthPiece> BSHearth::BenchSteps(const FBSSaveValue& Cfg, std::vector<int32>& OutStamps)
{
	std::vector<FBSHearthPiece> Out;
	OutStamps.clear();
	for (int32 I = 0; I < Cfg["banc"].Num(); ++I)
	{
		Out.push_back(BSHearthDetail::PieceAt(Cfg["banc"], I, std::string()));
		OutStamps.push_back(BSHearthDetail::Whole(Cfg["banc"].At(I)["poincons"]));
	}
	return Out;
}

std::vector<std::string> BSHearth::Locked(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	std::vector<std::string> Out;
	const FBSSaveValue& All = Cfg["ouvrages"];
	for (int32 W = 0; W < All.Num(); ++W)
	{
		const FBSSaveValue& List = All.At(W)["paliers"];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			const std::string Target = List.At(I)["cible"].AsText();
			if (List.At(I)["type"].AsText() == Kind && !Owns(Kind, Target, Profile)) { Out.push_back(Target); }
		}
	}
	return Out;
}

bool BSHearth::Owns(const std::string& Kind, const std::string& Target, const FBSSaveValue& Profile)
{
	return Profile[BSHearthDetail::Key]["ouvert"].ContainsText(Kind + ":" + Target);
}

bool BSHearth::IsNew(const std::string& Kind, const std::string& Target, const FBSSaveValue& Profile)
{
	return Profile[BSHearthDetail::Key]["neuf"][Kind + ":" + Target].AsInt() > 0;
}

std::string BSHearth::Promised(const FBSSaveValue& Profile)
{
	return Profile[BSHearthDetail::Key]["promis"].AsText();
}

int32 BSHearth::PromiseRank(const std::string& Target, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& All = Cfg["secours"];
	for (int32 I = 0; !Target.empty() && I < All.Num(); ++I) { if (All.At(I)["cible"].AsText() == Target) { return I + 1; } }
	return 0;
}

std::string BSHearth::PromiseAt(int32 Rank, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& All = Cfg["secours"];
	return Rank >= 1 && Rank <= All.Num() && All.At(Rank - 1)["type"].AsText() == "carte" ? All.At(Rank - 1)["cible"].AsText() : std::string();
}

bool BSHearth::HasWon(const FBSSaveValue& Profile)
{
	return Profile[BSHearthDetail::Key]["victoires"].AsInt() > 0 || Profile["stats"]["won"].AsInt() > 0;
}

void BSHearth::Stoke(FBSSaveValue& Profile, const std::string& Genre, const FBSSaveValue& Cfg)
{
	Settle(Profile, Cfg);
	FBSSaveValue Hearth = Profile[BSHearthDetail::Key];
	const bool bKnown = BSHearthDetail::WorkOf(Genre, Cfg).IsObject();
	Hearth.Set("attise", bKnown && !BSHearthDetail::WinsOnly(Genre, Cfg) && Hearth["attise"].AsText() != Genre ? Genre : std::string());
	Profile.Set(BSHearthDetail::Key, Hearth);
}

void BSHearth::Wear(FBSSaveValue& Profile, const std::string& Kind, const std::string& Target)
{
	if ((Kind != "lueur" && Kind != "voile") || !Owns(Kind, Target, Profile)) { return; }
	FBSSaveValue& Worn = Profile.Edit(BSHearthDetail::Key).Edit("porte");
	Worn.Set(Kind, Worn[Kind].AsText() == Target ? std::string() : Target);
}

std::vector<std::string> BSHearth::WornColors(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	std::vector<std::string> Out;
	const std::string Target = Profile[BSHearthDetail::Key]["porte"][Kind].AsText();
	if (Target.empty()) { return Out; }
	const FBSSaveValue& Look = Cfg[Kind == "voile" ? "voiles" : "lueurs"][Target];
	if (Look["couleur"].IsText()) { Out.push_back(Look["couleur"].AsText()); }
	for (int32 I = 0; I < Look["couleurs"].Num(); ++I) { Out.push_back(Look["couleurs"].At(I).AsText()); }
	return Out;
}

std::string BSHearth::Line(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	const FBSSaveValue& Hearth = Profile[Key];
	const FBSSaveValue& All = Cfg["paroles"];
	std::string Out;
	if (Hearth["parole"].IsNumber()) { Out = Spoken(All.At(Whole(Hearth["parole"]))["dit"].AsText()); }
	else
	{
		for (int32 I = 0; I < All.Num() && Out.empty(); ++I)
		{
			const std::string About = All.At(I)["si"].AsText();
			if (About == (Hearth["ouvert"].Num() > 0 ? "general" : "premier")) { Out = Spoken(All.At(I)["dit"].AsText()); }
		}
	}
	const FBSSaveValue& L = Hearth["derniere"];
	const FBSSaveValue& Foes = Cfg["tueurs"];
	const std::string Killer = Spoken(Foes[Foes.Has(L["killer"].AsText()) ? L["killer"].AsText() : std::string()]["nom"].AsText());
	const std::vector<std::string> Bosses = Split(L["bosses"].AsText());
	const std::string Boss = Spoken(Foes[!L["neuf"].AsText().empty() ? L["neuf"].AsText() : (Bosses.empty() ? std::string() : Bosses.back())]["nom"].AsText());
	Swap(Out, "{vague}", std::to_string(Whole(L["wave"])));
	Swap(Out, "{tueur}", Killer);
	Swap(Out, "{Tueur}", Raised(Killer));
	// En tête de phrase, la majuscule
	Swap(Out, "{boss}", Out.compare(0, 6, "{boss}") == 0 ? Raised(Boss) : Boss);
	return Out;
}
