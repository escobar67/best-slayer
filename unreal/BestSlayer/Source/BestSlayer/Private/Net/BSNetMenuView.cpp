#include "Net/BSNetMenuView.h"

#include "Net/BSNetHandshake.h"

namespace BSNetMenuViewImpl
{
	EBSMenuOnlineStage StageOf(EBSNetState State)
	{
		switch (State)
		{
		case EBSNetState::Joining: return EBSMenuOnlineStage::Joining;
		case EBSNetState::Hosting:
		case EBSNetState::Lobby: return EBSMenuOnlineStage::Lobby;
		case EBSNetState::Loading: return EBSMenuOnlineStage::Loading;
		case EBSNetState::Running: return EBSMenuOnlineStage::Playing;
		default: return EBSMenuOnlineStage::Offline;
		}
	}

	bool SameList(const TArray<FString>& A, const TArray<FString>& B)
	{
		if (A.Num() != B.Num()) { return false; }
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (!(A[I] == B[I])) { return false; }
		}
		return true;
	}
}

FString BSNetMenuView::NoticeKey(const FString& TextKey)
{
	return TextKey.StartsWith(TEXT("net.")) ? TextKey.Mid(4, TextKey.Len() - 4) : TextKey;
}

EBSMenuOnlineReach BSNetMenuView::ReachOf(const FString& Address)
{
	const BSNetAddress::FTarget Target = BSNetAddress::Parse(Address, 1024);
	switch (BSNetAddress::KindOf(Target.IsOk() ? Target.Address : Address))
	{
	case BSNetAddress::EKind::Public: return EBSMenuOnlineReach::Public;
	case BSNetAddress::EKind::Tunnel: return EBSMenuOnlineReach::Tunnel;
	default: return EBSMenuOnlineReach::Local;
	}
}

FBSMenuOnlineView BSNetMenuView::Build(const FBSNetMenuFacts& Facts)
{
	FBSMenuOnlineView View;
	View.Stage = BSNetMenuViewImpl::StageOf(Facts.State);
	View.Address = Facts.Address;
	View.Name = Facts.Name;
	View.Notice = Facts.Notice;
	if (Facts.Catalog)
	{
		View.Modes = Facts.Catalog->Modes;
		// La carte du Débordement va avec son mode : l'écran la montre sans la proposer
		for (const FString& Map : Facts.Catalog->Maps)
		{
			if (!(Map == FBSNetCatalog::Pvp())) { View.Maps.Add(Map); }
		}
	}
	if (Facts.State == EBSNetState::Offline)
	{
		View.bSearching = Facts.bSearching;
		View.ResumeS = Facts.ResumeS;
		View.ResumeAddress = Facts.ResumeAddress;
		for (const FBSNetLanFound& Host : Facts.Found)
		{
			FBSMenuOnlineFound Row;
			Row.Address = Host.Address;
			Row.Name = Host.Card.Name;
			Row.Mode = Host.Card.Mode;
			Row.Players = Host.Card.Players;
			Row.MaxPlayers = Host.Card.MaxPlayers;
			// La version d'abord : attendre une place ne servirait à rien
			Row.Why = !Host.bSameGame ? (Host.Card.Protocol > FBSNetBuild::ProtocolVersion ? TEXT("old_me") : Host.Card.Protocol < FBSNetBuild::ProtocolVersion ? TEXT("old_host") : TEXT("files"))
				: Host.Card.State == FBSNetLanCard::EState::Full ? TEXT("full") : Host.Card.State == FBSNetLanCard::EState::Playing ? TEXT("playing") : TEXT("");
			View.Found.Add(Row);
		}
	}
	if (Facts.State == EBSNetState::Offline || Facts.State == EBSNetState::Joining || !Facts.Lobby)
	{
		return View;
	}
	View.bHost = Facts.bHost;
	View.MySlot = FMath::Max(Facts.MySlot, 1);
	View.MaxPlayers = Facts.Lobby->MaxPlayers;
	View.Mode = Facts.Lobby->Options.Mode;
	View.Difficulty = Facts.Lobby->Options.Difficulty;
	View.Map = Facts.Lobby->Options.Map;
	View.Trials = Facts.Lobby->Options.Trials;
	for (const FBSNetPlayer& P : Facts.Lobby->Players)
	{
		FBSMenuOnlinePlayer Shown;
		Shown.Slot = P.Slot;
		Shown.Name = BSNetName::Clean(P.Name);
		Shown.Hero = P.HeroId;
		Shown.bReady = P.bReady || P.Slot == FBSNetSlots::HostSlot;
		Shown.bBot = P.bBot;
		View.Players.Add(Shown);
	}
	if (Facts.bHost)
	{
		View.bCanStart = Facts.State == EBSNetState::Hosting && Facts.Lobby->AllReady();
		for (int32 I = 0; I < Facts.Addresses.Num(); ++I)
		{
			const FString& Text = Facts.Addresses[I];
			FBSMenuOnlineAddress Address;
			Address.Text = Text;
			Address.Reach = ReachOf(Text);
			if (Facts.Codes.IsValidIndex(I)) { Address.Code = Facts.Codes[I]; }
			View.Addresses.Add(Address);
		}
		const FString Nat = NoticeKey(BSNetUpnp::TextKey(Facts.Nat));
		View.Nat = Nat.StartsWith(TEXT("nat.")) ? Nat.Mid(4, Nat.Len() - 4) : FString();
	}
	else if (Facts.PingMs > 0.0)
	{
		View.PingMs = FMath::Max(FMath::RoundToInt(static_cast<float>(Facts.PingMs / PingStepMs)) * static_cast<int32>(PingStepMs), 1);
	}
	return View;
}

