#include "../../Tests/BSTestMacros.h"
#include "BSNetTestKit.h"
#include "Net/BSNetCode.h"
#include "Net/BSNetLan.h"
#include "Net/BSNetSessions.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSNetSessionsKit
{
	FString Ip(uint32 V)
	{
		return FString::FromInt(static_cast<int32>(V >> 24)) + TEXT(".") + FString::FromInt(static_cast<int32>((V >> 16) & 255)) + TEXT(".")
			+ FString::FromInt(static_cast<int32>((V >> 8) & 255)) + TEXT(".") + FString::FromInt(static_cast<int32>(V & 255));
	}

	FString Swap(const FString& Text, int32 A, int32 B)
	{
		FString Out;
		for (int32 I = 0; I < Text.Len(); ++I) { Out = Out + Text.Mid(I == A ? B : I == B ? A : I, 1); }
		return Out;
	}

	FString Put(const FString& Text, int32 At, const FString& Sign) { return Text.Mid(0, At) + Sign + Text.Mid(At + 1, Text.Len() - At - 1); }

	TArray<uint8> Head(const TArray<uint8>& Bytes, int32 Num)
	{
		TArray<uint8> Out;
		for (int32 I = 0; I < Num; ++I) { Out.Add(Bytes[I]); }
		return Out;
	}

	/** Un salon et ses questions passent par le même fil que le jeu : octets et adresses. */
	FBSNetLanCard Card(const TCHAR* Name, uint32 Serial)
	{
		FBSNetLobby Lobby;
		FBSNetPlayer Host;
		Host.Slot = FBSNetSlots::HostSlot;
		Host.Name = Name;
		Lobby.Players.Add(Host);
		Lobby.Options.Mode = TEXT("full");
		return BSNetSessions::CardOf(Lobby, BSNetTestKit::Build(), false, Serial, {BSNetCode::Make(TEXT("82.64.10.7"), 0)});
	}
}

BS_TEST(FBSNetCodeRoundTest, "BestSlayer.Net.CodeAllerRetour")
{
	using namespace BSNetSessionsKit;
	uint32 Dice = 12345;
	int32 Bad = 0;
	for (int32 I = 0; I < 20000; ++I)
	{
		Dice = Dice * 1664525u + 1013904223u;
		const FString Address = Ip(((Dice >> 8) % 223u + 1u) << 24 | (Dice >> 3 & 0xFFFFFFu));
		const FString Code = BSNetCode::Make(Address, I % BSNetCode::Ports);
		const BSNetCode::FRead Back = BSNetCode::Read(Code);
		Bad += Code.Len() == 9 && Back.IsOk() && Back.Address == Address && Back.PortStep == I % BSNetCode::Ports ? 0 : 1;
	}
	BS_EQ("20000 adresses rendues à l'identique", Bad, 0);
	BS_TRUE("bouts de la plage", BSNetCode::Read(BSNetCode::Make(TEXT("223.255.255.255"), 5)).Address == FString(TEXT("223.255.255.255")) && BSNetCode::Read(BSNetCode::Make(TEXT("1.0.0.0"), 0)).IsOk());
	for (const TCHAR* None : {TEXT("0.0.0.0"), TEXT("239.1.1.1"), TEXT("ami.example"), TEXT("fe80::1"), TEXT("")}) { BS_TRUE("pas de code", BSNetCode::Make(None, 0).IsEmpty()); }
	BS_TRUE("port hors plage : pas de code", BSNetCode::Make(TEXT("192.168.1.20"), 6).IsEmpty() && BSNetCode::Make(TEXT("192.168.1.20"), -1).IsEmpty());
	// Voisins de palier : au moins quatre signes de différence
	const FString A = BSNetCode::Make(TEXT("192.168.1.20"), 0);
	const FString B = BSNetCode::Make(TEXT("192.168.1.21"), 0);
	int32 Apart = 0;
	for (int32 I = 0; I < A.Len(); ++I) { Apart += (*A)[I] != (*B)[I] ? 1 : 0; }
	BS_TRUE("deux postes voisins ne se confondent pas", Apart >= 4);
	BS_PASS;
}

