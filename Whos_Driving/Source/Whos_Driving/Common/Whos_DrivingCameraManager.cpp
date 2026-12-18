// Copyright Epic Games, Inc. All Rights Reserved.


#include "Whos_DrivingCameraManager.h"

AWhos_DrivingCameraManager::AWhos_DrivingCameraManager()
{
	bUseClientSideCameraUpdates = false;
	// set the min/max pitch
	ViewPitchMin = -70.0f;
	ViewPitchMax = 80.0f;
}
