// Fill out your copyright notice in the Description page of Project Settings.


#include "ASC/GA/MeleeGA/LrThrowGA.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimInstance.h"
#include "ASC/LrASC.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/LrGAListDA.h"
#include "Data/LrInteractionAnimationDA.h"
#include "Engine/World.h"
#include "Game/LrGameModeBase.h"
#include "Lib/LrCommonLibrary.h"
#include "Mover/LrAllModes.h"
#include "Mover/LrMoverComponent.h"
#include "Pawn/LrPawnBase.h"
#include "Tags/LrGameplayTags.h"

ULrThrowGA::ULrThrowGA()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void ULrThrowGA::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	bThrowTriggered = false;
	bVictimMoverLocked = false;
	TargetAActor = nullptr;
	AttackerMontage = nullptr;
	VictimMontage = nullptr;

	// ========== 0. 合法性校验 ==========
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	ALrPawnBase* OwnerPawn = Cast<ALrPawnBase>(ActorInfo->AvatarActor.Get());
	if (!OwnerPawn)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	ULrCombatComponentBase* Combat = OwnerPawn->FindComponentByClass<ULrCombatComponentBase>();
	if (!Combat)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// ========== 1. 找到正前方的敌人 ==========
	ConeParams.Origin = OwnerPawn->GetActorLocation();
	ConeParams.Forward = OwnerPawn->GetActorForwardVector();
	TargetAActor = Combat->GetClosestEnemyInCone(ConeParams);

	ALrPawnBase* VictimPawn = Cast<ALrPawnBase>(TargetAActor.Get());
	if (!VictimPawn || VictimPawn->IsDead())
	{
		UE_LOG(LogTemp, Warning, TEXT("ULrThrowGA: 前方没有可投掷的目标"));
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// ========== 2. 根据双方生物类型查找配对动画 ==========
	// 优先使用技能上直接配置的 DA，客户端也能读到；否则回退到 GameMode。
	ULrInteractionAnimationDA* InteractionAnimationDA = nullptr;
	if (const ALrGameModeBase* LrGameMode = ULrCommonLibrary::GetLrGameModeBase(OwnerPawn))
	{
		InteractionAnimationDA = LrGameMode->InteractionAnimationDA;
	}
	if (InteractionAnimationDA == nullptr)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}


	const FLrExecutionRoleAnimation* RoleAnimation = InteractionAnimationDA
		                                                 ? InteractionAnimationDA->FindFLrExecutionRoleAnimation(OwnerPawn->PawnType, VictimPawn->PawnType)
		                                                 : nullptr;

	if (!RoleAnimation || !RoleAnimation->AttackerMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("ULrThrowGA: 没有找到 Attacker=%d Victim=%d 的配对动画"),
		       static_cast<int32>(OwnerPawn->PawnType), static_cast<int32>(VictimPawn->PawnType));
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	AttackerMontage = RoleAnimation->AttackerMontage;
	VictimMontage = RoleAnimation->VictimMontage;

	// ========== 3. 设置 Motion Warping ==========
	// RelativeRootTransform 是“攻击者相对于受害者根节点”的变换。
	// 因此把受害者当前位置当作锚点，反推出攻击者应该站的位置。
	// 注意 UE 的 FTransform 乘法顺序：Relative * Victim 表示先应用 Relative 再应用 Victim。
	const FTransform AttackerDesiredTransform = RoleAnimation->RelativeRootTransform * VictimPawn->GetActorTransform();

	FRotator DesiredRotation = AttackerDesiredTransform.Rotator();
	// 只保留水平转身，避免角色倾斜
	DesiredRotation.Pitch = 0.f;
	DesiredRotation.Roll = 0.f;

	if (OwnerPawn->LrMotionWarpingComponent)
	{
		OwnerPawn->LrMotionWarpingComponent->AddOrUpdateWarpTargetFromLocationAndRotation(
			WarpTargetName,
			AttackerDesiredTransform.GetLocation(),
			DesiredRotation
		);
	}

	// 蒙太奇播放期间让 Mover 锁定到配对站位的朝向
	if (OwnerPawn->LrMoverComponent)
	{
		OwnerPawn->LrMoverComponent->AttackWarpRotation = DesiredRotation;
		OwnerPawn->LrMoverComponent->bIsInAttackWarp = true;
	}

	// ========== 4. 锁住受害者，避免 AI 在配对动画期间走开 ==========
	// 移动模式由 Server 权威控制，客户端不要改模拟代理的 Mover。
	if (OwnerPawn->HasAuthority() && VictimPawn->LrMoverComponent)
	{
		VictimPawn->LrMoverComponent->QueueNextMode(LrAllModes::Empty);
		bVictimMoverLocked = true;
	}

	// ========== 5. 播放受害者的配对蒙太奇 ==========
	if (VictimMontage && VictimPawn->LrSkeletalMeshComponent)
	{
		if (UAnimInstance* VictimAnimInstance = VictimPawn->LrSkeletalMeshComponent->GetAnimInstance())
		{
			VictimAnimInstance->Montage_Play(VictimMontage, 1.f);
		}
	}

	// ========== 6. 播放攻击者蒙太奇 ==========
	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		AttackerMontage,
		1.f,
		NAME_None,
		true // 允许 BlendOut，避免结束技能时动画被硬切
	);

	if (!MontageTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageFinished);
	MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageFinished);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageCancelled);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageCancelled);
	MontageTask->ReadyForActivation();

	// ========== 7. 等待蒙太奇上的“投掷/伤害”事件 ==========
	FLrGAConfig LrDAConfig;
	const FGameplayTagContainer& AssetTags = GetAssetTags();
	if (AssetTags.Num() > 0)
	{
		LrDAConfig = ULrCommonLibrary::FindGAConfig(OwnerPawn, AssetTags.First());
	}

	if (LrDAConfig.MontageEvent.IsValid())
	{
		UAbilityTask_WaitGameplayEvent* EventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
			this,
			LrDAConfig.MontageEvent
		);

		EventTask->EventReceived.AddDynamic(this, &ULrThrowGA::OnAttackEvent);
		EventTask->ReadyForActivation();
	}
	else
	{
		// 没有配置事件时，在蒙太奇结束时兜底结算
		UE_LOG(LogTemp, Warning, TEXT("ULrThrowGA: MontageEvent 未配置，将在蒙太奇结束时结算"));
	}
}

