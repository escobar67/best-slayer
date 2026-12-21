#pragma once

#include "CoreMinimal.h"
#include "Hero/Demain9/BSDemain9Config.h"

/**
 * Plan d'ultime de Demain-9 (portage de `cast_camera.gd`, logique pure) : pendant la préparation la caméra se rapproche
 * et se resserre ; au départ de l'ultime elle est éjectée plus loin que la normale, puis revient en place.
 * Rend le décalage à ajouter à la caméra : X = champ de vision (degrés), Y = longueur du bras (mètres).
 */
struct FBSDemain9CastCamera
{
	enum class EPhase : uint8 { Idle, In, Out };

	EPhase Phase = EPhase::Idle;

	/** Départ de la préparation, resserrée en WindupSeconds. Sans effet si la fiche n'a pas de plan d'ultime. */
	void Begin(float WindupSeconds, const FBSDemain9Config& Config)
	{
		if (!Config.bHasUltCamera)
		{
			return;
		}
		Zoom = FVector2D(Config.UltCamZoomFovDeg, Config.UltCamZoomDistanceM);
		Wide = FVector2D(Config.UltCamSnapFovDeg, Config.UltCamSnapDistanceM);
		SnapS = FMath::Max(Config.UltCamSnapS, 0.01f);
		SettleS = FMath::Max(Config.UltCamSettleS, 0.01f);
		MaxHoldS = Config.UltCamMaxHoldS;
		Windup = FMath::Max(WindupSeconds, 0.05f);
		Time = 0.f;
		Phase = EPhase::In;
	}

	/** Départ de l'ultime : éjection en SnapS, retour en SettleS. */
	void Release()
	{
		if (Phase == EPhase::Idle)
		{
			return;
		}
		Start = Offset();
		Time = 0.f;
		Phase = EPhase::Out;
	}

	void Cancel() { Phase = EPhase::Idle; Time = 0.f; }

	void Step(float DeltaSeconds)
	{
		if (Phase == EPhase::Idle)
		{
			return;
		}
		Time += DeltaSeconds;
		if (Phase == EPhase::In && Time > Windup + MaxHoldS)
		{
			Release(); // filet de sécurité : le départ n'est jamais venu
		}
		else if (Phase == EPhase::Out && Time >= SnapS + SettleS)
		{
			Cancel();
		}
	}

	FVector2D Offset() const
	{
		if (Phase == EPhase::In)
		{
			const float U = FMath::Clamp(Time / Windup, 0.f, 1.f);
			return Zoom * static_cast<double>(U * U * (3.f - 2.f * U));
		}
		if (Phase == EPhase::Out)
		{
			if (Time < SnapS)
			{
				const float Left = 1.f - Time / SnapS;
				return Start - (Start - Wide) * static_cast<double>(1.f - Left * Left * Left);
			}
			const float Back = 1.f - FMath::Clamp((Time - SnapS) / SettleS, 0.f, 1.f);
			return Wide * static_cast<double>(Back * Back);
		}
		return FVector2D(0.0, 0.0);
	}

private:
	FVector2D Zoom = FVector2D(0.0, 0.0);
	FVector2D Wide = FVector2D(0.0, 0.0);
	FVector2D Start = FVector2D(0.0, 0.0);
	float SnapS = 0.08f;
	float SettleS = 0.45f;
	float MaxHoldS = 0.6f;
	float Windup = 1.f;
	float Time = 0.f;
};
