// Éditeur seulement. Moteur : Engine/Public/ShaderCompiler.h
#pragma once
#include "CoreMinimal.h"
class FShaderCompilingManager { public: bool IsCompiling() const; int32 GetNumRemainingJobs() const; };
extern FShaderCompilingManager* GShaderCompilingManager;
