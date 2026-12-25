// Copyright Epic Games, Inc. All Rights Reserved.

#include "GASBlaster/GASBlasterGameplayEffects.h"
#include "GASBlaster/GASBlasterAttributeSet.h"
#include "GASBlaster/GASBlasterGameplayTags.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

namespace
{
	void AddScalableModifier(
		UGameplayEffect* Effect,
		const FGameplayAttribute& Attribute,
		EGameplayModOp::Type Op,
		float Value)
	{
		FGameplayModifierInfo ModInfo;
		ModInfo.Attribute = Attribute;
		ModInfo.ModifierOp = Op;
		ModInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
		Effect->Modifiers.Add(ModInfo);
	}

	void AddSetByCallerModifier(
		UGameplayEffect* Effect,
		const FGameplayAttribute& Attribute,
		EGameplayModOp::Type Op,
		const FGameplayTag& DataTag)
	{
		FGameplayModifierInfo ModInfo;
		ModInfo.Attribute = Attribute;
		ModInfo.ModifierOp = Op;
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;
		ModInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
		Effect->Modifiers.Add(ModInfo);
	}

	void GrantTargetTag(UGameplayEffect* Effect, UTargetTagsGameplayEffectComponent* TagComp, const FGameplayTag& Tag)
	{
		if (!Effect || !TagComp || !Tag.IsValid())
		{
			return;
		}
		FInheritedTagContainer TagContainer;
		TagContainer.Added.AddTag(Tag);
		TagComp->SetAndApplyTargetTagChanges(TagContainer);
	}
}

UGE_BlasterInitAttributes::UGE_BlasterInitAttributes()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	AddScalableModifier(this, UGASBlasterAttributeSet::GetMaxHealthAttribute(), EGameplayModOp::Override, 100.0f);
	AddScalableModifier(this, UGASBlasterAttributeSet::GetHealthAttribute(), EGameplayModOp::Override, 100.0f);
	AddScalableModifier(this, UGASBlasterAttributeSet::GetMaxShieldAttribute(), EGameplayModOp::Override, 100.0f);
	AddScalableModifier(this, UGASBlasterAttributeSet::GetShieldAttribute(), EGameplayModOp::Override, 0.0f);
	AddScalableModifier(this, UGASBlasterAttributeSet::GetMoveSpeedAttribute(), EGameplayModOp::Override, 600.0f);
	AddScalableModifier(this, UGASBlasterAttributeSet::GetJumpZVelocityAttribute(), EGameplayModOp::Override, 600.0f);
}

UGE_BlasterDamage::UGE_BlasterDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	AddSetByCallerModifier(this, UGASBlasterAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, GASBlasterTags::Data_Damage.GetTag());
}

UGE_BlasterHeal::UGE_BlasterHeal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	AddSetByCallerModifier(this, UGASBlasterAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, GASBlasterTags::Data_Heal.GetTag());
}

UGE_BlasterShield::UGE_BlasterShield()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	AddSetByCallerModifier(this, UGASBlasterAttributeSet::GetShieldAttribute(), EGameplayModOp::Additive, GASBlasterTags::Data_Shield.GetTag());
}

UGE_BlasterSpeedBuff::UGE_BlasterSpeedBuff()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(8.0f));
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;
	StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;

	AddScalableModifier(this, UGASBlasterAttributeSet::GetMoveSpeedAttribute(), EGameplayModOp::Additive, 280.0f);

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("SpeedBuffTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Buff_Speed.GetTag());
}

UGE_BlasterJumpBuff::UGE_BlasterJumpBuff()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(8.0f));
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;
	StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;

	AddScalableModifier(this, UGASBlasterAttributeSet::GetJumpZVelocityAttribute(), EGameplayModOp::Additive, 320.0f);

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("JumpBuffTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Buff_Jump.GetTag());
}

UGE_BlasterAimSlow::UGE_BlasterAimSlow()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;

	AddScalableModifier(this, UGASBlasterAttributeSet::GetMoveSpeedAttribute(), EGameplayModOp::MultiplyAdditive, 0.6f);

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("AimSlowTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Combat_Aiming.GetTag());
}

UGE_BlasterReloading::UGE_BlasterReloading()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("ReloadingTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Combat_Reloading.GetTag());
}

UGE_BlasterGrenadeCooldown::UGE_BlasterGrenadeCooldown()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(5.0f));

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("GrenadeCooldownTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::Cooldown_Combat_Grenade.GetTag());
}

UGE_BlasterEliminated::UGE_BlasterEliminated()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("EliminatedTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Dead.GetTag());
}

UGE_BlasterDisabled::UGE_BlasterDisabled()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;

	UTargetTagsGameplayEffectComponent* TargetTags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("DisabledTargetTags"));
	GEComponents.Add(TargetTags);
	GrantTargetTag(this, TargetTags, GASBlasterTags::State_Disabled.GetTag());
}
