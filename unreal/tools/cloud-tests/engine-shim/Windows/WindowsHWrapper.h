// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
extern "C" { struct HKL__; unsigned int MapVirtualKeyExW(unsigned int, unsigned int, HKL__*); HKL__* GetKeyboardLayout(unsigned long); }
struct HWND__; struct HMONITOR__; using HWND = HWND__*; using HMONITOR = HMONITOR__*;
struct tagRECT { long left, top, right, bottom; };
struct tagMONITORINFO { unsigned long cbSize; tagRECT rcMonitor; tagRECT rcWork; unsigned long dwFlags; };
struct MONITORINFOEXW : tagMONITORINFO { wchar_t szDevice[32]; };
struct DEVMODEW { wchar_t dmDeviceName[32]; unsigned short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; unsigned long dmFields, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency; };
extern "C" { HWND GetActiveWindow(); HMONITOR MonitorFromWindow(HWND, unsigned long); int GetMonitorInfoW(HMONITOR, tagMONITORINFO*); int EnumDisplaySettingsW(const wchar_t*, unsigned long, DEVMODEW*); }
unsigned int MapVirtualKeyW(unsigned int uCode, unsigned int uMapType);
// Macros du vrai winuser.h qui renomment nos méthodes homonymes dans les .cpp suivants d'une même unité (à annuler après l'include)
#define GetMessage GetMessageW
#define LoadImage LoadImageW
