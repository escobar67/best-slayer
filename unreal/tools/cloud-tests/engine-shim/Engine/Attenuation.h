// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
enum class EAttenuationDistanceModel : uint8 { Linear, Logarithmic, Inverse, LogReverse, NaturalSound, Custom }; namespace EAttenuationShape { enum Type : int { Sphere, Capsule, Box, Cone }; } struct FBaseAttenuationSettings { virtual ~FBaseAttenuationSettings(); EAttenuationDistanceModel DistanceAlgorithm; TEnumAsByte<EAttenuationShape::Type> AttenuationShape; float dBAttenuationAtMax; FVector AttenuationShapeExtents; float ConeOffset, FalloffDistance; FRuntimeFloatCurve CustomAttenuationCurve; };
