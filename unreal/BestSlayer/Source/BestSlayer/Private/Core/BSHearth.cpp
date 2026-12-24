#include "Core/BSHearth.h"

#include <algorithm>

namespace BSHearthDetail
{
	const char* const Key = "foyer";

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

	/** Braises reçues par un ouvrage, tous paliers payés compris : le plus petit nombre est le plus froid. */
	int32 Heat(const std::string& Genre, const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		int32 Sum = Whole(Hearth["braises"][Genre]);
		for (int32 I = 0; I < Whole(Hearth["payes"][Genre]); ++I) { Sum += BSHearth::Cost(I, Cfg); }
		return Sum;
	}

	std::string Coldest(const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		std::string Out;
		int32 Least = 0;
		const FBSSaveValue& All = Cfg["ouvrages"];
		for (int32 I = 0; I < All.Num(); ++I)
		{
			const std::string Genre = All.At(I)["id"].AsText();
			const int32 H = Heat(Genre, Hearth, Cfg);
			if (NextIn(Genre, Hearth, Cfg).IsValid() && (Out.empty() || H < Least))
			{
				Out = Genre;
				Least = H;
			}
		}
		return Out;
	}

	/** Ouvrage que le joueur attise ; terminé ou non choisi : le plus froid. */
	std::string Stoked(const FBSSaveValue& Hearth, const FBSSaveValue& Cfg)
	{
		const std::string Wanted = Hearth["attise"].AsText();
		return !Wanted.empty() && NextIn(Wanted, Hearth, Cfg).IsValid() ? Wanted : Coldest(Hearth, Cfg);
	}

	/** Ouvre un palier : titre rangé avec les autres titres, première lueur et premier voile portés d'office. */
	void Open(FBSSaveValue& Profile, FBSSaveValue& Hearth, const FBSHearthPiece& P)
	{
		Hearth.EditArray("ouvert").Add(FBSSaveValue(P.Id()));
		if (P.Kind == "titre" && !Profile["titles"].ContainsText(P.Target)) { Profile.EditArray("titles").Add(FBSSaveValue(P.Target)); }
		if ((P.Kind == "lueur" || P.Kind == "voile") && !Hearth["porte"].Has(P.Kind)) { Hearth.Edit("porte").Set(P.Kind, P.Target); }
	}

