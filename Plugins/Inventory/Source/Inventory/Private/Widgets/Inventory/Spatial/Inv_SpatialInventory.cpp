// Fill out your copyright notice in the Description page of Project Settings.


#include "Widgets/Inventory/Spatial/Inv_SpatialInventory.h"

#include "Inventory.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "InventoryManagement/Inv_InventoryStatics.h"
#include "InventoryManagement/Components/Inv_InventoryComponent.h"
#include "Items/Inv_InventoryItem.h"
#include "Player/Inv_PlayerController.h"
#include "Widgets/Inventory/GridSlots/Inv_EquippedGridSlot.h"
#include "Widgets/Inventory/HoverItem/Inv_HoverItem.h"
#include "Widgets/Inventory/SlottedItems/Inv_EquippedSlottedItem.h"
#include "Widgets/Inventory/Spatial/Inv_InventoryGrid.h"
#include "Widgets/ItemDescription/Inv_ItemDescription.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UInv_SpatialInventory::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	

	// A widget with Grid_Unified shows every category in one grid; otherwise one grid per category with tab buttons.
	if (IsValid(Grid_Unified))
	{
		Grid_Unified->SetOwningCanvas(CanvasPanel);
		ActiveGrid = Grid_Unified;
		
		if (IsValid(Switcher)) Switcher->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		if (IsValid(Button_Equippables)) Button_Equippables->OnClicked.AddDynamic(this, &ThisClass::ShowEquippables);
		if (IsValid(Button_Consumables)) Button_Consumables->OnClicked.AddDynamic(this, &ThisClass::ShowConsumables);
		if (IsValid(Button_Craftables)) Button_Craftables->OnClicked.AddDynamic(this, &ThisClass::ShowCraftables);

		for (UInv_InventoryGrid* Grid : {Grid_Equippables.Get(), Grid_Consumables.Get(), Grid_Craftables.Get()})
		{
			if (IsValid(Grid)) Grid->SetOwningCanvas(CanvasPanel);
		}
		ShowEquippables();
	}

	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (UInv_EquippedGridSlot* EquippedGridSlot = Cast<UInv_EquippedGridSlot>(Widget); IsValid(EquippedGridSlot))
		{
			EquippedGridSlots.Add(EquippedGridSlot);
			EquippedGridSlot->EquippedGridSlotClicked.AddDynamic(this, &ThisClass::EquippedGridSlotClicked);
		}
	});
	
	UpdateWeightDisplay();
}

void UInv_SpatialInventory::NativeConstruct()
{
	Super::NativeConstruct();
	
	// Bind to inventory component delegates
	UInv_InventoryComponent* InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	if (IsValid(InventoryComponent))
	{
		InventoryComponent->OnItemAdded.AddDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemRemoved.AddDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemEquipped.AddDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemUnequipped.AddDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnStackChange.AddDynamic(this, &ThisClass::OnInventoryStackChanged);
	}
}

void UInv_SpatialInventory::NativeDestruct()
{
	// Unbind from inventory component delegates
	UInv_InventoryComponent* InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	if (IsValid(InventoryComponent))
	{
		InventoryComponent->OnItemAdded.RemoveDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemRemoved.RemoveDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemEquipped.RemoveDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnItemUnequipped.RemoveDynamic(this, &ThisClass::OnInventoryItemChanged);
		InventoryComponent->OnStackChange.RemoveDynamic(this, &ThisClass::OnInventoryStackChanged);
	}
	
	Super::NativeDestruct();
}

void UInv_SpatialInventory::UpdateWeightDisplay()
{
	if (!IsValid(Text_TotalWeight)) return;

	const UInv_InventoryComponent* InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	if (!IsValid(InventoryComponent)) return;

	const int32 TotalWeight = InventoryComponent->GetInventoryWeight();
	FString WeightText = FString::Printf(TEXT("Weight: %d"), TotalWeight);
	if (const AInv_PlayerController* InvPlayerController = Cast<AInv_PlayerController>(GetOwningPlayer()))
	{
		WeightText = FString::Printf(TEXT("Weight: %d (%s)"), TotalWeight, *InvPlayerController->GetWeightTierName());
	}
	Text_TotalWeight->SetText(FText::FromString(WeightText));
}

void UInv_SpatialInventory::OnInventoryItemChanged(UInv_InventoryItem* Item)
{
	UpdateWeightDisplay();
}

void UInv_SpatialInventory::OnInventoryStackChanged(const FInv_SlotAvailabilityResult& Result)
{
	UpdateWeightDisplay();
}

