#include "Core/BSSaveJson.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

#ifndef BS_CLOUD_TESTS
#include "Containers/StringConv.h"
#endif

namespace BSSaveJsonDetail
{
	const FBSSaveValue NullValue;
	constexpr int32 MaxDepth = 256;
	constexpr int64 MaxSafeInt = 9007199254740992LL;
	const char* const BigIntPrefix = "#i64:";
	constexpr size_t BigIntPrefixLen = 5;

	/** Convertit un réel en entier sans comportement indéfini. */
	int64 ToInt(double V, int64 Fallback)
	{
		if (!std::isfinite(V))
		{
			return Fallback;
		}
		if (V >= 9223372036854775807.0)
		{
			return std::numeric_limits<int64>::max();
		}
		if (V <= -9223372036854775808.0)
		{
			return std::numeric_limits<int64>::min();
		}
		return static_cast<int64>(V);
	}

	class FReader
	{
	public:
		explicit FReader(const std::string& InText) : Cur(InText.data()), End(InText.data() + InText.size()) {}

		bool ReadAll(FBSSaveValue& Out)
		{
			if (!Value(Out, 0))
			{
				return false;
			}
			Space();
			return Cur == End;
		}

	private:
		const char* Cur;
		const char* End;

		void Space()
		{
			while (Cur < End && static_cast<unsigned char>(*Cur) <= 32)
			{
				++Cur;
			}
		}

		bool Take(char C)
		{
			Space();
			if (Cur < End && *Cur == C)
			{
				++Cur;
				return true;
			}
			return false;
		}

		bool Word(const char* W)
		{
			const char* P = Cur;
			for (; *W != '\0'; ++W, ++P)
			{
				if (P >= End || *P != *W)
				{
					return false;
				}
			}
			Cur = P;
			return true;
		}

		static bool IsDigit(char C) { return C >= '0' && C <= '9'; }

		bool Number(FBSSaveValue& Out)
		{
			const char* From = Cur;
			if (*Cur == '-')
			{
				++Cur;
			}
			const char* Digits = Cur;
			while (Cur < End && IsDigit(*Cur)) { ++Cur; }
			if (Cur == Digits)
			{
				return false;
			}
			if (Cur < End && *Cur == '.')
			{
				++Cur;
				while (Cur < End && IsDigit(*Cur)) { ++Cur; }
			}
			if (Cur < End && (*Cur == 'e' || *Cur == 'E'))
			{
				++Cur;
				if (Cur < End && (*Cur == '+' || *Cur == '-')) { ++Cur; }
				const char* Exp = Cur;
				while (Cur < End && IsDigit(*Cur)) { ++Cur; }
				if (Cur == Exp)
				{
					return false;
				}
			}
			double V = 0.0;
			const std::from_chars_result R = std::from_chars(From, Cur, V);
			if (R.ec == std::errc::result_out_of_range)
			{
				// Trop grand ou trop petit : aucune mesure du jeu n'y arrive, un fichier trafiqué ne doit rien donner
				V = 0.0;
			}
			else if (R.ec != std::errc())
			{
				return false;
			}
			Out = FBSSaveValue(V);
			return true;
		}

		bool Hex4(uint32& Out)
		{
			if (End - Cur < 4)
			{
				return false;
			}
			Out = 0;
			for (int32 I = 0; I < 4; ++I, ++Cur)
			{
				const char C = *Cur;
				uint32 D = 0;
				if (IsDigit(C)) { D = static_cast<uint32>(C - '0'); }
				else if (C >= 'a' && C <= 'f') { D = static_cast<uint32>(C - 'a') + 10u; }
				else if (C >= 'A' && C <= 'F') { D = static_cast<uint32>(C - 'A') + 10u; }
				else { return false; }
				Out = Out * 16u + D;
			}
			return true;
		}

