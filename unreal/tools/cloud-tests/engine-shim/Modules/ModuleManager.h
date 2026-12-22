// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
class IModuleInterface { public: virtual ~IModuleInterface(); virtual void StartupModule(); virtual void ShutdownModule(); }; class FDefaultModuleImpl : public IModuleInterface {}; class FDefaultGameModuleImpl : public FDefaultModuleImpl {}; class FModuleManager { public: static FModuleManager& Get(); template <typename T> static T& LoadModuleChecked(FName); bool IsModuleLoaded(FName) const; };
#define IMPLEMENT_MODULE(I, N) static I* ShimModule##N()  { return new I(); } inline auto ShimUse##N = &ShimModule##N;
#define IMPLEMENT_PRIMARY_GAME_MODULE(I, N, D) IMPLEMENT_MODULE(I, N)
