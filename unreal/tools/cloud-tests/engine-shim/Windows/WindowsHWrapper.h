// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
extern "C" { struct HKL__; unsigned int MapVirtualKeyExW(unsigned int, unsigned int, HKL__*); HKL__* GetKeyboardLayout(unsigned long); }
unsigned int MapVirtualKeyW(unsigned int uCode, unsigned int uMapType);
// Macros du vrai winuser.h qui renomment nos méthodes homonymes dans les .cpp suivants d'une même unité (à annuler après l'include)
#define GetMessage GetMessageW
#define LoadImage LoadImageW
