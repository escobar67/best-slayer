#include "Vfx/BSPortalPane.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

UBSPortalPane* UBSPortalPane::Hang(AActor& Host, const TCHAR* Material)
{
	const FString Path = FString(TEXT("/Game/BestSlayer/Materials/Vfx/")) + Material + TEXT(".") + Material;
	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Master == nullptr)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Portails : matériau %s absent (unreal/tools/setup_portal_materials.py), dessin simple gardé"), *Path);
		return nullptr;
	}
	UBSPortalPane* Pane = NewObject<UBSPortalPane>(&Host);
	Pane->SetupAttachment(Host.GetRootComponent());
	// L'hôte grandit, tourne et s'efface : la vitre, elle, se place seule dans le monde
	Pane->SetUsingAbsoluteLocation(true);
	Pane->SetUsingAbsoluteRotation(true);
	Pane->SetUsingAbsoluteScale(true);
	Pane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pane->SetCanEverAffectNavigation(false);
	Pane->SetCastShadow(false);
	Pane->RegisterComponent();
	// X s'enfonce dans le portail, Y va vers la droite de celui qui le regarde, Z monte ; U et V suivent Y et Z
	const TArray<FVector> Corners = {FVector(0.0, -0.5, 0.0), FVector(0.0, 0.5, 0.0), FVector(0.0, 0.5, 1.0), FVector(0.0, -0.5, 1.0)};
	const TArray<FVector2D> UV = {FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0)};
	TArray<FVector> Normals;
	Normals.Init(FVector(-1.0, 0.0, 0.0), 4);
	const TArray<FProcMeshTangent> NoTangents;
	Pane->CreateMeshSection(0, Corners, {0, 2, 1, 0, 3, 2}, Normals, UV, TArray<FColor>(), NoTangents, false);
	Pane->Skin = UMaterialInstanceDynamic::Create(Master, Pane);
	Pane->SetMaterial(0, Pane->Skin);
	Pane->SetVisibility(false);
	return Pane;
}

void UBSPortalPane::Set(const TCHAR* Name, float Value)
{
	Skin->SetScalarParameterValue(Name, Value);
}

void UBSPortalPane::Stand(const FVector& Low, const FVector& Toward, float WideCm, float TallCm)
{
	const FRotator Turn = (-Toward).Rotation();
	SetWorldLocationAndRotation(Low, Turn);
	SetWorldScale3D(FVector(1.0, static_cast<double>(WideCm), static_cast<double>(TallCm)));
	const FVector Right = FVector::CrossProduct(FVector(0, 0, 1), -Toward);
	Skin->SetVectorParameterValue(TEXT("Cote"), FLinearColor(static_cast<float>(Right.X), static_cast<float>(Right.Y), static_cast<float>(Right.Z)));
	Skin->SetVectorParameterValue(TEXT("Face"), FLinearColor(static_cast<float>(Toward.X), static_cast<float>(Toward.Y), static_cast<float>(Toward.Z)));
	Skin->SetScalarParameterValue(TEXT("Large"), WideCm * 0.01f);
	Skin->SetScalarParameterValue(TEXT("Long"), TallCm * 0.01f);
}

void UBSPortalPane::ShowTear(const FBSVfxSheet& Cfg, const BSAaaTear::FTear& Tear)
{
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (Viewer == nullptr || Viewer->PlayerCameraManager == nullptr) { return; }
	const FVector Eye = Viewer->PlayerCameraManager->GetCameraLocation();
	const BSAaaTear::FPane Look = BSAaaTear::Pane(Cfg, Tear, static_cast<float>(FVector2D(Eye.X - Tear.Foot.X, Eye.Y - Tear.Foot.Y).Size()));
	SetVisibility(Look.Force > 0.001f);
	if (Look.Force <= 0.001f) { return; }
	// De la place pour les éclairs qui s'arrachent des lèvres et les lambeaux au-dessus de la pointe
	const float K = 100.f * Tear.SizeK, Room = 2.9f;
	Stand(Tear.Foot + FVector(0, 0, static_cast<double>(Look.LiftM * K)), Tear.Toward, 2.f * (Look.HalfM + Room) * K, (Look.HighM + 2.f) * K);
	Skin->SetVectorParameterValue(TEXT("Teinte"), Tear.Color);
	Set(TEXT("Taille"), Tear.SizeK);
	Set(TEXT("Temps"), Look.TimeS);
	Set(TEXT("Hauteur"), Look.HighM);
	Set(TEXT("Demi"), Look.HalfM);
	Set(TEXT("Ouvert"), Look.Open);
	Set(TEXT("Elan"), Look.Rush);
	Set(TEXT("Bas"), Look.From);
	Set(TEXT("Haut"), Look.To);
	Set(TEXT("Graine"), static_cast<float>(Tear.Seed % 97));
	Set(TEXT("Calme"), Tear.bCalm ? 1.f : 0.f);
	Set(TEXT("Force"), Look.Force);
}

void UBSPortalPane::ShowGate(const BSHubPortal::FPortal& Portal, float AheadCm)
{
	SetVisibility(true);
	const bool bBreath = AheadCm > 0.f;
	// Le souffle déborde sur l'anneau et coule plus bas que lui
	const float Wide = Portal.HalfWide * (bBreath ? 2.2f : 1.05f), Below = Portal.HalfTall * (bBreath ? 2.2f : 1.05f), Above = Portal.HalfTall * (bBreath ? 2.2f : 1.05f);
	Stand(Portal.Heart + Portal.Out * static_cast<double>(AheadCm) - FVector(0, 0, static_cast<double>(Below)), Portal.Out, 2.f * Wide, Below + Above);
	Skin->SetVectorParameterValue(TEXT("Teinte"), Portal.Color);
	Set(TEXT("Dessous"), Below * 0.01f);
	Set(TEXT("DemiX"), Portal.HalfWide * 0.01f);
	Set(TEXT("DemiY"), Portal.HalfTall * 0.01f);
	Set(TEXT("Temps"), BSAaaTear::ShaderTime(Portal.TimeS, Portal.bCalm));
	Set(TEXT("Calme"), Portal.bCalm ? 1.f : 0.f);
}
