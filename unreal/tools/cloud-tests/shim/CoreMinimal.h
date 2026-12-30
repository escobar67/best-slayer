// Remplaçant minimal de CoreMinimal.h d'Unreal pour compiler la LOGIQUE PURE du combat avec g++ dans le cloud
// (pas d'Unreal dans la VM). Seuls les types et fonctions utilisés par Source/BestSlayer/*/Combat/BS*.h (hors
// composant et lecture JSON) sont imités. Ce n'est PAS une référence de l'API Unreal : la vraie compilation se fait
// sur le PC (unreal/tools/build-and-test.ps1).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <type_traits>
#include <set>
#include <string>
#include <vector>

/** Référence de fonction d'Unreal (Templates/Function.h) : ici une std::function, le comportement est le même. */
template <typename Sig>
using TFunctionRef = std::function<Sig>;
/** Fonction possédée : même std::function (vide au départ, testable comme un booléen). */
template <typename Sig>
using TFunction = std::function<Sig>;


#define BESTSLAYER_API
#define TEXT(x) x
using TCHAR = char;
// Macros de réflexion d'Unreal : sans effet ici (les en-têtes .generated.h du cloud sont des fichiers vides du shim).
#define UENUM(...)
#define UMETA(...)

/** Chaîne minimale (FString d'Unreal) : juste ce que la logique de combat utilise. */
class FString
{
public:
	FString() = default;
	FString(const char* S) : Str(S ? S : "") {}
	bool IsEmpty() const { return Str.empty(); }
	bool operator==(const FString& O) const { return Str == O.Str; }
	bool operator!=(const FString& O) const { return Str != O.Str; }
	bool operator<(const FString& O) const { return Str < O.Str; }
	FString operator+(const FString& O) const { FString R; R.Str = Str + O.Str; return R; }
	FString& operator+=(const FString& O) { Str += O.Str; return *this; }
	bool StartsWith(const FString& P) const { return Str.compare(0, P.Str.size(), P.Str) == 0; }
	const char* operator*() const { return Str.c_str(); }
	/** Entier en texte (comme FString::FromInt d'Unreal). */
	static FString FromInt(int32_t V) { return FString(std::to_string(V).c_str()); }
	int32_t Len() const { return static_cast<int32_t>(Str.size()); }
	bool EndsWith(const FString& P) const { return Str.size() >= P.Str.size() && Str.compare(Str.size() - P.Str.size(), P.Str.size(), P.Str) == 0; }
	bool Contains(const FString& P) const { return Str.find(P.Str) != std::string::npos; }
	FString ToLower() const { FString R = *this; for (char& C : R.Str) { C = static_cast<char>(std::tolower(static_cast<unsigned char>(C))); } return R; }
	FString Replace(const char* From, const char* To) const { FString R = *this; const std::string F(From), W(To); for (size_t I = 0; !F.empty() && (I = R.Str.find(F, I)) != std::string::npos; I += W.size()) { R.Str.replace(I, F.size(), W); } return R; }
	FString Mid(int32_t Start, int32_t Count) const { FString R; if (Start < static_cast<int32_t>(Str.size()) && Count > 0) { R.Str = Str.substr(Start, Count); } return R; }
private:
	std::string Str;
};
#ifndef PI
#define PI 3.1415926535897932f
#endif

using int32 = int32_t;
using int64 = int64_t;
using uint8 = uint8_t;
using uint32 = uint32_t;
using uint64 = uint64_t;