		static void PutUtf8(std::string& S, uint32 C)
		{
			if (C < 0x80u)
			{
				S.push_back(static_cast<char>(C));
			}
			else if (C < 0x800u)
			{
				S.push_back(static_cast<char>(0xC0u | (C >> 6)));
				S.push_back(static_cast<char>(0x80u | (C & 0x3Fu)));
			}
			else if (C < 0x10000u)
			{
				S.push_back(static_cast<char>(0xE0u | (C >> 12)));
				S.push_back(static_cast<char>(0x80u | ((C >> 6) & 0x3Fu)));
				S.push_back(static_cast<char>(0x80u | (C & 0x3Fu)));
			}
			else
			{
				S.push_back(static_cast<char>(0xF0u | (C >> 18)));
				S.push_back(static_cast<char>(0x80u | ((C >> 12) & 0x3Fu)));
				S.push_back(static_cast<char>(0x80u | ((C >> 6) & 0x3Fu)));
				S.push_back(static_cast<char>(0x80u | (C & 0x3Fu)));
			}
		}

		bool Text(std::string& Out)
		{
			if (!Take('"'))
			{
				return false;
			}
			while (Cur < End)
			{
				const char C = *Cur++;
				if (C == '"')
				{
					return true;
				}
				if (C != '\\')
				{
					Out.push_back(C);
					continue;
				}
				if (Cur >= End)
				{
					return false;
				}
				switch (*Cur++)
				{
				case '"': Out.push_back('"'); break;
				case '\\': Out.push_back('\\'); break;
				case '/': Out.push_back('/'); break;
				case 'b': Out.push_back('\b'); break;
				case 'f': Out.push_back('\f'); break;
				case 'n': Out.push_back('\n'); break;
				case 'r': Out.push_back('\r'); break;
				case 't': Out.push_back('\t'); break;
				case 'u':
				{
					uint32 Code = 0;
					if (!Hex4(Code))
					{
						return false;
					}
					if (Code >= 0xD800u && Code <= 0xDBFFu)
					{
						uint32 Low = 0;
						if (End - Cur < 6 || Cur[0] != '\\' || Cur[1] != 'u')
						{
							return false;
						}
						Cur += 2;
						if (!Hex4(Low) || Low < 0xDC00u || Low > 0xDFFFu)
						{
							return false;
						}
						Code = 0x10000u + ((Code - 0xD800u) << 10) + (Low - 0xDC00u);
					}
					else if (Code >= 0xDC00u && Code <= 0xDFFFu)
					{
						return false;
					}
					PutUtf8(Out, Code);
					break;
				}
				default: return false;
				}
			}
			return false;
		}

		bool List(FBSSaveValue& Out, int32 Depth)
		{
			Out = FBSSaveValue::Array();
			bool bFirst = true;
			while (true)
			{
				if (Take(']'))
				{
					return true;
				}
				if (!bFirst)
				{
					if (!Take(','))
					{
						return false;
					}
					// Une virgule finale est acceptée, comme dans Godot
					if (Take(']'))
					{
						return true;
					}
				}
				bFirst = false;
				FBSSaveValue Item;
				if (!Value(Item, Depth + 1))
				{
					return false;
				}
				Out.Add(Item);
			}
		}

		bool Dict(FBSSaveValue& Out, int32 Depth)
		{
			Out = FBSSaveValue::Object();
			bool bFirst = true;
			while (true)
			{
				if (Take('}'))
				{
					return true;
				}
				if (!bFirst)
				{
					if (!Take(','))
					{
						return false;
					}
					if (Take('}'))
					{
						return true;
					}
				}
				bFirst = false;
				std::string Key;
				FBSSaveValue Item;
				if (!Text(Key) || !Take(':') || !Value(Item, Depth + 1))
				{
					return false;
				}
				Out.Set(Key, Item);
			}
		}

