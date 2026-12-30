#include "UI/Menus/BSMenuSeed.h"

namespace BSMenuSeedDetail
{
	const TCHAR* const Alphabet = TEXT("0123456789ABCDEFGHJKMNPQRSTVWXYZ");

	uint32 Rotr(uint32 V, uint32 N)
	{
		return (V >> N) | (V << (32u - N));
	}

	/** Premier mot du SHA-256 d'un message de 8 octets (un seul bloc). */
	uint32 Sha256FirstWord(const uint8 (&Bytes)[8])
	{
		static const uint32 K[64] = {
			0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
			0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
			0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
			0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
			0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
			0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
			0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
			0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
		uint32 W[64] = {};
		W[0] = (static_cast<uint32>(Bytes[0]) << 24) | (static_cast<uint32>(Bytes[1]) << 16) | (static_cast<uint32>(Bytes[2]) << 8) | Bytes[3];
		W[1] = (static_cast<uint32>(Bytes[4]) << 24) | (static_cast<uint32>(Bytes[5]) << 16) | (static_cast<uint32>(Bytes[6]) << 8) | Bytes[7];
		W[2] = 0x80000000u;
		W[15] = 64u;
		for (int32 I = 16; I < 64; ++I)
		{
			const uint32 S0 = Rotr(W[I - 15], 7) ^ Rotr(W[I - 15], 18) ^ (W[I - 15] >> 3);
			const uint32 S1 = Rotr(W[I - 2], 17) ^ Rotr(W[I - 2], 19) ^ (W[I - 2] >> 10);
			W[I] = W[I - 16] + S0 + W[I - 7] + S1;
		}
		uint32 H[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
		const uint32 First = H[0];
		for (int32 I = 0; I < 64; ++I)
		{
			const uint32 S1 = Rotr(H[4], 6) ^ Rotr(H[4], 11) ^ Rotr(H[4], 25);
			const uint32 Ch = (H[4] & H[5]) ^ (~H[4] & H[6]);
			const uint32 T1 = H[7] + S1 + Ch + K[I] + W[I];
			const uint32 S0 = Rotr(H[0], 2) ^ Rotr(H[0], 13) ^ Rotr(H[0], 22);
			const uint32 Maj = (H[0] & H[1]) ^ (H[0] & H[2]) ^ (H[1] & H[2]);
			const uint32 T2 = S0 + Maj;
			for (int32 J = 7; J > 0; --J)
			{
				H[J] = H[J - 1];
			}
			H[4] += T1;
			H[0] = T1 + T2;
		}
		return First + H[0];
	}

	/** Valeur d'un caractère Crockford (O = 0, I et L = 1), −1 sinon. */
	int32 ValueOf(uint32 C)
	{
		const uint32 Fixed = C == 'O' ? '0' : ((C == 'I' || C == 'L') ? '1' : C);
		for (int32 I = 0; I < 32; ++I)
		{
			if (static_cast<uint32>(Alphabet[I]) == Fixed)
			{
				return I;
			}
		}
		return -1;
	}

	/**
	 * Le texte en points de code Unicode, comme les String de Godot : UTF-16 (paires de substitution) sous Unreal,
	 * UTF-8 au cloud où un TCHAR est un octet. Sans cela, « été » ou un émoji donnerait une autre graine que Godot.
	 */
	TArray<uint32> CodePoints(const FString& Text)
	{
		TArray<uint32> Out;
		const TCHAR* P = *Text;
		const int32 N = Text.Len();
		for (int32 I = 0; I < N; ++I)
		{
			uint32 C = static_cast<uint32>(P[I]);
			if constexpr (sizeof(TCHAR) == 1)
			{
				C &= 0xffu;
				const int32 More = C >= 0xf0u ? 3 : (C >= 0xe0u ? 2 : (C >= 0xc0u ? 1 : 0));
				if (More > 0 && I + More < N)
				{
					C &= 0x3fu >> More;
					for (int32 K = 0; K < More; ++K)
					{
						C = (C << 6) | (static_cast<uint32>(P[++I]) & 0x3fu);
					}
				}
			}
			else if (C >= 0xd800u && C < 0xdc00u && I + 1 < N)
			{
				const uint32 Low = static_cast<uint32>(P[I + 1]);
				if (Low >= 0xdc00u && Low < 0xe000u)
				{
					C = 0x10000u + ((C - 0xd800u) << 10) + (Low - 0xdc00u);
					++I;
				}
			}
			Out.Add(C);
		}
		return Out;
	}
}

int32 BSMenuSeed::Control(int64 Master)
{
	uint8 Bytes[8];
	const uint64 U = static_cast<uint64>(Master);
	for (int32 I = 0; I < 8; ++I)
	{
		Bytes[I] = static_cast<uint8>((U >> (8 * I)) & 255u);
	}
	return static_cast<int32>(BSMenuSeedDetail::Sha256FirstWord(Bytes) >> 27);
}

FString BSMenuSeed::Encode(int64 Master)
{
	const uint64 U = static_cast<uint64>(Master);
	TCHAR Out[21] = {};
	int32 N = 0;
	Out[N++] = 'B';
	Out[N++] = 'S';
	for (int32 I = 0; I < 14; ++I)
	{
		if (I % 5 == 0)
		{
			Out[N++] = '-';
		}
		const int32 V = I == 13 ? Control(Master) : static_cast<int32>((U >> (5 * (12 - I))) & (I == 0 ? 15u : 31u));
		Out[N++] = BSMenuSeedDetail::Alphabet[V];
	}
	return FString(Out);
}

FBSMenuSeedResult BSMenuSeed::Parse(const FString& Text)
{
	// Bords (tout caractère ≤ 32, comme strip_edges de Godot : espace, tabulation, retour à la ligne) et casse ignorés
	const TArray<uint32> P = BSMenuSeedDetail::CodePoints(Text);
	int32 A = 0;
	int32 B = P.Num();
	while (A < B && P[A] <= 32u)
	{
		++A;
	}
	while (B > A && P[B - 1] <= 32u)
	{
		--B;
	}
	if (A == B)
	{
		return FBSMenuSeedResult();
	}
	TArray<uint32> Clean;
	for (int32 I = A; I < B; ++I)
	{
		if (P[I] != '-' && P[I] != ' ')
		{
			Clean.Add(P[I] >= 'a' && P[I] <= 'z' ? P[I] - 32u : P[I]);
		}
	}
	const bool bPrefix = Clean.Num() >= 2 && Clean[0] == 'B' && Clean[1] == 'S';
	const bool bMarked = bPrefix && B - A > 2 && (P[A + 2] == '-' || P[A + 2] == ' ');
	if (bPrefix && (bMarked || Clean.Num() == 16))
	{
		uint64 Master = 0;
		bool bOk = Clean.Num() == 16;
		int32 Last = -1;
		for (int32 I = 0; bOk && I < 14; ++I)
		{
			Last = BSMenuSeedDetail::ValueOf(Clean[I + 2]);
			bOk = Last >= 0 && !(I == 0 && Last > 15);
			if (bOk && I < 13)
			{
				Master = (Master << 5) | static_cast<uint64>(Last);
			}
		}
		if (bOk && Last == Control(static_cast<int64>(Master)))
		{
			return FBSMenuSeedResult{true, static_cast<int64>(Master)};
		}
		return FBSMenuSeedResult{false, 0};
	}
	// Mot libre : même hachage que String.hash() de Godot (djb2 sur 32 bits, par point de code), donc même partie
	uint32 H = 5381u;
	for (int32 I = A; I < B; ++I)
	{
		H = H * 33u + P[I];
	}
	return FBSMenuSeedResult{true, H == 0u ? int64(1) : static_cast<int64>(H)};
}

int32 BSMenuSeed::ToRunSeed(int64 Master)
{
	const uint64 U = static_cast<uint64>(Master);
	const int32 V = static_cast<int32>((U ^ (U >> 32)) & 0x7fffffffu);
	return V != 0 ? V : 1;
}
