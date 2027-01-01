#pragma once

#include "CoreMinimal.h"

/** Code ou adresse de l'hôte, écrit ou collé par un joueur : le lire, la vérifier, et savoir si elle doit rester discrète. Sans réseau. */
namespace BSMenuAddress
{
	/** Une IPv6 entre crochets et son port tiennent dedans, un nom de machine aussi. */
	constexpr int32 MaxLen = 60;
	/** Clé de fr.po sans « net. » : « fail.empty », « fail.bad_address », « fail.bad_port », « fail.code_typo »… ; vide si l'adresse est utilisable. */
	BESTSLAYER_API FString Fault(const FString& Address);
	/** Code ou adresse trouvé dans un texte collé (« rejoins-moi : 82.64.10.7:24680 ! ») ; vide s'il n'y en a pas. Un port hors limites est gardé, pour être expliqué. */
	BESTSLAYER_API FString Find(const FString& Text);
	/** Adresse, ou code qui en contient une, qui peut désigner une box sur Internet : à masquer tant que le joueur ne demande pas à la voir. */
	BESTSLAYER_API bool IsPublic(const FString& Address);
}
