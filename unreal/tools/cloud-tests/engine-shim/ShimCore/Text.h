// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "ShimCore/Containers.h"
class FString; class FName; class FText;
class FStringView { public: FStringView(); FStringView(const TCHAR*); FStringView(const FString&); int32 Len() const; bool IsEmpty() const; const TCHAR* GetData() const; };
namespace UEShim
{
	consteval void BadFormat(const char* Why);
	// Unreal vérifie les formats de Printf / UE_LOG à la compilation : %s veut un const TCHAR*, %d un entier de 32 bits, etc.
	template <typename T> consteval char Kind()
	{
		using U = std::decay_t<T>;
		if constexpr (std::is_same_v<U, const TCHAR*> || std::is_same_v<U, TCHAR*>) { return 's'; }
		else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) { return 'S'; }
		else if constexpr (std::is_same_v<U, TCHAR> || std::is_same_v<U, char>) { return 'c'; }
		else if constexpr (std::is_floating_point_v<U>) { return 'f'; }
		else if constexpr (std::is_enum_v<U> || std::is_integral_v<U>) { return sizeof(U) == 8 ? 'l' : 'd'; }
		else if constexpr (std::is_pointer_v<U>) { return 'p'; }
		else { return '?'; }
	}
	template <typename... Ts> struct TFormat
	{
		template <size_t N> consteval TFormat(const TCHAR (&F)[N])
		{
			constexpr size_t Count = sizeof...(Ts);
			const char Kinds[Count + 1] = {Kind<Ts>()..., 0};
			size_t A = 0;
			for (size_t I = 0; I + 1 < N; ++I)
			{
				if (F[I] != L'%') { continue; }
				++I;
				if (F[I] == L'%') { continue; }
				bool b64 = false;
				while (I + 1 < N && (F[I] == L'-' || F[I] == L'+' || F[I] == L' ' || F[I] == L'#' || F[I] == L'.' || F[I] == L'*' || (F[I] >= L'0' && F[I] <= L'9')))
				{
					if (F[I] == L'*') { if (A >= Count || Kinds[A] != 'd') { BadFormat("'*' veut un int32"); } ++A; }
					++I;
				}
				while (F[I] == L'l' || F[I] == L'h' || F[I] == L'z') { b64 = b64 || (F[I] == L'l' && F[I + 1] == L'l') || F[I] == L'z'; ++I; }
				if (A >= Count) { BadFormat("pas assez d'arguments"); }
				const char K = Kinds[A++];
				switch (F[I])
				{
				case L's': if (K != 's') { BadFormat("%s veut un const TCHAR* (FString : *Texte)"); } break;
				case L'S': if (K != 'S') { BadFormat("%S veut un const char*"); } break;
				case L'd': case L'i': case L'u': case L'x': case L'X': if (K != (b64 ? 'l' : 'd') && K != 'c') { BadFormat(b64 ? "%lld veut un entier de 64 bits" : "%d veut un entier de 32 bits"); } break;
				case L'f': case L'g': case L'e': if (K != 'f') { BadFormat("%f veut un flottant"); } break;
				case L'c': if (K != 'c' && K != 'd') { BadFormat("%c veut un caractère"); } break;
				case L'p': if (K != 'p' && K != 's') { BadFormat("%p veut un pointeur"); } break;
				default: BadFormat("format inconnu");
				}
			}
			if (A != Count) { BadFormat("trop d'arguments"); }
		}
	};
}
struct ESearchCase { enum Type { CaseSensitive, IgnoreCase }; };
struct ESearchDir { enum Type { FromStart, FromEnd }; };
struct FChar { static bool IsHexDigit(TCHAR); static bool IsDigit(TCHAR); static bool IsAlpha(TCHAR); static bool IsAlnum(TCHAR); static bool IsUpper(TCHAR); static bool IsLower(TCHAR); static bool IsWhitespace(TCHAR); static TCHAR ToUpper(TCHAR); static TCHAR ToLower(TCHAR); };
struct FCString { static int32 Atoi(const TCHAR*); static float Atof(const TCHAR*); static double Atod(const TCHAR*); static int32 Strcmp(const TCHAR*, const TCHAR*); static int32 Stricmp(const TCHAR*, const TCHAR*); static int32 Strlen(const TCHAR*); static bool ToBool(const TCHAR*); };
class FString
{
public:
	FString(); FString(const FString&); FString(FString&&); FString(const TCHAR*); FString(int32 Len, const TCHAR*); explicit FString(const ANSICHAR*); explicit FString(FStringView);
	FString& operator=(const FString&); FString& operator=(FString&&); FString& operator=(const TCHAR*);
	const TCHAR* operator*() const; TCHAR& operator[](int32); const TCHAR& operator[](int32) const; int32 Len() const; bool IsEmpty() const; bool IsValidIndex(int32) const; void Empty(int32 = 0); void Reset(int32 = 0); void Reserve(int32);
	FString& Append(const FString&); FString& AppendChar(TCHAR); void AppendInt(int32); void InsertAt(int32, const FString&); void RemoveAt(int32, int32 = 1, EAllowShrinking = EAllowShrinking::Default);
	FString& operator+=(const FString&); FString& operator+=(const TCHAR*); FString& operator+=(TCHAR); FString& operator/=(const FString&);
	friend FString operator+(const FString&, const FString&); friend FString operator+(const FString&, const TCHAR*); friend FString operator+(const TCHAR*, const FString&); friend FString operator+(const FString&, TCHAR);
	friend FString operator/(const FString&, const FString&); friend FString operator/(const FString&, const TCHAR*);
	friend bool operator==(const FString&, const FString&); friend bool operator==(const FString&, const TCHAR*); friend bool operator<(const FString&, const FString&);
	template <typename... Ts> static FString Printf(UEShim::TFormat<std::type_identity_t<Ts>...>, Ts...);
	static FString FromInt(int32); static FString SanitizeFloat(double, int32 = 1); static FString Chr(TCHAR); static FString ChrN(int32, TCHAR);
	template <typename T, typename A> static FString Join(const TArray<T, A>&, const TCHAR*); template <typename T, typename A, typename P> static FString JoinBy(const TArray<T, A>&, const TCHAR*, P);
	bool Equals(const FString&, ESearchCase::Type = ESearchCase::CaseSensitive) const; int32 Compare(const FString&, ESearchCase::Type = ESearchCase::CaseSensitive) const;
	bool Contains(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase, ESearchDir::Type = ESearchDir::FromStart) const; bool Contains(const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase, ESearchDir::Type = ESearchDir::FromStart) const;
	int32 Find(const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase, ESearchDir::Type = ESearchDir::FromStart, int32 = INDEX_NONE) const; int32 Find(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase, ESearchDir::Type = ESearchDir::FromStart, int32 = INDEX_NONE) const; bool FindChar(TCHAR, int32&) const; bool FindLastChar(TCHAR, int32&) const;
	bool StartsWith(const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase) const; bool StartsWith(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase) const; bool EndsWith(const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase) const; bool EndsWith(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase) const;
	[[nodiscard]] FString Left(int32) const; [[nodiscard]] FString LeftChop(int32) const; [[nodiscard]] FString Right(int32) const; [[nodiscard]] FString RightChop(int32) const; [[nodiscard]] FString Mid(int32, int32 = MAX_int32) const; void LeftChopInline(int32, EAllowShrinking = EAllowShrinking::Default); void RightChopInline(int32, EAllowShrinking = EAllowShrinking::Default); void MidInline(int32, int32 = MAX_int32, EAllowShrinking = EAllowShrinking::Default); void LeftInline(int32, EAllowShrinking = EAllowShrinking::Default);
	[[nodiscard]] FString ToUpper() const; [[nodiscard]] FString ToLower() const; void ToUpperInline(); void ToLowerInline(); [[nodiscard]] FString TrimStartAndEnd() const; [[nodiscard]] FString TrimStart() const; [[nodiscard]] FString TrimEnd() const; void TrimStartAndEndInline(); [[nodiscard]] FString TrimQuotes(bool* = nullptr) const; [[nodiscard]] FString LeftPad(int32) const; [[nodiscard]] FString RightPad(int32) const;
	[[nodiscard]] FString Replace(const TCHAR*, const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase) const; int32 ReplaceInline(const TCHAR*, const TCHAR*, ESearchCase::Type = ESearchCase::IgnoreCase); bool RemoveFromStart(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase); bool RemoveFromEnd(const FString&, ESearchCase::Type = ESearchCase::IgnoreCase);
	bool Split(const FString&, FString*, FString*, ESearchCase::Type = ESearchCase::IgnoreCase, ESearchDir::Type = ESearchDir::FromStart) const; int32 ParseIntoArray(TArray<FString>&, const TCHAR*, bool = true) const; int32 ParseIntoArrayWS(TArray<FString>&, const TCHAR* = nullptr, bool = true) const; int32 ParseIntoArrayLines(TArray<FString>&, bool = true) const;
	bool IsNumeric() const; bool ToBool() const;
	TCHAR* begin(); TCHAR* end(); const TCHAR* begin() const; const TCHAR* end() const;
};
uint32 GetTypeHash(const FString&);
FString LexToString(const FString&); FString LexToString(int32); FString LexToString(int64); FString LexToString(uint64); FString LexToString(float); FString LexToString(double); FString LexToString(bool); FString LexToString(const TCHAR*);
enum EName : uint32 { NAME_None_Shim };
#define NAME_None FName()
class FName
{
public:
	FName(); FName(const TCHAR*); FName(const ANSICHAR*); FName(const TCHAR*, int32); explicit FName(const FString&); explicit FName(FStringView);
	FString ToString() const; void ToString(FString&) const; bool IsNone() const; bool IsValid() const; int32 GetNumber() const; int32 Compare(const FName&) const; bool LexicalLess(const FName&) const; bool FastLess(const FName&) const;
	bool operator==(const FName&) const; bool operator==(const TCHAR*) const; bool operator==(const ANSICHAR*) const;
	bool IsEqual(const FName&) const;
};
uint32 GetTypeHash(const FName&); FString LexToString(const FName&);
struct FNameLexicalLess { bool operator()(const FName&, const FName&) const; }; struct FNameFastLess { bool operator()(const FName&, const FName&) const; };
struct FNumberFormattingOptions { FNumberFormattingOptions& SetMaximumFractionalDigits(int32); FNumberFormattingOptions& SetMinimumFractionalDigits(int32); FNumberFormattingOptions& SetUseGrouping(bool); FNumberFormattingOptions& SetAlwaysSign(bool); int32 MaximumFractionalDigits, MinimumFractionalDigits; bool UseGrouping; };
class FCulture; using FCulturePtr = TSharedPtr<FCulture>;
struct FFormatArgumentValue { FFormatArgumentValue(int32); FFormatArgumentValue(uint32); FFormatArgumentValue(int64); FFormatArgumentValue(uint64); FFormatArgumentValue(float); FFormatArgumentValue(double); FFormatArgumentValue(const FText&); FFormatArgumentValue(FText&&); };
using FFormatNamedArguments = TMap<FString, FFormatArgumentValue>; using FFormatOrderedArguments = TArray<FFormatArgumentValue>;
class FTextFormat { public: FTextFormat(const FText&); static FTextFormat FromString(const FString&); };
class FText
{
public:
	FText(); static const FText& GetEmpty(); static FText FromString(const FString&); static FText FromString(FString&&); static FText FromName(const FName&); static FText AsCultureInvariant(const FString&);
	template <typename T> requires std::is_arithmetic_v<T> static FText AsNumber(T, const FNumberFormattingOptions* = nullptr, const FCulturePtr& = nullptr); static FText AsPercent(double, const FNumberFormattingOptions* = nullptr);
	static FText Format(FTextFormat, const FFormatNamedArguments&); static FText Format(FTextFormat, const FFormatOrderedArguments&); template <typename... Ts> requires (std::is_constructible_v<FFormatArgumentValue, Ts> && ...) static FText Format(FTextFormat, Ts&&...);
	template <typename A> static FText Join(const FText&, const TArray<FText, A>&); template <typename... Ts> static FText Join(const FText&, Ts&&...);
	const FString& ToString() const; FString BuildSourceString() const; bool IsEmpty() const; bool IsEmptyOrWhitespace() const; bool EqualTo(const FText&) const; bool IdenticalTo(const FText&) const; FText ToUpper() const; FText ToLower() const; int32 CompareTo(const FText&) const;
};
#define LOCTEXT_SHIM(NS, K, T) ((void)L##NS, (void)L##K, FText::FromString(L##T))
#define LOCTEXT(K, T) LOCTEXT_SHIM("", K, T)
#define NSLOCTEXT(NS, K, T) LOCTEXT_SHIM(NS, K, T)
#define INVTEXT(T) FText::FromString(L##T)
struct FShimToTchar { FShimToTchar(const ANSICHAR*); const TCHAR* Get() const; int32 Length() const; operator const TCHAR*() const; }; struct FShimToAnsi { FShimToAnsi(const TCHAR*); const ANSICHAR* Get() const; int32 Length() const; operator const ANSICHAR*() const; };
class FTCHARToUTF8 { public: explicit FTCHARToUTF8(const TCHAR* Source); const ANSICHAR* Get() const; int32 Length() const; };
#define ANSI_TO_TCHAR(S) ((const TCHAR*)FShimToTchar((const ANSICHAR*)(S)).Get())
#define UTF8_TO_TCHAR(S) ((const TCHAR*)FShimToTchar((const ANSICHAR*)(S)).Get())
#define TCHAR_TO_ANSI(S) ((const ANSICHAR*)FShimToAnsi((const TCHAR*)(S)).Get())
#define TCHAR_TO_UTF8(S) ((const ANSICHAR*)FShimToAnsi((const TCHAR*)(S)).Get())
