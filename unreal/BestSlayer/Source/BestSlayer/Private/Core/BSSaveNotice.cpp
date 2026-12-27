#include "Core/BSSaveNotice.h"

#include <algorithm>

void FBSSaveNotice::Configure(const FBSSaveValue& Hud)
{
	IconSeconds = static_cast<float>(std::max(0.1, Hud["save_icon_seconds"].AsDouble(IconSeconds)));
	NoticeSeconds = static_cast<float>(std::max(0.5, Hud["save_notice_seconds"].AsDouble(NoticeSeconds)));
	FadeSeconds = static_cast<float>(std::clamp(Hud["save_fade_seconds"].AsDouble(FadeSeconds), 0.0, IconSeconds * 0.5));
}

namespace
{
	/** Rien que des blancs : save_indicator_model.gd > _push écarte le texte après strip_edges (un bandeau vide resterait 5 s). */
	bool IsBlank(const FString& Text)
	{
		for (auto P = *Text; *P; ++P)
		{
			if (*P != ' ' && *P != '\t' && *P != '\n' && *P != '\r')
			{
				return false;
			}
		}
		return true;
	}
}

void FBSSaveNotice::Say(const FString& Text)
{
	if (IsBlank(Text) || (Queue.Num() > 0 && Queue[Queue.Num() - 1] == Text))
	{
		return;
	}
	Queue.Add(Text);
	if (Queue.Num() == 1)
	{
		MessageLeft = NoticeSeconds;
	}
}

void FBSSaveNotice::Tick(float Dt)
{
	IconLeft = std::max(0.f, IconLeft - Dt);
	if (Queue.Num() == 0)
	{
		return;
	}
	MessageLeft -= Dt;
	if (MessageLeft <= 0.f)
	{
		Queue.RemoveAt(0);
		MessageLeft = Queue.Num() > 0 ? NoticeSeconds : 0.f;
	}
}

float FBSSaveNotice::Fade(float Left) const
{
	return Left <= 0.f ? 0.f : (FadeSeconds <= 0.f ? 1.f : std::min(Left / FadeSeconds, 1.f));
}
