// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GASBlasterAttributeSet.generated.h"

#define GASBLASTER_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

UCLASS()
class STUDYDEMO_API UGASBlasterAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UGASBlasterAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "GASBlaster|Attributes")
	FGameplayAttributeData Health;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "GASBlaster|Attributes")
	FGameplayAttributeData MaxHealth;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Shield, Category = "GASBlaster|Attributes")
	FGameplayAttributeData Shield;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, Shield)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxShield, Category = "GASBlaster|Attributes")
	FGameplayAttributeData MaxShield;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, MaxShield)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MoveSpeed, Category = "GASBlaster|Attributes")
	FGameplayAttributeData MoveSpeed;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, MoveSpeed)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_JumpZVelocity, Category = "GASBlaster|Attributes")
	FGameplayAttributeData JumpZVelocity;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, JumpZVelocity)

	// Server-side meta attribute (never replicated)
	UPROPERTY(BlueprintReadOnly, Category = "GASBlaster|Attributes")
	FGameplayAttributeData IncomingDamage;
	GASBLASTER_ATTRIBUTE_ACCESSORS(UGASBlasterAttributeSet, IncomingDamage)

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);

	UFUNCTION()
	void OnRep_Shield(const FGameplayAttributeData& OldShield);

	UFUNCTION()
	void OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield);

	UFUNCTION()
	void OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed);

	UFUNCTION()
	void OnRep_JumpZVelocity(const FGameplayAttributeData& OldJumpZVelocity);
};
