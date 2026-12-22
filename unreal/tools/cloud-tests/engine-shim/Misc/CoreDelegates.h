// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
struct FCoreDelegates { static TMulticastDelegate<void()> OnEndFrame, OnBeginFrame, OnPostEngineInit; };
