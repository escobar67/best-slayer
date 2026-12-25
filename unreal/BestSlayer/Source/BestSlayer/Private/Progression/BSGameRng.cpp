#include "Progression/BSGameRng.h"

#include "Progression/BSProgressionNum.h"

#include <cstddef>
#include <vector>

namespace BSGameRngDetail
{
	constexpr uint64 PcgMultiplier = 6364136223846793005ull;
	/** Incrément par défaut de RandomPCG (Godot). */
	constexpr uint64 PcgDefaultInc = 1442695040888963407ull;
	constexpr uint64 Two32 = 4294967296ull;

	constexpr uint32 ShaK[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

	uint32 RotR(uint32 X, int32 N) { return (X >> N) | (X << (32 - N)); }

	/** SHA-256 : renvoie les 8 premiers octets, lus en petit-boutiste (comme `decode_s64`). */
	uint64 Sha256Head(std::vector<uint8> Msg)
	{
		const uint64 BitLen = static_cast<uint64>(Msg.size()) * 8u;
		Msg.push_back(0x80);
		while (Msg.size() % 64 != 56)
		{
			Msg.push_back(0);
		}
		for (int32 i = 7; i >= 0; --i)
		{
			Msg.push_back(static_cast<uint8>((BitLen >> (8 * i)) & 0xffu));
		}
		uint32 H[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
		for (std::size_t Block = 0; Block < Msg.size(); Block += 64)
		{
			uint32 W[64];
			for (std::size_t i = 0; i < 16; ++i)
			{
				const std::size_t P = Block + i * 4;
				W[i] = (static_cast<uint32>(Msg[P]) << 24) | (static_cast<uint32>(Msg[P + 1]) << 16)
					| (static_cast<uint32>(Msg[P + 2]) << 8) | static_cast<uint32>(Msg[P + 3]);
			}
			for (int32 i = 16; i < 64; ++i)
			{
				const uint32 S0 = RotR(W[i - 15], 7) ^ RotR(W[i - 15], 18) ^ (W[i - 15] >> 3);
				const uint32 S1 = RotR(W[i - 2], 17) ^ RotR(W[i - 2], 19) ^ (W[i - 2] >> 10);
				W[i] = W[i - 16] + S0 + W[i - 7] + S1;
			}
			uint32 V[8];
			for (int32 i = 0; i < 8; ++i)
			{
				V[i] = H[i];
			}
			for (int32 i = 0; i < 64; ++i)
			{
				const uint32 S1 = RotR(V[4], 6) ^ RotR(V[4], 11) ^ RotR(V[4], 25);
				const uint32 Ch = (V[4] & V[5]) ^ (~V[4] & V[6]);
				const uint32 T1 = V[7] + S1 + Ch + ShaK[i] + W[i];
				const uint32 S0 = RotR(V[0], 2) ^ RotR(V[0], 13) ^ RotR(V[0], 22);
				const uint32 Maj = (V[0] & V[1]) ^ (V[0] & V[2]) ^ (V[1] & V[2]);
				const uint32 T2 = S0 + Maj;
				V[7] = V[6]; V[6] = V[5]; V[5] = V[4]; V[4] = V[3] + T1;
				V[3] = V[2]; V[2] = V[1]; V[1] = V[0]; V[0] = T1 + T2;
			}
			for (int32 i = 0; i < 8; ++i)
			{
				H[i] += V[i];
			}
		}
		uint64 Out = 0;
		for (int32 i = 0; i < 8; ++i)
		{
			const uint32 Byte = (H[i / 4] >> (24 - 8 * (i % 4))) & 0xffu;
			Out |= static_cast<uint64>(Byte) << (8 * i);
		}
		return Out;
	}

	bool IsFixedStream(const FString& Name)
	{
		static const TCHAR* const Names[] = {TEXT("arena"), TEXT("waves"), TEXT("spawns"), TEXT("enemy_ai"), TEXT("boss"),
			TEXT("mutators"), TEXT("events"), TEXT("combat"), TEXT("rift")};
		for (const TCHAR* N : Names)
		{
			if (Name == FString(N)) { return true; }
		}
		return false;
	}

	bool IsSlottedStream(const FString& Name)
	{
		static const TCHAR* const Names[] = {TEXT("loot"), TEXT("loot_reroll"), TEXT("uniques"), TEXT("drops"), TEXT("merchant"),
			TEXT("craft"), TEXT("payback")};
		for (const TCHAR* N : Names)
		{
			if (Name == FString(N)) { return true; }
		}
		return false;
	}
}

// --- Flux ------------------------------------------------------------------------------------------------------------

void FBSGameRng::SetSeed(uint64 Seed)
{
	State = 0;
	Inc = (BSGameRngDetail::PcgDefaultInc << 1) | 1u;
	Next();
	State += Seed;
	Next();
}

uint32 FBSGameRng::Next()
{
	const uint64 Old = State;
	State = Old * BSGameRngDetail::PcgMultiplier + Inc;
	const uint32 XorShifted = static_cast<uint32>(((Old >> 18) ^ Old) >> 27);
	const uint32 Rot = static_cast<uint32>(Old >> 59);
	return (XorShifted >> Rot) | (XorShifted << ((32u - Rot) & 31u));
}

int32 FBSGameRng::IntRange(int32 Lo, int32 Hi)
{
	if (Hi <= Lo)
	{
		return Lo;
	}
	const uint64 N = static_cast<uint64>(static_cast<int64>(Hi) - static_cast<int64>(Lo) + 1);
	const uint64 Limit = BSGameRngDetail::Two32 - (BSGameRngDetail::Two32 % N);
	uint64 R = Next();
	while (R >= Limit)
	{
		R = Next();
	}
	return static_cast<int32>(static_cast<int64>(Lo) + static_cast<int64>(R % N));
}

double FBSGameRng::Float01()
{
	return static_cast<double>(Next()) / 4294967296.0;
}

double FBSGameRng::RangeF(double Lo, double Hi)
{
	return Lo + Float01() * (Hi - Lo);
}

bool FBSGameRng::Chance(double P)
{
	return Float01() < P;
}

int32 FBSGameRng::PickIndex(int32 Num)
{
	return Num <= 0 ? -1 : IntRange(0, Num - 1);
}

int32 FBSGameRng::PickWeighted(const TArray<FBSWeighted>& Items)
{
	TArray<int32> Order;
	int32 Total = 0;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		Order.Add(i);
		Total += FMath::Max(Items[i].Weight, 0);
	}
	if (Total <= 0)
	{
		return -1;
	}
	Order.Sort([&Items](int32 A, int32 B)
	{
		if (BSProgressionNum::Less(Items[A].Id, Items[B].Id)) { return true; }
		if (BSProgressionNum::Less(Items[B].Id, Items[A].Id)) { return false; }
		return A < B;
	});
	const int32 R = IntRange(0, Total - 1);
	int32 Cumulative = 0;
	for (const int32 i : Order)
	{
		Cumulative += FMath::Max(Items[i].Weight, 0);
		if (R < Cumulative)
		{
			return i;
		}
	}
	return -1;
}

int32 FBSGameRng::PickWeightedValues(const TArray<double>& Weights)
{
	double Total = 0.0;
	for (const double W : Weights)
	{
		Total += FMath::Max(W, 0.0);
	}
	if (Total <= 0.0)
	{
		return -1;
	}
	double Roll = Float01() * Total;
	for (int32 i = 0; i < Weights.Num(); ++i)
	{
		Roll -= FMath::Max(Weights[i], 0.0);
		if (Roll < 0.0)
		{
			return i;
		}
	}
	return Weights.Num() - 1;
}

// --- Flux nommés -----------------------------------------------------------------------------------------------------

uint64 FBSRngStreams::DeriveSeed(uint64 InMaster, const FString& Name, int32 Slot)
{
	std::vector<uint8> Bytes;
	for (const char C : {'B', 'S', 'R', 'N', 'G', '1'})
	{
		Bytes.push_back(static_cast<uint8>(C));
	}
	for (int32 i = 0; i < 8; ++i)
	{
		Bytes.push_back(static_cast<uint8>((InMaster >> (8 * i)) & 0xffu));
	}
	// Les noms de flux sont en ASCII (liste fermée, voir ParseKey) : un octet par caractère
	const TCHAR* Chars = *Name;
	for (int32 i = 0; i < Name.Len(); ++i)
	{
		Bytes.push_back(static_cast<uint8>(Chars[i]));
	}
	Bytes.push_back(static_cast<uint8>(Slot & 0xff));
	return BSGameRngDetail::Sha256Head(Bytes);
}

bool FBSRngStreams::ParseKey(const FString& Key, FString& OutName, int32& OutSlot)
{
	const TCHAR* Chars = *Key;
	int32 Colon = -1;
	for (int32 i = 0; i < Key.Len() && Colon < 0; ++i)
	{
		if (Chars[i] == TEXT(':')) { Colon = i; }
	}
	OutSlot = 0;
	if (Colon < 0)
	{
		OutName = Key;
		return BSGameRngDetail::IsFixedStream(Key);
	}
	OutName = Key.Mid(0, Colon);
	const int32 Digits = Key.Len() - Colon - 1;
	if (Digits < 1 || Digits > 2)
	{
		return false;
	}
	for (int32 i = Colon + 1; i < Key.Len(); ++i)
	{
		if (Chars[i] < TEXT('0') || Chars[i] > TEXT('9')) { return false; }
		OutSlot = OutSlot * 10 + static_cast<int32>(Chars[i] - TEXT('0'));
	}
	return OutSlot >= 1 && OutSlot <= MaxSlot && BSGameRngDetail::IsSlottedStream(OutName);
}

void FBSRngStreams::BeginMatch(uint64 InMaster)
{
	Streams.clear();
	Uniques.clear();
	Master = InMaster;
	bSeeded = true;
}

void FBSRngStreams::EndMatch()
{
	Streams.clear();
	Uniques.clear();
	bSeeded = false;
}

FBSGameRng* FBSRngStreams::Stream(const FString& Key)
{
	if (!bAuthority || !bSeeded)
	{
		return nullptr;
	}
	for (FStream& S : Streams)
	{
		if (S.Key == Key)
		{
			return &S.Rng;
		}
	}
	FString Name;
	int32 Slot = 0;
	if (!ParseKey(Key, Name, Slot))
	{
		return nullptr;
	}
	Streams.push_back(FStream{Key, FBSGameRng(DeriveSeed(Master, Name, Slot))});
	return &Streams.back().Rng;
}

FBSUniqueState& FBSRngStreams::UniqueState(const FString& Key)
{
	for (FUnique& U : Uniques)
	{
		if (U.Key == Key)
		{
			return U.State;
		}
	}
	Uniques.push_back(FUnique{Key, FBSUniqueState()});
	return Uniques.back().State;
}

FBSRngSnapshot FBSRngStreams::Snapshot() const
{
	FBSRngSnapshot Out;
	Out.Master = Master;
	for (const FStream& S : Streams)
	{
		FBSRngSnapshot::FStreamState E;
		E.Key = S.Key;
		E.State = S.Rng.GetState();
		Out.Streams.Add(E);
	}
	for (const FUnique& U : Uniques)
	{
		FBSRngSnapshot::FUniqueEntry E;
		E.Key = U.Key;
		E.State = U.State;
		Out.Uniques.Add(E);
	}
	return Out;
}

void FBSRngStreams::Restore(const FBSRngSnapshot& Data)
{
	BeginMatch(Data.Master);
	for (const FBSRngSnapshot::FStreamState& S : Data.Streams)
	{
		if (FBSGameRng* R = Stream(S.Key))
		{
			R->SetState(S.State);
		}
	}
	for (const FBSRngSnapshot::FUniqueEntry& U : Data.Uniques)
	{
		UniqueState(U.Key) = U.State;
	}
}
