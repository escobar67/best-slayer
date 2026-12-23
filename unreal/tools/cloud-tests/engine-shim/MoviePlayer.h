// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
struct FLoadingScreenAttributes { bool bAutoCompleteWhenLoadingCompletes, bMoviesAreSkippable, bWaitForManualStop, bAllowInEarlyStartup, bAllowEngineTick; float MinimumLoadingScreenDisplayTime; TArray<FString> MoviePaths; TSharedPtr<SWidget> WidgetLoadingScreen; FLoadingScreenAttributes(); bool IsValid() const; };
class IGameMoviePlayer { public: virtual ~IGameMoviePlayer(); virtual void SetupLoadingScreen(const FLoadingScreenAttributes& InLoadingScreenAttributes) = 0; virtual bool PlayMovie() = 0; virtual void StopMovie() = 0; virtual bool IsMovieCurrentlyPlaying() const = 0; };
IGameMoviePlayer* GetMoviePlayer(); bool IsMoviePlayerEnabled();