bool BSNetMenuView::Same(const FBSMenuOnlineView& A, const FBSMenuOnlineView& B)
{
	if (A.Stage != B.Stage || A.bHost != B.bHost || A.MySlot != B.MySlot || A.MaxPlayers != B.MaxPlayers || A.bCanStart != B.bCanStart
		|| A.PingMs != B.PingMs || A.Notice.Serial != B.Notice.Serial || !(A.Notice.Key == B.Notice.Key) || !(A.Mode == B.Mode)
		|| !(A.Difficulty == B.Difficulty) || !(A.Map == B.Map) || !(A.Nat == B.Nat) || !(A.Address == B.Address) || !(A.Name == B.Name)
		|| A.bSearching != B.bSearching || A.ResumeS != B.ResumeS || !(A.ResumeAddress == B.ResumeAddress) || A.Found.Num() != B.Found.Num()
		|| A.Players.Num() != B.Players.Num() || A.Addresses.Num() != B.Addresses.Num()
		|| !BSNetMenuViewImpl::SameList(A.Modes, B.Modes) || !BSNetMenuViewImpl::SameList(A.Maps, B.Maps) || !BSNetMenuViewImpl::SameList(A.Trials, B.Trials))
	{
		return false;
	}
	for (int32 I = 0; I < A.Players.Num(); ++I)
	{
		const FBSMenuOnlinePlayer& P = A.Players[I];
		const FBSMenuOnlinePlayer& Q = B.Players[I];
		if (P.Slot != Q.Slot || !(P.Name == Q.Name) || !(P.Hero == Q.Hero) || P.bReady != Q.bReady || P.bBot != Q.bBot) { return false; }
	}
	for (int32 I = 0; I < A.Found.Num(); ++I)
	{
		const FBSMenuOnlineFound& P = A.Found[I];
		const FBSMenuOnlineFound& Q = B.Found[I];
		if (!(P.Address == Q.Address) || !(P.Name == Q.Name) || !(P.Mode == Q.Mode) || !(P.Why == Q.Why) || P.Players != Q.Players || P.MaxPlayers != Q.MaxPlayers) { return false; }
	}
	for (int32 I = 0; I < A.Addresses.Num(); ++I)
	{
		if (!(A.Addresses[I].Text == B.Addresses[I].Text) || !(A.Addresses[I].Code == B.Addresses[I].Code)) { return false; }
	}
	return true;
}
