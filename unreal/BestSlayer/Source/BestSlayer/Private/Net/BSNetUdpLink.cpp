#include "Net/BSNetUdpLink.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetWire.h"

namespace BSNetUdp
{
	// Genre d'un datagramme : poids fort = signature du jeu, poids faible = genre
	constexpr int32 Magic = 0xB0;
	constexpr int32 KindAsk = 1;
	constexpr int32 KindChallenge = 2;
	constexpr int32 KindAnswer = 3;
	constexpr int32 KindWelcome = 4;
	constexpr int32 KindData = 5;
	constexpr int32 KindDataNoAck = 6;
	constexpr int32 KindBye = 7;

	constexpr int32 FlagFirst = 1;
	constexpr int32 FlagLast = 2;
	constexpr int32 ChunkHeader = 6;
	/** Morceaux en vol au plus, et numéros d'avance acceptés à la réception. */
	constexpr int32 Window = 64;
	/** File d'un pair qui ne vide plus rien : 4 000 morceaux, soit 4 Mo. */
	constexpr int32 QueueMax = 4000;
	/** Débit fiable : un morceau toutes les 4 ms (2 Mbit/s), par salves de 8. */
	constexpr double CreditPerMs = 0.25;
	constexpr double CreditMax = 8.0;
	constexpr int64 DialEveryMs = 250;
	constexpr int64 KeepAliveMs = 250;
	constexpr int64 AckDelayMs = 15;

	int32 Next16(int32 V) { return (V + 1) & 0xFFFF; }
	/** A − B sur 16 bits, dans [−32768, 32767]. */
	int32 Diff16(int32 A, int32 B)
	{
		const int32 D = (A - B) & 0xFFFF;
		return D < 0x8000 ? D : D - 0x10000;
	}

	uint64 Rotl(uint64 V, int32 By) { return (V << By) | (V >> (64 - By)); }
	void SipRound(uint64 (&V)[4])
	{
		V[0] += V[1]; V[1] = Rotl(V[1], 13); V[1] ^= V[0]; V[0] = Rotl(V[0], 32);
		V[2] += V[3]; V[3] = Rotl(V[3], 16); V[3] ^= V[2];
		V[0] += V[3]; V[3] = Rotl(V[3], 21); V[3] ^= V[0];
		V[2] += V[1]; V[1] = Rotl(V[1], 17); V[1] ^= V[2]; V[2] = Rotl(V[2], 32);
	}
	/** SipHash-2-4 : empreinte à clé, pour un défi que l'hôte n'a pas à retenir. */
	uint64 SipHash(const uint32 (&Key)[4], const TArray<uint8>& Data)
	{
		const uint64 K0 = static_cast<uint64>(Key[0]) | (static_cast<uint64>(Key[1]) << 32);
		const uint64 K1 = static_cast<uint64>(Key[2]) | (static_cast<uint64>(Key[3]) << 32);
		uint64 V[4] = { K0 ^ 0x736f6d6570736575ull, K1 ^ 0x646f72616e646f6dull, K0 ^ 0x6c7967656e657261ull, K1 ^ 0x7465646279746573ull };
		const int32 Size = Data.Num();
		uint64 Word = 0;
		for (int32 I = 0; I < Size; ++I)
		{
			Word |= static_cast<uint64>(Data[I]) << (8 * (I % 8));
			if (I % 8 == 7)
			{
				V[3] ^= Word; SipRound(V); SipRound(V); V[0] ^= Word;
				Word = 0;
			}
		}
		Word |= static_cast<uint64>(Size & 0xFF) << 56;
		V[3] ^= Word; SipRound(V); SipRound(V); V[0] ^= Word;
		V[2] ^= 0xFF;
		for (int32 I = 0; I < 4; ++I)
		{
			SipRound(V);
		}
		return V[0] ^ V[1] ^ V[2] ^ V[3];
	}
}