void ULrThrowGA::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// 恢复攻击者的转身控制
	if (ALrPawnBase* OwnerPawn = Cast<ALrPawnBase>(GetAvatarActorFromActorInfo()))
	{
		if (OwnerPawn->LrMoverComponent)
		{
			OwnerPawn->LrMoverComponent->bIsInAttackWarp = false;
			OwnerPawn->LrMoverComponent->AttackWarpRotation = FRotator::ZeroRotator;
		}
	}

	ReleaseVictim();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void ULrThrowGA::OnMontageFinished()
{
	if (!IsActive())
	{
		return;
	}

	// 没有收到蒙太奇事件时，蒙太奇结束就是投掷时刻
	if (!bThrowTriggered)
	{
		ThrowTarget();
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void ULrThrowGA::OnMontageCancelled()
{
	if (!IsActive())
	{
		return;
	}

	// 被打断时不结算伤害；EndAbility 里会恢复受害者的移动和动画
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void ULrThrowGA::OnAttackEvent(FGameplayEventData Payload)
{
	// 只在 Server 结算
	if (!GetAvatarActorFromActorInfo() || !GetAvatarActorFromActorInfo()->HasAuthority())
	{
		return;
	}

	if (bThrowTriggered)
	{
		return;
	}

	ALrPawnBase* OwnerPawn = Cast<ALrPawnBase>(GetAvatarActorFromActorInfo());
	if (!OwnerPawn) return;

	// ========== 1. 播放武器轨迹 Niagara ==========
	SpawnWeaponTrailFX(OwnerPawn);

	ThrowTarget();
}

void ULrThrowGA::ThrowTarget()
{
	bThrowTriggered = true;

	ALrPawnBase* OwnerPawn = Cast<ALrPawnBase>(GetAvatarActorFromActorInfo());
	if (!OwnerPawn)
	{
		return;
	}

	ALrPawnBase* VictimPawn = Cast<ALrPawnBase>(TargetAActor.Get());
	if (!VictimPawn)
	{
		return;
	}

	if (VictimPawn->IsDead() && !bThrowDeadTarget)
	{
		return;
	}

	// ========== 1. 造成伤害（只在 Server 结算） ==========
	if (OwnerPawn->HasAuthority())
	{
		if (ULrASC* OwnerASC = Cast<ULrASC>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OwnerPawn)))
		{
			// 没有在蓝图里配置伤害时使用原近战技能的默认值
			FDamageEffectParams FinalDamageParams = DamageEffectParams;
			if (FinalDamageParams.DamageValue <= 0.f)
			{
				FinalDamageParams.DamageValue = 5.f;
			}
			OwnerASC->ApplyDamageToTarget(OwnerPawn, VictimPawn, FinalDamageParams);
		}
	}

	// ========== 2. 停止受害者的配对动画 ==========
	if (VictimMontage && VictimPawn->LrSkeletalMeshComponent)
	{
		if (UAnimInstance* VictimAnimInstance = VictimPawn->LrSkeletalMeshComponent->GetAnimInstance())
		{
			VictimAnimInstance->Montage_Stop(0.1f, VictimMontage);
		}
	}

	// ========== 3. 把受害者扔出去（Server 权威；位移会复制到客户端） ==========
	if (OwnerPawn->HasAuthority())
	{
		if (ULrMoverComponent* VictimMover = VictimPawn->LrMoverComponent)
		{
			bVictimMoverLocked = false;

			FVector ThrowDirection = VictimPawn->GetActorLocation() - OwnerPawn->GetActorLocation();
			ThrowDirection.Z = 0.f;
			ThrowDirection = ThrowDirection.GetSafeNormal();
			if (ThrowDirection.IsNearlyZero())
			{
				ThrowDirection = OwnerPawn->GetActorForwardVector();
			}

			// 蓝图/GE 里配置了击退向量时优先使用，否则用技能默认值
			const FVector Impulse = !DamageEffectParams.RepelVector.IsNearlyZero()
				                        ? DamageEffectParams.RepelVector
				                        : ThrowDirection * ThrowImpulse.X + FVector(0.f, 0.f, ThrowImpulse.Z);

			// Launch 内部会切到 Knock 模式，这里不要再排 Air，避免模式队列里多一次无效切换
			VictimMover->Launch(Impulse, ThrowDuration);
		}
	}
}

void ULrThrowGA::ReleaseVictim()
{
	ALrPawnBase* VictimPawn = Cast<ALrPawnBase>(TargetAActor.Get());
	if (!VictimPawn)
	{
		return;
	}

	// 被打断/取消时恢复正常移动模式
	if (bVictimMoverLocked && !bThrowTriggered && VictimPawn->LrMoverComponent)
	{
		VictimPawn->LrMoverComponent->QueueNextMode(LrAllModes::Air);
	}
	bVictimMoverLocked = false;

	// 被打断时停掉受害者仍在播放的配对动画
	if (VictimMontage && VictimPawn->LrSkeletalMeshComponent)
	{
		if (UAnimInstance* VictimAnimInstance = VictimPawn->LrSkeletalMeshComponent->GetAnimInstance())
		{
			if (VictimAnimInstance->Montage_IsPlaying(VictimMontage))
			{
				VictimAnimInstance->Montage_Stop(0.2f, VictimMontage);
			}
		}
	}
}

void ULrThrowGA::SpawnWeaponTrailFX(ALrPawnBase* OwnerPawn)
{
}

void ULrThrowGA::PerformMeleeTrace(ALrPawnBase* OwnerPawn, TArray<FHitResult>& Array)
{
}

void ULrThrowGA::OnAttackEventReceived(const FGameplayEventData* GameplayEventData) const
{
}
