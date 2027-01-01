// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "EngineGlobals.h"
bool IsRunningCommandlet();
bool IsInGameThread();
extern bool GIsEditor;