	void Drop(FBSSaveValue& Profile, FBSSaveValue& Hearth, std::string Genre, const char* Why, const FBSSaveValue& Cfg, FBSHearthReport& Out)
	{
		// Un ouvrage terminé laisse passer la braise vers l'ouvrage attisé
		if (!NextIn(Genre, Hearth, Cfg).IsValid()) { Genre = Stoked(Hearth, Cfg); }
		if (Genre.empty()) { return; }
		Out.Embers.push_back(FBSHearthEmber{Genre, Why});
		const int32 Paid = Whole(Hearth["payes"][Genre]);
		const int32 Have = Whole(Hearth["braises"][Genre]) + 1;
		if (Have < BSHearth::Cost(Paid, Cfg))
		{
			Hearth.Edit("braises").Set(Genre, Have);
			return;
		}
		Hearth.Edit("braises").Set(Genre, 0);
		Hearth.Edit("payes").Set(Genre, Paid + 1);
		const FBSHearthPiece P = NextIn(Genre, Hearth, Cfg);
		Open(Profile, Hearth, P);
		Out.Lit.push_back(P);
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
		if (Whole(Hearth["serie_tueur"]) >= 2) { Out.push_back("meme"); }
		// Un sujet sur deux parties : la même mort ne monopolise pas la parole
		const bool bTurn = Whole(Hearth["parties"]) % 2 == 0;
		std::vector<std::string> Often;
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

int32 BSHearth::Cost(int32 Paid, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& Costs = Cfg["couts"];
	return Costs.Num() == 0 ? 1 : std::max(BSHearthDetail::Whole(Costs.At(std::clamp(Paid, 0, Costs.Num() - 1)), 1), 1);
}

std::string BSHearth::GenreOf(const std::string& Killer, const FBSSaveValue& Cfg)
{
	const FBSSaveValue& All = Cfg["tueurs"];
	return All[All.Has(Killer) ? Killer : std::string()]["genre"].AsText();
}

FBSSaveValue BSHearth::Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	FBSSaveValue Hearth = Profile[Key];
	const bool bNew = !Hearth.IsObject();
	if (bNew) { Hearth = FBSSaveValue::Object(); }
	Renamed(Hearth, Cfg);
	for (const char* Name : {"braises", "payes", "derniere", "porte"}) { Hearth.Edit(Name); }
	for (const char* Name : {"ouvert", "boss", "dites"}) { Hearth.EditArray(Name); }
	for (const char* Name : {"parties", "victoires", "vague_max", "banc", "defaites", "serie_tueur"})
	{
		if (!Hearth[Name].IsNumber()) { Hearth.Set(Name, 0); }
	}
	for (const char* Name : {"attise", "chaud", "tueur"})
	{
		if (!Hearth[Name].IsText()) { Hearth.Set(Name, ""); }
	}
	const FBSSaveValue& Stats = Profile["stats"];
	const bool bPlayed = Stats["played"].AsInt() > 0 || Profile["meta"]["pm"].AsInt() > 0 || !Profile["last_multi_match_id"].AsText().empty();
	if (!bNew || !bPlayed || !IsOn(Cfg)) { return Hearth; }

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
	FBSSaveValue Copy = Profile;
	FBSHearthReport Past;
	for (int32 I = 0; I < std::min(Won, Whole(Cfg["or_repris"])); ++I) { Drop(Copy, Hearth, "or", "victoire", Cfg, Past); }
	return Hearth;
}

FBSHearthReport BSHearth::Apply(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg)
{
	using namespace BSHearthDetail;
	FBSHearthReport Out;
	const std::string Killer = Run["killer"].AsText();
	if (!IsOn(Cfg) || Killer == "duel") { return Out; }
	FBSSaveValue Hearth = Block(Profile, Cfg);
	const std::string Result = Run["result"].AsText();
	const bool bWon = Result == "won";
	const int32 Wave = Whole(Run["wave"]);
	const std::vector<std::string> Bosses = Split(Run["bosses"].AsText());

	FBSSaveValue Last = FBSSaveValue::Object();
	Last.Set("result", Result);
	Last.Set("wave", Wave);
	Last.Set("bosses", Run["bosses"].AsText());
	Last.Set("killer", bWon ? std::string() : Killer);
	Last.Set("banc", bWon ? Whole(Run["banc"]) : 0);
	for (const std::string& Id : Bosses)
	{
		// Trophée : gardé même si la partie est quittée ensuite
		if (!Hearth["boss"].ContainsText(Id))
		{
			Hearth.EditArray("boss").Add(FBSSaveValue(Id));
			Last.Set("neuf", Id);
		}
	}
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
	const int32 Rushed = !bWon && Wave <= 1 && !bRecord ? Whole(Hearth["expediees"]) + 1 : 0;
	Hearth.Set("expediees", Rushed);
	Out.bRushed = Cfg.Has("max_expediees") && Rushed > Whole(Cfg["max_expediees"]);

	if (bWon)
	{
		Last.Set("premiere", Whole(Hearth["victoires"]) == 0);
		Hearth.Set("victoires", Whole(Hearth["victoires"]) + 1);
		Hearth.Set("defaites", 0);
		Hearth.Set("serie_tueur", 0);
		Hearth.Set("tueur", "");
		Hearth.Set("chaud", "");
		Drop(Profile, Hearth, "or", "victoire", Cfg, Out);
	}
	else
	{
		Out.KillerName = Cfg["tueurs"][Cfg["tueurs"].Has(Killer) ? Killer : std::string()]["nom"].AsText();
		Hearth.Set("defaites", Whole(Hearth["defaites"]) + 1);
		Hearth.Set("serie_tueur", !Killer.empty() && Hearth["tueur"].AsText() == Killer ? Whole(Hearth["serie_tueur"]) + 1 : 1);
		Hearth.Set("tueur", Killer);
		const std::string Genre = GenreOf(Killer, Cfg);
		const bool bHot = Hearth["chaud"].AsText() == Genre;
		// Une fois sur deux seulement : celui qui tombe toujours pareil voit aussi les autres ouvrages se rallumer
		Hearth.Set("chaud", bHot ? std::string() : Genre);
		// Mourir exprès dès la première vague, en boucle, ne rallume rien : les premières fois seulement
		if (!Out.bRushed) { Drop(Profile, Hearth, bHot ? Stoked(Hearth, Cfg) : Genre, bHot ? "deja_chaud" : "chute", Cfg, Out); }
	}
	const int32 Most = std::max(Whole(Cfg["max_par_partie"], 3), 1);
	const auto HasRoom = [&Out, Most]() { return static_cast<int32>(Out.Embers.size()) < Most; };
	const int32 ByBoss = std::min(static_cast<int32>(Bosses.size()), Whole(Cfg["max_boss"], 2));
	for (int32 I = 0; I < ByBoss && HasRoom(); ++I) { Drop(Profile, Hearth, Stoked(Hearth, Cfg), "boss", Cfg, Out); }
	if (bRecord && HasRoom()) { Drop(Profile, Hearth, Stoked(Hearth, Cfg), "record", Cfg, Out); }

	bool bComplete = false;
	for (const FBSHearthPiece& P : Out.Lit) { bComplete |= !NextIn(P.Genre, Hearth, Cfg).IsValid(); }
	Last.Set("complet", bComplete);
	if (bWon && Whole(Run["banc"]) > Whole(Hearth["banc"]))
	{
		Hearth.Set("banc", Whole(Run["banc"]));
		std::vector<int32> Needs;
		const std::vector<FBSHearthPiece> Steps = BenchSteps(Cfg, Needs);
		for (size_t I = 0; I < Steps.size(); ++I)
		{
			if (Needs[I] <= Whole(Hearth["banc"]) && !Hearth["ouvert"].ContainsText(Steps[I].Id()))
			{
				Open(Profile, Hearth, Steps[I]);
				Out.Lit.push_back(Steps[I]);
			}
		}
	}
	Last.Set("allumes", static_cast<int32>(Out.Lit.size()));

	int32 Gap = 0;
	for (int32 W = 0; W < Cfg["ouvrages"].Num(); ++W)
	{
		const std::string Genre = Cfg["ouvrages"].At(W)["id"].AsText();
		const FBSHearthPiece P = NextIn(Genre, Hearth, Cfg);
		const int32 Have = Whole(Hearth["braises"][Genre]);
		const int32 Price = Cost(Whole(Hearth["payes"][Genre]), Cfg);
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
		Work.Cost = Work.Lit < Work.Total ? Cost(Whole(Hearth["payes"][Work.Genre]), Cfg) : 0;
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

bool BSHearth::HasWon(const FBSSaveValue& Profile)
{
	return Profile[BSHearthDetail::Key]["victoires"].AsInt() > 0 || Profile["stats"]["won"].AsInt() > 0;
}

void BSHearth::Stoke(FBSSaveValue& Profile, const std::string& Genre, const FBSSaveValue& Cfg)
{
	FBSSaveValue Hearth = Block(Profile, Cfg);
	const bool bKnown = BSHearthDetail::WorkOf(Genre, Cfg).IsObject();
	Hearth.Set("attise", bKnown && Hearth["attise"].AsText() != Genre ? Genre : std::string());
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
	if (Hearth["parole"].IsNumber()) { Out = All.At(Whole(Hearth["parole"]))["dit"].AsText(); }
	else
	{
		for (int32 I = 0; I < All.Num() && Out.empty(); ++I)
		{
			const std::string About = All.At(I)["si"].AsText();
			if (About == (Hearth["ouvert"].Num() > 0 ? "general" : "premier")) { Out = All.At(I)["dit"].AsText(); }
		}
	}
	const FBSSaveValue& L = Hearth["derniere"];
	const FBSSaveValue& Foes = Cfg["tueurs"];
	const std::string Killer = Foes[Foes.Has(L["killer"].AsText()) ? L["killer"].AsText() : std::string()]["nom"].AsText();
	const std::vector<std::string> Bosses = Split(L["bosses"].AsText());
	const std::string Boss = Foes[!L["neuf"].AsText().empty() ? L["neuf"].AsText() : (Bosses.empty() ? std::string() : Bosses.back())]["nom"].AsText();
	Swap(Out, "{vague}", std::to_string(Whole(L["wave"])));
	Swap(Out, "{tueur}", Killer);
	Swap(Out, "{Tueur}", Raised(Killer));
	// En tête de phrase, la majuscule
	Swap(Out, "{boss}", Out.compare(0, 6, "{boss}") == 0 ? Raised(Boss) : Boss);
	return Out;
}
