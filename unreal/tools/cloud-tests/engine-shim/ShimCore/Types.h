// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <cfloat>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include <new>
using int8 = signed char; using int16 = short; using int32 = int; using int64 = long long;
using uint8 = unsigned char; using uint16 = unsigned short; using uint32 = unsigned int; using uint64 = unsigned long long;
using TCHAR = wchar_t; using ANSICHAR = char; using SIZE_T = size_t; using UPTRINT = uint64;
#define TEXT(x) L##x
#define BESTSLAYER_API
#define FORCEINLINE inline
#define FORCENOINLINE
#define UE_NODISCARD [[nodiscard]]
#define UE_INLINE_GENERATED_CPP_BY_NAME(x)
#define UE_DEPRECATED(V, M) [[deprecated(M)]]
#define INDEX_NONE (-1)
#define MAX_int32 ((int32)0x7fffffff)
#define MIN_int32 ((int32)0x80000000)
#define MAX_uint32 ((uint32)0xffffffff)
#define MAX_uint8 ((uint8)0xff)
#define MAX_int64 ((int64)0x7fffffffffffffffll)
#define MAX_uint64 ((uint64)0xffffffffffffffffull)
#define MAX_flt FLT_MAX
#define MAX_FLT FLT_MAX
#define MAX_dbl DBL_MAX
#define WITH_EDITOR 1
#define WITH_EDITORONLY_DATA 1
#define WITH_DEV_AUTOMATION_TESTS 1
#define WITH_AUTOMATION_TESTS 1
#define UE_BUILD_SHIPPING 0
#define UE_BUILD_TEST 0
#define UE_BUILD_DEVELOPMENT 1
#define PLATFORM_WINDOWS 1
#define ENABLE_DRAW_DEBUG 1
#define check(...) do { if (!(__VA_ARGS__)) {} } while (0)
#define checkf(E, ...) do { if (!(E)) {} } while (0)
#define verify(...) do { if (!(__VA_ARGS__)) {} } while (0)
#define checkNoEntry() do {} while (0)
#define unimplemented() do {} while (0)
#define ensure(...) (!!(__VA_ARGS__))
#define ensureMsgf(E, ...) (!!(E))
#define ensureAlways(...) (!!(__VA_ARGS__))
#define UE_ARRAY_COUNT(A) (sizeof(::UEShim::ArrayCount(A)))
#define ENUM_CLASS_FLAGS(E) \
	inline constexpr E operator|(E A, E B) { return (E)((std::underlying_type_t<E>)A | (std::underlying_type_t<E>)B); } \
	inline constexpr E operator&(E A, E B) { return (E)((std::underlying_type_t<E>)A & (std::underlying_type_t<E>)B); } \
	inline constexpr E operator~(E A) { return (E)~(std::underlying_type_t<E>)A; } \
	inline E& operator|=(E& A, E B) { return A = A | B; } \
	inline E& operator&=(E& A, E B) { return A = A & B; } \
	inline constexpr bool operator!(E A) { return !(std::underlying_type_t<E>)A; }
namespace UEShim { template <typename T, size_t N> char (&ArrayCount(const T (&)[N]))[N]; }
template <typename E> constexpr bool EnumHasAnyFlags(E F, E C) { return ((std::underlying_type_t<E>)F & (std::underlying_type_t<E>)C) != 0; }
template <typename E> constexpr bool EnumHasAllFlags(E F, E C) { return ((std::underlying_type_t<E>)F & (std::underlying_type_t<E>)C) == (std::underlying_type_t<E>)C; }
template <typename T> constexpr std::remove_reference_t<T>&& MoveTemp(T&& O) noexcept
{
	static_assert(std::is_lvalue_reference_v<T>, "MoveTemp called on an rvalue");
	static_assert(!std::is_const_v<std::remove_reference_t<T>>, "MoveTemp called on a const object");
	return static_cast<std::remove_reference_t<T>&&>(O);
}
template <typename T> constexpr T&& Forward(std::remove_reference_t<T>& O) noexcept { return static_cast<T&&>(O); }
template <typename T> constexpr T&& Forward(std::remove_reference_t<T>&& O) noexcept { return static_cast<T&&>(O); }
template <typename T> void Swap(T& A, T& B) { T C = static_cast<T&&>(A); A = static_cast<T&&>(B); B = static_cast<T&&>(C); }
template <typename T> void Exchange(T& A, T& B) { Swap(A, B); }
template <typename T> struct TNumericLimits;
#define SHIM_LIMITS(T, Lo, Hi) template <> struct TNumericLimits<T> { static constexpr T Min() { return Lo; } static constexpr T Max() { return Hi; } static constexpr T Lowest() { return Lo; } };
SHIM_LIMITS(uint8, 0, 255) SHIM_LIMITS(int32, MIN_int32, MAX_int32) SHIM_LIMITS(uint32, 0, MAX_uint32) SHIM_LIMITS(int64, -MAX_int64 - 1, MAX_int64) SHIM_LIMITS(uint64, 0, MAX_uint64)
template <> struct TNumericLimits<float> { static constexpr float Min() { return FLT_MIN; } static constexpr float Max() { return FLT_MAX; } static constexpr float Lowest() { return -FLT_MAX; } };
template <> struct TNumericLimits<double> { static constexpr double Min() { return DBL_MIN; } static constexpr double Max() { return DBL_MAX; } static constexpr double Lowest() { return -DBL_MAX; } };
enum ENoInit { NoInit };
enum EForceInit { ForceInit, ForceInitToZero };
struct FNoncopyable { FNoncopyable() = default; FNoncopyable(const FNoncopyable&) = delete; FNoncopyable& operator=(const FNoncopyable&) = delete; };
template <typename T> requires (std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_pointer_v<T>) uint32 GetTypeHash(T);
uint32 HashCombine(uint32 A, uint32 B);
uint32 HashCombineFast(uint32 A, uint32 B);
template <typename T> concept CShimHashable = requires(const T& V) { { GetTypeHash(V) } -> std::convertible_to<uint32>; };
template <typename E> class TEnumAsByte
{
public:
	TEnumAsByte() = default; TEnumAsByte(E V) : Value((uint8)V) {} explicit TEnumAsByte(int32 V) : Value((uint8)V) {}
	operator E() const { return (E)Value; } E GetValue() const { return (E)Value; }
	bool operator==(E O) const { return (E)Value == O; }
private:
	uint8 Value;
};
template <typename T> class TGuardValue { public: TGuardValue(T& Ref, const T& NewValue); ~TGuardValue(); TGuardValue(const TGuardValue&) = delete; const T& GetOriginalValue() const; };
struct FMemory { static void* Memcpy(void*, const void*, SIZE_T); static void* Memset(void*, uint8, SIZE_T); static void* Memzero(void*, SIZE_T); static int32 Memcmp(const void*, const void*, SIZE_T); };
struct FGuid { uint32 A, B, C, D; static FGuid NewGuid(); bool IsValid() const; bool operator==(const FGuid&) const; };