		bool Value(FBSSaveValue& Out, int32 Depth)
		{
			Space();
			if (Cur >= End || Depth > MaxDepth)
			{
				return false;
			}
			switch (*Cur)
			{
			case '{': ++Cur; return Dict(Out, Depth);
			case '[': ++Cur; return List(Out, Depth);
			case '"':
			{
				std::string S;
				if (!Text(S))
				{
					return false;
				}
				Out = FBSSaveValue(S);
				return true;
			}
			case 't': Out = FBSSaveValue(true); return Word("true");
			case 'f': Out = FBSSaveValue(false); return Word("false");
			case 'n': Out = FBSSaveValue(); return Word("null");
			default: return (*Cur == '-' || IsDigit(*Cur)) && Number(Out);
			}
		}
	};

	void PutText(std::string& Out, const std::string& S)
	{
		Out.push_back('"');
		for (const char C : S)
		{
			switch (C)
			{
			case '"': Out += "\\\""; break;
			case '\\': Out += "\\\\"; break;
			case '\b': Out += "\\b"; break;
			case '\f': Out += "\\f"; break;
			case '\n': Out += "\\n"; break;
			case '\r': Out += "\\r"; break;
			case '\t': Out += "\\t"; break;
			// Godot écrit « \v », qu'il ne sait pas relire : écrit ici dans la forme standard
			case '\v': Out += "\\u000b"; break;
			default: Out.push_back(C); break;
			}
		}
		Out.push_back('"');
	}

	void Put(std::string& Out, const FBSSaveValue& V, bool bIndent, bool bSort, int32 Level)
	{
		const auto Line = [&Out, bIndent](int32 L)
		{
			if (bIndent)
			{
				Out.push_back('\n');
				Out.append(static_cast<size_t>(L), '\t');
			}
		};
		switch (V.GetType())
		{
		case FBSSaveValue::EType::Null: Out += "null"; return;
		case FBSSaveValue::EType::Bool: Out += V.AsBool() ? "true" : "false"; return;
		case FBSSaveValue::EType::Int: Out += std::to_string(V.AsInt()); return;
		case FBSSaveValue::EType::Float: Out += BSSaveJson::NumberText(V.AsDouble()); return;
		case FBSSaveValue::EType::Text: PutText(Out, V.AsText()); return;
		case FBSSaveValue::EType::Array:
		{
			if (V.Num() == 0)
			{
				Out += "[]";
				return;
			}
			Out.push_back('[');
			for (int32 I = 0; I < V.Num(); ++I)
			{
				if (I > 0) { Out.push_back(','); }
				Line(Level + 1);
				Put(Out, V.At(I), bIndent, bSort, Level + 1);
			}
			Line(Level);
			Out.push_back(']');
			return;
		}
		case FBSSaveValue::EType::Object:
		{
			if (V.Num() == 0)
			{
				Out += "{}";
				return;
			}
			std::vector<int32> Order;
			for (int32 I = 0; I < V.Num(); ++I) { Order.push_back(I); }
			if (bSort)
			{
				std::sort(Order.begin(), Order.end(), [&V](int32 A, int32 B) { return V.KeyAt(A) < V.KeyAt(B); });
			}
			Out.push_back('{');
			for (size_t I = 0; I < Order.size(); ++I)
			{
				if (I > 0) { Out.push_back(','); }
				Line(Level + 1);
				PutText(Out, V.KeyAt(Order[I]));
				Out += bIndent ? ": " : ":";
				Put(Out, V.At(Order[I]), bIndent, bSort, Level + 1);
			}
			Line(Level);
			Out.push_back('}');
			return;
		}
		}
	}

	template <typename F>
	FBSSaveValue Map(const FBSSaveValue& V, F&& Leaf)
	{
		if (V.IsObject())
		{
			FBSSaveValue Out = FBSSaveValue::Object();
			for (int32 I = 0; I < V.Num(); ++I) { Out.Set(V.KeyAt(I), Map(V.At(I), Leaf)); }
			return Out;
		}
		if (V.IsArray())
		{
			FBSSaveValue Out = FBSSaveValue::Array();
			for (int32 I = 0; I < V.Num(); ++I) { Out.Add(Map(V.At(I), Leaf)); }
			return Out;
		}
		return Leaf(V);
	}

