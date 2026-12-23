#pragma once

#include "CoreMinimal.h"
#include "Core/BSSaveJson.h"

/**
 * Indicateur de sauvegarde, en logique pure (save_indicator_model.gd) : une icône une seconde après chaque écriture, et les
 * messages au joueur (secours repris, disque plein) l'un après l'autre. Dessin : UBSSaveNoticeWidget.
 */
class BESTSLAYER_API FBSSaveNotice
{
public:
	/** Durées de hud.json : save_icon_seconds, save_notice_seconds, save_fade_seconds. */
	void Configure(const FBSSaveValue& Hud);

	/** Écriture réussie : l'icône seule. */
	void NoteSaved() { IconLeft = IconSeconds; }
	/** Le même message deux fois de suite n'est dit qu'une fois. */
	void Say(const FString& Text);
	/** Secondes réelles : ni la pause ni un ralenti ne gardent un message à l'écran. */
	void Tick(float Dt);

	float GetIconAlpha() const { return Fade(IconLeft); }
	/** Vide : rien à dire. */
	FString GetMessage() const { return Queue.Num() > 0 ? Queue[0] : FString(); }
	float GetMessageAlpha() const { return Queue.Num() > 0 ? Fade(MessageLeft) : 0.f; }

private:
	float IconSeconds = 1.f;
	float NoticeSeconds = 5.f;
	float FadeSeconds = 0.25f;
	float IconLeft = 0.f;
	float MessageLeft = 0.f;
	TArray<FString> Queue;

	float Fade(float Left) const;
};
