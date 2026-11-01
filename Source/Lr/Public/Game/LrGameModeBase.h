// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LrGameModeBase.generated.h"

class ULrInteractionAnimationDA;
class ULrLeveSequenceDA;
class ULrCorpseConfigDA;
class ULrExcelConfig;
class ULrBuffDA;
class ULrGAListDA;
/**
 * 
 */
UCLASS()
class LR_API ALrGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrGAListDA> LrGAListDA;
	
	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrBuffDA> LrBuffDA;

	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrExcelConfig> LrExcelConfig;

	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrCorpseConfigDA> LrCorpseConfigDA;

	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrLeveSequenceDA> LrLeveSequenceDA;

	UPROPERTY(EditDefaultsOnly, Category = "Character Class Defaults")
	TObjectPtr<ULrInteractionAnimationDA> InteractionAnimationDA;

	
};
