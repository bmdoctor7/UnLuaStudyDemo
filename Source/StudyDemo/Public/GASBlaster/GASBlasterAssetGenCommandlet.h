// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "GASBlasterAssetGenCommandlet.generated.h"

/**
 * Generates EnhancedInput assets (/Game/GASBlaster/Input/) and the FFA template map
 * (/Game/GASBlaster/Maps/L_GASBlaster_FFA) based on UE's Template_Default.
 * Run: UnrealEditor-Cmd.exe StudyDemo.uproject -run=GASBlasterAssetGen
 */
UCLASS()
class STUDYDEMO_API UGASBlasterAssetGenCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UGASBlasterAssetGenCommandlet();
	virtual int32 Main(const FString& Params) override;
};
