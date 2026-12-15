// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

struct lua_State;

/**
 * Minimal, self-contained UE Reflection <-> Lua 5.4 C API bridge.
 * Demonstrates lua_pcall stack balance, userdata+metatable object bridging,
 * FProperty offset access, UFunction/ProcessEvent marshaling, TWeakObjectPtr GC guard,
 * and lua_sethook instruction-count budgeting.
 */
class STUDYDEMO_API FLuaReflectionBridge
{
public:
	static constexpr const char* ProxyMetatableName = "StudyDemo.UObjectProxy";
	static constexpr int32 DefaultInstructionBudget = 50000;

	FLuaReflectionBridge();
	~FLuaReflectionBridge();

	FLuaReflectionBridge(const FLuaReflectionBridge&) = delete;
	FLuaReflectionBridge& operator=(const FLuaReflectionBridge&) = delete;

	bool Initialize();
	void Shutdown();
	bool IsInitialized() const { return L != nullptr; }
	int32 GetStackTop() const;

	bool BindGlobalObject(const FString& GlobalName, UObject* Object);
	bool LoadScript(const FString& ScriptCode, FString& OutError);
	bool CallMissionEvent(const FString& EventName, FString& OutReturnText, FString& OutError);
	bool RunRawSnippet(const FString& Snippet, FString& OutError);

	FString DumpClassReflectionInfo(UClass* TargetClass) const;

	TFunction<void(const FString&)> OnTraceLog;
	int32 InstructionBudget = DefaultInstructionBudget;

private:
	lua_State* L = nullptr;

	void EmitTrace(const FString& Message) const;
	bool ExecuteBufferProtected(const FString& ChunkName, const FString& Code, FString& OutError);
	void ArmBudgetHook();
	void DisarmBudgetHook();

	static FLuaReflectionBridge* GetBridgeFromRegistry(lua_State* InL);
	static void InstructionBudgetHook(lua_State* InL, struct lua_Debug* Ar);
	static int LuaPrint(lua_State* InL);
	static int LuaProxyGC(lua_State* InL);
	static int LuaProxyToString(lua_State* InL);
	static int LuaProxyIndex(lua_State* InL);
	static int LuaProxyNewIndex(lua_State* InL);
	static int LuaInvokeUFunction(lua_State* InL);
};
