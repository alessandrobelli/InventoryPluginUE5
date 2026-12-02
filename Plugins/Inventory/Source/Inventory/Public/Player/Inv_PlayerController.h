// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Items/Components/Inv_ItemComponent.h"
#include "Types/Inv_GridTypes.h"
#include "Inv_PlayerController.generated.h"

/**
 * 
 */

class ACharacter;
class UInv_InventoryComponent;
class UInv_HUDWidget;
class UInputAction;
class UInputMappingContext;
UCLASS()
class INVENTORY_API AInv_PlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AInv_PlayerController();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	virtual void ToggleInventory();

	void UpdateMovementSpeedBasedOnWeight();
	float GetWeightSpeedMultiplier() const;
	int32 GetWeightTier() const;
	FString GetWeightTierName() const;

	UFUNCTION()
	void OnInventoryItemAdded(UInv_InventoryItem* Item);
	
	UFUNCTION()
	void OnInventoryItemRemoved(UInv_InventoryItem* Item);
	
	UFUNCTION()
	void OnInventoryStackChanged(const FInv_SlotAvailabilityResult& Result);
	
protected:
	virtual void BeginPlay() override;
	virtual void SetPawn(APawn* InPawn) override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float BasePlayerWeight = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float LightWeightThreshold = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float MediumWeightThreshold = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float HeavyWeightThreshold = 75.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float LightSpeedMultiplier = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float MediumSpeedMultiplier = 0.85f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float HeavySpeedMultiplier = 0.7f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory|Weight")
	float OverburdenedSpeedMultiplier = 0.5f;

private:
	// The weight multiplier currently applied to SpeedScaledCharacter's MaxWalkSpeed.
	float AppliedSpeedMultiplier{1.f};
	TWeakObjectPtr<ACharacter> SpeedScaledCharacter;

	void PrimaryInteract();
	void CompletePickup();
	void CreateHUDWidget();
	void TraceForItem();

	TWeakObjectPtr<UInv_InventoryComponent> InventoryComponent;
	
	
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	TArray<UInputMappingContext*> DefaultIMCs;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	TObjectPtr<UInputAction> PrimaryInventoryAction;

		UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	TObjectPtr<UInputAction> ToggleInventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	TSubclassOf<UInv_HUDWidget> HUDWidgetClass;

	UPROPERTY()
	TObjectPtr<UInv_HUDWidget> HUDWidget;

	UPROPERTY()
	double TraceLength;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	TEnumAsByte<ECollisionChannel> ItemTraceChannel;

	TWeakObjectPtr<AActor> ThisActor;
	TWeakObjectPtr<AActor> LastActor;

	UPROPERTY()
	UInv_ItemComponent* PendingPickupComponent{nullptr};
	
	FTimerHandle PickupDelayTimer;
	
	bool bCanInteract{true};
};
