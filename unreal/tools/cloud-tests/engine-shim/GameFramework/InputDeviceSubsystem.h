// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "HAL/PlatformMisc.h"
#include "Subsystems/EngineSubsystem.h"
struct FHardwareDeviceIdentifier { FName InputClassName; FName HardwareDeviceIdentifier; };
class UInputDeviceSubsystem : public UEngineSubsystem
{
public:
	static UClass* StaticClass();
	FHardwareDeviceIdentifier GetMostRecentlyUsedHardwareDevice(const FPlatformUserId InUserId) const;
};