void UInv_SpatialInventory::EquippedGridSlotClicked(UInv_EquippedGridSlot* GridSlot,
                                                    const FGameplayTag& EquipmentTypeTag)
{
	// Check if we can equip the hover item
	if (!CanEquipHoverItem(GridSlot, EquipmentTypeTag)) return;

	UInv_HoverItem* HoverItem = GetHoverItem();
	// Create an Equipped Slotted item and add it to the equipped grid slot ( call EquippedGridslot on item equipped )
	const float TileSize = UInv_InventoryStatics::GetInventoryWidget(GetOwningPlayer())->GetTileSize();
	UInv_EquippedSlottedItem* EquippedSlottedItem =
		GridSlot->OnItemEquipped(HoverItem->GetInventoryItem(), EquipmentTypeTag, TileSize);

	EquippedSlottedItem->OnEquippedSlottedItemClicked.AddDynamic(this, &ThisClass::EquippedSlottedItemClicked);

	// Inform the server that we've equipped an item (potentially unequipping an item as well)
	UInv_InventoryComponent* InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	check(IsValid(InventoryComponent));

	InventoryComponent->Server_EquipSlotClicked(HoverItem->GetInventoryItem(), nullptr);

	// Clear the Hover Item
	if (ActiveGrid.IsValid())
	{
		ActiveGrid->ClearHoverItem();
	}
}

void UInv_SpatialInventory::EquippedSlottedItemClicked(UInv_EquippedSlottedItem* EquippedSlottedItem)
{
	// remove item description if there's one
	UInv_InventoryStatics::ItemUnhovered(GetOwningPlayer());

	if (IsValid(GetHoverItem()) && GetHoverItem()->IsStackable()) return;

	// Get item to equip
	UInv_InventoryItem* ItemToEquip = IsValid(GetHoverItem()) ? GetHoverItem()->GetInventoryItem() : nullptr;

	// get item to unequip
	UInv_InventoryItem* ItemToUnequip = EquippedSlottedItem->GetInventoryItem();

	// get the equipped grid slot holding this item
	UInv_EquippedGridSlot* EquippedGridSlot = FindSlotWithEquippedItem(ItemToUnequip);

	// clear the slot of this item (set its inventory item to nullptr)
	ClearSlotOfItem(EquippedGridSlot);

	// Assign previously equipped item to the hover item
	if (ActiveGrid.IsValid())
	{
		ActiveGrid->AssignHoverItem(ItemToUnequip);
	}

	// Remove of the equipped slotted item from the equipped grid slot
	RemoveEquippedSlottedItem(EquippedSlottedItem);

	// Make a new equipped slotted item ( for the item we held in hoveritem)
	MakeEquippedSlottedItem(EquippedSlottedItem, EquippedGridSlot, ItemToEquip);

	// Broadcast delegates for OnItemEquipped/OnItemUnequipped (from IC)
	BroadcastSlotClickedDelegates(ItemToEquip, ItemToUnequip);
}

FReply UInv_SpatialInventory::NativeOnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (ActiveGrid.IsValid()) ActiveGrid->DropItem();
	return FReply::Handled();
}

void UInv_SpatialInventory::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!IsValid(ItemDescription)) return;
	SetItemDescriptionSizeAndPosition(ItemDescription, CanvasPanel);
	SetEquippedItemDescriptionSizeAndPosition(ItemDescription, EquippedItemDescription, CanvasPanel);
}

void UInv_SpatialInventory::SetItemDescriptionSizeAndPosition(UInv_ItemDescription* Description,
                                                              UCanvasPanel* Canvas) const
{
	UCanvasPanelSlot* ItemDescriptionCPS = UWidgetLayoutLibrary::SlotAsCanvasSlot(Description);
	if (!IsValid(ItemDescriptionCPS)) return;

	const FVector2D ItemDescriptionSize = Description->GetBoxSize();
	ItemDescriptionCPS->SetSize(ItemDescriptionSize);

	FVector2D ClampedPosition = UInv_WidgetUtils::GetClampedWidgetPosition(
		UInv_WidgetUtils::GetWidgetSize(Canvas), ItemDescriptionSize,
		UWidgetLayoutLibrary::GetMousePositionOnViewport(GetOwningPlayer()));

	ItemDescriptionCPS->SetPosition(ClampedPosition);
}