FBSNetUdpLink::FBSNetUdpLink(IBSNetDatagrams& InOut, IBSNetRandom& InRandom, const FBSNetConfig& InConfig)
	: Out(InOut), Random(InRandom), Config(InConfig)
{
	for (uint32& K : Key)
	{
		K = Random.Next();
	}
}

void FBSNetUdpLink::Listen()
{
	bHost = true;
}

void FBSNetUdpLink::Close()
{
	for (const FPeer& P : Peers)
	{
		Farewell(P, EBSNetBye::Left);   // jeu quitté ou nouvelle session : personne à rappeler
	}
	Peers.Reset();
	Dial = EDial::Idle;
	bHost = false;
}

void FBSNetUdpLink::Connect(const FString& Address)
{
	for (const FPeer& P : Peers)
	{
		Farewell(P, EBSNetBye::Cut);
	}
	Peers.Reset();
	bHost = false;
	Dial = EDial::Asking;
	DialAddress = Address;
	DialSalt[0] = Random.Next();
	DialSalt[1] = Random.Next();
	DialUntilMs = -1;   // posé au premier Tick, qui connaît l'heure
	DialNextMs = 0;
}

FBSNetUdpLink::FPeer* FBSNetUdpLink::Find(int32 Id)
{
	for (FPeer& P : Peers)
	{
		if (P.Id == Id)
		{
			return &P;
		}
	}
	return nullptr;
}

const FBSNetUdpLink::FPeer* FBSNetUdpLink::Find(int32 Id) const
{
	for (const FPeer& P : Peers)
	{
		if (P.Id == Id)
		{
			return &P;
		}
	}
	return nullptr;
}

FBSNetUdpLink::FPeer& FBSNetUdpLink::AddPeer(int32 Id, const FString& Address, uint32 A, uint32 B, int64 NowMs)
{
	FPeer& P = Peers.AddDefaulted_GetRef();
	P.Id = Id;
	P.Address = Address;
	P.TokenA = A;
	P.TokenB = B;
	P.LastHeardMs = NowMs;
	P.LastSentMs = NowMs;
	P.WindowMs = NowMs;
	return P;
}

void FBSNetUdpLink::Cookie(const FString& Address, uint32 SaltA, uint32 SaltB, uint32& OutA, uint32& OutB) const
{
	FBSNetWriter W;
	W.Text(Address);
	W.U32(SaltA);
	W.U32(SaltB);
	const uint64 H = BSNetUdp::SipHash(Key, W.Bytes);
	OutA = static_cast<uint32>(H & 0xFFFFFFFFull);
	OutB = static_cast<uint32>(H >> 32);
}

void FBSNetUdpLink::SendHandshake(const FString& Address, int32 Kind, uint32 A, uint32 B, uint32 C, uint32 D, bool bPad)
{
	FBSNetWriter W;
	W.U8(BSNetUdp::Magic | Kind);
	W.U32(A);
	W.U32(B);
	W.U32(C);
	W.U32(D);
	while (bPad && W.Bytes.Num() < HelloBytes)
	{
		W.U8(0);
	}
	Out.SendTo(Address, W.Bytes);
}

void FBSNetUdpLink::Farewell(const FPeer& P, EBSNetBye Why)
{
	FBSNetWriter W;
	W.U8(BSNetUdp::Magic | BSNetUdp::KindBye);
	W.U32(P.TokenA);
	W.U32(P.TokenB);
	W.U8(static_cast<int32>(Why));
	for (int32 I = 0; I < 3; ++I)   // non fiable : trois copies, sinon l'autre attend le délai de coupure
	{
		Out.SendTo(P.Address, W.Bytes);
	}
}

void FBSNetUdpLink::Disconnect(int32 Peer, EBSNetBye Why)
{
	for (int32 I = 0; I < Peers.Num(); ++I)
	{
		if (Peers[I].Id == Peer)
		{
			Farewell(Peers[I], Why);
			Peers.RemoveAt(I);
			return;
		}
	}
}

void FBSNetUdpLink::SetLoading(int32 Peer, bool bLoading)
{
	if (FPeer* P = Find(Peer))
	{
		P->bLoading = bLoading;
	}
}

