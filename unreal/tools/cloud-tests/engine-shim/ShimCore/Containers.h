// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "ShimCore/Types.h"
#include <concepts>
struct FDefaultAllocator {};
template <uint32 N, typename S = FDefaultAllocator> struct TInlineAllocator {};
template <uint32 N> struct TFixedAllocator {};
enum class EAllowShrinking : uint8 { No, Yes, Default = Yes };
template <typename T> struct TShimDeref { using Arg = const T&; };
template <typename T> struct TShimDeref<T*> { using Arg = const T&; };
template <typename T> struct TLess { bool operator()(const T& A, const T& B) const { return A < B; } };
template <typename T> struct TGreater { bool operator()(const T& A, const T& B) const { return B < A; } };
template <typename T, typename SizeType = int32> class TArrayView;
template <typename T, typename Alloc = FDefaultAllocator>
class TArray
{
	static_assert(!std::is_reference_v<T> && !std::is_const_v<T>, "TArray : type d'élément non stockable");
public:
	using ElementType = T; using SizeType = int32;
	TArray(); TArray(std::initializer_list<T>); TArray(const T* P, int32 N); TArray(const TArray&); TArray(TArray&&) noexcept;
	template <typename U, typename A2> requires std::is_constructible_v<T, const U&> explicit TArray(const TArray<U, A2>&);
	template <typename A2> TArray(const TArray<T, A2>&);
	TArray& operator=(const TArray&); TArray& operator=(TArray&&) noexcept; TArray& operator=(std::initializer_list<T>);
	template <typename A2> TArray& operator=(const TArray<T, A2>&);
	~TArray();
	int32 Num() const; int32 Max() const; bool IsEmpty() const; bool IsValidIndex(int32) const; SIZE_T GetAllocatedSize() const;
	T* GetData(); const T* GetData() const; static constexpr uint32 GetTypeSize() { return sizeof(T); }
	T& operator[](int32); const T& operator[](int32) const;
	T& Last(int32 FromEnd = 0); const T& Last(int32 FromEnd = 0) const; T& Top(); const T& Top() const;
	int32 Add(const T&); int32 Add(T&&); int32 AddUnique(const T&); int32 AddUnique(T&&); int32 AddZeroed(int32 = 1); int32 AddDefaulted(int32 = 1); int32 AddUninitialized(int32 = 1);
	[[nodiscard]] T& AddDefaulted_GetRef(); T& AddZeroed_GetRef(); T& Add_GetRef(const T&); T& Add_GetRef(T&&);
	template <typename... As> requires std::is_constructible_v<T, As...> int32 Emplace(As&&...);
	template <typename... As> requires std::is_constructible_v<T, As...> T& Emplace_GetRef(As&&...);
	int32 Insert(const T&, int32); int32 Insert(T&&, int32); int32 Insert(std::initializer_list<T>, int32); int32 Insert(const TArray&, int32); T& Insert_GetRef(const T&, int32); int32 InsertDefaulted(int32, int32 = 1);
	template <typename... As> void EmplaceAt(int32, As&&...);
	template <typename U, typename A2> requires std::is_constructible_v<T, const U&> void Append(const TArray<U, A2>&); void Append(TArray&&); void Append(const T*, int32); void Append(std::initializer_list<T>);
	void Init(const T&, int32); void Push(const T&); void Push(T&&); T Pop(EAllowShrinking = EAllowShrinking::Default);
	void Reset(int32 = 0); void Empty(int32 = 0); void Reserve(int32); void Shrink();
	void SetNum(int32, EAllowShrinking = EAllowShrinking::Default); void SetNumZeroed(int32, EAllowShrinking = EAllowShrinking::Default); void SetNumUninitialized(int32, EAllowShrinking = EAllowShrinking::Default);
	void RemoveAt(int32); void RemoveAt(int32, int32, EAllowShrinking = EAllowShrinking::Default); void RemoveAt(int32, EAllowShrinking);
	[[deprecated("RemoveAt(Index, Count, bool) : passer EAllowShrinking")]] void RemoveAt(int32, int32, bool);
	void RemoveAtSwap(int32); void RemoveAtSwap(int32, int32, EAllowShrinking = EAllowShrinking::Default); void RemoveAtSwap(int32, EAllowShrinking);
	int32 Remove(const T&); int32 RemoveSingle(const T&); int32 RemoveSwap(const T&); int32 RemoveSingleSwap(const T&);
	template <std::predicate<const T&> P> int32 RemoveAll(const P&); template <std::predicate<const T&> P> int32 RemoveAllSwap(const P&);
	void Swap(int32, int32); void SwapMemory(int32, int32);
	template <typename C> requires requires(const T& A, const C& B) { { A == B } -> std::convertible_to<bool>; } bool Contains(const C&) const;
	template <std::predicate<const T&> P> bool ContainsByPredicate(const P&) const;
	int32 Find(const T&) const; bool Find(const T&, int32&) const; int32 FindLast(const T&) const;
	template <typename K> T* FindByKey(const K&); template <typename K> const T* FindByKey(const K&) const; template <typename K> int32 IndexOfByKey(const K&) const;
	template <std::predicate<const T&> P> T* FindByPredicate(const P&); template <std::predicate<const T&> P> const T* FindByPredicate(const P&) const;
	template <std::predicate<const T&> P> int32 IndexOfByPredicate(const P&) const; template <std::predicate<const T&> P> int32 FindLastByPredicate(const P&) const;
	template <std::predicate<const T&> P> TArray<T> FilterByPredicate(const P&) const;
	void Sort(); template <typename P> requires std::predicate<P&, typename TShimDeref<T>::Arg, typename TShimDeref<T>::Arg> void Sort(P);
	void StableSort(); template <typename P> requires std::predicate<P&, typename TShimDeref<T>::Arg, typename TShimDeref<T>::Arg> void StableSort(P);
	template <typename P> void Heapify(const P&); template <typename P> int32 HeapPush(const T&, const P&); template <typename P> int32 HeapPush(T&&, const P&); template <typename P> void HeapPop(T&, const P&, EAllowShrinking = EAllowShrinking::Default);
	template <typename P> void HeapPopDiscard(const P&, EAllowShrinking = EAllowShrinking::Default); const T& HeapTop() const;
	bool operator==(const TArray&) const;
	T* begin(); T* end(); const T* begin() const; const T* end() const;
	struct TIterator { TIterator(TArray&); T& operator*() const; T* operator->() const; TIterator& operator++(); explicit operator bool() const; int32 GetIndex() const; void RemoveCurrent(); };
	struct TConstIterator { TConstIterator(const TArray&); const T& operator*() const; const T* operator->() const; TConstIterator& operator++(); explicit operator bool() const; int32 GetIndex() const; };
	TIterator CreateIterator(); TConstIterator CreateConstIterator() const;
};
template <typename T, typename SizeType> class TArrayView
{
public:
	TArrayView(); template <typename A> TArrayView(TArray<std::remove_const_t<T>, A>&); template <typename A> requires std::is_const_v<T> TArrayView(const TArray<std::remove_const_t<T>, A>&);
	template <size_t N> TArrayView(T (&)[N]); TArrayView(T*, SizeType); TArrayView(std::initializer_list<std::remove_const_t<T>>) requires std::is_const_v<T>;
	SizeType Num() const; bool IsEmpty() const; bool IsValidIndex(SizeType) const; T* GetData() const; T& operator[](SizeType) const; T& Last(SizeType = 0) const;
	template <typename C> bool Contains(const C&) const; TArrayView Slice(SizeType, SizeType) const; T* begin() const; T* end() const;
};
template <typename T> using TConstArrayView = TArrayView<const T>;
template <typename T, size_t N, uint32 Align = alignof(T)> struct TStaticArray { T Elements[N]; T& operator[](uint32); const T& operator[](uint32) const; static constexpr int32 Num() { return N; } T* begin(); T* end(); const T* begin() const; const T* end() const; };
template <typename K, typename V> struct TPair
{
	K Key; V Value;
	TPair() = default; TPair(const TPair&) = default; TPair(TPair&&) = default; TPair& operator=(const TPair&) = default; TPair& operator=(TPair&&) = default;
	template <typename K2, typename V2> requires (std::is_constructible_v<K, K2&&> && std::is_constructible_v<V, V2&&>) TPair(K2&& InKey, V2&& InValue);
	template <typename K2, typename V2> requires (!(std::is_same_v<K, K2> && std::is_same_v<V, V2>) && std::is_constructible_v<K, const K2&> && std::is_constructible_v<V, const V2&>) TPair(const TPair<K2, V2>&);
	bool operator==(const TPair&) const;
};
template <typename K, typename V> TPair<std::decay_t<K>, std::decay_t<V>> MakeTuple(K&&, V&&);
template <typename K, typename V> uint32 GetTypeHash(const TPair<K, V>&);
struct FDefaultSetAllocator {};
template <typename T, typename KeyFuncs = void, typename Alloc = FDefaultSetAllocator> class TSet
{
public:
	TSet(); TSet(std::initializer_list<T>); template <typename A> explicit TSet(const TArray<T, A>&);
	int32 Num() const; bool IsEmpty() const; void Reset(); void Empty(int32 = 0); void Reserve(int32);
	int32 Add(const T&, bool* = nullptr) { static_assert(CShimHashable<T>, "TSet : GetTypeHash manque"); return 0; }
	template <typename... As> int32 Emplace(As&&...); void Append(const TSet&); template <typename A> void Append(const TArray<T, A>&);
	int32 Remove(const T&); bool Contains(const T&) const; T* Find(const T&); const T* Find(const T&) const; TArray<T> Array() const;
	TSet Union(const TSet&) const; TSet Intersect(const TSet&) const; TSet Difference(const TSet&) const; bool Includes(const TSet&) const; template <typename P> void Sort(const P&);
	struct TIter { T& operator*() const; T* operator->() const; TIter& operator++(); explicit operator bool() const; bool operator!=(const TIter&) const; void RemoveCurrent(); };
	struct TConstIter { const T& operator*() const; const T* operator->() const; TConstIter& operator++(); explicit operator bool() const; bool operator!=(const TConstIter&) const; };
	TIter begin(); TIter end(); TConstIter begin() const; TConstIter end() const; TIter CreateIterator(); TConstIter CreateConstIterator() const;
};
template <typename K, typename V, typename Alloc = FDefaultSetAllocator, typename KeyFuncs = void> class TMap
{
public:
	using ElementType = TPair<K, V>;
	TMap(); TMap(std::initializer_list<TPair<K, V>>);
	int32 Num() const; bool IsEmpty() const; void Reset(); void Empty(int32 = 0); void Reserve(int32);
	V& Add(const K&, const V&) { static_assert(CShimHashable<K>, "TMap : GetTypeHash manque pour la clé"); return *(V*)nullptr; }
	V& Add(const K&, V&&); V& Add(K&&, const V&); V& Add(K&&, V&&); V& Add(const K&); V& Add(K&&);
	template <typename K2, typename V2> V& Emplace(K2&&, V2&&); template <typename K2> V& Emplace(K2&&);
	void Append(const TMap&); int32 Remove(const K&); bool RemoveAndCopyValue(const K&, V&);
	V* Find(const K&); const V* Find(const K&) const; V FindRef(const K&) const; V FindRef(const K&, const V&) const; V& FindChecked(const K&); const V& FindChecked(const K&) const; const K* FindKey(const V&) const;
	V& FindOrAdd(const K&); V& FindOrAdd(K&&); V& FindOrAdd(const K&, const V&); bool Contains(const K&) const;
	V& operator[](const K&); const V& operator[](const K&) const;
	template <typename A> int32 GetKeys(TArray<K, A>&) const; int32 GetKeys(TSet<K>&) const; template <typename A> void GenerateKeyArray(TArray<K, A>&) const; template <typename A> void GenerateValueArray(TArray<V, A>&) const;
	template <typename P> void KeySort(const P&); template <typename P> void ValueSort(const P&);
	struct TIterator { TPair<K, V>& operator*() const; TPair<K, V>* operator->() const; TIterator& operator++(); explicit operator bool() const; bool operator!=(const TIterator&) const; void RemoveCurrent(); K& Key() const; V& Value() const; };
	struct TConstIterator { const TPair<K, V>& operator*() const; const TPair<K, V>* operator->() const; TConstIterator& operator++(); explicit operator bool() const; bool operator!=(const TConstIterator&) const; const K& Key() const; const V& Value() const; };
	TIterator begin(); TIterator end(); TConstIterator begin() const; TConstIterator end() const; TIterator CreateIterator(); TConstIterator CreateConstIterator() const;
};
struct FNullOpt {}; inline constexpr FNullOpt NullOpt{};
template <typename T> class TOptional
{
public:
	TOptional(); TOptional(const T&); TOptional(T&&); TOptional(FNullOpt); bool IsSet() const; explicit operator bool() const; T& GetValue(); const T& GetValue() const; const T& Get(const T&) const; void Reset(); template <typename... As> T& Emplace(As&&...);
	T* operator->(); const T* operator->() const; T& operator*(); const T& operator*() const; bool operator==(const TOptional&) const;
};
namespace ESPMode { enum Type : uint8 { NotThreadSafe, ThreadSafe }; }
enum class ESPModeShim : uint8 { NotThreadSafe, ThreadSafe };
template <typename T, ESPModeShim M = ESPModeShim::ThreadSafe> class TSharedRef;
template <typename T, ESPModeShim M = ESPModeShim::ThreadSafe> class TWeakPtr;
template <typename T, ESPModeShim M = ESPModeShim::ThreadSafe> class TSharedPtr
{
public:
	TSharedPtr(std::nullptr_t = nullptr); TSharedPtr(const TSharedPtr&); TSharedPtr(TSharedPtr&&);
	template <typename U> requires std::is_convertible_v<U*, T*> explicit TSharedPtr(U*);
	template <typename U> requires std::is_convertible_v<U*, T*> TSharedPtr(const TSharedPtr<U, M>&); template <typename U> requires std::is_convertible_v<U*, T*> TSharedPtr(const TSharedRef<U, M>&);
	TSharedPtr& operator=(const TSharedPtr&); TSharedPtr& operator=(TSharedPtr&&); TSharedPtr& operator=(std::nullptr_t);
	T* Get() const; T* operator->() const; T& operator*() const; bool IsValid() const; explicit operator bool() const; void Reset(); bool IsUnique() const; int32 GetSharedReferenceCount() const; TSharedRef<T, M> ToSharedRef() const; TWeakPtr<T, M> ToWeakPtr() const;
	template <typename U> bool operator==(const TSharedPtr<U, M>&) const; bool operator==(std::nullptr_t) const;
};
template <typename T, ESPModeShim M> class TSharedRef
{
public:
	template <typename U> requires std::is_convertible_v<U*, T*> explicit TSharedRef(U*); template <typename U> requires std::is_convertible_v<U*, T*> TSharedRef(const TSharedRef<U, M>&); TSharedRef(const TSharedRef&);
	T& Get() const; T* operator->() const; T& operator*() const; TSharedPtr<T, M> ToSharedPtr() const; bool operator==(const TSharedRef&) const;
};
template <typename T, ESPModeShim M> class TWeakPtr { public: TWeakPtr(std::nullptr_t = nullptr); TWeakPtr(const TSharedPtr<T, M>&); TWeakPtr(const TSharedRef<T, M>&); TSharedPtr<T, M> Pin() const; bool IsValid() const; void Reset(); };
template <typename T, typename... As> requires std::is_constructible_v<T, As...> TSharedRef<T> MakeShared(As&&...);
template <typename T> struct TShimRawProxy { T* Object; template <typename U> requires std::is_convertible_v<T*, U*> operator TSharedPtr<U>() const; template <typename U> requires std::is_convertible_v<T*, U*> operator TSharedRef<U>() const; };
template <typename T> TShimRawProxy<T> MakeShareable(T*);
template <typename To, typename From> TSharedPtr<To> StaticCastSharedPtr(const TSharedPtr<From>&);
template <typename To, typename From> TSharedRef<To> StaticCastSharedRef(const TSharedRef<From>&);
template <typename T> class TSharedFromThis { public: TSharedRef<T> AsShared(); TSharedRef<const T> AsShared() const; TWeakPtr<T> AsWeak(); };
template <typename T> struct TDefaultDelete { void operator()(T* P) const { static_assert(sizeof(T) > 0, "TUniquePtr d'un type incomplet"); delete P; } };
template <typename T, typename D = TDefaultDelete<T>> class TUniquePtr
{
public:
	TUniquePtr(); TUniquePtr(std::nullptr_t); explicit TUniquePtr(T*); TUniquePtr(TUniquePtr&&); TUniquePtr(const TUniquePtr&) = delete; ~TUniquePtr() { D()(Ptr); }
	template <typename U> requires std::is_convertible_v<U*, T*> TUniquePtr(TUniquePtr<U>&&); TUniquePtr& operator=(TUniquePtr&&); TUniquePtr& operator=(std::nullptr_t); TUniquePtr& operator=(const TUniquePtr&) = delete;
	T* Get() const; T* operator->() const; T& operator*() const; bool IsValid() const; explicit operator bool() const; T* Release(); void Reset(T* = nullptr);
private: T* Ptr;
};
template <typename T, typename... As> requires std::is_constructible_v<T, As...> TUniquePtr<T> MakeUnique(As&&...);
template <typename F> class TFunctionRef; template <typename F> class TFunction; template <typename F> class TUniqueFunction;
template <typename R, typename... Ps> class TFunctionRef<R(Ps...)> { public: template <typename F> requires (!std::is_same_v<std::decay_t<F>, TFunctionRef> && std::is_invocable_r_v<R, F&, Ps...>) TFunctionRef(F&&); R operator()(Ps...) const; };
template <typename R, typename... Ps> class TFunction<R(Ps...)> { public: TFunction(std::nullptr_t = nullptr); template <typename F> requires (!std::is_same_v<std::decay_t<F>, TFunction> && std::is_invocable_r_v<R, F&, Ps...>) TFunction(F&&); TFunction(const TFunction&); TFunction(TFunction&&); TFunction& operator=(const TFunction&); TFunction& operator=(TFunction&&); R operator()(Ps...) const; explicit operator bool() const; bool IsSet() const; void Reset(); };
template <typename R, typename... Ps> class TUniqueFunction<R(Ps...)> { public: TUniqueFunction(std::nullptr_t = nullptr); template <typename F> requires (!std::is_same_v<std::decay_t<F>, TUniqueFunction> && std::is_invocable_r_v<R, F&, Ps...>) TUniqueFunction(F&&); TUniqueFunction(TUniqueFunction&&); TUniqueFunction& operator=(TUniqueFunction&&); R operator()(Ps...) const; explicit operator bool() const; };
namespace Algo
{
	template <typename R> void Sort(R&&); template <typename R, typename P> void Sort(R&&, P); template <typename R> void Reverse(R&&); template <typename R, typename P> void SortBy(R&&, P); template <typename R> auto MaxElement(R&& X) -> decltype(X.GetData()); template <typename R> auto MinElement(R&& X) -> decltype(X.GetData());
	template <typename R, typename P> bool AnyOf(const R&, P); template <typename R, typename P> bool AllOf(const R&, P);
}
