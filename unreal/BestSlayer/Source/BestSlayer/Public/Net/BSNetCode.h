#pragma once

#include "CoreMinimal.h"

/**
 * Code d'un salon : huit signes, « K7MP-4R2X », à la place d'une adresse IP. Il CONTIENT l'adresse IPv4 et le port de l'hôte :
 * aucun serveur ne le traduit, et le donner revient à donner l'adresse. Logique pure, partagée par l'écran et le réseau.
 *
 * Alphabet de 31 signes (2 à 9 et les lettres sans I, L, O) : 31 est premier, donc le dernier signe repère à coup sûr un signe
 * faux ou deux signes échangés, les deux fautes d'un code dicté.
 */
namespace BSNetCode
{
	constexpr int32 Len = 8;
	/** Ports essayés par un hôte à partir de net.json > port : deux jeux sur la même box ont chacun le leur, et le code le dit. */
	constexpr int32 Ports = 6;

	/** « K7MP-4R2X » ; vide si l'adresse n'est pas une IPv4 utile ou si le port sort de la plage. */
	BESTSLAYER_API FString Make(const FString& Address, int32 PortStep);

	struct FRead
	{
		FString Address;
		int32 PortStep = 0;
		/** « code_letters », « code_length », « code_typo » ; vide si le code est bon. */
		FString Error;
		bool IsOk() const { return Error.IsEmpty(); }
	};
	/** Lit un code, avec ou sans tiret, en majuscules ou non. */
	BESTSLAYER_API FRead Read(const FString& Text);
	/** Le joueur veut écrire un code, même faux : ni point ni deux-points, et la coupe ou la longueur d'un code. Sans tiret, « gamespc2 » n'en est
	 *  un que si son contrôle est bon : sinon c'est un nom de machine. */
	BESTSLAYER_API bool IsMeant(const FString& Text);
	/** Huit signes valides, un contrôle faux, et l'allure d'un nom de PC (« gamespc2 », « nasb-maze ») : nom, ou code mal recopié. Rien ne tranche :
	 *  on l'essaie comme un nom, mais on le masque. */
	BESTSLAYER_API bool IsDoubtful(const FString& Text);
	/** Seulement des signes de l'alphabet : un code en train de s'écrire. */
	BESTSLAYER_API bool IsPartial(const FString& Text);
	/** Majuscules, tiret au milieu. */
	BESTSLAYER_API FString Pretty(const FString& Text);
	/** Code trouvé dans un texte collé (« viens : K7MP-4R2X ! ») ; vide s'il n'y en a pas. Un code mal recopié est rendu tel quel. */
	BESTSLAYER_API FString Find(const FString& Text);
	/** À lire à voix haute : « Kilo 7 Marteau Piston, 4 Rouille 2 Xylophone ». */
	BESTSLAYER_API FString Spoken(const FString& Code);
	/** Marque d'un code, échangée sur le réseau local à la place du code. 0 : aucune. */
	BESTSLAYER_API uint32 Mark(const FString& Code);
	/** Signes de l'alphabet, dans l'ordre du pavé. */
	BESTSLAYER_API FString Alphabet();
}
