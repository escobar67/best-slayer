#include "Net/BSNetSessions.h"

#include "Net/BSNetCode.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetHandshake.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetSlots.h"

FString FBSNetDirectSessions::CodeOf(const FString& Address, int32 OpenPort) const
{
	return BSNetCode::Make(Address, OpenPort - Port);
}

bool FBSNetDirectSessions::HostTake(const FString& From, const TArray<uint8>& Bytes, TFunctionRef<FBSNetLanCard()> Card, int64 NowMs, TArray<uint8>& OutReply)
{
	return Host.Take(From, Bytes, Card, NowMs, OutReply);
}

void FBSNetDirectSessions::SearchStart(uint32 Nonce, const FBSNetBuild& Build)
{
	Search.Start(Nonce, Build.Protocol, Build.ContentHash);
}

TArray<FString> FBSNetDirectSessions::SearchTick(const TArray<FString>& Mine, int64 NowMs, TArray<uint8>& OutBytes)
{
	if (!Search.Due(NowMs)) { return TArray<FString>(); }
	OutBytes = BSNetLan::Ask(Search.GetNonce());
	return BSNetLan::Targets(Mine, Port, BSNetCode::Ports);
}

FBSNetWay FBSNetDirectSessions::Resolve(const FString& Typed, int64 NowMs) const
{
	FBSNetWay Way;
	if (!BSNetCode::IsMeant(Typed))
	{
		const BSNetAddress::FTarget Target = BSNetAddress::Parse(Typed, Port);
		Way.Error = Target.Error;
		Way.Address = Target.IsOk() ? Typed : FString();
		return Way;
	}
	Way.bByCode = true;
	const BSNetCode::FRead Code = BSNetCode::Read(Typed);
	Way.Error = Code.Error;
	if (!Way.IsOk()) { return Way; }
	// Même maison, code d'Internet : beaucoup de box ne laissent pas revenir par leur adresse publique
	const FString Near = Search.AddressOf(Typed, NowMs);
	Way.Address = !Near.IsEmpty() ? Near : Code.Address + TEXT(":") + FString::FromInt(Port + Code.PortStep);
	return Way;
}

IBSNetSessionService* BSNetSessions::Make(const FBSNetConfig& Config, FString& OutWhy)
{
	OutWhy = FString();
	if (!(Config.SessionService == FString(TEXT("direct"))))
	{
		OutWhy = FString(TEXT("coop.json > session_service : « ")) + Config.SessionService + TEXT(" » n'est pas branché, « direct » le remplace");
	}
	return new FBSNetDirectSessions(Config.Port);
}

FBSNetLanCard BSNetSessions::CardOf(const FBSNetLobby& Lobby, const FBSNetBuild& Build, bool bPlaying, uint32 Serial, const TArray<FString>& Codes)
{
	FBSNetLanCard Card;
	Card.Protocol = Build.Protocol;
	Card.Content = Build.ContentHash;
	Card.Mode = Lobby.Options.Mode;
	Card.Players = Lobby.Players.Num();
	Card.MaxPlayers = Lobby.MaxPlayers;
	Card.State = bPlaying ? FBSNetLanCard::EState::Playing : Card.Players >= Card.MaxPlayers ? FBSNetLanCard::EState::Full : FBSNetLanCard::EState::Open;
	Card.Serial = Serial;
	if (const FBSNetPlayer* Owner = Lobby.Find(FBSNetSlots::HostSlot)) { Card.Name = Owner->Name; }
	for (const FString& Code : Codes)
	{
		const uint32 Mark = BSNetCode::Mark(Code);
		if (!Card.Marks.Contains(Mark)) { Card.Marks.Add(Mark); }
	}
	return Card;
}