bool FBSNetUdpLink::Quality(int32 Peer, double& OutLoss, double& OutRttMs) const
{
	const FPeer* P = Find(Peer);
	if (P == nullptr || !P->bRttKnown)
	{
		return false;
	}
	OutLoss = P->Loss;
	OutRttMs = P->RttMs;
	return true;
}

int32 FBSNetUdpLink::Backlog(int32 Peer) const
{
	int32 Total = 0;
	if (const FPeer* P = Find(Peer))
	{
		for (const FChunk& C : P->Out)
		{
			Total += C.Bytes.Num();
		}
	}
	return Total;
}

void FBSNetUdpLink::Send(int32 Peer, EBSNetChannel Channel, const TArray<uint8>& Bytes)
{
	FPeer* P = Find(Peer);
	if (P == nullptr || P->bDrop || Bytes.Num() == 0)
	{
		return;
	}
	if (Channel != EBSNetChannel::Reliable)
	{
		FBSNetWriter W;
		W.U8(static_cast<int32>(Channel));
		W.Raw(Bytes);
		if (W.Bytes.Num() <= PayloadBytes)
		{
			SendPacket(*P, W.Bytes, TArray<int32>());
		}
		return;
	}
	for (int32 At = 0; At < Bytes.Num(); At += ChunkBytes)
	{
		FChunk& C = P->Out.AddDefaulted_GetRef();
		C.Id = P->NextChunk;
		P->NextChunk = BSNetUdp::Next16(P->NextChunk);
		C.Flags = (At == 0 ? BSNetUdp::FlagFirst : 0) | (At + ChunkBytes >= Bytes.Num() ? BSNetUdp::FlagLast : 0);
		const int32 End = FMath::Min(At + ChunkBytes, Bytes.Num());
		for (int32 I = At; I < End; ++I)
		{
			C.Bytes.Add(Bytes[I]);
		}
	}
	if (P->Out.Num() > BSNetUdp::QueueMax)
	{
		P->bDrop = true;   // ce pair n'écoute plus : coupé au prochain Tick
	}
}

void FBSNetUdpLink::SendPacket(FPeer& P, const TArray<uint8>& Payload, const TArray<int32>& Chunks)
{
	FBSNetWriter W;
	W.U8(BSNetUdp::Magic | (P.bHeard ? BSNetUdp::KindData : BSNetUdp::KindDataNoAck));
	W.U32(P.TokenA);
	W.U32(P.TokenB);
	W.U16(P.OutSeq);
	W.U16(P.InSeq);
	W.U32(P.InBits);
	W.Raw(Payload);
	FSent& S = P.Sent.AddDefaulted_GetRef();
	S.Seq = P.OutSeq;
	S.AtMs = Now;
	S.Chunks = Chunks;
	S.bAnswered = Payload.Num() > 0;
	P.OutSeq = BSNetUdp::Next16(P.OutSeq);
	P.LastSentMs = Now;
	P.bAckDue = false;
	++Counters.Sent;
	Out.SendTo(P.Address, W.Bytes);
}