	uint32 Rot(uint32 X, int32 N) { return (X >> N) | (X << (32 - N)); }
}

// --- Valeur ----------------------------------------------------------------------------------------------------------

int64 FBSSaveValue::AsInt(int64 Fallback) const
{
	if (Type == EType::Int)
	{
		return Whole;
	}
	return Type == EType::Float ? BSSaveJsonDetail::ToInt(Real, Fallback) : Fallback;
}

double FBSSaveValue::AsDouble(double Fallback) const
{
	if (Type == EType::Int)
	{
		return static_cast<double>(Whole);
	}
	return Type == EType::Float && std::isfinite(Real) ? Real : Fallback;
}

const FBSSaveValue& FBSSaveValue::At(int32 Index) const
{
	return Index >= 0 && Index < Num() ? Items[static_cast<size_t>(Index)] : BSSaveJsonDetail::NullValue;
}

int32 FBSSaveValue::IndexOf(const std::string& Key) const
{
	for (size_t I = 0; I < Keys.size(); ++I)
	{
		if (Keys[I] == Key)
		{
			return static_cast<int32>(I);
		}
	}
	return -1;
}

const FBSSaveValue& FBSSaveValue::operator[](const std::string& Key) const
{
	return At(IndexOf(Key));
}

void FBSSaveValue::Set(const std::string& Key, const FBSSaveValue& V)
{
	// Copie d'abord : V peut être un enfant de cette valeur
	const FBSSaveValue Copy = V;
	if (Type != EType::Object)
	{
		*this = Object();
	}
	const int32 I = IndexOf(Key);
	if (I >= 0)
	{
		Items[static_cast<size_t>(I)] = Copy;
		return;
	}
	Keys.push_back(Key);
	Items.push_back(Copy);
}

FBSSaveValue& FBSSaveValue::Child(const std::string& Key, EType Wanted)
{
	if (Type != EType::Object || (*this)[Key].GetType() != Wanted)
	{
		Set(Key, FBSSaveValue(Wanted));
	}
	return Items[static_cast<size_t>(IndexOf(Key))];
}

void FBSSaveValue::Remove(const std::string& Key)
{
	const int32 I = IndexOf(Key);
	if (I >= 0)
	{
		Keys.erase(Keys.begin() + I);
		Items.erase(Items.begin() + I);
	}
}

void FBSSaveValue::Add(const FBSSaveValue& V)
{
	const FBSSaveValue Copy = V;
	if (Type != EType::Array)
	{
		*this = Array();
	}
	Items.push_back(Copy);
}

void FBSSaveValue::AddFront(const FBSSaveValue& V)
{
	const FBSSaveValue Copy = V;
	if (Type != EType::Array)
	{
		*this = Array();
	}
	Items.insert(Items.begin(), Copy);
}

void FBSSaveValue::RemoveAt(int32 Index)
{
	if (Index >= 0 && Index < Num())
	{
		Items.erase(Items.begin() + Index);
		if (Type == EType::Object)
		{
			Keys.erase(Keys.begin() + Index);
		}
	}
}

void FBSSaveValue::Clear()
{
	Keys.clear();
	Items.clear();
}

bool FBSSaveValue::ContainsText(const std::string& V) const
{
	return Type == EType::Array && std::any_of(Items.begin(), Items.end(), [&V](const FBSSaveValue& I) { return I.IsText() && I.Str == V; });
}

void FBSSaveValue::RemoveText(const std::string& V)
{
	if (Type == EType::Array)
	{
		Items.erase(std::remove_if(Items.begin(), Items.end(), [&V](const FBSSaveValue& I) { return I.IsText() && I.Str == V; }), Items.end());
	}
}

