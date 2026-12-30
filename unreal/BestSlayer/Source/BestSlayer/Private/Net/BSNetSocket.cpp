#include "Net/BSNetSocket.h"

#include "BestSlayer.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "Net/BSNetHandshake.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

#include <mutex>
#include <random>

/** Recherche de nom en cours : l'état partagé survit à la prise si elle se ferme avant la réponse. */
struct FBSNetResolver
{
	FString Name;
	int32 Port = 0;
	std::mutex Lock;
	bool bDone = false;
	TSharedPtr<FInternetAddr> Found;
};

uint32 FBSNetSecureRandom::Next()
{
	// Générateur du système (BCryptGenRandom sous Windows, getrandom sous Linux)
	static thread_local std::random_device Device;
	return static_cast<uint32>(Device());
}

FBSNetUdpSocket::FBSNetUdpSocket()
{
	Buffer.SetNumUninitialized(BufferBytes);
}

FBSNetUdpSocket::~FBSNetUdpSocket()
{
	Close();
}

bool FBSNetUdpSocket::OpenFamily(const FName& Protocol, int32 Port, FString& OutError, const FInternetAddr* At)
{
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	FSocket* Made = Net ? Net->CreateSocket(FName(TEXT("DGram")), TEXT("BestSlayer"), Protocol) : nullptr;
	if (!Made)
	{
		OutError = TEXT("socket");
		return false;
	}
	int32 Got = 0;
	Made->SetNonBlocking(true);
	Made->SetReceiveBufferSize(1024 * 1024, Got);
	Made->SetSendBufferSize(512 * 1024, Got);
	const TSharedRef<FInternetAddr> Mine = At ? At->Clone() : Net->CreateInternetAddr(Protocol);
	if (!At) { Mine->SetAnyAddress(); }
	Mine->SetPort(Port);
	if (!Made->Bind(*Mine))
	{
		OutError = Net->GetLastErrorCode() == SE_EADDRINUSE ? TEXT("port_busy") : TEXT("socket");
		Made->Close();
		Net->DestroySocket(Made);
		return false;
	}
	FFamily Entry;
	Entry.Socket = Made;
	Entry.Protocol = Protocol;
	Entry.bOwnAddress = At != nullptr;
	Families.Add(Entry);
	return true;
}

bool FBSNetUdpSocket::OpenOwnV6(int32 Port, FString& OutError)
{
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TArray<TSharedPtr<FInternetAddr>> Found;
	if (!Net || !Net->GetLocalAdapterAddresses(Found)) { return false; }
	int32 Opened = 0;
	for (const TSharedPtr<FInternetAddr>& Address : Found)
	{
		if (Opened >= OwnV6Max) { break; }
		if (!Address.IsValid() || Address->GetProtocolType() != FName(FNetworkProtocolTypes::IPv6)) { continue; }
		// Seulement celles que l'écran du salon donne aux amis : ni boucle locale, ni lien local
		const TArray<FString> One = {Address->ToString(false)};
		if (BSNetAddress::Shareable(One).Num() == 0) { continue; }
		Opened += OpenFamily(FNetworkProtocolTypes::IPv6, Port, OutError, Address.Get()) ? 1 : 0;
	}
	return Opened > 0;
}

bool FBSNetUdpSocket::Open(int32 Port, FString& OutError)
{
	Close();
	FString V6Error;
	const bool bV4 = OpenFamily(FNetworkProtocolTypes::IPv4, Port, OutError);
	// Hôte : le port d'IPv4 est celui que les amis tapent ; s'il est pris, un hôte à moitié joignable tromperait
	if (!bV4 && Port != 0)
	{
		return false;
	}
	bool bV6 = OpenFamily(FNetworkProtocolTypes::IPv6, Port, V6Error);
	// Unreal ouvre l'IPv6 en double pile : sous Windows, « toutes les adresses » compte aussi celles d'IPv4, déjà prises
	if (!bV6 && bV4 && Port != 0) { bV6 = OpenOwnV6(Port, V6Error); }
	if (bV4 != bV6)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : port %d ouvert en %s seulement (%s)"), Port, bV4 ? TEXT("IPv4") : TEXT("IPv6"), bV4 ? *V6Error : *OutError);
	}
	if (bV4 || bV6)
	{
		OutError.Reset();
		return true;
	}
	return false;
}

void FBSNetUdpSocket::Close()
{
	if (ISocketSubsystem* Net = Families.Num() > 0 ? ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM) : nullptr)
	{
		for (const FFamily& F : Families)
		{
			F.Socket->Close();
			Net->DestroySocket(F.Socket);
		}
	}
	Families.Reset();
	Known.Reset();
	Delayed.Reset();
	AliasName.Reset();
	AliasKey.Reset();
	Resolver.Reset();
	bResolveFailed = false;
}

