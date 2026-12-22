// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#define DOREPLIFETIME(C, V) ((void)sizeof(((C*)0)->V))
