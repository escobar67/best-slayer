#include "Core/BSScreenRate.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
// Compilation unity : ces macros de Windows renommeraient nos méthodes dans les .cpp qui suivent
#undef GetMessage
#undef LoadImage
#undef PlaySound
#undef GetCurrentTime
#endif

int32 BSScreenRate::Read(int32 Known)
{
#if PLATFORM_WINDOWS
	const HWND GameWindow = ::GetActiveWindow();
	if (GameWindow == nullptr && Known > 0) { return Known; }
	constexpr uint32 PrimaryIfNone = 1;             // MONITOR_DEFAULTTOPRIMARY
	constexpr uint32 CurrentMode = 0xFFFFFFFFu;     // ENUM_CURRENT_SETTINGS
	MONITORINFOEXW Screen = {};
	Screen.cbSize = sizeof(Screen);
	DEVMODEW ScreenMode = {};
	ScreenMode.dmSize = sizeof(ScreenMode);
	if (::GetMonitorInfoW(::MonitorFromWindow(GameWindow, PrimaryIfNone), &Screen) && ::EnumDisplaySettingsW(Screen.szDevice, CurrentMode, &ScreenMode))
	{
		return static_cast<int32>(ScreenMode.dmDisplayFrequency);
	}
#endif
	return Known;
}
