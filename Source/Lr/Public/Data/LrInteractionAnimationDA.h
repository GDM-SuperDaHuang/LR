// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LrInteractionAnimationDA.generated.h"


class UAnimMontage;

USTRUCT(BlueprintType)
struct FLrExecutionRoleAnimation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	uint16 AttackerPawnType; //攻击者生物类型
	
	UPROPERTY(EditAnywhere)
	uint16 VictimPawnType; //受击者生物类型
	
	// 攻击者动画配置
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TObjectPtr<UAnimMontage> AttackerMontage = nullptr;

	// 受击者动画配置
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TObjectPtr<UAnimMontage> VictimMontage = nullptr;

	//相对于目标敌人根节点的完整变换，在配对动画中的相对站位，位置、旋转、缩放
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	FTransform RelativeRootTransform = FTransform(
		FRotator(0.0, 180.0, 0.0),
		FVector(100.0, 0.0, 0.0),
		FVector::OneVector
	);

	// 此角色动画中的接触骨骼或 Socket
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	FName ContactSocket = NAME_None;
};

/**
 * 互动动画
 */
UCLASS()
class LR_API ULrInteractionAnimationDA : public UDataAsset
{
	GENERATED_BODY()

public:
	// 攻击者动画配置
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	TArray<FLrExecutionRoleAnimation> LrAttackerConfigs;
	const FLrExecutionRoleAnimation* FindFLrExecutionRoleAnimation(const uint32 AttackerPawnType,const uint32 VictimPawnType) const;
};
