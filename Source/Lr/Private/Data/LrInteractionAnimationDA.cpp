// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/LrInteractionAnimationDA.h"

const FLrExecutionRoleAnimation* ULrInteractionAnimationDA::FindFLrExecutionRoleAnimation(const uint32 AttackerPawnType, const uint32 VictimPawnType) const
{
	for (const FLrExecutionRoleAnimation& LrExecutionRoleAnimation : LrAttackerConfigs)
	{
		if (LrExecutionRoleAnimation.AttackerPawnType == AttackerPawnType && LrExecutionRoleAnimation.VictimPawnType == VictimPawnType)
		{
			return &LrExecutionRoleAnimation;
		}
	}
	return nullptr;
}