bool FBSSaveValue::operator==(const FBSSaveValue& O) const
{
	if (IsNumber() && O.IsNumber())
	{
		return Type == EType::Int && O.Type == EType::Int ? Whole == O.Whole : AsDouble() == O.AsDouble();
	}
	if (Type != O.Type || Items.size() != O.Items.size())
	{
		return false;
	}
	switch (Type)
	{
	case EType::Null: return true;
	case EType::Bool: return Whole == O.Whole;
	case EType::Text: return Str == O.Str;
	case EType::Array:
		return Items == O.Items;
	case EType::Object:
		for (size_t I = 0; I < Keys.size(); ++I)
		{
			const int32 J = O.IndexOf(Keys[I]);
			if (J < 0 || !(Items[I] == O.Items[static_cast<size_t>(J)]))
			{
				return false;
			}
		}
		return true;
	default: return false;
	}
}

// --- Texte -----------------------------------------------------------------------------------------------------------

bool BSSaveJson::Parse(const std::string& Text, FBSSaveValue& Out)
{
	FBSSaveValue V;
	if (!BSSaveJsonDetail::FReader(Text).ReadAll(V))
	{
		Out = FBSSaveValue();
		return false;
	}
	Out = V;
	return true;
}

std::string BSSaveJson::Write(const FBSSaveValue& V, bool bIndent, bool bSortKeys)
{
	std::string Out;
	BSSaveJsonDetail::Put(Out, V, bIndent, bSortKeys, 0);
	return Out;
}

std::string BSSaveJson::NumberText(double V)
{
	if (!std::isfinite(V))
	{
		return "null";
	}
	if (V == 0.0)
	{
		return "0.0";
	}
	const int32 Magnitude = static_cast<int32>(std::floor(std::log10(std::fabs(V))));
	const int32 Decimals = std::clamp(14 - Magnitude, 1, 32);
	// 309 chiffres avant la virgule au plus, puis 32
	char Buffer[400];
	const std::to_chars_result R = std::to_chars(Buffer, Buffer + sizeof(Buffer), V, std::chars_format::fixed, Decimals);
	std::string S(Buffer, R.ptr);
	const size_t Dot = S.find('.');
	size_t Last = S.size();
	while (Last > Dot + 2 && S[Last - 1] == '0')
	{
		--Last;
	}
	S.resize(Last);
	return S;
}