void UInv_SpatialInventory::SetEquippedItemDescriptionSizeAndPosition(UInv_ItemDescription* Description,
                                                                      UInv_ItemDescription* EquippedDescription,
                                                                      UCanvasPanel* Canvas) const
{
	UCanvasPanelSlot* ItemDescriptionCPS = UWidgetLayoutLibrary::SlotAsCanvasSlot(Description);
	UCanvasPanelSlot* EquippedItemDescriptionCPS = UWidgetLayoutLibrary::SlotAsCanvasSlot(EquippedDescription);
	if (!IsValid(ItemDescriptionCPS) || !IsValid(EquippedItemDescriptionCPS)) return;

	const FVector2D ItemDescriptionSize = Description->GetBoxSize();
	const FVector2D EquippedItemDescriptionSize = EquippedDescription->GetBoxSize();

	FVector2D MousePosition = UWidgetLayoutLibrary::GetMousePositionOnViewport(GetOwningPlayer());
	
	FVector2D ClampedPosition = UInv_WidgetUtils::GetClampedWidgetPosition(
		UInv_WidgetUtils::GetWidgetSize(Canvas), ItemDescriptionSize, MousePosition);
	ClampedPosition.X -= EquippedItemDescriptionSize.X;

	EquippedItemDescriptionCPS->SetSize(EquippedItemDescriptionSize);
	EquippedItemDescriptionCPS->SetPosition(ClampedPosition);
}

bool UInv_SpatialInventory::CanEquipHoverItem(UInv_EquippedGridSlot* EquippedGridSlot,
                                              const FGameplayTag& EquipmentTypeTag) const
{
	if (!IsValid(EquippedGridSlot) || EquippedGridSlot->GetInventoryItem().IsValid()) return false;
	const UInv_HoverItem* HoverItem = GetHoverItem();
	if (!IsValid(HoverItem)) return false;

	const UInv_InventoryItem* HeldItem = HoverItem->GetInventoryItem();

	return HasHoverItem() && IsValid(HeldItem) && !HoverItem->IsStackable() && HeldItem->GetItemManifest().
		GetItemCategory() == EInv_ItemCategory::Equippable && HeldItem->GetItemManifest().GetItemType().MatchesTag(
			EquipmentTypeTag);
}

UInv_EquippedGridSlot* UInv_SpatialInventory::FindSlotWithEquippedItem(UInv_InventoryItem* EquippedItem) const
{
	auto* FoundEquippedSlot = EquippedGridSlots.FindByPredicate([EquippedItem](const UInv_EquippedGridSlot* GridSlot)
	{
		return GridSlot->GetInventoryItem() == EquippedItem;
	});

	return FoundEquippedSlot ? *FoundEquippedSlot : nullptr;
}

void UInv_SpatialInventory::ClearSlotOfItem(UInv_EquippedGridSlot* EquippedGridSlot)
{
	if (IsValid(EquippedGridSlot))
	{
		EquippedGridSlot->SetEquippedSlottedItem(nullptr);
		EquippedGridSlot->SetInventoryItem(nullptr);
	}
}

void UInv_SpatialInventory::RemoveEquippedSlottedItem(UInv_EquippedSlottedItem* EquippedSlottedItem)
{
	if (!IsValid(EquippedSlottedItem)) return;

	if (EquippedSlottedItem->OnEquippedSlottedItemClicked.IsAlreadyBound(this, &ThisClass::EquippedSlottedItemClicked))
	{
		EquippedSlottedItem->OnEquippedSlottedItemClicked.RemoveDynamic(this, &ThisClass::EquippedSlottedItemClicked);
	}
	EquippedSlottedItem->RemoveFromParent();
}

void UInv_SpatialInventory::MakeEquippedSlottedItem(UInv_EquippedSlottedItem* EquippedSlottedItem,
                                                    UInv_EquippedGridSlot* EquippedGridSlot,
                                                    UInv_InventoryItem* ItemToEquip)
{
	if (!IsValid(EquippedGridSlot)) return;

	UInv_EquippedSlottedItem* SlottedItem = EquippedGridSlot->OnItemEquipped(
		ItemToEquip, EquippedSlottedItem->GetEquipmentTypeTag(),
		UInv_InventoryStatics::GetInventoryWidget(GetOwningPlayer())->GetTileSize());
	if (IsValid(SlottedItem))
		SlottedItem->OnEquippedSlottedItemClicked.AddDynamic(
			this, &ThisClass::EquippedSlottedItemClicked);

	EquippedGridSlot->SetEquippedSlottedItem(SlottedItem);
}