BS_TEST(FBSNetCodeFaultTest, "BestSlayer.Net.CodeFautes")
{
	using namespace BSNetSessionsKit;
	const FString Signs = BSNetCode::Alphabet();
	BS_EQ("31 signes", Signs.Len(), 31);
	for (const TCHAR* Mute : {TEXT("0"), TEXT("O"), TEXT("1"), TEXT("I"), TEXT("L")}) { BS_TRUE("signe ambigu absent", !Signs.Contains(Mute)); }
	int32 Missed = 0;
	int32 Tried = 0;
	for (const TCHAR* Address : {TEXT("192.168.1.20"), TEXT("82.64.10.7"), TEXT("10.0.0.3"), TEXT("100.94.12.7")})
	{
		const FString Code = BSNetCode::Make(Address, 1).Replace(TEXT("-"), TEXT(""));
		for (int32 At = 0; At < 8; ++At)
		{
			for (int32 S = 0; S < Signs.Len(); ++S)
			{
				const FString Wrong = Put(Code, At, Signs.Mid(S, 1));
				if (Wrong == Code) { continue; }
				++Tried;
				Missed += BSNetCode::Read(Wrong).IsOk() ? 1 : 0;
			}
			for (int32 Other = At + 1; Other < 8; ++Other)
			{
				const FString Wrong = Swap(Code, At, Other);
				if (Wrong == Code) { continue; }
				++Tried;
				Missed += BSNetCode::Read(Wrong).IsOk() ? 1 : 0;
			}
		}
	}
	BS_TRUE("un millier de fautes essayées", Tried > 1000);
	BS_EQ("un signe faux ou deux échangés : toujours vu", Missed, 0);
	BS_TRUE("O pour zéro : dit", BSNetCode::Read(TEXT("K7OP-4R2X")).Error == FString(TEXT("code_letters")));
	BS_TRUE("trop court : dit", BSNetCode::Read(TEXT("K7MP-4R")).Error == FString(TEXT("code_length")));
	const FString Code = BSNetCode::Make(TEXT("82.64.10.7"), 0);
	const FString Low = Code.ToLower();
	BS_TRUE("minuscules et espace acceptés", BSNetCode::Read(Low.Replace(TEXT("-"), TEXT(" "))).Address == FString(TEXT("82.64.10.7")));
	BS_TRUE("collé dans une phrase", BSNetCode::Find(FString(TEXT("viens vite : ")) + Low + TEXT(" !")) == Code);
	BS_TRUE("collé seul, sans tiret", BSNetCode::Find(Code.Replace(TEXT("-"), TEXT(""))) == Code);
	BS_TRUE("une phrase n'est pas un code", BSNetCode::Find(TEXT("quatorze serrures dehors, mauvaise nouvelle")).IsEmpty());
	BS_TRUE("épelé sans lettre qui rime", BSNetCode::Spoken(TEXT("K7MP-4R2X")) == FString(TEXT("Kilo 7 Marteau Piston, 4 Rouille 2 Xylophone")));
	for (const TCHAR* Not : {TEXT("192.168.1.20"), TEXT("ami.example"), TEXT("localhost"), TEXT("[fe80::1]:24680"), TEXT("PC-LEA24"), TEXT("maison-pc"), TEXT("gamespc2"), TEXT("SALON24"), TEXT("bureauxx")}) { BS_TRUE("adresse, pas un code", !BSNetCode::IsMeant(Not)); }
	for (const TCHAR* Yes : {TEXT("K7MP-4R2X"), TEXT("k7mp4r2x"), TEXT("K7MP 4R2"), TEXT("K7OP-4R2X")}) { BS_TRUE("voulu comme un code", BSNetCode::IsMeant(Yes)); }
	for (const TCHAR* Both : {TEXT("gamespc2"), TEXT("nasb-maze"), TEXT("bureauxx")}) { BS_TRUE("nom, ou code mal recopié", BSNetCode::IsDoubtful(Both) && !BSNetCode::IsMeant(Both)); }
	for (const TCHAR* Sure : {TEXT("SALON24"), TEXT("maison-pc"), TEXT("PC-LEA24"), TEXT("K7MP-4R2X"), TEXT("ami.example")}) { BS_TRUE("aucun doute", !BSNetCode::IsDoubtful(Sure)); }
	BS_PASS;
}

