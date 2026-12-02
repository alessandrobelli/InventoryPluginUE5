// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/DragDropOperation.h"
#include "Inv_DragDropOperation.generated.h"

class UInv_InventoryGrid;
class UInv_InventoryItem;
class UInv_SlottedItem;

/**
 * Drag-drop payload used when dragging a slotted item around the inventory grid.
 */
UCLASS()
class INVENTORY_API UInv_DragDropOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DragDrop Payload")
	TObjectPtr<UInv_InventoryItem> DraggedItemData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DragDrop Payload")
	TObjectPtr<UInv_SlottedItem> OriginalSlotWidget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DragDrop Payload")
	TWeakObjectPtr<UInv_InventoryGrid> OwningGrid;

	// Shift+drag on a stack: the drop asks how many to split off instead of moving the whole stack.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DragDrop Payload")
	bool bSplitStack{false};

protected:
	virtual void DragCancelled_Implementation(const FPointerEvent& PointerEvent) override;
};
