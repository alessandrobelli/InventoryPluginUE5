// Fill out your copyright notice in the Description page of Project Settings.


#include "Widgets/Inventory/SlottedItems/Inv_SlottedItem.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "InventoryManagement/Inv_InventoryStatics.h"
#include "Items/Fragments/Inv_ItemFragment.h"
#include "Items/Manifest/Inv_ItemManifest.h"
#include "Player/Inv_DragDropOperation.h"

FReply UInv_SlottedItem::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Left button starts drag detection; NativeOnDragDetected creates the operation.
	if (InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
	{
		return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
	}

	// Other buttons (e.g. right-click for the pop-up menu) go to the grid.
	OnSlottedItemClicked.Broadcast(GridIndex, InMouseEvent);
	return FReply::Handled();
}

void UInv_SlottedItem::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent,
                                            UDragDropOperation*& OutOperation)
{
	Super::NativeOnDragDetected(InGeometry, InMouseEvent, OutOperation);

	if (!GetInventoryItem()) return;

	UInv_DragDropOperation* Operation = Cast<UInv_DragDropOperation>(
		UWidgetBlueprintLibrary::CreateDragDropOperation(UInv_DragDropOperation::StaticClass()));
	if (!Operation) return;

	// Fill the payload before broadcasting: the grid reads it to build the drag visual.
	Operation->DraggedItemData = GetInventoryItem();
	Operation->OriginalSlotWidget = this;
	Operation->bSplitStack = InMouseEvent.IsShiftDown() && IsStackable();
	OnDragStarted.Broadcast(Operation);

	// Hide the original widget so the grid slots underneath receive the drop.
	// The grid removes it on a successful drop or shows it again otherwise.
	SetVisibility(ESlateVisibility::Hidden);

	OutOperation = Operation;
}

void UInv_SlottedItem::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UInv_InventoryStatics::ItemHovered(GetOwningPlayer(), InventoryItem.Get());
}

void UInv_SlottedItem::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	UInv_InventoryStatics::ItemUnhovered(GetOwningPlayer());
}

void UInv_SlottedItem::SetImageBrush(const FSlateBrush& Brush) const
{
	Image_Icon->SetBrush(Brush);
}

void UInv_SlottedItem::UpdateStackCount(int32 StackCount)
{
	if (StackCount > 0)
	{
		Text_StackCount->SetText(FText::AsNumber(StackCount));
		Text_StackCount->SetVisibility(ESlateVisibility::Visible);
	}else
	{
		Text_StackCount->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UInv_SlottedItem::UpdateItemName()
{
	if (Text_ItemName)
	{
		if (HasItemName())
		{
			Text_ItemName->SetText(GetItemName());
			Text_ItemName->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			Text_ItemName->SetText(FText::GetEmpty());
			Text_ItemName->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

FText UInv_SlottedItem::GetItemName() const
{
	if (!InventoryItem.IsValid())
	{
		return FText::GetEmpty();
	}
	
	const FInv_ItemManifest& Manifest = InventoryItem->GetItemManifest();
	const FInv_TextFragment* TextFragment = Manifest.GetFragmentOfType<FInv_TextFragment>();
	if (TextFragment)
	{
		return TextFragment->GetText();
	}
	
	return FText::GetEmpty();
}

bool UInv_SlottedItem::HasItemName() const
{
	if (!InventoryItem.IsValid())
	{
		return false;
	}
	
	const FInv_ItemManifest& Manifest = InventoryItem->GetItemManifest();
	const FInv_TextFragment* TextFragment = Manifest.GetFragmentOfType<FInv_TextFragment>();
	return TextFragment != nullptr && !TextFragment->GetText().IsEmpty();
}
