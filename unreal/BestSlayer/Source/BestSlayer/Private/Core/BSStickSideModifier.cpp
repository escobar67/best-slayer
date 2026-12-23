#include "Core/BSStickSideModifier.h"

void UBSStickSideModifier::Set(EBSMapKind InFrom, EBSMapKind InTo)
{
	From = static_cast<uint8>(InFrom);
	To = static_cast<uint8>(InTo);
}

FInputActionValue UBSStickSideModifier::ModifyRaw_Implementation(const UEnhancedPlayerInput* /*PlayerInput*/, FInputActionValue CurrentValue, float /*DeltaTime*/)
{
	const FVector2D Stick = CurrentValue.Get<FVector2D>();
	float X = static_cast<float>(Stick.X);
	float Y = static_cast<float>(Stick.Y);
	BSSettingsModel::StickSide(static_cast<EBSMapKind>(From), static_cast<EBSMapKind>(To), X, Y);
	return FInputActionValue(FVector2D(X, Y));
}