void UInv_SpatialInventory::BroadcastSlotClickedDelegates(UInv_InventoryItem* ItemToEquip,
                                                          UInv_InventoryItem* ItemToUnequip) const
{
	UInv_InventoryComponent* InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	if (!IsValid(InventoryComponent)) return;
	InventoryComponent->Server_EquipSlotClicked(ItemToEquip, ItemToUnequip);

	// Only broadcast locally on client - in standalone/server the RPC will handle it
	if (GetOwningPlayer()->GetNetMode() == NM_Client)
	{
		InventoryComponent->OnItemEquipped.Broadcast(ItemToEquip);
		InventoryComponent->OnItemUnequipped.Broadcast(ItemToUnequip);
	}
}


FInv_SlotAvailabilityResult UInv_SpatialInventory::HasRoomForItem(UInv_ItemComponent* ItemComponent) const
{
	if (IsValid(Grid_Unified))
	{
		return Grid_Unified->HasRoomForItem(ItemComponent);
	}

	if (UInv_InventoryGrid* Grid = GetGridForCategory(UInv_InventoryStatics::GetItemCategoryFromItemComp(ItemComponent)))
	{
		return Grid->HasRoomForItem(ItemComponent);
	}

	UE_LOG(LogInventory, Error, TEXT("UInv_SpatialInventory::HasRoomForItem - no grid for this item's category"));
	return FInv_SlotAvailabilityResult();
}

void UInv_SpatialInventory::OnItemHovered(UInv_InventoryItem* Item)
{
	const auto& Manifest = Item->GetItemManifest();
	UInv_ItemDescription* DescriptionWidget = GetItemDescription();
	DescriptionWidget->SetVisibility(ESlateVisibility::Collapsed);

	GetOwningPlayer()->GetWorldTimerManager().ClearTimer(DescriptionTimer);
	GetOwningPlayer()->GetWorldTimerManager().ClearTimer(EquippedDescriptionTimer);

	FTimerDelegate DescriptionTimerDelegate;
	DescriptionTimerDelegate.BindLambda([this, Item, &Manifest, DescriptionWidget]()
	{
		GetItemDescription()->SetVisibility(ESlateVisibility::HitTestInvisible);
		Manifest.AssimilateInventoryFragments(DescriptionWidget);

		// For the second item description, showing the equipped item of this type.
		FTimerDelegate EquippedDescriptionTimerDelegate;
		EquippedDescriptionTimerDelegate.BindUObject(this, &ThisClass::ShowEquippedItemDescription, Item);
		GetOwningPlayer()->GetWorldTimerManager().SetTimer(EquippedDescriptionTimer, EquippedDescriptionTimerDelegate,
		                                                   EquippedDescriptionTimerDelay, false);
	});

	GetOwningPlayer()->GetWorldTimerManager().SetTimer(DescriptionTimer, DescriptionTimerDelegate,
	                                                   DescriptionTimerDelay, false);
}

void UInv_SpatialInventory::OnItemUnhovered()
{
	GetItemDescription()->SetVisibility(ESlateVisibility::Collapsed);
	GetOwningPlayer()->GetWorldTimerManager().ClearTimer(DescriptionTimer);

	GetEquippedItemDescription()->SetVisibility(ESlateVisibility::Collapsed);
	GetOwningPlayer()->GetWorldTimerManager().ClearTimer(EquippedDescriptionTimer);
}

bool UInv_SpatialInventory::HasHoverItem() const
{
	if (IsValid(Grid_Unified))
	{
		return Grid_Unified->HasHoverItem();
	}

	for (const UInv_InventoryGrid* Grid : {Grid_Equippables.Get(), Grid_Consumables.Get(), Grid_Craftables.Get()})
	{
		if (IsValid(Grid) && Grid->HasHoverItem()) return true;
	}
	return false;
}

UInv_HoverItem* UInv_SpatialInventory::GetHoverItem() const
{
	if (!ActiveGrid.IsValid()) return nullptr;
	return ActiveGrid->GetHoverItem();
}

float UInv_SpatialInventory::GetTileSize() const
{
	if (IsValid(Grid_Unified))
	{
		return Grid_Unified->GetTileSize();
	}
	if (ActiveGrid.IsValid())
	{
		return ActiveGrid->GetTileSize();
	}
	return 64.0f;
}

