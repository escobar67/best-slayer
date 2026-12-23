// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
enum class EAsyncExecution { TaskGraph, TaskGraphMainTick, TaskGraphMainThread, Thread, ThreadIfForkSafe, ThreadPool, LargeThreadPool };
template <typename ResultType> class TFuture { public: bool IsValid() const; bool IsReady() const; void Wait() const; ResultType Get() const; };
template <typename CallableType> auto Async(EAsyncExecution Execution, CallableType&& Callable, TFunction<void()> CompletionCallback = nullptr) -> TFuture<decltype(Callable())>;
template <typename C> void AsyncTask(ENamedThreads::Type, C&&);
