// Copyright Epic Games, Inc. All Rights Reserved.

#include "LuaReflection/LuaReflectionBridge.h"
#include "UObject/UnrealType.h"
#include "UObject/Class.h"

extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}

namespace LuaReflectionInternal
{
	struct FLuaUObjectProxy
	{
		TWeakObjectPtr<UObject> Object;
	};

	static char BridgeRegistryKey = 0;

	static void CopyErrorToPodBuffer(const FString& Message, char* OutBuf, size_t BufSize)
	{
		FTCHARToUTF8 Utf8(*Message);
		const int32 CopyLen = FMath::Min<int32>(Utf8.Length(), static_cast<int32>(BufSize) - 1);
		if (CopyLen > 0)
		{
			FMemory::Memcpy(OutBuf, Utf8.Get(), CopyLen);
		}
		OutBuf[FMath::Max(0, CopyLen)] = '\0';
	}

	static FString ReadPropertyAsDisplayString(FProperty* Prop, const void* Container)
	{
		if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
		{
			return FString::Printf(TEXT("%.2f"), FloatProp->GetPropertyValue_InContainer(Container));
		}
		if (const FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
		{
			return FString::Printf(TEXT("%.2f"), DoubleProp->GetPropertyValue_InContainer(Container));
		}
		if (const FIntProperty* IntProp = CastField<FIntProperty>(Prop))
		{
			return FString::FromInt(IntProp->GetPropertyValue_InContainer(Container));
		}
		if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
		{
			return BoolProp->GetPropertyValue_InContainer(Container) ? TEXT("true") : TEXT("false");
		}
		if (const FStrProperty* StrProp = CastField<FStrProperty>(Prop))
		{
			return FString::Printf(TEXT("\"%s\""), *StrProp->GetPropertyValue_InContainer(Container));
		}
		return TEXT("<unsupported>");
	}

	static bool PushPropertyToLua(lua_State* L, FProperty* Prop, const void* Container, FString& OutDisplayValue)
	{
		if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
		{
			const float Val = FloatProp->GetPropertyValue_InContainer(Container);
			lua_pushnumber(L, static_cast<lua_Number>(Val));
			OutDisplayValue = FString::Printf(TEXT("%.2f"), Val);
			return true;
		}
		if (const FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
		{
			const double Val = DoubleProp->GetPropertyValue_InContainer(Container);
			lua_pushnumber(L, static_cast<lua_Number>(Val));
			OutDisplayValue = FString::Printf(TEXT("%.2f"), Val);
			return true;
		}
		if (const FIntProperty* IntProp = CastField<FIntProperty>(Prop))
		{
			const int32 Val = IntProp->GetPropertyValue_InContainer(Container);
			lua_pushinteger(L, static_cast<lua_Integer>(Val));
			OutDisplayValue = FString::FromInt(Val);
			return true;
		}
		if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
		{
			const bool Val = BoolProp->GetPropertyValue_InContainer(Container);
			lua_pushboolean(L, Val ? 1 : 0);
			OutDisplayValue = Val ? TEXT("true") : TEXT("false");
			return true;
		}
		if (const FStrProperty* StrProp = CastField<FStrProperty>(Prop))
		{
			const FString Val = StrProp->GetPropertyValue_InContainer(Container);
			FTCHARToUTF8 Utf8(*Val);
			lua_pushlstring(L, Utf8.Get(), Utf8.Length());
			OutDisplayValue = FString::Printf(TEXT("\"%s\""), *Val);
			return true;
		}
		return false;
	}

	static bool SetPropertyFromLua(lua_State* L, int32 StackIdx, FProperty* Prop, void* Container, FString& OutDisplayValue, FString& OutError)
	{
		if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
		{
			if (lua_type(L, StackIdx) != LUA_TNUMBER)
			{
				OutError = FString::Printf(TEXT("Type mismatch for '%s': expected number, got %s"), *Prop->GetName(), UTF8_TO_TCHAR(luaL_typename(L, StackIdx)));
				return false;
			}
			const float Val = static_cast<float>(lua_tonumber(L, StackIdx));
			FloatProp->SetPropertyValue_InContainer(Container, Val);
			OutDisplayValue = FString::Printf(TEXT("%.2f"), Val);
			return true;
		}
		if (const FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
		{
			if (lua_type(L, StackIdx) != LUA_TNUMBER)
			{
				OutError = FString::Printf(TEXT("Type mismatch for '%s': expected number, got %s"), *Prop->GetName(), UTF8_TO_TCHAR(luaL_typename(L, StackIdx)));
				return false;
			}
			const double Val = static_cast<double>(lua_tonumber(L, StackIdx));
			DoubleProp->SetPropertyValue_InContainer(Container, Val);
			OutDisplayValue = FString::Printf(TEXT("%.2f"), Val);
			return true;
		}
		if (const FIntProperty* IntProp = CastField<FIntProperty>(Prop))
		{
			if (lua_type(L, StackIdx) != LUA_TNUMBER)
			{
				OutError = FString::Printf(TEXT("Type mismatch for '%s': expected integer/number, got %s"), *Prop->GetName(), UTF8_TO_TCHAR(luaL_typename(L, StackIdx)));
				return false;
			}
			const int32 Val = static_cast<int32>(lua_tointeger(L, StackIdx));
			IntProp->SetPropertyValue_InContainer(Container, Val);
			OutDisplayValue = FString::FromInt(Val);
			return true;
		}
		if (const FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
		{
			if (lua_type(L, StackIdx) != LUA_TBOOLEAN)
			{
				OutError = FString::Printf(TEXT("Type mismatch for '%s': expected boolean, got %s"), *Prop->GetName(), UTF8_TO_TCHAR(luaL_typename(L, StackIdx)));
				return false;
			}
			const bool Val = (lua_toboolean(L, StackIdx) != 0);
			BoolProp->SetPropertyValue_InContainer(Container, Val);
			OutDisplayValue = Val ? TEXT("true") : TEXT("false");
			return true;
		}
		if (const FStrProperty* StrProp = CastField<FStrProperty>(Prop))
		{
			if (lua_type(L, StackIdx) != LUA_TSTRING)
			{
				OutError = FString::Printf(TEXT("Type mismatch for '%s': expected string, got %s"), *Prop->GetName(), UTF8_TO_TCHAR(luaL_typename(L, StackIdx)));
				return false;
			}
			const FString Val = UTF8_TO_TCHAR(lua_tostring(L, StackIdx));
			StrProp->SetPropertyValue_InContainer(Container, Val);
			OutDisplayValue = FString::Printf(TEXT("\"%s\""), *Val);
			return true;
		}

		OutError = FString::Printf(TEXT("Unsupported reflected property type '%s' for '%s'"), *Prop->GetCPPType(), *Prop->GetName());
		return false;
	}

	static void DestroyFunctionParms(UFunction* Func, TArray<uint8>& Parms)
	{
		for (TFieldIterator<FProperty> It(Func); It && (It->PropertyFlags & CPF_Parm); ++It)
		{
			It->DestroyValue_InContainer(Parms.GetData());
		}
	}
}

FLuaReflectionBridge::FLuaReflectionBridge() = default;

FLuaReflectionBridge::~FLuaReflectionBridge()
{
	Shutdown();
}

bool FLuaReflectionBridge::Initialize()
{
	Shutdown();

	L = luaL_newstate();
	if (!L)
	{
		return false;
	}

	// Open safe standard libraries (omit io/os/debug for sandbox isolation).
	luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
	lua_pop(L, 1);
	luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
	lua_pop(L, 1);
	luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
	lua_pop(L, 1);
	luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
	lua_pop(L, 1);
	luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
	lua_pop(L, 1);

	// Store `this` in Lua registry keyed by static BridgeRegistryKey address.
	lua_pushlightuserdata(L, this);
	lua_rawsetp(L, LUA_REGISTRYINDEX, &LuaReflectionInternal::BridgeRegistryKey);

	// Override global print to route into our trace log.
	lua_pushcfunction(L, &FLuaReflectionBridge::LuaPrint);
	lua_setglobal(L, "print");

	// Register UObject proxy metatable.
	if (luaL_newmetatable(L, ProxyMetatableName) != 0)
	{
		lua_pushcfunction(L, &FLuaReflectionBridge::LuaProxyIndex);
		lua_setfield(L, -2, "__index");

		lua_pushcfunction(L, &FLuaReflectionBridge::LuaProxyNewIndex);
		lua_setfield(L, -2, "__newindex");

		lua_pushcfunction(L, &FLuaReflectionBridge::LuaProxyGC);
		lua_setfield(L, -2, "__gc");

		lua_pushcfunction(L, &FLuaReflectionBridge::LuaProxyToString);
		lua_setfield(L, -2, "__tostring");
	}
	lua_pop(L, 1);

	EmitTrace(TEXT("[Init] Lua 5.4.3 VM created (safe libs + UObjectProxy metatable registered)."));
	return true;
}

void FLuaReflectionBridge::Shutdown()
{
	if (L)
	{
		lua_close(L);
		L = nullptr;
	}
}

int32 FLuaReflectionBridge::GetStackTop() const
{
	return L ? lua_gettop(L) : 0;
}

void FLuaReflectionBridge::EmitTrace(const FString& Message) const
{
	if (OnTraceLog)
	{
		OnTraceLog(Message);
	}
}

void FLuaReflectionBridge::ArmBudgetHook()
{
	if (L && InstructionBudget > 0)
	{
		lua_sethook(L, &FLuaReflectionBridge::InstructionBudgetHook, LUA_MASKCOUNT, InstructionBudget);
	}
}

void FLuaReflectionBridge::DisarmBudgetHook()
{
	if (L)
	{
		lua_sethook(L, nullptr, 0, 0);
	}
}

bool FLuaReflectionBridge::BindGlobalObject(const FString& GlobalName, UObject* Object)
{
	if (!L || !IsValid(Object))
	{
		return false;
	}

	const int32 Top = lua_gettop(L);
	void* RawMem = lua_newuserdatauv(L, sizeof(LuaReflectionInternal::FLuaUObjectProxy), 0);
	new (RawMem) LuaReflectionInternal::FLuaUObjectProxy{ TWeakObjectPtr<UObject>(Object) };

	luaL_getmetatable(L, ProxyMetatableName);
	lua_setmetatable(L, -2);

	FTCHARToUTF8 GlobalUtf8(*GlobalName);
	lua_setglobal(L, GlobalUtf8.Get());
	lua_settop(L, Top);

	EmitTrace(FString::Printf(TEXT("[C++ -> Lua Bind] Global '%s' -> UObjectProxy(%s:%s)"),
		*GlobalName, *Object->GetClass()->GetName(), *Object->GetName()));
	return true;
}

bool FLuaReflectionBridge::ExecuteBufferProtected(const FString& ChunkName, const FString& Code, FString& OutError)
{
	if (!L)
	{
		OutError = TEXT("Lua VM is not initialized.");
		return false;
	}

	const int32 Top = lua_gettop(L);
	FTCHARToUTF8 CodeUtf8(*Code);
	FTCHARToUTF8 NameUtf8(*ChunkName);

	const int32 LoadStatus = luaL_loadbuffer(L, CodeUtf8.Get(), CodeUtf8.Length(), NameUtf8.Get());
	if (LoadStatus != LUA_OK)
	{
		OutError = UTF8_TO_TCHAR(lua_tostring(L, -1));
		lua_settop(L, Top);
		return false;
	}

	ArmBudgetHook();
	const int32 CallStatus = lua_pcall(L, 0, 0, 0);
	DisarmBudgetHook();

	if (CallStatus != LUA_OK)
	{
		OutError = UTF8_TO_TCHAR(lua_tostring(L, -1));
		lua_settop(L, Top);
		return false;
	}

	lua_settop(L, Top);
	return true;
}

bool FLuaReflectionBridge::LoadScript(const FString& ScriptCode, FString& OutError)
{
	if (!ExecuteBufferProtected(TEXT("=LabScript"), ScriptCode, OutError))
	{
		EmitTrace(FString::Printf(TEXT("[Lua Error] LoadScript failed: %s"), *OutError));
		return false;
	}

	EmitTrace(TEXT("[C++ -> Lua] Script loaded & compiled (stack balanced)."));
	return true;
}

bool FLuaReflectionBridge::CallMissionEvent(const FString& EventName, FString& OutReturnText, FString& OutError)
{
	if (!L)
	{
		OutError = TEXT("Lua VM is not initialized.");
		return false;
	}

	const int32 Top = lua_gettop(L);
	EmitTrace(FString::Printf(TEXT("[C++ -> Lua] lua_pcall(OnMission, \"%s\")"), *EventName));

	lua_getglobal(L, "OnMission");
	if (!lua_isfunction(L, -1))
	{
		OutError = TEXT("Global function 'OnMission(event)' is not defined in script.");
		lua_settop(L, Top);
		EmitTrace(FString::Printf(TEXT("[Lua Error] %s"), *OutError));
		return false;
	}

	FTCHARToUTF8 EventUtf8(*EventName);
	lua_pushlstring(L, EventUtf8.Get(), EventUtf8.Length());

	ArmBudgetHook();
	const int32 Status = lua_pcall(L, 1, 1, 0);
	DisarmBudgetHook();

	if (Status != LUA_OK)
	{
		OutError = UTF8_TO_TCHAR(lua_tostring(L, -1));
		lua_settop(L, Top);
		EmitTrace(FString::Printf(TEXT("[Lua Error] lua_pcall failed: %s (stack restored to %d)"), *OutError, Top));
		return false;
	}

	if (lua_type(L, -1) != LUA_TSTRING)
	{
		OutError = FString::Printf(TEXT("OnMission('%s') must return string, got %s"),
			*EventName, UTF8_TO_TCHAR(luaL_typename(L, -1)));
		lua_settop(L, Top);
		EmitTrace(FString::Printf(TEXT("[Lua Error] %s (stack restored to %d)"), *OutError, Top));
		return false;
	}

	OutReturnText = UTF8_TO_TCHAR(lua_tostring(L, -1));
	lua_settop(L, Top);

	EmitTrace(FString::Printf(TEXT("[Lua -> C++] Return: \"%s\" (stack restored to %d)"), *OutReturnText, Top));
	return true;
}

bool FLuaReflectionBridge::RunRawSnippet(const FString& Snippet, FString& OutError)
{
	return ExecuteBufferProtected(TEXT("=Snippet"), Snippet, OutError);
}

FString FLuaReflectionBridge::DumpClassReflectionInfo(UClass* TargetClass) const
{
	if (!TargetClass)
	{
		return TEXT("<Null UClass>");
	}

	FString Report;
	Report += FString::Printf(TEXT("=== UE Reflection Metadata: %s (PropertiesSize=%dB) ===\n"),
		*TargetClass->GetName(), TargetClass->GetPropertiesSize());

	Report += TEXT("[FProperty Fields]\n");
	for (TFieldIterator<FProperty> PropIt(TargetClass, EFieldIteratorFlags::ExcludeSuper); PropIt; ++PropIt)
	{
		const FProperty* Prop = *PropIt;
		Report += FString::Printf(TEXT("  - %s : %s (Offset=+0x%X, Size=%dB)\n"),
			*Prop->GetName(), *Prop->GetCPPType(), Prop->GetOffset_ForInternal(), Prop->GetSize());
	}

	Report += TEXT("[UFunction Methods]\n");
	for (TFieldIterator<UFunction> FuncIt(TargetClass, EFieldIteratorFlags::ExcludeSuper); FuncIt; ++FuncIt)
	{
		const UFunction* Func = *FuncIt;
		FString ParamsDesc;
		FString ReturnDesc = TEXT("void");
		for (TFieldIterator<FProperty> ParamIt(Func); ParamIt && (ParamIt->PropertyFlags & CPF_Parm); ++ParamIt)
		{
			const FProperty* Param = *ParamIt;
			if (Param->PropertyFlags & CPF_ReturnParm)
			{
				ReturnDesc = Param->GetCPPType();
			}
			else
			{
				if (!ParamsDesc.IsEmpty())
				{
					ParamsDesc += TEXT(", ");
				}
				ParamsDesc += FString::Printf(TEXT("%s %s"), *Param->GetCPPType(), *Param->GetName());
			}
		}

		Report += FString::Printf(TEXT("  - %s %s(%s) [ParmsSize=%dB]\n"),
			*ReturnDesc, *Func->GetName(), *ParamsDesc, Func->ParmsSize);
	}

	return Report;
}

FLuaReflectionBridge* FLuaReflectionBridge::GetBridgeFromRegistry(lua_State* InL)
{
	lua_rawgetp(InL, LUA_REGISTRYINDEX, &LuaReflectionInternal::BridgeRegistryKey);
	FLuaReflectionBridge* Bridge = static_cast<FLuaReflectionBridge*>(lua_touserdata(InL, -1));
	lua_pop(InL, 1);
	return Bridge;
}

void FLuaReflectionBridge::InstructionBudgetHook(lua_State* InL, lua_Debug* Ar)
{
	(void)Ar;
	int32 Budget = DefaultInstructionBudget;
	{
		if (FLuaReflectionBridge* Bridge = GetBridgeFromRegistry(InL))
		{
			Budget = Bridge->InstructionBudget;
			Bridge->EmitTrace(FString::Printf(TEXT("[Sandbox Guard] Instruction budget exceeded (%d ops) -> aborting!"), Budget));
		}
	}
	luaL_error(InL, "Lua instruction budget exceeded (%d ops) - infinite loop aborted", Budget);
}

int FLuaReflectionBridge::LuaPrint(lua_State* InL)
{
	const int32 ArgCount = lua_gettop(InL);
	FString Combined;
	for (int32 i = 1; i <= ArgCount; ++i)
	{
		size_t Len = 0;
		const char* Str = luaL_tolstring(InL, i, &Len);
		if (i > 1)
		{
			Combined += TEXT("\t");
		}
		Combined += UTF8_TO_TCHAR(Str ? Str : "");
		lua_pop(InL, 1);
	}

	if (FLuaReflectionBridge* Bridge = GetBridgeFromRegistry(InL))
	{
		Bridge->EmitTrace(FString::Printf(TEXT("[Lua print] %s"), *Combined));
	}
	return 0;
}

int FLuaReflectionBridge::LuaProxyGC(lua_State* InL)
{
	if (LuaReflectionInternal::FLuaUObjectProxy* Proxy =
		static_cast<LuaReflectionInternal::FLuaUObjectProxy*>(luaL_testudata(InL, 1, ProxyMetatableName)))
	{
		Proxy->~FLuaUObjectProxy();
	}
	return 0;
}

int FLuaReflectionBridge::LuaProxyToString(lua_State* InL)
{
	LuaReflectionInternal::FLuaUObjectProxy* Proxy =
		static_cast<LuaReflectionInternal::FLuaUObjectProxy*>(luaL_checkudata(InL, 1, ProxyMetatableName));

	FString Desc;
	if (UObject* Obj = Proxy->Object.Get(); IsValid(Obj))
	{
		Desc = FString::Printf(TEXT("UObjectProxy(%s:%s)"), *Obj->GetClass()->GetName(), *Obj->GetName());
	}
	else
	{
		Desc = TEXT("UObjectProxy(<Expired/GC'd>)");
	}

	FTCHARToUTF8 Utf8(*Desc);
	lua_pushlstring(InL, Utf8.Get(), Utf8.Length());
	return 1;
}

int FLuaReflectionBridge::LuaProxyIndex(lua_State* InL)
{
	LuaReflectionInternal::FLuaUObjectProxy* Proxy =
		static_cast<LuaReflectionInternal::FLuaUObjectProxy*>(luaL_checkudata(InL, 1, ProxyMetatableName));
	const char* KeyUtf8 = luaL_checkstring(InL, 2);

	bool bShouldError = false;
	char ErrBuf[512] = {};
	int32 ReturnCount = 0;

	{
		FLuaReflectionBridge* Bridge = GetBridgeFromRegistry(InL);
		UObject* Obj = Proxy->Object.Get();
		if (!IsValid(Obj))
		{
			if (Bridge)
			{
				Bridge->EmitTrace(TEXT("[GC Safety] Blocked __index on expired/GC'd UObject!"));
			}
			LuaReflectionInternal::CopyErrorToPodBuffer(TEXT("Attempt to index a destroyed/GC'd UObject"), ErrBuf, sizeof(ErrBuf));
			bShouldError = true;
		}
		else
		{
			const FName MemberName(UTF8_TO_TCHAR(KeyUtf8));
			UClass* Class = Obj->GetClass();

			if (FProperty* Prop = Class->FindPropertyByName(MemberName))
			{
				FString DisplayValue;
				if (LuaReflectionInternal::PushPropertyToLua(InL, Prop, Obj, DisplayValue))
				{
					if (Bridge)
					{
						Bridge->EmitTrace(FString::Printf(TEXT("[Lua -> C++ __index] %s::%s (%s @ +0x%X) -> %s"),
							*Class->GetName(), *Prop->GetName(), *Prop->GetCPPType(), Prop->GetOffset_ForInternal(), *DisplayValue));
					}
					ReturnCount = 1;
				}
				else
				{
					LuaReflectionInternal::CopyErrorToPodBuffer(
						FString::Printf(TEXT("Unsupported FProperty type '%s' on '%s'"), *Prop->GetCPPType(), *Prop->GetName()),
						ErrBuf, sizeof(ErrBuf));
					bShouldError = true;
				}
			}
			else if (UFunction* Func = Class->FindFunctionByName(MemberName))
			{
				if (Bridge)
				{
					Bridge->EmitTrace(FString::Printf(TEXT("[Lua -> C++ __index] Resolve UFunction %s::%s (ParmsSize=%dB)"),
						*Class->GetName(), *Func->GetName(), Func->ParmsSize));
				}
				lua_pushlightuserdata(InL, Func);
				lua_pushlightuserdata(InL, Bridge);
				lua_pushcclosure(InL, &FLuaReflectionBridge::LuaInvokeUFunction, 2);
				ReturnCount = 1;
			}
			else
			{
				lua_pushnil(InL);
				ReturnCount = 1;
			}
		}
	}

	if (bShouldError)
	{
		return luaL_error(InL, "%s", ErrBuf);
	}
	return ReturnCount;
}

int FLuaReflectionBridge::LuaProxyNewIndex(lua_State* InL)
{
	LuaReflectionInternal::FLuaUObjectProxy* Proxy =
		static_cast<LuaReflectionInternal::FLuaUObjectProxy*>(luaL_checkudata(InL, 1, ProxyMetatableName));
	const char* KeyUtf8 = luaL_checkstring(InL, 2);

	bool bShouldError = false;
	char ErrBuf[512] = {};

	{
		FLuaReflectionBridge* Bridge = GetBridgeFromRegistry(InL);
		UObject* Obj = Proxy->Object.Get();
		if (!IsValid(Obj))
		{
			if (Bridge)
			{
				Bridge->EmitTrace(TEXT("[GC Safety] Blocked __newindex on expired/GC'd UObject!"));
			}
			LuaReflectionInternal::CopyErrorToPodBuffer(TEXT("Attempt to write property on a destroyed/GC'd UObject"), ErrBuf, sizeof(ErrBuf));
			bShouldError = true;
		}
		else
		{
			const FName MemberName(UTF8_TO_TCHAR(KeyUtf8));
			UClass* Class = Obj->GetClass();
			FProperty* Prop = Class->FindPropertyByName(MemberName);
			if (!Prop)
			{
				LuaReflectionInternal::CopyErrorToPodBuffer(
					FString::Printf(TEXT("Unknown FProperty '%s' on %s"), *MemberName.ToString(), *Class->GetName()),
					ErrBuf, sizeof(ErrBuf));
				bShouldError = true;
			}
			else
			{
				FString DisplayValue;
				FString ErrorMsg;
				if (!LuaReflectionInternal::SetPropertyFromLua(InL, 3, Prop, Obj, DisplayValue, ErrorMsg))
				{
					if (Bridge)
					{
						Bridge->EmitTrace(FString::Printf(TEXT("[Reflection Guard] %s"), *ErrorMsg));
					}
					LuaReflectionInternal::CopyErrorToPodBuffer(ErrorMsg, ErrBuf, sizeof(ErrBuf));
					bShouldError = true;
				}
				else if (Bridge)
				{
					Bridge->EmitTrace(FString::Printf(TEXT("[Lua -> C++ __newindex] %s::%s (%s @ +0x%X) = %s"),
						*Class->GetName(), *Prop->GetName(), *Prop->GetCPPType(), Prop->GetOffset_ForInternal(), *DisplayValue));
				}
			}
		}
	}

	if (bShouldError)
	{
		return luaL_error(InL, "%s", ErrBuf);
	}
	return 0;
}

int FLuaReflectionBridge::LuaInvokeUFunction(lua_State* InL)
{
	UFunction* Func = static_cast<UFunction*>(lua_touserdata(InL, lua_upvalueindex(1)));
	FLuaReflectionBridge* Bridge = static_cast<FLuaReflectionBridge*>(lua_touserdata(InL, lua_upvalueindex(2)));
	LuaReflectionInternal::FLuaUObjectProxy* Proxy =
		static_cast<LuaReflectionInternal::FLuaUObjectProxy*>(luaL_checkudata(InL, 1, ProxyMetatableName));

	bool bShouldError = false;
	char ErrBuf[512] = {};
	int32 ReturnCount = 0;

	{
		UObject* Obj = Proxy->Object.Get();
		if (!IsValid(Obj) || !IsValid(Func))
		{
			if (Bridge)
			{
				Bridge->EmitTrace(TEXT("[GC Safety] Blocked UFunction::ProcessEvent on expired/GC'd UObject!"));
			}
			LuaReflectionInternal::CopyErrorToPodBuffer(TEXT("Attempt to call UFunction on a destroyed/GC'd UObject"), ErrBuf, sizeof(ErrBuf));
			bShouldError = true;
		}
		else
		{
			TArray<uint8> Parms;
			Parms.SetNumZeroed(Func->ParmsSize);
			for (TFieldIterator<FProperty> It(Func); It && (It->PropertyFlags & CPF_Parm); ++It)
			{
				It->InitializeValue_InContainer(Parms.GetData());
			}

			FString ArgsSummary;
			int32 LuaArgIndex = 2; // Stack slot 1 is `self`
			for (TFieldIterator<FProperty> It(Func); It && (It->PropertyFlags & CPF_Parm); ++It)
			{
				FProperty* Param = *It;
				if (Param->PropertyFlags & CPF_ReturnParm)
				{
					continue;
				}

				if (LuaArgIndex > lua_gettop(InL))
				{
					const FString Err = FString::Printf(TEXT("Missing argument '%s' for %s::%s"),
						*Param->GetName(), *Obj->GetClass()->GetName(), *Func->GetName());
					if (Bridge)
					{
						Bridge->EmitTrace(FString::Printf(TEXT("[Reflection Guard] %s"), *Err));
					}
					LuaReflectionInternal::CopyErrorToPodBuffer(Err, ErrBuf, sizeof(ErrBuf));
					bShouldError = true;
					break;
				}

				FString DisplayArg;
				FString ArgErr;
				if (!LuaReflectionInternal::SetPropertyFromLua(InL, LuaArgIndex, Param, Parms.GetData(), DisplayArg, ArgErr))
				{
					if (Bridge)
					{
						Bridge->EmitTrace(FString::Printf(TEXT("[Reflection Guard] %s"), *ArgErr));
					}
					LuaReflectionInternal::CopyErrorToPodBuffer(ArgErr, ErrBuf, sizeof(ErrBuf));
					bShouldError = true;
					break;
				}

				if (!ArgsSummary.IsEmpty())
				{
					ArgsSummary += TEXT(", ");
				}
				ArgsSummary += FString::Printf(TEXT("%s=%s"), *Param->GetName(), *DisplayArg);
				++LuaArgIndex;
			}

			if (!bShouldError)
			{
				if (Bridge)
				{
					Bridge->EmitTrace(FString::Printf(TEXT("[Lua -> C++ ProcessEvent] %s::%s(%s) [ParmsSize=%dB]"),
						*Obj->GetClass()->GetName(), *Func->GetName(), *ArgsSummary, Func->ParmsSize));
				}

				Obj->ProcessEvent(Func, Parms.GetData());

				if (FProperty* ReturnProp = Func->GetReturnProperty())
				{
					FString RetDisplay;
					if (LuaReflectionInternal::PushPropertyToLua(InL, ReturnProp, Parms.GetData(), RetDisplay))
					{
						ReturnCount = 1;
					}
				}
			}

			LuaReflectionInternal::DestroyFunctionParms(Func, Parms);
		}
	}

	if (bShouldError)
	{
		return luaL_error(InL, "%s", ErrBuf);
	}
	return ReturnCount;
}
