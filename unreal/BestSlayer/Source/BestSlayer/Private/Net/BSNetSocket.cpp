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

bool FBSNetUdpSocket::OpenFamily(const FName& Protocol, int32 Port, FString& OutError)
{
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	FSocket* Made = Net ? Net->CreateSocket(FName(TEXT("DGram")), TEXT("BestSlayer"), Protocol) : nullptr;
	if (!Made)
	{
		OutError = TEXT("socket");
		return false;
	}
	const bool bV6 = Protocol == FName(FNetworkProtocolTypes::IPv6);
	int32 Got = 0;
	Made->SetNonBlocking(true);
	Made->SetReceiveBufferSize(1024 * 1024, Got);
	Made->SetSendBufferSize(512 * 1024, Got);
	// Chaque famille a sa prise : celle d'IPv6 ne doit pas prendre le port d'IPv4
	if (bV6) { Made->SetIPv6Only(true); }
	const TSharedRef<FInternetAddr> Any = Net->CreateInternetAddr(Protocol);
	Any->SetAnyAddress();
	Any->SetPort(Port);
	if (!Made->Bind(*Any))
	{
		OutError = Net->GetLastErrorCode() == SE_EADDRINUSE ? TEXT("port_busy") : TEXT("socket");
		Made->Close();
		Net->DestroySocket(Made);
		return false;
	}
	FFamily Entry;
	Entry.Socket = Made;
	Entry.Protocol = Protocol;
	Families.Add(Entry);
	return true;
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
	const bool bV6 = OpenFamily(FNetworkProtocolTypes::IPv6, Port, V6Error);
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
			const bool bV4 = Data.AddressProtocol == FName(FNetworkProtocolTypes::IPv4);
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

void FBSNetUdpSocket::SendNow(const FString& Address, const TArray<uint8>& Bytes)
{
	const TSharedPtr<FInternetAddr> To = Lookup(Address);
	if (!To.IsValid())
	{
		return; // perdu, comme n'importe quel datagramme : la liaison renvoie
	}
	const FName Protocol = To->GetProtocolType();
	for (const FFamily& F : Families)
	{
		if (F.Protocol != Protocol)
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

void FBSNetUdpSocket::DrainDelayed(FBSNetUdpLink& Link, int64 NowMs)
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
		else { Link.Receive(D.Address, D.Bytes, NowMs); }
	}
}

void FBSNetUdpSocket::Poll(FBSNetUdpLink& Link, int64 NowMs)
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
				if (Code == SE_ECONNRESET || Code == SE_UDP_ERR_PORT_UNREACH)
				{
					continue; // Windows rapporte ici le départ d'un autre joueur : les datagrammes suivants sont bons
				}
				break;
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
			TArray<uint8> Bytes;
			Bytes.Append(Buffer.GetData(), Read);
			if (!Fake.IsOn())
			{
				Link.Receive(Key, Bytes, NowMs);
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
	DrainDelayed(Link, NowMs);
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
