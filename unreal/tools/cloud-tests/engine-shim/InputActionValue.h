// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
enum class EInputActionValueType : uint8 { Boolean, Axis1D, Axis2D, Axis3D }; struct FInputActionValue { using Axis1D = float; using Axis2D = FVector2D; using Axis3D = FVector; FInputActionValue(); explicit FInputActionValue(bool); FInputActionValue(Axis1D); FInputActionValue(Axis2D); FInputActionValue(Axis3D); template <typename T> requires (std::is_same_v<T, bool> || std::is_same_v<T, float> || std::is_same_v<T, FVector2D> || std::is_same_v<T, FVector>) T Get() const; bool IsNonZero(float = KINDA_SMALL_NUMBER) const; float GetMagnitude() const; EInputActionValueType GetValueType() const; };