void FBSNetUdpLink::FlushReliable(FPeer& P, double DeltaMs)
{
	P.Credit = FMath::Min(P.Credit + DeltaMs * BSNetUdp::CreditPerMs, BSNetUdp::CreditMax);
	const double Rto = FMath::Clamp(P.RttMs + 4.0 * P.RttVar + static_cast<double>(BSNetUdp::AckDelayMs), 60.0, 1000.0);
	FBSNetWriter W;
	TArray<int32> Ids;
	const int32 Count = FMath::Min(P.Out.Num(), BSNetUdp::Window);
	for (int32 I = 0; I < Count && P.Credit >= 1.0; ++I)
	{
		FChunk& C = P.Out[I];
		if (BSNetUdp::Diff16(C.Id, P.Out[0].Id) >= BSNetUdp::Window)
		{
			break;   // le premier morceau n'est pas arrivé : l'autre poste ne garderait pas celui-ci
		}
		const double Wait = Rto * static_cast<double>(1 << FMath::Min(C.Tries, 3));
		if (C.SentMs >= 0 && static_cast<double>(Now - C.SentMs) < FMath::Min(Wait, 2000.0))
		{
			continue;
		}
		if (W.Bytes.Num() + BSNetUdp::ChunkHeader + C.Bytes.Num() > PayloadBytes)
		{
			SendPacket(P, W.Bytes, Ids);
			W.Bytes.Reset();
			Ids.Reset();
		}
		W.U8(0);
		W.U16(C.Id);
		W.U8(C.Flags);
		W.Blob(C.Bytes);
		Ids.Add(C.Id);
		Counters.Resent += C.Tries > 0 ? 1 : 0;
		C.SentMs = Now;
		++C.Tries;
		P.Credit -= FMath::Max(static_cast<double>(C.Bytes.Num()) / static_cast<double>(ChunkBytes), 0.1);
	}
	if (Ids.Num() > 0)
	{
		SendPacket(P, W.Bytes, Ids);
	}
}

void FBSNetUdpLink::Tick(int64 NowMs)
{
	// Depuis le dernier Tick, pas depuis Now : Receive l'avance aussi, et le débit accordé tomberait à zéro dès que
	// l'autre poste parle à chaque image
	const double DeltaMs = bClock ? static_cast<double>(FMath::Max(NowMs - TickedMs, static_cast<int64>(0))) : 0.0;
	bClock = true;
	TickedMs = NowMs;
	Now = NowMs;
	if (Dial != EDial::Idle)
	{
		if (DialUntilMs < 0)
		{
			DialUntilMs = Now + static_cast<int64>(Config.ConnectTimeoutS * 1000.f);
		}
		if (Now >= DialUntilMs)
		{
			Dial = EDial::Idle;
			if (Events != nullptr)
			{
				Events->OnConnectFailed();
			}
			return;
		}
		if (Now >= DialNextMs)
		{
			DialNextMs = Now + BSNetUdp::DialEveryMs;
			const bool bAsk = Dial == EDial::Asking;
			SendHandshake(DialAddress, bAsk ? BSNetUdp::KindAsk : BSNetUdp::KindAnswer, DialSalt[0], DialSalt[1], bAsk ? 0 : DialCookie[0],
				bAsk ? 0 : DialCookie[1], true);
		}
	}
	TArray<int32> Gone;
	for (FPeer& P : Peers)
	{
		const int64 Limit = P.bLoading ? Config.LoadingTimeoutMs : Config.TimeoutMaxMs;
		// Une image très longue (arène chargée d'un bloc) : ce poste n'écoutait pas, ce silence ne compte pas
		if (DeltaMs > 1000.0)
		{
			P.LastHeardMs = FMath::Max(P.LastHeardMs, Now - Limit / 2);
		}
		if (P.bDrop || Now - P.LastHeardMs > Limit)
		{
			Gone.Add(P.Id);
			continue;
		}
		// Paquets sans accusé depuis longtemps : perdus
		for (int32 I = 0; I < P.Sent.Num();)
		{
			if (Now - P.Sent[I].AtMs > 2000)
			{
				++P.WindowLost;
				P.Sent.RemoveAt(I);
				continue;
			}
			++I;
		}
		if (Now - P.WindowMs >= 1000)
		{
			const int32 Total = P.WindowAcked + P.WindowLost;
			P.Loss = Total > 0 ? static_cast<double>(P.WindowLost) / static_cast<double>(Total) : 0.0;
			P.WindowAcked = 0;
			P.WindowLost = 0;
			P.WindowMs = Now;
		}
		FlushReliable(P, DeltaMs);
		if ((P.bAckDue && Now - P.LastSentMs >= BSNetUdp::AckDelayMs) || Now - P.LastSentMs >= BSNetUdp::KeepAliveMs)
		{
			SendPacket(P, TArray<uint8>(), TArray<int32>());
		}
	}
	for (const int32 Id : Gone)
	{
		Disconnect(Id, EBSNetBye::Cut);
		if (Events != nullptr)
		{
			Events->OnPeerDisconnected(Id, EBSNetBye::Cut);
		}
	}
}

