#include "Net/BSNetPortOpener.h"

#include "Async/Async.h"
#include "BestSlayer.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "Misc/DateTime.h"
#include "Net/BSNetHandshake.h"
#include "Net/BSNetSocket.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

#include <atomic>
#include <mutex>

/** État partagé avec le fil de travail : il survit au salon qui l'a lancé. */
struct FBSNetPortJob
{
	int32 Port = 0;
	FBSNetConfig Config;
	std::mutex Lock;
	/** Sous Lock. */
	FBSNetUpnpResult Result;
	bool bReady = false;
	bool bBusy = false;
	bool bStop = false;
	bool bRenewed = true;
};

namespace BSNetPortOpenerImpl
{
	/** Attente d'une prise entre deux regards au drapeau d'abandon. */
	constexpr double SliceS = 0.05;
	constexpr double ExchangeS = 3.0;
	constexpr double RetryRenewS = 60.0;

	/** Fils en cours, tous salons confondus ; et l'ordre d'abandonner (fermeture du jeu). */
	std::atomic<int32> Running{0};
	std::atomic<bool> bAbandon{false};

	std::string Ascii(const FString& Text)
	{
		std::string Out;
		for (int32 I = 0; I < Text.Len(); ++I) { Out += static_cast<char>((*Text)[I]); }
		return Out;
	}

	/** Prises du système. Appelé depuis un fil à part : chaque attente est courte et s'arrête sur bAbandon. */
	class FWire : public IBSNetUpnpWire
	{
	public:
		virtual std::vector<FBSNetUpnpAnswer> Discover(const std::vector<std::string>& Messages, int32 TimeoutMs) override
		{
			std::vector<FBSNetUpnpAnswer> Out;
			ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			bool bValid = false;
			const TSharedPtr<FInternetAddr> Group = Net ? TSharedPtr<FInternetAddr>(Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4)) : nullptr;
			if (Group.IsValid()) { Group->SetIp(TEXT("239.255.255.250"), bValid); Group->SetPort(1900); }
			if (!bValid) { return Out; }
			// Une prise par carte réseau : la recherche part sur chacune, et la réponse dit laquelle mène à la box
			struct FCard { FSocket* Socket = nullptr; std::string Address; };
			TArray<FCard> Cards;
			for (const FString& Local : FBSNetUdpSocket::LocalAddresses())
			{
				if (BSNetAddress::KindOf(Local) != BSNetAddress::EKind::Private) { continue; }
				FSocket* Made = Net->CreateSocket(FName(TEXT("DGram")), TEXT("BestSlayerUpnp"), FName(FNetworkProtocolTypes::IPv4));
				if (!Made) { continue; }
				const TSharedRef<FInternetAddr> From = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
				From->SetIp(*Local, bValid);
				From->SetPort(0);
				Made->SetNonBlocking(true);
				if (!bValid || !Made->Bind(*From))
				{
					Made->Close();
					Net->DestroySocket(Made);
					continue;
				}
				Made->SetMulticastInterface(*From);
				Made->SetMulticastTtl(2);
				FCard Card;
				Card.Socket = Made;
				Card.Address = Ascii(Local);
				Cards.Add(Card);
			}
			const double Start = FPlatformTime::Seconds();
			const double End = Start + static_cast<double>(TimeoutMs) / 1000.0;
			double SendAt = Start;
			double StopAt = End;
			uint8 Buffer[2048];
			while (Cards.Num() > 0 && FPlatformTime::Seconds() < StopAt && !bAbandon.load())
			{
				if (FPlatformTime::Seconds() >= SendAt)
				{
					// Deux envois : un datagramme se perd facilement en Wi-Fi
					SendAt = SendAt == Start ? Start + 0.5 : End + 1.0;
					for (const FCard& Card : Cards)
					{
						for (const std::string& Message : Messages)
						{
							int32 Sent = 0;
							Card.Socket->SendTo(reinterpret_cast<const uint8*>(Message.data()), static_cast<int32>(Message.size()), Sent, *Group);
						}
					}
				}
				for (const FCard& Card : Cards)
				{
					int32 Read = 0;
					const TSharedRef<FInternetAddr> Source = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
					while (Out.size() < 32 && Card.Socket->RecvFrom(Buffer, sizeof(Buffer), Read, *Source) && Read > 0)
					{
						FBSNetUpnpAnswer Answer;
						Answer.Text.assign(reinterpret_cast<const char*>(Buffer), static_cast<size_t>(Read));
						Answer.From = Ascii(Source->ToString(false));
						Answer.LocalAddress = Card.Address;
						// Un court délai de plus pour une autre box, puis on parle à celles qui ont répondu
						if (!BSNetUpnp::LocationOf(Answer).empty()) { StopAt = FMath::Min(StopAt, FPlatformTime::Seconds() + 0.25); }
						Out.push_back(Answer);
						Read = 0;
					}
				}
				FPlatformProcess::Sleep(0.02f);
			}
			for (const FCard& Card : Cards)
			{
				Card.Socket->Close();
				Net->DestroySocket(Card.Socket);
			}
			return Out;
		}