BS_TEST(FBSNetLanTest, "BestSlayer.Net.PartiesDuReseauLocal")
{
	using namespace BSNetSessionsKit;
	const TArray<uint8> Ask = BSNetLan::Ask(77);
	BS_TRUE("question reconnue, et jamais prise pour la liaison", BSNetLan::IsMine(Ask) && (Ask[0] & 0xF0) != 0xB0);
	FBSNetLanHost Host;
	TArray<uint8> Reply;
	const FBSNetLanCard Mine = Card(TEXT("Léa"), 5);
	int32 Made = 0;
	const auto Tell = [&Mine, &Made]() { ++Made; return Mine; };
	BS_TRUE("réponse", Host.Take(TEXT("192.168.1.9:50000"), Ask, Tell, 0, Reply) && Reply.Num() > 0);
	BS_TRUE("jamais plus longue que la question", Reply.Num() <= Ask.Num());
	FBSNetLanCard Wide = Mine;
	Wide.Name = TEXT("abcdefghijklmnopqrstuvwxyz");
	Wide.Mode = TEXT("abcdefghijklmnopqrstuvwxyz");
	Wide.Marks = {1, 2, 3, 4, 5, 6};
	BS_TRUE("même remplie au plus", BSNetLan::Answer(1, Wide).Num() <= BSNetLan::AskBytes);
	const TArray<uint8> Good = Reply;
	BS_TRUE("question d'Internet : silence", Host.Take(TEXT("82.64.10.7:50000"), Ask, Tell, 0, Reply) && Reply.Num() == 0);
	const TArray<uint8> Short = Head(Ask, 40);
	BS_TRUE("question courte (amplification) : silence", Host.Take(TEXT("192.168.1.9:50000"), Short, Tell, 0, Reply) && Reply.Num() == 0);
	int32 Said = 0;
	for (int32 I = 0; I < 500; ++I)
	{
		Host.Take(TEXT("192.168.1.9:50000"), Ask, Tell, 5000, Reply);
		Said += Reply.Num() > 0 ? 1 : 0;
	}
	BS_EQ("avalanche : dix réponses par seconde à la même adresse", Said, BSNetLan::AnswersPerS);
	BS_EQ("carte fabriquée pour les seules réponses", Made, BSNetLan::AnswersPerS + 1);
	Host.Take(TEXT("192.168.1.9:50001"), Ask, Tell, 5000, Reply);
	BS_EQ("changer de port n'y change rien", Reply.Num(), 0);
	Host.Take(TEXT("192.168.1.10:50000"), Ask, Tell, 5000, Reply);
	BS_TRUE("un poste bavard ne fait pas taire l'hôte pour un autre", Reply.Num() > 0);
	Said = 0;
	for (int32 I = 0; I < 1000; ++I)
	{
		Host.Take(FString(TEXT("10.0.")) + FString::FromInt(I / 250) + TEXT(".") + FString::FromInt(I % 250 + 1) + TEXT(":50000"), Ask, Tell, 7000, Reply);
		Said += Reply.Num() > 0 ? 1 : 0;
	}
	BS_EQ("mille adresses : une limite pour tous", Said, BSNetLan::AnswersPerSAll);
	Host.Take(TEXT("192.168.1.9:50000"), Ask, Tell, 8000, Reply);
	BS_TRUE("la seconde d'après, on répond de nouveau", Reply.Num() > 0);
	const TArray<uint8> Link = {0xB1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
	BS_FALSE("la liaison de partie passe son chemin", Host.Take(TEXT("192.168.1.9:50000"), Link, Tell, 0, Reply));

	FBSNetLanSearch Search;
	Search.Start(77, BSNetTestKit::Build().Protocol, BSNetTestKit::Build().ContentHash);
	BS_TRUE("une question tout de suite", Search.Due(0) && !Search.Due(100) && Search.Due(BSNetLan::AskEveryMs));
	BS_TRUE("réponse retenue", Search.Take(TEXT("192.168.1.20:24680"), Good, 100));
	TArray<FBSNetLanFound> List = Search.List(200);
	BS_TRUE("salon montré", List.Num() == 1 && List[0].Card.Name == FString(TEXT("Léa")) && List[0].Card.Players == 1 && List[0].bSameGame);
	Search.Take(TEXT("100.94.12.7:24680"), Good, 150);
	BS_EQ("même salon par deux cartes réseau : une ligne", Search.List(200).Num(), 1);
	BS_FALSE("réponse à une autre question", Search.Take(TEXT("192.168.1.21:24680"), BSNetLan::Answer(78, Mine), 100));
	BS_FALSE("réponse venue d'Internet", Search.Take(TEXT("82.64.10.7:24680"), Good, 100));
	FBSNetLanCard Other = Card(TEXT("Autre"), 6);
	Other.Protocol += 1;
	Search.Take(TEXT("192.168.1.22:24680"), BSNetLan::Answer(77, Other), 120);
	List = Search.List(200);
	BS_TRUE("autre version : visible, mais après et marquée", List.Num() == 2 && List[0].bSameGame && !List[1].bSameGame);
	for (int32 Cut = 0; Cut < Good.Num(); ++Cut)
	{
		const TArray<uint8> Torn = Head(Good, Cut);
		uint32 Nonce = 0;
		FBSNetLanCard Out;
		BS_FALSE("réponse coupée : refusée", BSNetLan::ReadAnswer(Torn, Nonce, Out));
	}
	BS_EQ("hôte muet : oublié", Search.List(BSNetLan::ForgetMs + 200).Num(), 0);
	const TArray<FString> To = BSNetLan::Targets({TEXT("192.168.1.9"), TEXT("192.168.1.10"), TEXT("100.94.12.7")}, 24680, 6);
	BS_TRUE("deux réseaux, six ports", To.Num() == 12 && To.Contains(TEXT("255.255.255.255:24680")) && To.Contains(TEXT("192.168.1.255:24685")));
	BS_PASS;
}

BS_TEST(FBSNetSessionServiceTest, "BestSlayer.Net.RejoindreParCode")
{
	using namespace BSNetSessionsKit;
	FString Why;
	IBSNetSessionService* Host = BSNetSessions::Make(BSNetTestKit::Config(), Why);
	BS_TRUE("service direct, sans plainte", Host && Why.IsEmpty());
	IBSNetSessionService* Guest = BSNetSessions::Make(BSNetTestKit::Config(), Why);
	const int32 Port = BSNetTestKit::Config().Port;
	const FString Code = Host->CodeOf(TEXT("82.64.10.7"), Port + 2);
	FBSNetWay Way = Guest->Resolve(Code, 0);
	BS_TRUE("code : adresse et port de l'hôte", Way.IsOk() && Way.bByCode && Way.Address == FString(TEXT("82.64.10.7:")) + FString::FromInt(Port + 2));
	BS_TRUE("port choisi à la main : pas de code", Host->CodeOf(TEXT("82.64.10.7"), Port + 40).IsEmpty());
	Way = Guest->Resolve(TEXT("192.168.1.20"), 0);
	BS_TRUE("adresse à l'ancienne : gardée", Way.IsOk() && !Way.bByCode && Way.Address == FString(TEXT("192.168.1.20")));
	BS_TRUE("faute de frappe : rien n'est appelé", !Guest->Resolve(Put(Code, 0, Code.StartsWith(TEXT("K")) ? TEXT("M") : TEXT("K")), 0).IsOk());

	// Même maison : le code d'Internet mène à l'adresse locale, sans passer par la box
	Guest->SearchStart(9, BSNetTestKit::Build());
	TArray<uint8> Ask;
	BS_TRUE("questions envoyées", Guest->SearchTick({TEXT("192.168.1.9")}, 0, Ask).Num() == 12);
	FBSNetLobby Lobby;
	FBSNetPlayer Owner;
	Owner.Slot = FBSNetSlots::HostSlot;
	Lobby.Players.Add(Owner);
	const FBSNetLanCard Mine = BSNetSessions::CardOf(Lobby, BSNetTestKit::Build(), false, 3, {Code});
	TArray<uint8> Reply;
	BS_TRUE("l'hôte répond", Host->HostTake(TEXT("192.168.1.9:50000"), Ask, [&Mine]() { return Mine; }, 0, Reply) && Reply.Num() > 0);
	Guest->SearchTake(TEXT("192.168.1.20:24682"), Reply, 10);
	BS_EQ("salon vu", Guest->Found(20).Num(), 1);
	BS_TRUE("code d'Internet, adresse locale", Guest->Resolve(Code, 20).Address == FString(TEXT("192.168.1.20:24682")));
	Lobby.MaxPlayers = 1;
	BS_TRUE("plein", BSNetSessions::CardOf(Lobby, BSNetTestKit::Build(), false, 3, {}).State == FBSNetLanCard::EState::Full);
	BS_TRUE("en partie", BSNetSessions::CardOf(Lobby, BSNetTestKit::Build(), true, 3, {}).State == FBSNetLanCard::EState::Playing);

	FBSNetConfig Steam = BSNetTestKit::Config();
	Steam.SessionService = TEXT("steam");
	IBSNetSessionService* Kept = BSNetSessions::Make(Steam, Why);
	BS_TRUE("service non branché : direct, et la raison", Kept && Why.Contains(TEXT("steam")) && Kept->Resolve(Code, 0).IsOk());
	delete Host;
	delete Guest;
	delete Kept;
	BS_PASS;
}

#endif
