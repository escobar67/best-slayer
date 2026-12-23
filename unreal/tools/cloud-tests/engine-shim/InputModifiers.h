// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "InputActionValue.h"
class UEnhancedPlayerInput;
class UInputModifier : public UObject { public: static UClass* StaticClass(); protected: virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput*, FInputActionValue, float); }; enum class EDeadZoneType : uint8 { Axial, Radial, UnscaledRadial }; class UInputModifierDeadZone : public UInputModifier { public: static UClass* StaticClass(); float LowerThreshold, UpperThreshold; EDeadZoneType Type; }; class UInputModifierScalar : public UInputModifier { public: static UClass* StaticClass(); FVector Scalar; }; class UInputModifierNegate : public UInputModifier { public: static UClass* StaticClass(); bool bX, bY, bZ; }; enum class EInputAxisSwizzle : uint8 { YXZ, ZYX, XZY, YZX, ZXY }; class UInputModifierSwizzleAxis : public UInputModifier { public: static UClass* StaticClass(); EInputAxisSwizzle Order; };
