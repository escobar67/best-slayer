#pragma once

#include "CoreMinimal.h"

/**
 * Touches gardées enfoncées pendant un menu (écart H39). À la reprise, la répétition du moteur les fait passer pour de
 * nouveaux appuis : le héros frapperait ou sauterait tout seul. Un bouton retenu ici attend son vrai relâchement.
 *
 * Exemple : Down(gâchette, Attack, faux) ; menu fermé → Resume() ; Allows(Attack) = faux jusqu'à Up(gâchette).
 */
class BESTSLAYER_API FBSHeroKeyGate
{
public:
	/** Touche enfoncée. bRepeat faux prouve qu'elle avait été relâchée, même si ce relâchement s'est perdu (alt-tab). */
	void Down(const FString& Key, uint32 Button, bool bRepeat);
	void Up(const FString& Key);
	/** Le jeu reprend (pause, cartes, choix) : tout ce qui est encore enfoncé est retenu. */
	void Resume();
	/** Fenêtre quittée : les relâchements ne nous arrivent plus, tout est oublié (C29). */
	void Clear() { Pressed.Reset(); }
	/** Un appui sur Button vaut-il ? Une autre touche du même bouton, pressée depuis la reprise, suffit. */
	bool Allows(uint32 Button) const;

private:
	struct FHeroKeyState
	{
		FString Key;
		uint32 Button = 0;
		bool bLocked = false;
	};
	TArray<FHeroKeyState> Pressed;
	int32 Find(const FString& Key) const;
};
