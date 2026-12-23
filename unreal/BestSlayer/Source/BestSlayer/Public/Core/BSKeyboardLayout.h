#pragma once

#include "Core/BSSettingsModel.h"

namespace BSKeyboardLayout
{
	/**
	 * Disposition du clavier lue dans Windows : quelle lettre Unreal annonce pour chaque position. Identité (QWERTY) ailleurs,
	 * ou avec bs.Core.KeyLayout 0 ; bs.Core.KeyLayout 2 impose l'AZERTY.
	 */
	BESTSLAYER_API FBSKeyLayout Current();
}