struct FMath
{
	template <typename T> static T Max(T A, T B) { return A > B ? A : B; }
	template <typename T> static T Min(T A, T B) { return A < B ? A : B; }
	// Unreal mélange float et double (LWC) : même chose ici, au type commun.
	template <typename A, typename B> static auto Min(A X, B Y) -> std::common_type_t<A, B> { using T = std::common_type_t<A, B>; return T(X) < T(Y) ? T(X) : T(Y); }
	template <typename A, typename B> static auto Max(A X, B Y) -> std::common_type_t<A, B> { using T = std::common_type_t<A, B>; return T(X) > T(Y) ? T(X) : T(Y); }
	template <typename T> static T Clamp(T V, T Lo, T Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
	// Unreal accepte float et double mélangés (surcharges LWC) : même chose ici, au type commun.
	template <typename A, typename B, typename C> static auto Clamp(A V, B Lo, C Hi) -> std::common_type_t<A, B, C>
	{
		using T = std::common_type_t<A, B, C>;
		const T X = V, L = Lo, H = Hi;
		return X < L ? L : (X > H ? H : X);
	}
	template <typename T> static T Abs(T V) { return V < 0 ? -V : V; }
	template <typename T> static T Square(T V) { return V * V; }
	static int32 RoundToInt(float V) { return static_cast<int32>(std::floor(V + 0.5f)); }
	static double RoundToDouble(double V) { return std::floor(V + 0.5); }
	static int32 CeilToInt(float V) { return static_cast<int32>(std::ceil(V)); }
	static float Tan(float V) { return std::tan(V); }
	static float Sin(float V) { return std::sin(V); }
	static float Cos(float V) { return std::cos(V); }
	static float Atan2(float Y, float X) { return std::atan2(Y, X); }
	static float Atan(float V) { return std::atan(V); }
	static float Acos(float V) { return std::acos(V); }
	static float Asin(float V) { return std::asin(V); }
	static float Sqrt(float V) { return std::sqrt(V); }
	static float Exp(float V) { return std::exp(V); }
	static float Pow(float A, float B) { return std::pow(A, B); }
	static float Fmod(float A, float B) { return std::fmod(A, B); }
	template <typename T> static T Sign(T V) { return V > 0 ? T(1) : (V < 0 ? T(-1) : T(0)); }
	static int32 TruncToInt(float V) { return static_cast<int32>(V); }
	static int32 FloorToInt(float V) { return static_cast<int32>(std::floor(V)); }
	static float DegreesToRadians(float D) { return D * PI / 180.f; }
	static float RadiansToDegrees(float R) { return R * 180.f / PI; }
	static float Lerp(float A, float B, float T) { return A + (B - A) * T; }
	static float UnwindDegrees(float A)
	{
		while (A > 180.f) A -= 360.f;
		while (A < -180.f) A += 360.f;
		return A;
	}
};

struct FVector
{
	double X = 0, Y = 0, Z = 0;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	static const FVector ZeroVector;
	FVector operator+(const FVector& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
	FVector operator-(const FVector& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
	FVector operator-() const { return {-X, -Y, -Z}; }
	FVector operator*(double S) const { return {X * S, Y * S, Z * S}; }
	FVector operator/(double S) const { return {X / S, Y / S, Z / S}; }
	FVector& operator+=(const FVector& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	double SizeSquared() const { return X * X + Y * Y + Z * Z; }
	FVector GetSafeNormal() const { const double S = Size(); return S < 1e-8 ? FVector() : *this / S; }
	FVector GetSafeNormal2D() const { return FVector(X, Y, 0).GetSafeNormal(); }
	FVector GetClampedToMaxSize(double M) const { const double S = Size(); return S > M && S > 0 ? *this * (M / S) : *this; }
	static FVector CrossProduct(const FVector& A, const FVector& B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }
	static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	bool IsNearlyZero(double Tol = 1e-4) const { return std::fabs(X) <= Tol && std::fabs(Y) <= Tol && std::fabs(Z) <= Tol; }
	double& operator[](int32 I) { return I == 0 ? X : (I == 1 ? Y : Z); }
	double operator[](int32 I) const { return I == 0 ? X : (I == 1 ? Y : Z); }
};
inline const FVector FVector::ZeroVector = FVector();
inline FVector operator*(double S, const FVector& V) { return V * S; }

struct FLinearColor
{
	float R = 0.f, G = 0.f, B = 0.f, A = 1.f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.f) : R(InR), G(InG), B(InB), A(InA) {}
	FLinearColor operator*(float S) const { return {R * S, G * S, B * S, A * S}; }
	static const FLinearColor Red;
	static const FLinearColor White;
	static const FLinearColor Black;
};
inline const FLinearColor FLinearColor::Red = FLinearColor(1.f, 0.f, 0.f, 1.f);
inline const FLinearColor FLinearColor::Black = FLinearColor(0.f, 0.f, 0.f, 1.f);
inline const FLinearColor FLinearColor::White = FLinearColor(1.f, 1.f, 1.f, 1.f);

struct FVector2D
{
	double X = 0, Y = 0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	static const FVector2D ZeroVector;
	FVector2D operator*(double S) const { return {X * S, Y * S}; }
	double Size() const { return std::sqrt(X * X + Y * Y); }
	double SizeSquared() const { return X * X + Y * Y; }
	FVector2D GetSafeNormal() const { const double S = Size(); return S < 1e-8 ? FVector2D() : FVector2D(X / S, Y / S); }
	FVector2D operator-(const FVector2D& O) const { return {X - O.X, Y - O.Y}; }
	FVector2D operator+(const FVector2D& O) const { return {X + O.X, Y + O.Y}; }
	FVector2D operator/(double S) const { return {X / S, Y / S}; }
	static double DotProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
	static double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }
};
inline const FVector2D FVector2D::ZeroVector = FVector2D();

template <typename T>
class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> L) : V(L) {}
	int32 Num() const { return static_cast<int32>(V.size()); }
	void Add(const T& X) { V.push_back(X); }
	void AddDefaulted(int32 N = 1) { V.resize(V.size() + N); }
	[[nodiscard]] T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	void Reset() { V.clear(); }
	void Reserve(int32 N) { V.reserve(static_cast<size_t>(N)); }
	void Empty() { V.clear(); }
	void Insert(const T& X, int32 I) { V.insert(V.begin() + I, X); }
	void RemoveAt(int32 I, int32 Count = 1) { V.erase(V.begin() + I, V.begin() + I + Count); }
	void RemoveAtSwap(int32 I) { V[I] = V.back(); V.pop_back(); }
	template <typename P> void Sort(P Less) { std::sort(V.begin(), V.end(), Less); }
	T& Last() { return V.back(); }
	const T& Last() const { return V.back(); }
	bool IsEmpty() const { return V.empty(); }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < Num(); }
	template <typename P> int32 RemoveAll(P Pred) { const auto N = V.size(); V.erase(std::remove_if(V.begin(), V.end(), Pred), V.end()); return static_cast<int32>(N - V.size()); }
	bool Contains(const T& X) const { return std::find(V.begin(), V.end(), X) != V.end(); }
	template <typename P> T* FindByPredicate(P Pred) { const auto I = std::find_if(V.begin(), V.end(), Pred); return I == V.end() ? nullptr : &*I; }
	template <typename P> const T* FindByPredicate(P Pred) const { const auto I = std::find_if(V.begin(), V.end(), Pred); return I == V.end() ? nullptr : &*I; }
	template <typename P> bool ContainsByPredicate(P Pred) const { return std::find_if(V.begin(), V.end(), Pred) != V.end(); }
	T& operator[](int32 I) { return V[I]; }
	const T& operator[](int32 I) const { return V[I]; }
	auto begin() { return V.begin(); }
	auto end() { return V.end(); }
	auto begin() const { return V.begin(); }
	auto end() const { return V.end(); }
private:
	std::vector<T> V;
};

template <typename T>
class TSet
{
public:
	bool Contains(const T& X) const { return S.count(X) > 0; }
	void Add(const T& X) { S.insert(X); }
	void Reset() { S.clear(); }
	int32 Num() const { return static_cast<int32>(S.size()); }
private:
	std::set<T> S;
};

/** Pointeur partagé : déclaré seulement, pour lire les en-têtes qui le citent (lecture des JSON, jamais compilée ici). */
template <typename T> class TSharedPtr;

// FName et TMap font partie de CoreMinimal.h dans Unreal.
#include "BSGameDataTypes.generated.h"