void FBSNetUdpLink::Receive(const FString& Address, const TArray<uint8>& Bytes, int64 NowMs)
{
	Now = FMath::Max(Now, NowMs);
	++Counters.Received;
	if (Bytes.Num() < 9 || (Bytes[0] & 0xF0) != BSNetUdp::Magic)
	{
		++Counters.Malformed;
		return;
	}
	const int32 Kind = Bytes[0] & 0x0F;
	if (Kind >= BSNetUdp::KindAsk && Kind <= BSNetUdp::KindWelcome)
	{
		OnHandshake(Address, Kind, Bytes);
		return;
	}
	FBSNetReader R(Bytes);
	R.U8();
	const uint32 A = R.U32();
	const uint32 B = R.U32();
	int32 Id = 0;
	for (const FPeer& P : Peers)
	{
		if (P.TokenA == A && P.TokenB == B && P.Address == Address)
		{
			Id = P.Id;
			break;
		}
	}
	if (Id == 0)
	{
		++Counters.Foreign;
		return;
	}
	if (Kind == BSNetUdp::KindBye)
	{
		const EBSNetBye Why = R.Left() > 0 && R.U8() == static_cast<int32>(EBSNetBye::Left) ? EBSNetBye::Left : EBSNetBye::Cut;
		for (int32 I = 0; I < Peers.Num(); ++I)
		{
			if (Peers[I].Id == Id)
			{
				Peers.RemoveAt(I);
				break;
			}
		}
		if (Events != nullptr)
		{
			Events->OnPeerDisconnected(Id, Why);
		}
		return;
	}
	if (Kind == BSNetUdp::KindData || Kind == BSNetUdp::KindDataNoAck)
	{
		OnData(Id, Bytes, Kind == BSNetUdp::KindData);
		return;
	}
	++Counters.Malformed;
}

void FBSNetUdpLink::OnHandshake(const FString& Address, int32 Kind, const TArray<uint8>& Bytes)
{
	const bool bPadded = Kind == BSNetUdp::KindAsk || Kind == BSNetUdp::KindAnswer;
	if (Bytes.Num() != (bPadded ? HelloBytes : 17))
	{
		++Counters.Malformed;
		return;
	}
	FBSNetReader R(Bytes);
	R.U8();
	const uint32 SaltA = R.U32();
	const uint32 SaltB = R.U32();
	const uint32 C = R.U32();
	const uint32 D = R.U32();
	if (bHost && bPadded)
	{
		uint32 CookieA = 0;
		uint32 CookieB = 0;
		Cookie(Address, SaltA, SaltB, CookieA, CookieB);
		if (Kind == BSNetUdp::KindAsk)
		{
			SendHandshake(Address, BSNetUdp::KindChallenge, SaltA, SaltB, CookieA, CookieB, false);
			return;
		}
		if (C != CookieA || D != CookieB)
		{
			++Counters.Foreign;
			return;
		}
		const uint32 TokenA = SaltA ^ CookieA;
		const uint32 TokenB = SaltB ^ CookieB;
		int32 Old = 0;
		for (const FPeer& P : Peers)
		{
			if (P.Address == Address)
			{
				if (P.TokenA == TokenA && P.TokenB == TokenB)
				{
					SendHandshake(Address, BSNetUdp::KindWelcome, SaltA, SaltB, CookieA, CookieB, false);   // réponse perdue
					return;
				}
				Old = P.Id;
			}
		}
		if (Old != 0)
		{
			// Même adresse, nouvelle connexion : le jeu de l'invité a été relancé, l'ancienne liaison est morte
			Disconnect(Old, EBSNetBye::Cut);
			if (Events != nullptr)
			{
				Events->OnPeerDisconnected(Old, EBSNetBye::Cut);
			}
		}
		if (Peers.Num() >= Config.MaxPlayers - 1 + Config.SpareConnections)
		{
			return;
		}
		const int32 Id = NextPeer++;
		AddPeer(Id, Address, TokenA, TokenB, Now);
		SendHandshake(Address, BSNetUdp::KindWelcome, SaltA, SaltB, CookieA, CookieB, false);
		if (Events != nullptr)
		{
			Events->OnPeerConnected(Id);
		}
		return;
	}
	if (bHost || Dial == EDial::Idle || !(Address == DialAddress) || SaltA != DialSalt[0] || SaltB != DialSalt[1])
	{
		++Counters.Foreign;
		return;
	}
	if (Kind == BSNetUdp::KindChallenge && Dial == EDial::Asking)
	{
		DialCookie[0] = C;
		DialCookie[1] = D;
		Dial = EDial::Answering;
		DialNextMs = Now + BSNetUdp::DialEveryMs;
		SendHandshake(DialAddress, BSNetUdp::KindAnswer, DialSalt[0], DialSalt[1], C, D, true);
	}
	else if (Kind == BSNetUdp::KindWelcome && Dial == EDial::Answering && C == DialCookie[0] && D == DialCookie[1])
	{
		Dial = EDial::Idle;
		AddPeer(HostPeer, Address, SaltA ^ C, SaltB ^ D, Now);
		if (Events != nullptr)
		{
			Events->OnPeerConnected(HostPeer);
		}
	}
}

