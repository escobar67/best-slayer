// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "SlateCore.h"
#define SLATE_BEGIN_ARGS(W) public: struct FArguments { typedef FArguments WidgetArgsType; FArguments()
#define SLATE_END_ARGS() };
template <typename W> struct TShimSlateDecl { template <typename... As> TShimSlateDecl(const char*, As&&... Args) { if (false) { static_cast<W*>(nullptr)->Construct(typename W::FArguments(), std::forward<As>(Args)...); } } operator TSharedRef<W>() const; operator TSharedRef<SWidget>() const; operator TSharedPtr<W>() const; operator TSharedPtr<SWidget>() const; };
#define SNew(W, ...) TShimSlateDecl<W>(#W __VA_OPT__(,) __VA_ARGS__)
