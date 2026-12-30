#pragma once

#include "CoreMinimal.h"

// Clip « death » du Contremaître à 0,9 s et une image avant (bos_contremaitre_robot.glb, cm du monde, pieds à 0) : la pose
// d'où part sa chute. x, y, z d'Unreal = x, z, y du GLB ; il regarde vers +y.

struct FBSFallPoseRow { const TCHAR* Bone; double Now[3]; double Was[3]; };
inline const FBSFallPoseRow BSForemanDeathPose[] = {
	{TEXT("Hips"), {45.8, 89.4, 538.2}, {45.8, 89.4, 538.2}},
	{TEXT("Spine1"), {45.8, 71.5, 661.6}, {45.8, 71.3, 661.6}},
	{TEXT("Neck"), {45.8, 93.5, 787.4}, {45.8, 92.5, 787.6}},
	{TEXT("Head"), {45.8, 124.8, 827.8}, {45.8, 123.5, 828.1}},
	{TEXT("HeadTop_End"), {65.1, 241.4, 856.7}, {64.8, 239.8, 858.6}},
	{TEXT("LeftArm"), {207.2, 54.1, 735.9}, {207.2, 53.4, 735.8}},
	{TEXT("LeftForeArm"), {213.4, 50.8, 597.7}, {213.7, 50.6, 597.6}},
	{TEXT("LeftHand"), {197.7, 83.1, 501.9}, {198.4, 83.8, 502.1}},
	{TEXT("RightArm"), {-111.3, 44.4, 734.4}, {-111.3, 43.7, 734.2}},
	{TEXT("RightForeArm"), {-132.7, -7.1, 604.0}, {-133.0, -7.5, 603.7}},
	{TEXT("RightHand"), {-168.4, -78.1, 489.3}, {-168.7, -78.0, 488.7}},
	{TEXT("LeftUpLeg"), {128.7, 89.4, 516.3}, {128.7, 89.4, 516.4}},
	{TEXT("LeftLeg"), {168.0, 79.5, 315.1}, {168.0, 78.0, 315.2}},
	{TEXT("LeftFoot"), {198.5, 17.7, 68.6}, {198.5, 18.1, 68.3}},
	{TEXT("RightUpLeg"), {-32.7, 89.4, 516.3}, {-32.7, 89.4, 516.4}},
	{TEXT("RightLeg"), {-67.6, 79.5, 315.1}, {-67.6, 78.0, 315.2}},
	{TEXT("RightFoot"), {-98.2, 17.7, 68.6}, {-98.2, 18.1, 68.3}},
	{TEXT("LeftToe_End"), {213.1, 119.3, 36.5}, {213.1, 119.8, 36.4}},
	{TEXT("RightToe_End"), {-105.5, 119.3, 36.5}, {-105.5, 119.8, 36.4}},
};
