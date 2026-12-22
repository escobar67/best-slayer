// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "Engine/World.h"
#include "GameFramework/Actor.h"
template <typename T> class TActorIterator { static_assert(std::is_base_of_v<AActor, T>); public: explicit TActorIterator(const UWorld*, TSubclassOf<AActor> = nullptr, int = 0); T* operator*() const; T* operator->() const; TActorIterator& operator++(); explicit operator bool() const; }; template <typename T> struct TShimRange { struct It { T* operator*() const; It& operator++(); bool operator!=(const It&) const; }; It begin() const; It end() const; }; template <typename T> TShimRange<T> TActorRange(const UWorld*, TSubclassOf<AActor> = nullptr); class FActorIterator : public TActorIterator<AActor> { public: using TActorIterator<AActor>::TActorIterator; };