void UInv_SpatialInventory::ShowEquippedItemDescription(UInv_InventoryItem* Item)
{
	const auto& Manifest = Item->GetItemManifest();
	const FInv_EquipmentFragment* EquipmentFragment = Manifest.GetFragmentOfType<FInv_EquipmentFragment>();
	if (!EquipmentFragment) return;

	const FGameplayTag HoveredEquipmentType = EquipmentFragment->GetEquipmentType();

	auto EquippedGridSlot = EquippedGridSlots.FindByPredicate([Item](const UInv_EquippedGridSlot* GridSlot)
	{
		return GridSlot->GetInventoryItem() == Item;
	});
	if (EquippedGridSlot != nullptr) return;
	// The hovered item is already equipped, we're already showing its Item Description

	// It's not equipped, so find the equipped item with the same equipment type
	auto FoundEquippedSlot = EquippedGridSlots.FindByPredicate(
		[HoveredEquipmentType](const UInv_EquippedGridSlot* GridSlot)
		{
			UInv_InventoryItem* InventoryItem = GridSlot->GetInventoryItem().Get();
			return IsValid(InventoryItem)
				       ? InventoryItem->GetItemManifest().GetFragmentOfType<FInv_EquipmentFragment>()->
				                        GetEquipmentType() == HoveredEquipmentType
				       : false;
		});
	UInv_EquippedGridSlot* EquippedSlot = FoundEquippedSlot ? *FoundEquippedSlot : nullptr;
	if (!IsValid(EquippedSlot)) return; // No equipped item with the same equipment type

	UInv_InventoryItem* EquippedItem = EquippedSlot->GetInventoryItem().Get();
	if (!IsValid(EquippedItem)) return;

	const auto& EquippedItemManifest = EquippedItem->GetItemManifest();
	UInv_ItemDescription* DescriptionWidget = GetEquippedItemDescription();

	DescriptionWidget->SetVisibility(ESlateVisibility::HitTestInvisible);    
	EquippedItemManifest.AssimilateInventoryFragments(DescriptionWidget);
}


UInv_ItemDescription* UInv_SpatialInventory::GetItemDescription()
{
	if (!IsValid(ItemDescription))
	{
		if (IsValid(ItemDescriptionClass))
		{
			ItemDescription = CreateWidget<UInv_ItemDescription>(GetOwningPlayer(), ItemDescriptionClass);
			CanvasPanel->AddChild(ItemDescription);
		}
	}

	return ItemDescription;
}

UInv_ItemDescription* UInv_SpatialInventory::GetEquippedItemDescription()
{
	if (!IsValid(EquippedItemDescription))
	{
		if (IsValid(EquippedItemDescriptionClass))
		{
			EquippedItemDescription = CreateWidget<UInv_ItemDescription>(GetOwningPlayer(), EquippedItemDescriptionClass);
			CanvasPanel->AddChild(EquippedItemDescription);
		}
	}

	return EquippedItemDescription;
}


void UInv_SpatialInventory::ShowEquippables()
{
	SetActiveGrid(Grid_Equippables, Button_Equippables);
}

void UInv_SpatialInventory::ShowConsumables()
{
	SetActiveGrid(Grid_Consumables, Button_Consumables);
}

void UInv_SpatialInventory::ShowCraftables()
{
	SetActiveGrid(Grid_Craftables, Button_Craftables);
}

void UInv_SpatialInventory::DisableButton(UButton* Button)
{
	for (UButton* TabButton : {Button_Equippables.Get(), Button_Consumables.Get(), Button_Craftables.Get()})
	{
		if (IsValid(TabButton)) TabButton->SetIsEnabled(true);
	}
	if (IsValid(Button)) Button->SetIsEnabled(false);
}

UInv_InventoryGrid* UInv_SpatialInventory::GetGridForCategory(EInv_ItemCategory Category) const
{
	switch (Category)
	{
	case EInv_ItemCategory::Equippable: return Grid_Equippables;
	case EInv_ItemCategory::Consumable: return Grid_Consumables;
	case EInv_ItemCategory::Craftable: return Grid_Craftables;
	default: return nullptr;
	}
}

void UInv_SpatialInventory::SetActiveGrid(UInv_InventoryGrid* Grid, UButton* Button)
{
	if (ActiveGrid.IsValid())
	{
		ActiveGrid->HideCursor();
		ActiveGrid->OnHide();
	}
	ActiveGrid = Grid;
	if (ActiveGrid.IsValid()) ActiveGrid->ShowCursor();
	DisableButton(Button);

	if (IsValid(Switcher))
	{
		Switcher->SetActiveWidget(Grid);
	}
}