		virtual std::string Exchange(const std::string& Host, int32 Port, const std::string& Request) override
		{
			std::string Out;
			ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			FSocket* Line = Net ? Net->CreateSocket(FName(TEXT("Stream")), TEXT("BestSlayerUpnp"), FName(FNetworkProtocolTypes::IPv4)) : nullptr;
			if (!Line) { return Out; }
			const TSharedRef<FInternetAddr> To = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
			bool bValid = false;
			To->SetIp(*FString(Host.c_str()), bValid);
			To->SetPort(Port);
			Line->SetNonBlocking(true);
			const double End = FPlatformTime::Seconds() + ExchangeS;
			if (bValid) { Line->Connect(*To); }
			const auto Until = [End, Line](ESocketWaitConditions::Type For)
			{
				while (FPlatformTime::Seconds() < End && !bAbandon.load())
				{
					if (Line->Wait(For, FTimespan::FromSeconds(SliceS))) { return true; }
				}
				return false;
			};
			int32 Done = 0;
			const int32 Total = static_cast<int32>(Request.size());
			while (bValid && Done < Total && Until(ESocketWaitConditions::WaitForWrite))
			{
				int32 Sent = 0;
				if (!Line->Send(reinterpret_cast<const uint8*>(Request.data()) + Done, Total - Done, Sent) || Sent <= 0) { break; }
				Done += Sent;
			}
			uint8 Buffer[4096];
			while (Done == Total && !BSNetUpnp::IsHttpComplete(Out) && Out.size() < static_cast<size_t>(BSNetUpnp::AnswerMax) && Until(ESocketWaitConditions::WaitForRead))
			{
				int32 Read = 0;
				if (!Line->Recv(Buffer, sizeof(Buffer), Read) || Read <= 0) { break; } // fermée par la box : réponse finie
				Out.append(reinterpret_cast<const char*>(Buffer), static_cast<size_t>(Read));
			}
			Line->Close();
			Net->DestroySocket(Line);
			return Out;
		}
	};

	/** Un passage : ouvre, renouvelle ou supprime selon l'état du travail, puis recommence si on l'a arrêté entre-temps. */
	void Work(const TSharedRef<FBSNetPortJob>& Job)
	{
		FWire Wire;
		while (true)
		{
			bool bStop, bReady;
			FBSNetGateway Gateway;
			{
				const std::lock_guard<std::mutex> Hold(Job->Lock);
				bStop = Job->bStop;
				bReady = Job->bReady;
				Gateway = Job->Result.IsMapped() ? Job->Result.Gateway : FBSNetGateway();
				if (bStop && !Gateway.IsValid())
				{
					Job->bBusy = false;
					break;
				}
			}
			if (bStop)
			{
				BSNetUpnp::Close(Wire, Gateway, Job->Port);
				const std::lock_guard<std::mutex> Hold(Job->Lock);
				Job->Result = FBSNetUpnpResult();
				Job->bBusy = false;
				break;
			}
			const FBSNetUpnpResult Found = bReady ? FBSNetUpnpResult() : BSNetUpnp::Open(Wire, Job->Port, Job->Config);
			const bool bRenewed = bReady && BSNetUpnp::Renew(Wire, Gateway, Job->Port, Job->Config);
			const std::lock_guard<std::mutex> Hold(Job->Lock);
			if (!bReady) { Job->Result = Found; }
			else { Job->bRenewed = bRenewed; }
			Job->bReady = true;
			// Salon quitté pendant la recherche : ce fil referme lui-même ce qu'il vient d'ouvrir
			if (!Job->bStop)
			{
				Job->bBusy = false;
				break;
			}
		}
		Running.fetch_sub(1);
	}

	/** Lance un fil ; bBusy déjà posé sous le verrou par l'appelant. */
	void Launch(const TSharedRef<FBSNetPortJob>& Job)
	{
		Running.fetch_add(1);
		Async(EAsyncExecution::Thread, [Job]() { Work(Job); });
	}
}

