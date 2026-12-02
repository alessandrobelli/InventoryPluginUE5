// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/Inv_PlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/Inv_Highlightable.h"
#include "InventoryManagement/Components/Inv_InventoryComponent.h"
#include "InventoryManagement/Inv_InventoryStatics.h"
#include "Items/Components/Inv_ItemComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/HUD/Inv_HUDWidget.h"
#include "Interaction/Inv_Interactable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Engine/GameViewportClient.h"


AInv_PlayerController::AInv_PlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	TraceLength = 500.0f;
	ItemTraceChannel = ECC_GameTraceChannel1;
}

void AInv_PlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TraceForItem();
	
}

void AInv_PlayerController::ToggleInventory()
{

	if (!InventoryComponent.IsValid())return;
	InventoryComponent->ToggleInventoryMenu();

	if (InventoryComponent->IsInventoryMenuOpen())
	{
		HUDWidget->SetVisibility(ESlateVisibility::Hidden);
	}
	else
	{
		HUDWidget->SetVisibility(ESlateVisibility::Visible);
	}
	
	
}

void AInv_PlayerController::SetPawn(APawn* InPawn)
{
	Super::SetPawn(InPawn);
	UpdateMovementSpeedBasedOnWeight();
}

void AInv_PlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
		if (IsValid(Subsystem))
		{
			for (UInputMappingContext* CurrentContext : DefaultIMCs)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}	
		}
	}

	InventoryComponent = FindComponentByClass<UInv_InventoryComponent>();
	
	CreateHUDWidget();

	if (InventoryComponent.IsValid())
	{
		InventoryComponent->OnItemAdded.AddDynamic(this, &AInv_PlayerController::OnInventoryItemAdded);
		InventoryComponent->OnItemRemoved.AddDynamic(this, &AInv_PlayerController::OnInventoryItemRemoved);
		InventoryComponent->OnStackChange.AddDynamic(this, &AInv_PlayerController::OnInventoryStackChanged);

		UpdateMovementSpeedBasedOnWeight();
	}
}

void AInv_PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (PrimaryInventoryAction)
		{
			EnhancedInputComponent->BindAction(PrimaryInventoryAction, ETriggerEvent::Started, this, &AInv_PlayerController::PrimaryInteract);
		}
		if (ToggleInventoryAction)
		{
			EnhancedInputComponent->BindAction(ToggleInventoryAction, ETriggerEvent::Started, this, &AInv_PlayerController::ToggleInventory);
		}
	}
}

void AInv_PlayerController::PrimaryInteract()
{
	// Check if we can interact
	if (!bCanInteract) return;

	if (!ThisActor.IsValid())
	{
		return;
	}

	UInv_ItemComponent* ItemComponent = ThisActor->FindComponentByClass<UInv_ItemComponent>();

	if (!IsValid(ItemComponent))
	{
		if (ThisActor->Implements<UInv_Interactable>())
		{
			IInv_Interactable::Execute_Interact(ThisActor.Get(), this);
			return;
		}

		return;
	}

	if (!InventoryComponent.IsValid()) return;

	// Check if this item has a pickup animation
	if (ItemComponent->PickupMontage && ItemComponent->AnimationDelay > 0.0f)
	{
		// Store for delayed pickup
		PendingPickupComponent = ItemComponent;

		// Disable further interactions during animation
		bCanInteract = false;

		// Play the pickup sequence
		if (ACharacter* CharacterPawn = GetPawn<ACharacter>())
		{
			ItemComponent->PlayPickupSequence(CharacterPawn);

			// Set timer for actual pickup after animation
			GetWorld()->GetTimerManager().SetTimer(
				PickupDelayTimer,
				this,
				&AInv_PlayerController::CompletePickup,
				ItemComponent->AnimationDelay,
				false
			);
		}
		else
		{
			// If no character pawn, pickup immediately
			CompletePickup();
		}
	}
	else
	{
		// No animation configured, pickup immediately
		InventoryComponent->TryAddItem(ItemComponent);
	}
}

void AInv_PlayerController::CompletePickup()
{
	if (IsValid(PendingPickupComponent) && InventoryComponent.IsValid())
	{
		InventoryComponent->TryAddItem(PendingPickupComponent);
		PendingPickupComponent = nullptr;
	}
	bCanInteract = true;
}


void AInv_PlayerController::CreateHUDWidget()
{
	if (HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UInv_HUDWidget>(this, HUDWidgetClass);
		if (IsValid(HUDWidget))
		{
			HUDWidget->AddToViewport();
		}
	}
}

