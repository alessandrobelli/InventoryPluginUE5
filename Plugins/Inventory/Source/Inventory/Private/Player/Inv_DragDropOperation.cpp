// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/Inv_DragDropOperation.h"

#include "Widgets/Inventory/SlottedItems/Inv_SlottedItem.h"
#include "Widgets/Inventory/Spatial/Inv_InventoryGrid.h"

void UInv_DragDropOperation::DragCancelled_Implementation(const FPointerEvent& PointerEvent)
{
	Super::DragCancelled_Implementation(PointerEvent);

	// A split released outside the grid is cancelled instead of dropping the whole stack.
	if (bSplitStack && OriginalSlotWidget)
	{
		OriginalSlotWidget->SetVisibility(ESlateVisibility::Visible);
		return;
	}

	// The drop was not handled by any widget: let the grid drop the item to the world.
	if (UInv_InventoryGrid* OwningGridPtr = OwningGrid.Get())
	{
		OwningGridPtr->HandleDragCancelled(this);
	}
	// Safety fallback in case the grid was destroyed during the drag.
	else if (OriginalSlotWidget)
	{
		OriginalSlotWidget->SetVisibility(ESlateVisibility::Visible);
	}
}
