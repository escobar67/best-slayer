// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "ShimCore/Text.h"
class UObject;
class FDelegateHandle { public: bool IsValid() const; void Reset(); bool operator==(const FDelegateHandle&) const; }; uint32 GetTypeHash(const FDelegateHandle&);
template <typename Sig> class TDelegate;
template <typename R, typename... Ps> class TDelegate<R(Ps...)>
{
public:
	TDelegate(); TDelegate(std::nullptr_t);
	template <typename U, typename C, typename... Vs> requires (std::is_base_of_v<C, U> && std::is_invocable_v<R (C::*)(Ps..., Vs...), U*, Ps..., Vs...>) static TDelegate CreateUObject(U*, R (C::*)(Ps..., Vs...), std::type_identity_t<Vs>...); template <typename U, typename C, typename... Vs> requires std::is_base_of_v<C, U> static TDelegate CreateUObject(const U*, R (C::*)(Ps..., Vs...) const, std::type_identity_t<Vs>...);
	template <typename F> requires std::is_invocable_r_v<R, F&, Ps...> static TDelegate CreateLambda(F&&); template <typename U, typename F> requires std::is_invocable_r_v<R, F&, Ps...> static TDelegate CreateWeakLambda(U*, F&&); static TDelegate CreateStatic(R (*)(Ps...));
	template <typename U, typename C> requires std::is_base_of_v<C, U> static TDelegate CreateRaw(U*, R (C::*)(Ps...)); template <typename U, typename C> requires std::is_base_of_v<C, U> static TDelegate CreateSP(U*, R (C::*)(Ps...));
	template <typename U, typename C, typename... Vs> requires std::is_base_of_v<C, U> void BindUObject(U*, R (C::*)(Ps..., Vs...), std::type_identity_t<Vs>...); template <typename F> requires std::is_invocable_r_v<R, F&, Ps...> void BindLambda(F&&); template <typename U, typename F> requires std::is_invocable_r_v<R, F&, Ps...> void BindWeakLambda(U*, F&&); template <typename U, typename C> requires std::is_base_of_v<C, U> void BindRaw(U*, R (C::*)(Ps...)); void BindStatic(R (*)(Ps...));
	bool IsBound() const; void Unbind(); R Execute(Ps...) const; bool ExecuteIfBound(Ps...) const;
};
template <typename Sig> class TMulticastDelegate;
template <typename... Ps> class TMulticastDelegate<void(Ps...)>
{
public:
	using FDelegate = TDelegate<void(Ps...)>;
	FDelegateHandle Add(const FDelegate&); FDelegateHandle Add(FDelegate&&); template <typename F> requires std::is_invocable_v<F&, Ps...> FDelegateHandle AddLambda(F&&); template <typename U, typename F> requires std::is_invocable_v<F&, Ps...> FDelegateHandle AddWeakLambda(U*, F&&);
	template <typename U, typename C, typename... Vs> requires std::is_base_of_v<C, U> FDelegateHandle AddUObject(U*, void (C::*)(Ps..., Vs...), std::type_identity_t<Vs>...); template <typename U, typename C, typename... Vs> requires std::is_base_of_v<C, U> FDelegateHandle AddUObject(const U*, void (C::*)(Ps..., Vs...) const, std::type_identity_t<Vs>...);
	template <typename U, typename C> requires std::is_base_of_v<C, U> FDelegateHandle AddRaw(U*, void (C::*)(Ps...)); template <typename U, typename C> requires std::is_base_of_v<C, U> FDelegateHandle AddSP(U*, void (C::*)(Ps...)); FDelegateHandle AddStatic(void (*)(Ps...)); bool Remove(FDelegateHandle); int32 RemoveAll(const void*); void Clear(); bool IsBound() const; bool IsBoundToObject(const void*) const; void Broadcast(Ps...) const;
};
template <typename... Ps> class TShimDynamicMulticast
{
public:
	template <typename U> void __Internal_AddDynamic(U*, void (std::type_identity_t<U>::*)(Ps...), const TCHAR*); template <typename U> void __Internal_AddUniqueDynamic(U*, void (std::type_identity_t<U>::*)(Ps...), const TCHAR*); template <typename U> void __Internal_RemoveDynamic(U*, void (std::type_identity_t<U>::*)(Ps...), const TCHAR*); template <typename U> bool __Internal_IsAlreadyBound(U*, void (std::type_identity_t<U>::*)(Ps...), const TCHAR*) const;
	void Broadcast(Ps...) const; bool IsBound() const; void Clear(); void RemoveAll(const UObject*);
};
template <typename R, typename... Ps> class TShimDynamic { public: template <typename U> void __Internal_BindDynamic(U*, R (std::type_identity_t<U>::*)(Ps...), const TCHAR*); void BindUFunction(UObject*, const FName&); bool IsBound() const; void Unbind(); R Execute(Ps...) const; bool ExecuteIfBound(Ps...) const; };
#define AddDynamic(O, F) __Internal_AddDynamic(O, F, L## #F)
#define AddUniqueDynamic(O, F) __Internal_AddUniqueDynamic(O, F, L## #F)
#define RemoveDynamic(O, F) __Internal_RemoveDynamic(O, F, L## #F)
#define IsAlreadyBound(O, F) __Internal_IsAlreadyBound(O, F, L## #F)
#define BindDynamic(O, F) __Internal_BindDynamic(O, F, L## #F)
#define DECLARE_DELEGATE(N) typedef TDelegate<void()> N
#define DECLARE_DELEGATE_OneParam(N, A) typedef TDelegate<void(A)> N
#define DECLARE_DELEGATE_TwoParams(N, A, B) typedef TDelegate<void(A, B)> N
#define DECLARE_DELEGATE_ThreeParams(N, A, B, C) typedef TDelegate<void(A, B, C)> N
#define DECLARE_DELEGATE_RetVal(R, N) typedef TDelegate<R()> N
#define DECLARE_DELEGATE_RetVal_OneParam(R, N, A) typedef TDelegate<R(A)> N
#define DECLARE_DELEGATE_RetVal_TwoParams(R, N, A, B) typedef TDelegate<R(A, B)> N
#define DECLARE_MULTICAST_DELEGATE(N) typedef TMulticastDelegate<void()> N
#define DECLARE_MULTICAST_DELEGATE_OneParam(N, A) typedef TMulticastDelegate<void(A)> N
#define DECLARE_MULTICAST_DELEGATE_TwoParams(N, A, B) typedef TMulticastDelegate<void(A, B)> N
#define DECLARE_MULTICAST_DELEGATE_ThreeParams(N, A, B, C) typedef TMulticastDelegate<void(A, B, C)> N
#define DECLARE_MULTICAST_DELEGATE_FourParams(N, A, B, C, D) typedef TMulticastDelegate<void(A, B, C, D)> N
#define DECLARE_MULTICAST_DELEGATE_FiveParams(N, A, B, C, D, E) typedef TMulticastDelegate<void(A, B, C, D, E)> N
#define DECLARE_EVENT(O, N) typedef TMulticastDelegate<void()> N
#define DECLARE_EVENT_OneParam(O, N, A) typedef TMulticastDelegate<void(A)> N
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE(N) class N : public TShimDynamicMulticast<> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(N, T1, P1) class N : public TShimDynamicMulticast<T1> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(N, T1, P1, T2, P2) class N : public TShimDynamicMulticast<T1, T2> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(N, T1, P1, T2, P2, T3, P3) class N : public TShimDynamicMulticast<T1, T2, T3> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(N, T1, P1, T2, P2, T3, P3, T4, P4) class N : public TShimDynamicMulticast<T1, T2, T3, T4> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(N, T1, P1, T2, P2, T3, P3, T4, P4, T5, P5) class N : public TShimDynamicMulticast<T1, T2, T3, T4, T5> {}
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_SixParams(N, T1, P1, T2, P2, T3, P3, T4, P4, T5, P5, T6, P6) class N : public TShimDynamicMulticast<T1, T2, T3, T4, T5, T6> {}
#define DECLARE_DYNAMIC_DELEGATE(N) class N : public TShimDynamic<void> {}
#define DECLARE_DYNAMIC_DELEGATE_OneParam(N, T1, P1) class N : public TShimDynamic<void, T1> {}
