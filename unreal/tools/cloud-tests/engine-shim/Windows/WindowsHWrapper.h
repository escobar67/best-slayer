// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
extern "C" { struct HKL__; unsigned int MapVirtualKeyExW(unsigned int, unsigned int, HKL__*); HKL__* GetKeyboardLayout(unsigned long); }
unsigned int MapVirtualKeyW(unsigned int uCode, unsigned int uMapType);