void FBSNetUdpLink::OnAck(FPeer& P, int32 Ack, uint32 Bits)
{
	for (int32 I = 0; I < P.Sent.Num();)
	{
		const int32 Behind = BSNetUdp::Diff16(Ack, P.Sent[I].Seq);
		const bool bAcked = Behind == 0 || (Behind > 0 && Behind <= 32 && (Bits >> (Behind - 1) & 1u) != 0);
		if (!bAcked && Behind <= 3)
		{
			++I;   // pas encore jugé : peut-être seulement en retard
			continue;
		}
		if (bAcked)
		{
			++P.WindowAcked;
			if (Behind == 0 && P.Sent[I].bAnswered)
			{
				const double Sample = static_cast<double>(Now - P.Sent[I].AtMs);
				P.RttVar = P.bRttKnown ? P.RttVar * 0.75 + FMath::Abs(Sample - P.RttMs) * 0.25 : Sample * 0.5;
				P.RttMs = P.bRttKnown ? P.RttMs * 0.875 + Sample * 0.125 : Sample;
				P.bRttKnown = true;
			}
		}
		else
		{
			++P.WindowLost;
		}
		for (const int32 Id : P.Sent[I].Chunks)
		{
			for (int32 J = 0; J < P.Out.Num() && J < BSNetUdp::Window; ++J)
			{
				if (P.Out[J].Id == Id)
				{
					if (bAcked)
					{
						P.Out.RemoveAt(J);
					}
					else if (P.Out[J].SentMs <= P.Sent[I].AtMs)
					{
						P.Out[J].SentMs = -1;   // trois paquets plus récents sont arrivés : renvoi sans attendre
					}
					break;
				}
			}
		}
		P.Sent.RemoveAt(I);
	}
}

