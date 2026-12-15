// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "LuaReflection/AstroBotState.h"
#include "LuaReflection/LuaReflectionBridge.h"
#include "LuaReflection/LuaReflectionLabActor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStudyDemoLuaReflectionSmokeTest,
	"StudyDemo.LuaReflection.BridgeSmoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStudyDemoLuaReflectionSmokeTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UAstroBotState* State = NewObject<UAstroBotState>();
	TestNotNull(TEXT("UAstroBotState created"), State);

	FLuaReflectionBridge Bridge;
	TestTrue(TEXT("Bridge initialized"), Bridge.Initialize());
	TestTrue(TEXT("BindGlobalObject succeeded"), Bridge.BindGlobalObject(TEXT("bot"), State));
	TestEqual(TEXT("Stack top after bind"), Bridge.GetStackTop(), 0);

	FString ErrorMsg;
	TestTrue(TEXT("Load default Lua script"), Bridge.LoadScript(ALuaReflectionLabActor::GetDefaultLuaScript(), ErrorMsg));
	TestEqual(TEXT("Stack top after LoadScript"), Bridge.GetStackTop(), 0);

	// 1. Trigger fault event -> Lua writes MoveSpeed & calls MoveTo(240, 160)
	FString ReturnText;
	TestTrue(TEXT("CallMissionEvent(fault)"), Bridge.CallMissionEvent(TEXT("fault"), ReturnText, ErrorMsg));
	TestEqual(TEXT("Stack top after fault"), Bridge.GetStackTop(), 0);
	TestEqual(TEXT("MoveSpeed set by Lua __newindex"), State->MoveSpeed, 120.0f);
	TestTrue(TEXT("bMoving set by ProcessEvent MoveTo"), State->bMoving);
	TestEqual(TEXT("TargetX"), State->TargetX, 240.0f);
	TestEqual(TEXT("TargetY"), State->TargetY, 160.0f);

	// 2. Step movement until arrival
	bool bArrived = false;
	for (int32 Step = 0; Step < 200; ++Step)
	{
		if (State->StepMove(0.05f))
		{
			bArrived = true;
			break;
		}
	}
	TestTrue(TEXT("Bot arrived at terminal"), bArrived);

	// 3. Trigger arrived event -> Lua calls Repair()
	TestTrue(TEXT("CallMissionEvent(arrived)"), Bridge.CallMissionEvent(TEXT("arrived"), ReturnText, ErrorMsg));
	TestEqual(TEXT("Stack top after arrived"), Bridge.GetStackTop(), 0);
	TestTrue(TEXT("bRepairing set by ProcessEvent Repair"), State->bRepairing);

	// 4. Step repair to 100%
	bool bFinishedRepair = false;
	for (int32 Step = 0; Step < 200; ++Step)
	{
		if (State->StepRepair(0.05f))
		{
			bFinishedRepair = true;
			break;
		}
	}
	TestTrue(TEXT("Repair reached 100%"), bFinishedRepair);
	TestTrue(TEXT("bRepaired is true"), State->bRepaired);

	// 5. Trigger done event
	TestTrue(TEXT("CallMissionEvent(done)"), Bridge.CallMissionEvent(TEXT("done"), ReturnText, ErrorMsg));
	TestEqual(TEXT("Stack top after done"), Bridge.GetStackTop(), 0);

	// 6. Infinite loop instruction budget protection
	TestFalse(TEXT("Infinite loop aborted by budget hook"), Bridge.RunRawSnippet(TEXT("while true do end"), ErrorMsg));
	TestTrue(TEXT("Budget error message"), ErrorMsg.Contains(TEXT("budget")));
	TestEqual(TEXT("Stack top after infinite loop"), Bridge.GetStackTop(), 0);

	// 7. Strict type checking on UFunction args
	TestFalse(TEXT("Invalid type rejected"), Bridge.RunRawSnippet(TEXT("bot:MoveTo('bad', 160)"), ErrorMsg));
	TestTrue(TEXT("Type mismatch error message"), ErrorMsg.Contains(TEXT("Type mismatch")));
	TestEqual(TEXT("Stack top after invalid type"), Bridge.GetStackTop(), 0);

	// 8. TWeakObjectPtr GC guard
	UAstroBotState* TransientState = NewObject<UAstroBotState>();
	TestTrue(TEXT("Bind transient object"), Bridge.BindGlobalObject(TEXT("temp_bot"), TransientState));
	TransientState->MarkAsGarbage();
	TestFalse(TEXT("GC'd UObject access blocked"), Bridge.RunRawSnippet(TEXT("temp_bot:Repair()"), ErrorMsg));
	TestTrue(TEXT("GC error message"), ErrorMsg.Contains(TEXT("GC'd")));
	TestEqual(TEXT("Stack top after GC guard"), Bridge.GetStackTop(), 0);

	// 9. Reflection metadata dump
	const FString Dump = Bridge.DumpClassReflectionInfo(UAstroBotState::StaticClass());
	TestTrue(TEXT("Dump contains MoveSpeed"), Dump.Contains(TEXT("MoveSpeed")));
	TestTrue(TEXT("Dump contains MoveTo"), Dump.Contains(TEXT("MoveTo")));

	return true;
}

#endif