void AInv_PlayerController::TraceForItem()
{
	// Don't trace if we're in the middle of picking something up
	if (!bCanInteract) return;
	
	if (!IsValid(GEngine) || !GEngine->GameViewport)
	{
		UE_LOG(LogTemp, Warning, TEXT("GEngine or GameViewport is not valid!"));
		return;
	}
	FVector2D ViewportSize;
	GEngine->GameViewport->GetViewportSize(ViewportSize);
	const FVector2D Center = ViewportSize / 2.0f;
	FVector TraceStart, Forward;

	if (!UGameplayStatics::DeprojectScreenToWorld(this, Center, TraceStart, Forward)) return;

	const FVector TraceEnd = TraceStart + (Forward * TraceLength);
	FHitResult HitResult;
	GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ItemTraceChannel);

	LastActor = ThisActor;
	ThisActor = HitResult.GetActor();

	if (!ThisActor.IsValid())
	{
		if (IsValid(HUDWidget)) HUDWidget->HidePickupMessage();

	}

	if (ThisActor == LastActor) return;
	if (ThisActor.IsValid())
	{
		if (UActorComponent* Highlightable = ThisActor->FindComponentByInterface(UInv_Highlightable::StaticClass()); IsValid(Highlightable))
		{
			IInv_Highlightable::Execute_Highlight(Highlightable);
		}

		UInv_ItemComponent* ItemComponent = ThisActor->FindComponentByClass<UInv_ItemComponent>();
		bool bIsInteractable = ThisActor->Implements<UInv_Interactable>();

		if (!ItemComponent && !bIsInteractable)
		{
			ThisActor = nullptr;
			if (IsValid(HUDWidget)) HUDWidget->HidePickupMessage();
			return;
		}

		if (ItemComponent && IsValid(HUDWidget))
		{
			HUDWidget->ShowPickupMessage(ItemComponent->GetPickupMessage());
		}
	}

	if (LastActor.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Last Actor: %s"), *LastActor->GetName());
				if (UActorComponent* Highlightable = LastActor->FindComponentByInterface(UInv_Highlightable::StaticClass()); IsValid(Highlightable))
		{
			IInv_Highlightable::Execute_UnHighlight(Highlightable);
		}
	}

	
}

void AInv_PlayerController::UpdateMovementSpeedBasedOnWeight()
{
	if (!InventoryComponent.IsValid()) return;

	ACharacter* CharacterPawn = GetPawn<ACharacter>();
	if (!CharacterPawn) return;

	UCharacterMovementComponent* MovementComponent = CharacterPawn->GetCharacterMovement();
	if (!MovementComponent) return;

	// A new pawn starts at its own default speed, with no weight multiplier applied yet.
	if (SpeedScaledCharacter.Get() != CharacterPawn)
	{
		SpeedScaledCharacter = CharacterPawn;
		AppliedSpeedMultiplier = 1.f;
	}

	// Scale the pawn's current speed relative to the multiplier already applied, so the
	// character's own walk/sprint speeds are kept instead of being replaced by a fixed value.
	const float SpeedMultiplier = GetWeightSpeedMultiplier();
	if (FMath::IsNearlyEqual(SpeedMultiplier, AppliedSpeedMultiplier) || AppliedSpeedMultiplier <= 0.f) return;

	MovementComponent->MaxWalkSpeed *= SpeedMultiplier / AppliedSpeedMultiplier;
	AppliedSpeedMultiplier = SpeedMultiplier;

	UE_LOG(LogTemp, Verbose, TEXT("Weight tier %s: walk speed x%.2f (%.0f)"), *GetWeightTierName(), SpeedMultiplier, MovementComponent->MaxWalkSpeed);
}

int32 AInv_PlayerController::GetWeightTier() const
{
	if (!InventoryComponent.IsValid()) return 0;

	const float TotalWeight = BasePlayerWeight + InventoryComponent->GetInventoryWeight();
	return UInv_InventoryStatics::GetWeightTier(TotalWeight, LightWeightThreshold, MediumWeightThreshold, HeavyWeightThreshold);
}

float AInv_PlayerController::GetWeightSpeedMultiplier() const
{
	const float Multipliers[] = { LightSpeedMultiplier, MediumSpeedMultiplier, HeavySpeedMultiplier, OverburdenedSpeedMultiplier };
	return Multipliers[GetWeightTier()];
}

FString AInv_PlayerController::GetWeightTierName() const
{
	static const TCHAR* Names[] = { TEXT("Light"), TEXT("Medium"), TEXT("Heavy"), TEXT("Overburdened") };
	return Names[GetWeightTier()];
}

void AInv_PlayerController::OnInventoryItemAdded(UInv_InventoryItem* Item)
{
	UpdateMovementSpeedBasedOnWeight();
}

void AInv_PlayerController::OnInventoryItemRemoved(UInv_InventoryItem* Item)
{
	UpdateMovementSpeedBasedOnWeight();
}

void AInv_PlayerController::OnInventoryStackChanged(const FInv_SlotAvailabilityResult& Result)
{
	UpdateMovementSpeedBasedOnWeight();
}
