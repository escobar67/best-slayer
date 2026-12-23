// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
enum class EAsyncExecution { TaskGraph, TaskGraphMainThread, Thread, ThreadIfForkSafe, ThreadPool };
template <typename C> void AsyncTask(ENamedThreads::Type, C&&);
