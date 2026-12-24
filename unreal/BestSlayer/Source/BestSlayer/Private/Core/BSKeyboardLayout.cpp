#include "Core/BSKeyboardLayout.h"

#include "HAL/IConsoleManager.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
// Compilation unity : ces macros de Windows renommeraient nos méthodes dans les .cpp qui suivent
#undef GetMessage
#undef LoadImage
#undef PlaySound
#undef GetCurrentTime
#endif

namespace BSKeyboardLayoutDetail
{
	TAutoConsoleVariable<int32> CVarKeyLayout(TEXT("bs.Core.KeyLayout"), 1,
		TEXT("Position des lettres du clavier : 0 QWERTY, 1 lue dans Windows, 2 AZERTY."));

	/** Codes de balayage (jeu 1) des lettres A à Z d'un clavier QWERTY : la position de la touche, quelle que soit la langue. */
	constexpr uint32 Scan[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
		0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
}

FBSKeyLayout BSKeyboardLayout::Current()
{
	const int32 Mode = BSKeyboardLayoutDetail::CVarKeyLayout.GetValueOnGameThread();
	if (Mode == 2)
	{
		return FBSKeyLayout::Azerty();
	}
	FBSKeyLayout Layout;
#if PLATFORM_WINDOWS
	if (Mode == 1)
	{
		constexpr uint32 ScanToVirtualKey = 1; // MAPVK_VSC_TO_VK
		for (int32 i = 0; i < 26; ++i)
		{
			const uint32 Shown = ::MapVirtualKeyExW(BSKeyboardLayoutDetail::Scan[i], ScanToVirtualKey, ::GetKeyboardLayout(0));
			// Une ponctuation à cette place (M d'un AZERTY) : la lettre garde son nom
			if (Shown >= 'A' && Shown <= 'Z')
			{
				Layout.Set(static_cast<char>('A' + i), static_cast<char>(Shown));
			}
		}
		Layout.Validate();
	}
#endif
	return Layout;
}