bool FBSNetUdpSocket::TakeResolveFailure()
{
	const bool bOut = bResolveFailed;
	bResolveFailed = false;
	return bOut;
}

void FBSNetUdpSocket::Remember(const FString& Key, const TSharedPtr<FInternetAddr>& Address)
{
	if (Known.Num() >= CacheMax)
	{
		// La plus anciennement utilisée : une pluie d'adresses inconnues ne chasse pas celles des joueurs
		int32 Oldest = 0;
		for (int32 I = 1; I < Known.Num(); ++I)
		{
			if (Known[I].UsedAt < Known[Oldest].UsedAt) { Oldest = I; }
		}
		Known.RemoveAt(Oldest);
	}
	FKnown Entry;
	Entry.Key = Key;
	Entry.Address = Address;
	Entry.UsedAt = ++Uses;
	Known.Add(Entry);
}

TSharedPtr<FInternetAddr> FBSNetUdpSocket::Lookup(const FString& Key)
{
	for (FKnown& Entry : Known)
	{
		if (Entry.Key == Key)
		{
			Entry.UsedAt = ++Uses;
			return Entry.Address;
		}
	}
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	const BSNetAddress::FTarget Target = BSNetAddress::Parse(Key, 0);
	if (!Net || !Target.IsOk())
	{
		return nullptr;
	}
	if (TSharedPtr<FInternetAddr> Numeric = Net->GetAddressFromString(Target.Address); Numeric.IsValid() && Numeric->IsValid())
	{
		Numeric->SetPort(Target.Port);
		Remember(Key, Numeric);
		return Numeric;
	}
	if (Resolver.IsValid() && Resolver->Name == Key)
	{
		return nullptr; // recherche en cours ; la liaison redemande d'elle-même
	}
	const TSharedPtr<FBSNetResolver> Job = MakeShared<FBSNetResolver>();
	Job->Name = Key;
	Job->Port = Target.Port;
	Resolver = Job;
	Net->GetAddressInfoAsync([Job](FAddressInfoResult Result)
	{
		// Autre fil d'exécution : ne toucher qu'à Job. IPv4 d'abord : c'est celle que l'hôte ouvre toujours
		TSharedPtr<FInternetAddr> Best;
		for (const FAddressInfoResultData& Data : Result.Results)
		{
			const bool bV4 = Data.AddressProtocolName == FName(FNetworkProtocolTypes::IPv4);
			if (!Best.IsValid() || bV4)
			{
				Best = Data.Address;
				if (bV4) { break; }
			}
		}
		if (Best.IsValid()) { Best->SetPort(Job->Port); }
		const std::lock_guard<std::mutex> Guard(Job->Lock);
		Job->Found = Best;
		Job->bDone = true;
	}, *Target.Address, nullptr, EAddressInfoFlags::Default, NAME_None, SOCKTYPE_Datagram);
	return nullptr;
}

void FBSNetUdpSocket::TakeResolved()
{
	if (!Resolver.IsValid())
	{
		return;
	}
	TSharedPtr<FInternetAddr> Found;
	{
		const std::lock_guard<std::mutex> Guard(Resolver->Lock);
		if (!Resolver->bDone)
		{
			return;
		}
		Found = Resolver->Found;
	}
	if (Found.IsValid())
	{
		AliasName = Resolver->Name;
		AliasKey = Found->ToString(true);
		Remember(AliasName, Found);
	}
	else
	{
		bResolveFailed = true;
	}
	Resolver.Reset();
}

void FBSNetUdpSocket::NoteVia(const FString& Key, const FInternetAddr& From, const FFamily& Family)
{
	if (!Family.bOwnAddress) { return; } // une seule prise pour cette famille : rien à retenir
	for (FKnown& Entry : Known)
	{
		if (Entry.Key == Key)
		{
			Entry.Via = Family.Socket;
			return; // UsedAt ne bouge qu'à l'envoi : une pluie d'inconnus ne chasse pas les joueurs
		}
	}
	Remember(Key, From.Clone());
	Known.Last().Via = Family.Socket;
	Known.Last().UsedAt = 0; // pas encore un joueur : première à partir s'il en vient trop
}

