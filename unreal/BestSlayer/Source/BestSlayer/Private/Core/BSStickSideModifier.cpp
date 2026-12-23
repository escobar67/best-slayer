#include "Core/BSStickSideModifier.h"

FInputActionValue UBSStickSideModifier::ModifyRaw_Implementation(const UEnhancedPlayerInput* /*PlayerInput*/, FInputActionValue CurrentValue, float /*DeltaTime*/)
{
	const FVector2D Stick = CurrentValue.Get<FVector2D>();
	float X = static_cast<float>(Stick.X);
	float Y = static_cast<float>(Stick.Y);
	BSSettingsModel::StickSide(From, To, X, Y);
	return FInputActionValue(FVector2D(X, Y));
}