void FBSNetUdpLink::OnData(int32 PeerId, const TArray<uint8>& Bytes, bool bHasAck)
{
	FPeer* P = Find(PeerId);
	FBSNetReader R(Bytes);
	R.U8();
	R.U32();
	R.U32();
	const int32 Seq = R.U16();
	const int32 Ack = R.U16();
	const uint32 Bits = R.U32();
	if (P == nullptr || !R.Ok())
	{
		++Counters.Malformed;
		return;
	}
	// Doublon ou paquet trop vieux : déjà traité
	const int32 Ahead = P->bHeard ? BSNetUdp::Diff16(Seq, P->InSeq) : 1;
	if (P->bHeard && (Ahead == 0 || Ahead < -32 || (Ahead < 0 && (P->InBits >> (-Ahead - 1) & 1u) != 0)))
	{
		++Counters.Late;
		return;
	}
	if (!P->bHeard)
	{
		P->InSeq = Seq;
		P->InBits = 0;
		P->bHeard = true;
	}
	else if (Ahead > 0)
	{
		P->InBits = Ahead >= 32 ? 0u : P->InBits << Ahead;
		P->InBits |= Ahead <= 32 ? 1u << (Ahead - 1) : 0u;
		P->InSeq = Seq;
	}
	else
	{
		P->InBits |= 1u << (-Ahead - 1);
	}
	P->LastHeardMs = Now;
	if (bHasAck)
	{
		OnAck(*P, Ack, Bits);
	}
	if (R.Left() == 0)
	{
		return;
	}
	P->bAckDue = true;
	const int32 Type = R.U8();
	if (Type == static_cast<int32>(EBSNetChannel::World) || Type == static_cast<int32>(EBSNetChannel::Input))
	{
		TArray<uint8> Payload;
		while (R.Left() > 0)
		{
			Payload.Add(static_cast<uint8>(R.U8()));
		}
		if (Events != nullptr)
		{
			Events->OnPeerMessage(PeerId, static_cast<EBSNetChannel>(Type), Payload);
		}
		return;
	}
	if (Type != 0)
	{
		++Counters.Malformed;
		return;
	}
	// Tous les morceaux du paquet sont lus avant la moindre livraison : la session peut couper ce pair en les recevant
	TArray<FChunk> Chunks;
	bool bMore = true;
	while (bMore)
	{
		FChunk& C = Chunks.AddDefaulted_GetRef();
		C.Id = R.U16();
		C.Flags = R.U8();
		C.Bytes = R.Blob(ChunkBytes);
		bMore = R.Ok() && R.Left() > 0 && R.U8() == 0;
	}
	if (!R.Done())
	{
		++Counters.Malformed;
		P->bDrop = true;
		return;
	}
	for (const FChunk& C : Chunks)
	{
		P = Find(PeerId);
		if (P == nullptr || !TakeChunk(*P, C))
		{
			return;
		}
	}
}

bool FBSNetUdpLink::TakeChunk(FPeer& P, const FChunk& Chunk)
{
	const int32 PeerId = P.Id;
	const int32 Ahead = BSNetUdp::Diff16(Chunk.Id, P.NextIn);
	if (Ahead < 0)
	{
		return true;   // déjà livré : son accusé s'était perdu
	}
	if (Ahead >= BSNetUdp::Window)
	{
		P.bDrop = true;   // un pair honnête n'a jamais plus d'une fenêtre d'avance
		return false;
	}
	for (const FChunk& C : P.In)
	{
		if (C.Id == Chunk.Id)
		{
			return true;
		}
	}
	P.In.Add(Chunk);
	FPeer* Peer = &P;
	while (Peer != nullptr)
	{
		int32 At = -1;
		for (int32 I = 0; I < Peer->In.Num(); ++I)
		{
			if (Peer->In[I].Id == Peer->NextIn)
			{
				At = I;
				break;
			}
		}
		if (At < 0)
		{
			return true;
		}
		const FChunk C = Peer->In[At];
		Peer->In.RemoveAt(At);
		Peer->NextIn = BSNetUdp::Next16(Peer->NextIn);
		if ((C.Flags & BSNetUdp::FlagFirst) != 0)
		{
			Peer->Assembly.Reset();
		}
		for (const uint8 B : C.Bytes)
		{
			Peer->Assembly.Add(B);
		}
		if (Peer->Assembly.Num() > (bHost ? GuestMessageMax : HostMessageMax))
		{
			Peer->bDrop = true;
			return false;
		}
		if ((C.Flags & BSNetUdp::FlagLast) != 0)
		{
			const TArray<uint8> Message = Peer->Assembly;
			Peer->Assembly.Reset();
			if (Events != nullptr)
			{
				Events->OnPeerMessage(PeerId, EBSNetChannel::Reliable, Message);
			}
			Peer = Find(PeerId);   // la session a pu le couper
		}
	}
	return false;
}
