// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ASC/GA/LrGABase.h"
#include "ASC/GE/LrGEContext.h"
#include "Component/Combat/LrCombatComponentBase.h"
#include "LrThrowGA.generated.h"

class ALrPawnBase;
class UAnimMontage;
class ULrInteractionAnimationDA;
/**
 * 投掷/处决：抓住前方敌人播放双人配对动画，然后在结算帧把敌人扔出去并造成伤害。
 */
UCLASS()
class LR_API ULrThrowGA : public ULrGABase
{
	GENERATED_BODY()
public:
	ULrThrowGA();

	UPROPERTY(BlueprintReadWrite, meta=(ExposeOnSpawn = true))
	FDamageEffectParams DamageEffectParams;
	
	UPROPERTY(EditDefaultsOnly)
	FLrCombatQueryParams ConeParams;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	

	UFUNCTION()
	void OnMontageFinished();

	/** 蒙太奇被打断：不结算伤害，直接结束技能 */
	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnAttackEvent(FGameplayEventData Payload);
	
	void SpawnWeaponTrailFX(ALrPawnBase* OwnerPawn);
	void PerformMeleeTrace(ALrPawnBase* OwnerPawn, TArray<FHitResult>& Array);

	void OnAttackEventReceived(const FGameplayEventData* GameplayEventData) const;

protected:
	/** 与配对动画中 MotionWarping 轨道同名的扭曲目标名 */
	UPROPERTY(EditDefaultsOnly, Category="Throw")
	FName WarpTargetName = FName("FacingTarget");

	/** 投掷冲量：X 为水平方向速度，Z 为向上的速度 */
	UPROPERTY(EditDefaultsOnly, Category="Throw")
	FVector ThrowImpulse = FVector(900.f, 0.f, 350.f);

	/** 投掷冲量持续时间 */
	UPROPERTY(EditDefaultsOnly, Category="Throw")
	float ThrowDuration = 0.6f;

	/** 结算时如果目标已死亡，是否仍然把它扔出去 */
	UPROPERTY(EditDefaultsOnly, Category="Throw")
	bool bThrowDeadTarget = false;

	// /**
	//  * 配对动画数据源。
	//  * 留空时从 GameMode 的 InteractionAnimationDA 读取；
	//  * 有联机需求时建议直接在这里配置，因为客户端拿不到 GameMode。
	//  */
	// UPROPERTY(EditDefaultsOnly, Category="Throw")
	// TObjectPtr<ULrInteractionAnimationDA> InteractionAnimationDAOverride = nullptr;

private:
	/** 当前被抓住的目标（可能中途死亡被销毁） */
	UPROPERTY()
	TWeakObjectPtr<AActor> TargetAActor;

	/** 本次配对的蒙太奇，用于结束/打断时清理 */
	UPROPERTY()
	TObjectPtr<UAnimMontage> AttackerMontage;

	UPROPERTY()
	TObjectPtr<UAnimMontage> VictimMontage;

	/** 是否已经把受害者切换到空移动模式（结束时要恢复） */
	bool bVictimMoverLocked = false;

	/** 伤害/投掷是否已经结算，避免事件和蒙太奇结束重复触发 */
	bool bThrowTriggered = false;

	/** 把目标扔出去并扣除伤害 */
	void ThrowTarget();

	/** 让受害者的 MotionWarping 与蒙太奇在结束时恢复 */
	void ReleaseVictim();
};