void FBSNetUdpSocket::SendNow(const FString& Address, const TArray<uint8>& Bytes)
{
	const TSharedPtr<FInternetAddr> To = Lookup(Address);
	if (!To.IsValid())
	{
		return; // perdu, comme n'importe quel datagramme : la liaison renvoie
	}
	const FName Protocol = To->GetProtocolType();
	const FKnown* Entry = Known.FindByPredicate([&Address](const FKnown& K) { return K.Key == Address; });
	const FSocket* Via = Entry ? Entry->Via : nullptr;
	for (const FFamily& F : Families)
	{
		if (F.Protocol != Protocol || (Via && F.Socket != Via))
		{
			continue;
		}
		int32 Sent = 0;
		if (!F.Socket->SendTo(Bytes.GetData(), Bytes.Num(), Sent, *To))
		{
			const ESocketErrors Code = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLastErrorCode();
			const double NowS = FPlatformTime::Seconds();
			if (Code != SE_EWOULDBLOCK && Code != SE_NO_ERROR && NowS - LastSendWarnS > 5.0)
			{
				LastSendWarnS = NowS;
				UE_LOG(LogBestSlayer, Warning, TEXT("Réseau : envoi refusé par le système (code %d)"), static_cast<int32>(Code));
			}
		}
		return;
	}
}

void FBSNetUdpSocket::SendTo(const FString& Address, const TArray<uint8>& Bytes)
{
	if (!Fake.IsOn())
	{
		SendNow(Address, Bytes);
		return;
	}
	if (static_cast<float>(Dice.Next() % 10000u) < Fake.Loss * 10000.f)
	{
		return;
	}
	FDelayed Late;
	Late.AtMs = LastMs + Fake.LagMs / 2;
	Late.Address = Address;
	Late.Bytes = Bytes;
	Late.bOut = true;
	Delayed.Add(Late);
}

void FBSNetUdpSocket::DrainDelayed(const FSink& Sink, int64 NowMs)
{
	TArray<FDelayed> Due;
	for (int32 I = 0; I < Delayed.Num();)
	{
		if (Delayed[I].AtMs <= NowMs)
		{
			Due.Add(Delayed[I]);
			Delayed.RemoveAt(I);
			continue;
		}
		++I;
	}
	for (const FDelayed& D : Due)
	{
		if (D.bOut) { SendNow(D.Address, D.Bytes); }
		else { Sink(D.Address, D.Bytes); }
	}
}

bool FBSNetUdpSocket::AllowBroadcast()
{
	bool bDone = false;
	for (const FFamily& F : Families)
	{
		if (F.Protocol == FName(FNetworkProtocolTypes::IPv4)) { bDone = F.Socket->SetBroadcast(true) || bDone; }
	}
	return bDone;
}

void FBSNetUdpSocket::Poll(const FSink& Sink, int64 NowMs)
{
	LastMs = NowMs;
	TakeResolved();
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!Net)
	{
		return;
	}
	const TArray<FFamily> Open = Families; // la liaison peut fermer la prise en lisant un message
	for (const FFamily& F : Open)
	{
		const TSharedRef<FInternetAddr> From = Net->CreateInternetAddr(F.Protocol);
		for (int32 I = 0; I < MaxPerPoll && IsOpen(); ++I)
		{
			int32 Read = 0;
			if (!F.Socket->RecvFrom(Buffer.GetData(), Buffer.Num(), Read, *From))
			{
				const ESocketErrors Code = Net->GetLastErrorCode();
				if (Code == SE_EWOULDBLOCK || Code == SE_NO_ERROR)
				{
					break; // plus rien à lire
				}
				// Windows rapporte ici le départ d'un autre joueur ou un datagramme trop gros : les suivants sont bons.
				// MaxPerPoll borne la boucle si l'erreur persiste
				continue;
			}
			if (Read <= 0)
			{
				// Vide : un datagramme de zéro octet est légal, ne pas s'arrêter dessus s'il en reste
				uint32 Pending = 0;
				if (!F.Socket->HasPendingData(Pending)) { break; }
				continue;
			}
			FString Key = From->ToString(true);
			if (!AliasKey.IsEmpty() && Key == AliasKey) { Key = AliasName; }
			NoteVia(Key, *From, F);
			TArray<uint8> Bytes;
			Bytes.Append(Buffer.GetData(), Read);
			if (!Fake.IsOn())
			{
				Sink(Key, Bytes);
			}
			else if (static_cast<float>(Dice.Next() % 10000u) >= Fake.Loss * 10000.f)
			{
				FDelayed Late;
				Late.AtMs = NowMs + Fake.LagMs / 2;
				Late.Address = Key;
				Late.Bytes = Bytes;
				Delayed.Add(Late);
			}
		}
	}
	DrainDelayed(Sink, NowMs);
}

TArray<FString> FBSNetUdpSocket::LocalAddresses()
{
	TArray<FString> Names;
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TArray<TSharedPtr<FInternetAddr>> Found;
	if (Net && Net->GetLocalAdapterAddresses(Found))
	{
		for (const TSharedPtr<FInternetAddr>& Address : Found)
		{
			if (Address.IsValid()) { Names.Add(Address->ToString(false)); }
		}
	}
	return BSNetAddress::Shareable(Names);
}
