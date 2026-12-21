// Remplace, pour g++ dans le cloud, l'en-tête généré par Unreal (UHT) de Data/BSGameDataTypes.h. Il apporte aussi le
// strict nécessaire pour compiler BSGameDataTypes.h et la logique pure des boss (Bosses/BSBossLogic.*) : macros de
// réflexion vides, FName, TMap, TPair, FLinearColor, FRandomStream, TFunctionRef. Ce n'est PAS une référence de
// l'API Unreal : la vraie compilation se fait sur le PC (unreal/tools/build-and-test.ps1).
#pragma once
#include <cctype>
#include <cstring>
#include <functional>
#include <utility>

#define USTRUCT(...)
#define UPROPERTY(...)
#define GENERATED_BODY(...)

#ifndef UE_PI
#define UE_PI 3.1415926535897932f
#define UE_TWO_PI 6.28318530717958647692f
#define UE_HALF_PI 1.57079632679489661923f
#endif

/** Nom d'Unreal : comparaison insensible à la casse, comme FName ; vide ou « None » = NAME_None. */
class FName
{
public:
	FName() = default;
	FName(const char* S) : Str(S ? S : "") {}
	FName(const std::string& S) : Str(S) {}
	bool IsNone() const { return Str.empty() || Lower() == "none"; }
	FString ToString() const { return FString(Str.c_str()); }
	bool operator==(const FName& O) const { return Lower() == O.Lower(); }
	bool operator!=(const FName& O) const { return !(*this == O); }
	bool operator<(const FName& O) const { return Lower() < O.Lower(); }
	const std::string& Raw() const { return Str; }
private:
	std::string Str;
	std::string Lower() const
	{
		std::string L = Str;
		for (char& C : L) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
		return L;
	}
};
inline const FName NAME_None;

template <typename K, typename V>
struct TPair
{
	K Key;
	V Value;
};

/** Table d'Unreal, ordre d'insertion (comme TMap sans suppression). Recherche linéaire : tests seulement. */
template <typename K, typename V>
class TMap
{
public:
	TMap() = default;
	TMap(std::initializer_list<TPair<K, V>> L) { for (const auto& P : L) Add(P.Key, P.Value); }
	V& Add(const K& Key, const V& Value)
	{
		if (V* Found = Find(Key)) { *Found = Value; return *Found; }
		Pairs.push_back({Key, Value});
		return Pairs.back().Value;
	}
	V* Find(const K& Key) { for (auto& P : Pairs) if (P.Key == Key) return &P.Value; return nullptr; }
	const V* Find(const K& Key) const { for (const auto& P : Pairs) if (P.Key == Key) return &P.Value; return nullptr; }
	V& FindChecked(const K& Key) { return *Find(Key); }
	const V& FindChecked(const K& Key) const { return *Find(Key); }
	V FindRef(const K& Key) const { const V* F = Find(Key); return F ? *F : V(); }
	V& FindOrAdd(const K& Key) { if (V* F = Find(Key)) return *F; return Add(Key, V()); }
	bool Contains(const K& Key) const { return Find(Key) != nullptr; }
	V& operator[](const K& Key) { return FindChecked(Key); }
	const V& operator[](const K& Key) const { return FindChecked(Key); }
	int32 Num() const { return static_cast<int32>(Pairs.size()); }
	bool IsEmpty() const { return Pairs.empty(); }
	void Reset() { Pairs.clear(); }
	void Empty() { Pairs.clear(); }
	void GetKeys(TArray<K>& Out) const { Out.Reset(); for (const auto& P : Pairs) Out.Add(P.Key); }
	auto begin() { return Pairs.begin(); }
	auto end() { return Pairs.end(); }
	auto begin() const { return Pairs.begin(); }
	auto end() const { return Pairs.end(); }
private:
	std::vector<TPair<K, V>> Pairs;
};

struct FLinearColor
{
	float R = 0.f, G = 0.f, B = 0.f, A = 1.f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.f) : R(InR), G(InG), B(InB), A(InA) {}
	static const FLinearColor Red;
	static const FLinearColor White;
};
inline const FLinearColor FLinearColor::Red = FLinearColor(1.f, 0.f, 0.f, 1.f);
inline const FLinearColor FLinearColor::White = FLinearColor(1.f, 1.f, 1.f, 1.f);

/** Flux pseudo-aléatoire d'Unreal (Math/RandomStream.h) : même suite pour une même graine. */
class FRandomStream
{
public:
	FRandomStream() = default;
	explicit FRandomStream(int32 InSeed) { Initialize(InSeed); }
	void Initialize(int32 InSeed) { InitialSeed = InSeed; Seed = static_cast<uint32>(InSeed); }
	void Reset() { Seed = static_cast<uint32>(InitialSeed); }
	float FRand() const
	{
		MutateSeed();
		const uint32 Bits = 0x3F800000U | (Seed >> 9);
		float Result;
		std::memcpy(&Result, &Bits, sizeof(Result));
		return Result - 1.f;
	}
	float FRandRange(float Min, float Max) const { return Min + (Max - Min) * FRand(); }
	int32 RandHelper(int32 A) const { return A > 0 ? FMath::Min(FMath::TruncToInt(FRand() * static_cast<float>(A)), A - 1) : 0; }
	int32 RandRange(int32 Min, int32 Max) const { return Min + RandHelper(Max - Min + 1); }
	uint32 GetCurrentSeed() const { return Seed; }
private:
	void MutateSeed() const { Seed = Seed * 196314165U + 907633515U; }
	int32 InitialSeed = 0;
	mutable uint32 Seed = 0;
};

/** Référence de fonction d'Unreal (Templates/Function.h) : ici une std::function, le comportement est le même. */
template <typename Sig>
using TFunctionRef = std::function<Sig>;
