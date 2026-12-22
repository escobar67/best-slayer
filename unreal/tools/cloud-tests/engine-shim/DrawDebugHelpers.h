// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
void DrawDebugLine(const UWorld*, FVector const&, FVector const&, FColor const&, bool = false, float = -1.f, uint8 = 0, float = 0.f); void DrawDebugSphere(const UWorld*, FVector const&, float, int32, FColor const&, bool = false, float = -1.f, uint8 = 0, float = 0.f); void DrawDebugPoint(const UWorld*, FVector const&, float, FColor const&, bool = false, float = -1.f, uint8 = 0); void DrawDebugBox(const UWorld*, FVector const&, FVector const&, FColor const&, bool = false, float = -1.f, uint8 = 0, float = 0.f); void DrawDebugString(const UWorld*, FVector const&, const FString&, class AActor* = nullptr, FColor const& = FColor::White, float = -1.f, bool = false, float = 1.f);
