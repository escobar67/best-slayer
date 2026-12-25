#include "Net/BSNetLan.h"

#include "Net/BSNetCode.h"
#include "Net/BSNetHandshake.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetWire.h"

namespace BSNetLanImpl
{
	/** « BSlan » : le premier octet n'est jamais celui de la liaison de partie (0xB0 à 0xBF). */
	constexpr int32 Tag[5] = {0x42, 0x53, 0x6C, 0x61, 0x6E};
	constexpr int32 KindAsk = 1;
	constexpr int32 KindAnswer = 2;
	constexpr int32 ContentLen = 12;
	constexpr int32 SeenMax = 32;

	FBSNetWriter Head(int32 Kind, uint32 Nonce)
	{
		FBSNetWriter W;
		for (const int32 Byte : Tag) { W.U8(Byte); }
		W.U8(Kind);
		W.U32(Nonce);
		return W;
	}

	bool ReadHead(FBSNetReader& R, int32 Kind, uint32& OutNonce)
	{
		for (const int32 Byte : Tag)
		{
			if (R.U8() != Byte) { return false; }
		}
		const bool bKind = R.U8() == Kind;
		OutNonce = R.U32();
		return bKind && R.Ok();
	}

	bool IsNear(const FString& From)
	{
		const BSNetAddress::FTarget Target = BSNetAddress::Parse(From, 1024);
		if (!Target.IsOk()) { return false; }
		const BSNetAddress::EKind Kind = BSNetAddress::KindOf(Target.Address);
		return Kind != BSNetAddress::EKind::None && Kind != BSNetAddress::EKind::Public;
	}
}

bool BSNetLan::IsMine(const TArray<uint8>& Bytes)
{
	if (Bytes.Num() < 10) { return false; }
	for (int32 I = 0; I < 5; ++I)
	{
		if (static_cast<int32>(Bytes[I]) != BSNetLanImpl::Tag[I]) { return false; }
	}
	return true;
}

TArray<uint8> BSNetLan::Ask(uint32 Nonce)
{
	FBSNetWriter W = BSNetLanImpl::Head(BSNetLanImpl::KindAsk, Nonce);
	while (W.Bytes.Num() < AskBytes) { W.U8(0); }
	return W.Bytes;
}

bool BSNetLan::ReadAsk(const TArray<uint8>& Bytes, uint32& OutNonce)
{
	FBSNetReader R(Bytes);
	return Bytes.Num() == AskBytes && BSNetLanImpl::ReadHead(R, BSNetLanImpl::KindAsk, OutNonce);
}

TArray<uint8> BSNetLan::Answer(uint32 Nonce, const FBSNetLanCard& Card)
{
	FBSNetWriter W = BSNetLanImpl::Head(BSNetLanImpl::KindAnswer, Nonce);
	W.U16(Card.Protocol);
	W.U32(Card.Serial);
	W.U8(static_cast<int32>(Card.State));
	W.U8(Card.Players);
	W.U8(Card.MaxPlayers);
	W.Text(Card.Content.Mid(0, BSNetLanImpl::ContentLen));
	W.Text(BSNetName::Clean(Card.Name));
	W.Text(Card.Mode.Mid(0, 24));
	const int32 Count = FMath::Min(Card.Marks.Num(), MarksMax);
	W.U8(Count);
	for (int32 I = 0; I < Count; ++I) { W.U32(Card.Marks[I]); }
	return W.Bytes;
}

bool BSNetLan::ReadAnswer(const TArray<uint8>& Bytes, uint32& OutNonce, FBSNetLanCard& Out)
{
	Out = FBSNetLanCard();
	FBSNetReader R(Bytes);
	if (Bytes.Num() > AskBytes || !BSNetLanImpl::ReadHead(R, BSNetLanImpl::KindAnswer, OutNonce)) { return false; }
	Out.Protocol = R.U16();
	Out.Serial = R.U32();
	const int32 State = R.U8();
	Out.Players = R.U8();
	Out.MaxPlayers = R.U8();
	Out.Content = R.Text(BSNetLanImpl::ContentLen);
	Out.Name = BSNetName::Clean(R.Text(64)); // vient d'un inconnu : nettoyé ici aussi
	Out.Mode = R.Text(24);
	const int32 Count = R.U8();
	if (!R.Ok() || State > 2 || Count > MarksMax || Out.MaxPlayers < 1 || Out.MaxPlayers > 8 || Out.Players > Out.MaxPlayers) { return false; }
	Out.State = static_cast<FBSNetLanCard::EState>(State);
	for (int32 I = 0; I < Count; ++I) { Out.Marks.Add(R.U32()); }
	return R.Ok(); // une version plus récente peut en dire plus à la suite
}