std::string BSSaveJson::Sha256Hex(const std::string& Bytes)
{
	using BSSaveJsonDetail::Rot;
	static const uint32 K[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
	uint32 H[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
	std::string M = Bytes;
	const uint64 Bits = static_cast<uint64>(Bytes.size()) * 8u;
	M.push_back(static_cast<char>(0x80));
	while (M.size() % 64 != 56)
	{
		M.push_back('\0');
	}
	for (int32 I = 7; I >= 0; --I)
	{
		M.push_back(static_cast<char>((Bits >> (I * 8)) & 0xFFu));
	}
	for (size_t Off = 0; Off < M.size(); Off += 64)
	{
		uint32 W[64];
		for (size_t I = 0; I < 16; ++I)
		{
			const auto B = [&M, Off, I](size_t N) { return static_cast<uint32>(static_cast<unsigned char>(M[Off + I * 4 + N])); };
			W[I] = (B(0) << 24) | (B(1) << 16) | (B(2) << 8) | B(3);
		}
		for (size_t I = 16; I < 64; ++I)
		{
			const uint32 S0 = Rot(W[I - 15], 7) ^ Rot(W[I - 15], 18) ^ (W[I - 15] >> 3);
			const uint32 S1 = Rot(W[I - 2], 17) ^ Rot(W[I - 2], 19) ^ (W[I - 2] >> 10);
			W[I] = W[I - 16] + S0 + W[I - 7] + S1;
		}
		uint32 S[8];
		std::copy(H, H + 8, S);
		for (size_t I = 0; I < 64; ++I)
		{
			const uint32 T1 = S[7] + (Rot(S[4], 6) ^ Rot(S[4], 11) ^ Rot(S[4], 25)) + ((S[4] & S[5]) ^ (~S[4] & S[6])) + K[I] + W[I];
			const uint32 T2 = (Rot(S[0], 2) ^ Rot(S[0], 13) ^ Rot(S[0], 22)) + ((S[0] & S[1]) ^ (S[0] & S[2]) ^ (S[1] & S[2]));
			for (size_t J = 7; J > 0; --J)
			{
				S[J] = S[J - 1];
			}
			S[4] += T1;
			S[0] = T1 + T2;
		}
		for (size_t I = 0; I < 8; ++I)
		{
			H[I] += S[I];
		}
	}
	std::string Out;
	for (const uint32 Part : H)
	{
		for (int32 Shift = 28; Shift >= 0; Shift -= 4)
		{
			Out.push_back("0123456789abcdef"[(Part >> Shift) & 15u]);
		}
	}
	return Out;
}

std::string BSSaveJson::Checksum(const FBSSaveValue& V)
{
	if (!V.Has("checksum"))
	{
		return Sha256Hex(Write(V, false, true));
	}
	FBSSaveValue Bare = V;
	Bare.Remove("checksum");
	return Sha256Hex(Write(Bare, false, true));
}

FBSSaveValue BSSaveJson::EncodeBigInts(const FBSSaveValue& V)
{
	return BSSaveJsonDetail::Map(V, [](const FBSSaveValue& L) -> FBSSaveValue
	{
		if (L.GetType() == FBSSaveValue::EType::Int && (L.AsInt() > BSSaveJsonDetail::MaxSafeInt || L.AsInt() < -BSSaveJsonDetail::MaxSafeInt))
		{
			return FBSSaveValue(BSSaveJsonDetail::BigIntPrefix + std::to_string(L.AsInt()));
		}
		return L;
	});
}

FBSSaveValue BSSaveJson::DecodeBigInts(const FBSSaveValue& V)
{
	return BSSaveJsonDetail::Map(V, [](const FBSSaveValue& L) -> FBSSaveValue
	{
		if (!L.IsText())
		{
			return L;
		}
		const std::string S = L.AsText();
		if (S.compare(0, BSSaveJsonDetail::BigIntPrefixLen, BSSaveJsonDetail::BigIntPrefix) != 0)
		{
			return L;
		}
		int64 N = 0;
		const char* const From = S.data() + BSSaveJsonDetail::BigIntPrefixLen;
		const char* const To = S.data() + S.size();
		const std::from_chars_result R = std::from_chars(From, To, N);
		return R.ec == std::errc() && R.ptr == To && From != To ? FBSSaveValue(N) : L;
	});
}

FBSSaveValue BSSaveJson::Normalize(const FBSSaveValue& V)
{
	FBSSaveValue Out;
	Parse(Write(EncodeBigInts(V)), Out);
	return Out;
}

std::string BSSaveJson::Seal(const FBSSaveValue& V, bool bIndent)
{
	FBSSaveValue Out = Normalize(V);
	Out.Remove("checksum");
	Out.Set("checksum", Checksum(Out));
	return Write(Out, bIndent, bIndent);
}

bool BSSaveJson::Unseal(const std::string& Text, FBSSaveValue& Out)
{
	FBSSaveValue V;
	Out = FBSSaveValue();
	if (!Parse(Text, V) || !V.IsObject() || V.Num() < 2)
	{
		return false;
	}
	const std::string Stored = V["checksum"].AsText();
	V.Remove("checksum");
	if (Stored != Checksum(V))
	{
		return false;
	}
	Out = DecodeBigInts(V);
	return true;
}

std::string BSSaveJson::ToUtf8(const FString& S)
{
#ifdef BS_CLOUD_TESTS
	return std::string(*S);
#else
	const FTCHARToUTF8 Utf8(*S);
	return std::string(reinterpret_cast<const char*>(Utf8.Get()), static_cast<size_t>(Utf8.Length()));
#endif
}

FString BSSaveJson::FromUtf8(const std::string& S)
{
#ifdef BS_CLOUD_TESTS
	return FString(S.c_str());
#else
	return FString(UTF8_TO_TCHAR(S.c_str()));
#endif
}