FBSNetPortOpener::~FBSNetPortOpener()
{
	Stop();
}

void FBSNetPortOpener::Start(int32 Port, const FBSNetConfig& Config)
{
	Stop();
	const TSharedRef<FBSNetPortJob> Made = MakeShared<FBSNetPortJob>();
	Made->Port = Port;
	Made->Config = Config;
	Made->bBusy = true;
	Job = Made;
	Nat = EBSNetNat::Searching;
	BSNetPortOpenerImpl::bAbandon.store(false);
	BSNetPortOpenerImpl::Launch(Made);
}

bool FBSNetPortOpener::Poll(double NowS)
{
	if (!Job.IsValid()) { return false; }
	bool bLaunch = false;
	bool bChanged = false;
	{
		const std::lock_guard<std::mutex> Hold(Job->Lock);
		if (Job->bBusy || !Job->bReady) { return false; }
		const double HalfLife = static_cast<double>(Job->Config.UpnpLeaseS) * 0.5;
		if (Nat == EBSNetNat::Searching)
		{
			Nat = Job->Result.Nat;
			PublicAddress = Job->Result.PublicAddress;
			PublicPort = Job->Result.Gateway.OuterPort;
			RenewAtS = NowS + HalfLife;
			bChanged = true;
		}
		else if (Nat == EBSNetNat::Open && HalfLife > 0.0 && NowS >= RenewAtS)
		{
			// Un refus passager (box qui redémarre) est retenté bientôt, bien avant la fin de la durée
			RenewAtS = NowS + (Job->bRenewed ? HalfLife : FMath::Min(HalfLife, BSNetPortOpenerImpl::RetryRenewS));
			Job->bBusy = true;
			bLaunch = true;
		}
	}
	if (bLaunch) { BSNetPortOpenerImpl::Launch(Job.ToSharedRef()); }
	return bChanged;
}

void FBSNetPortOpener::Stop()
{
	if (Job.IsValid())
	{
		bool bLaunch = false;
		{
			const std::lock_guard<std::mutex> Hold(Job->Lock);
			Job->bStop = true;
			bLaunch = !Job->bBusy && Job->Result.IsMapped();
			if (bLaunch) { Job->bBusy = true; }
		}
		if (bLaunch) { BSNetPortOpenerImpl::Launch(Job.ToSharedRef()); }
		Job.Reset();
	}
	Nat = EBSNetNat::None;
	PublicAddress.Reset();
}

void FBSNetPortOpener::Finish(int32 WaitMs)
{
	using namespace BSNetPortOpenerImpl;
	const double End = FPlatformTime::Seconds() + static_cast<double>(WaitMs) / 1000.0;
	while (Running.load() > 0 && FPlatformTime::Seconds() < End) { FPlatformProcess::Sleep(0.01f); }
	if (Running.load() == 0) { return; }
	// La box tarde : la redirection expirera seule. Le fil lâche ses prises avant que le moteur ne ferme le réseau
	UE_LOG(LogBestSlayer, Log, TEXT("Réseau : box trop lente, la redirection de port expirera seule"));
	bAbandon.store(true);
	const double Last = FPlatformTime::Seconds() + 4.0 * SliceS;
	while (Running.load() > 0 && FPlatformTime::Seconds() < Last) { FPlatformProcess::Sleep(0.01f); }
}
