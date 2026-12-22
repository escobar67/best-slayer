// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "ShimCore/Text.h"
namespace ELogVerbosity { enum Type : uint8 { NoLogging, Fatal, Error, Warning, Display, Log, Verbose, VeryVerbose, All = VeryVerbose }; }
struct FLogCategoryBase { const FName& GetCategoryName() const; };
#define DECLARE_LOG_CATEGORY_EXTERN(C, D, M) extern struct FLogCategory##C : public FLogCategoryBase { static constexpr int ShimD = ELogVerbosity::D; static constexpr int ShimM = ELogVerbosity::M; } C
#define DEFINE_LOG_CATEGORY(C) FLogCategory##C C
#define DEFINE_LOG_CATEGORY_STATIC(C, D, M) static struct FLogCategory##C : public FLogCategoryBase { } C
#define UE_LOG(C, V, F, ...) do { (void)C.GetCategoryName(); (void)ELogVerbosity::V; (void)FString::Printf(F, ##__VA_ARGS__); } while (0)
#define UE_CLOG(E, C, V, F, ...) do { if (E) { UE_LOG(C, V, F, ##__VA_ARGS__); } } while (0)
DECLARE_LOG_CATEGORY_EXTERN(LogTemp, Log, All); DECLARE_LOG_CATEGORY_EXTERN(LogCore, Log, All);
