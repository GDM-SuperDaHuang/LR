// Fill out your copyright notice in the Description page of Project Settings.


#include "Mover/Blink/LrBlinkMovementMode.h"

#include "Lr/Lr.h"
#include "MoveLibrary/FloorQueryUtils.h"
#include "MoveLibrary/MovementUtils.h"
#include "Mover/LrMoverComponent.h"
#include "Mover/LrAllModes.h"

void ULrBlinkMovementMode::Activate(const FMoverEventContext& Context, FName PrevModeName, const FMoverSimContext& SimContext, const FMoverTickStartData& StartState, FMoverSyncState* OutSyncState, FMoverAuxStateContext* OutAuxState)
{
	Super::Activate(Context, PrevModeName, SimContext, StartState, OutSyncState, OutAuxState);
	ElapsedTime = 0.f;

	ULrMoverComponent* Mover = Cast<ULrMoverComponent>(GetMoverComponent());

	if (!Mover) return;
	//移除飞行
	// Mover->bFly = false;
	Mover->Behavior&= ~LrBehavior::Fly;
	const FMoverSyncState& SyncState = Mover->GetSyncState();
	const FMoverDefaultSyncState* DefaultSync = SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();

	if (!DefaultSync) return;

	// 沿角色当前朝向闪烁（角色在 Walk 模式下已自动旋转指向移动方向）
	BlinkDirection = DefaultSync->GetOrientation_WorldSpace()
								.Vector()
								.GetSafeNormal2D();
	BlinkDirection.Z = 0.f;
	BlinkDirection.Normalize();
}

void ULrBlinkMovementMode::GenerateMove_Implementation(const FMoverSimContext& SimContext, const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, FProposedMove& OutProposedMove) const
{
	Super::GenerateMove_Implementation(SimContext, StartState, TimeStep, OutProposedMove);
	float BlinkSpeed = BlinkDistance / BlinkDuration;

	FVector Velocity = BlinkDirection * BlinkSpeed;

	// 保留重力
	if (!bIgnoreGravity)
	{
		const FMoverDefaultSyncState* SyncState = StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();

		if (SyncState)
		{
			Velocity.Z = SyncState->GetVelocity_WorldSpace().Z;
		}
	}

	OutProposedMove.LinearVelocity = Velocity;

	OutProposedMove.DirectionIntent = BlinkDirection;
}

void ULrBlinkMovementMode::SimulationTick_Implementation(const FSimulationTickParams& Params, FMoverTickEndData& OutputState)
{
	FMoverDefaultSyncState& OutputSyncState = OutputState.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
	const FMoverDefaultSyncState* StartSync = Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
	check(StartSync);
	float DeltaTime = Params.TimeStep.StepMs * 0.001f;
	ElapsedTime += DeltaTime;

	FQuat Rotation = StartSync->GetOrientation_WorldSpace().Quaternion();

	FVector Delta = Params.ProposedMove.LinearVelocity * DeltaTime;

	FHitResult Hit;

	const FMovingComponentSet MovingComps = UMovementUtils::GetMovingComponentSet(Params.SimContext);
	USceneComponent* UpdatedComp = MovingComps.UpdatedComponent.Get();
	if (!UpdatedComp)
	{
		return;
	}

	UpdatedComp->MoveComponent(
		Delta,
		Rotation,
		true,
		&Hit);

	// 撞墙结束
	if (Hit.IsValidBlockingHit())
	{
		ElapsedTime = BlinkDuration;
	}

	// 闪现结束
	if (ElapsedTime >= BlinkDuration)
	{
		FFloorCheckResult FloorResult;
		FFloorCheckSettings FloorSettings;
		FloorSettings.FloorSweepDistance = 50.f;
		FloorSettings.MaxWalkSlopeCosine = 0.f;
		FloorSettings.bUseFlatBaseForFloorChecks = true;

		UFloorQueryUtils::FindFloor(
			MovingComps,
			FloorSettings,
			UpdatedComp->GetComponentLocation(), FloorResult);

		if (FloorResult.bWalkableFloor)
		{
			OutputState.MovementEndState.NextModeName = LrAllModes::Walk;
		}
		else
		{
			OutputState.MovementEndState.NextModeName = LrAllModes::Air;
		}
	}

	OutputSyncState.SetTransforms_WorldSpace(
		UpdatedComp->GetComponentLocation(),
		Rotation.Rotator(),
		Params.ProposedMove.LinearVelocity,
		FVector::ZeroVector);
}