TArray<FString> BSNetLan::Targets(const TArray<FString>& Mine, int32 Port, int32 Ports)
{
	TArray<FString> Hosts;
	Hosts.Add(TEXT("255.255.255.255"));
	for (const FString& Address : Mine)
	{
		if (BSNetAddress::KindOf(Address) != BSNetAddress::EKind::Private) { continue; }
		int32 Cut = Address.Len();
		while (Cut > 0 && (*Address)[Cut - 1] != TEXT('.')) { --Cut; }
		const FString Wide = Address.Mid(0, Cut) + TEXT("255"); // masque des box : /24
		if (!Hosts.Contains(Wide)) { Hosts.Add(Wide); }
	}
	TArray<FString> Out;
	for (const FString& Where : Hosts)
	{
		for (int32 I = 0; I < Ports; ++I) { Out.Add(Where + TEXT(":") + FString::FromInt(Port + I)); }
	}
	return Out;
}

bool FBSNetLanHost::Take(const FString& From, const TArray<uint8>& Bytes, TFunctionRef<FBSNetLanCard()> Card, int64 NowMs, TArray<uint8>& OutReply)
{
	OutReply.Reset();
	if (!BSNetLan::IsMine(Bytes)) { return false; }
	uint32 Nonce = 0;
	if (!BSNetLanImpl::IsNear(From) || !BSNetLan::ReadAsk(Bytes, Nonce)) { return true; }
	if (WindowMs < 0 || NowMs - WindowMs >= 1000)
	{
		WindowMs = NowMs;
		InWindow = 0;
		Askers.Reset();
	}
	if (InWindow >= BSNetLan::AnswersPerSAll) { return true; }
	const FString Asking = BSNetAddress::Parse(From, 1024).Address;
	FAsker* Asker = Askers.FindByPredicate([&Asking](const FAsker& A) { return A.Host == Asking; });
	if (!Asker)
	{
		Asker = &Askers.AddDefaulted_GetRef();
		Asker->Host = Asking;
	}
	if (Asker->Count >= BSNetLan::AnswersPerS) { return true; }
	++Asker->Count;
	++InWindow;
	OutReply = BSNetLan::Answer(Nonce, Card());
	return true;
}

void FBSNetLanSearch::Start(uint32 InNonce, int32 InProtocol, const FString& InContent)
{
	Nonce = InNonce;
	Protocol = InProtocol;
	Content = InContent.Mid(0, BSNetLanImpl::ContentLen);
	NextAskMs = 0;
	Seen.Reset();
}

bool FBSNetLanSearch::Due(int64 NowMs)
{
	if (NowMs < NextAskMs) { return false; }
	NextAskMs = NowMs + BSNetLan::AskEveryMs;
	return true;
}

bool FBSNetLanSearch::Take(const FString& From, const TArray<uint8>& Bytes, int64 NowMs)
{
	FBSNetLanFound Fresh;
	uint32 Theirs = 0;
	if (!BSNetLanImpl::IsNear(From) || !BSNetLan::ReadAnswer(Bytes, Theirs, Fresh.Card) || Theirs != Nonce) { return false; }
	Fresh.Address = From;
	Fresh.SeenMs = NowMs;
	Fresh.bSameGame = Fresh.Card.Protocol == Protocol && Fresh.Card.Content == Content;
	for (FBSNetLanFound& Old : Seen)
	{
		if (Old.Card.Serial != Fresh.Card.Serial) { continue; }
		// Même salon par une autre carte réseau : la première adresse tient tant qu'elle répond
		if (!(Old.Address == From) && NowMs - Old.SeenMs < BSNetLan::ForgetMs) { return true; }
		Old = Fresh;
		return true;
	}
	if (Seen.Num() >= BSNetLanImpl::SeenMax) { Seen.RemoveAt(0); }
	Seen.Add(Fresh);
	return true;
}

TArray<FBSNetLanFound> FBSNetLanSearch::List(int64 NowMs) const
{
	TArray<FBSNetLanFound> Out;
	for (const FBSNetLanFound& Host : Seen)
	{
		if (NowMs - Host.SeenMs < BSNetLan::ForgetMs) { Out.Add(Host); }
	}
	const auto Rank = [](const FBSNetLanFound& H) { return H.bSameGame && H.Card.State == FBSNetLanCard::EState::Open ? 0 : 1; };
	Out.Sort([&Rank](const FBSNetLanFound& A, const FBSNetLanFound& B)
	{
		if (Rank(A) != Rank(B)) { return Rank(A) < Rank(B); }
		return A.Card.Name == B.Card.Name ? A.Card.Serial < B.Card.Serial : A.Card.Name < B.Card.Name;
	});
	while (Out.Num() > BSNetLan::ShownMax) { Out.RemoveAt(Out.Num() - 1); }
	return Out;
}

FString FBSNetLanSearch::AddressOf(const FString& Code, int64 NowMs) const
{
	const uint32 Wanted = BSNetCode::Mark(Code);
	for (const FBSNetLanFound& Host : Seen)
	{
		if (NowMs - Host.SeenMs < BSNetLan::ForgetMs && Host.Card.Marks.Contains(Wanted)) { return Host.Address; }
	}
	return FString();
}
