#pragma once

#include "CoreMinimal.h"

/**
 * Nuit du hub (hub.gd > _build_world et hub_decor.gd > night_environment, arena_ciel.gdshader), sans moteur : l'acteur
 * ABSHubNight la pose, et l'aperçu cloud (unreal/tools/hub_preview.py) lit les mêmes valeurs dans hub_scene.txt.
 */
struct FBSHubNightLook
{
	/** Lune : rotation de Godot (degrés), couleur sRVB et énergie. */
	FVector MoonRotationDeg = FVector(-60.0, 25.0, 0.0);
	FLinearColor MoonColor = FLinearColor(0.8f, 0.83f, 0.92f);
	float MoonEnergy = 1.f;
	/** Godot éclaire en albédo × énergie, Unreal en albédo × lux / π. */
	float LuxPerEnergy = 3.14f;
	/** Portée des ombres (m) : le parvis et ses galeries. */
	float ShadowM = 60.f;

	/** Astre peint dans le ciel, au-dessus de la Porte (repère de Godot, vers la lune). */
	FVector MoonInSky = FVector(-0.34, 0.5, -0.8);
	/** Ciel, valeurs linéaires. */
	FLinearColor Zenith = FLinearColor(0.004f, 0.006f, 0.014f);
	FLinearColor Horizon = FLinearColor(0.032f, 0.044f, 0.07f);
	FLinearColor Ground = FLinearColor(0.02f, 0.026f, 0.04f);
	FLinearColor CloudLit = FLinearColor(0.075f, 0.092f, 0.13f);
	FLinearColor CloudShade = FLinearColor(0.008f, 0.01f, 0.018f);
	FLinearColor MoonGlow = FLinearColor(0.36f, 0.43f, 0.58f);
	float Stars = 1.4f;
	/** Rayon de la coque peinte (m) : au-delà des îles les plus lointaines. */
	float DomeM = 420.f;

	/** Lumière du ciel : remonte les ombres sans les laver (art bible : jamais de noir pur). */
	float SkyLight = 5.f;
	FLinearColor LowerSky = FLinearColor(0.022f, 0.026f, 0.036f);

	/** Brume froide : elle éloigne les tours et les îles. */
	FLinearColor FogColor = FLinearColor(0.03f, 0.04f, 0.062f);
	float FogDensity = 0.045f;
	float FogFalloff = 0.12f;
	float FogMaxOpacity = 0.82f;

	/** Image : exposition fixe (EV), halo des feux contenu, contraste de Godot. */
	float ExposureEV = 0.8f;
	float Bloom = 0.5f;
	float BloomThreshold = 1.1f;
	float Contrast = 1.06f;
	float Vignette = 0.32f;
};
