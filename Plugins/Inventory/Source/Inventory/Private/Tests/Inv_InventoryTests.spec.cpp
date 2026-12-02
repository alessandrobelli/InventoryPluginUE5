// Automation tests for the Inventory plugin's pure logic.
// Run them from Session Frontend > Automation (filter "Inventory"), or headless:
// UnrealEditor-Cmd.exe <Project>.uproject -ExecCmds="Automation RunTests Inventory;Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InventoryManagement/Inv_InventoryStatics.h"
#include "Items/Inv_InventoryItem.h"
#include "Items/Fragments/Inv_ItemFragment.h"
#include "Items/Manifest/Inv_ItemManifest.h"
#include "Widgets/Utils/Inv_WidgetUtils.h"

namespace InvTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	// Same thresholds as AInv_PlayerController's defaults.
	constexpr float Light = 25.f;
	constexpr float Medium = 50.f;
	constexpr float Heavy = 75.f;

	UInv_InventoryItem* MakeItem(const TOptional<int32> Weight)
	{
		FInv_ItemManifest Manifest;
		if (Weight.IsSet())
		{
			FInv_WeightFragment WeightFragment;
			WeightFragment.SetWeight(Weight.GetValue());
			// The type must be explicit: Make(WeightFragment) picks the variadic overload and slices it to the base fragment.
			Manifest.GetFragmentsMutable().Add(TInstancedStruct<FInv_ItemFragment>::Make<FInv_WeightFragment>(WeightFragment));
		}
		UInv_InventoryItem* Item = NewObject<UInv_InventoryItem>();
		Item->SetItemManifest(Manifest);
		return Item;
	}
}

BEGIN_DEFINE_SPEC(FInv_WidgetUtilsSpec, "Inventory.WidgetUtils", InvTests::Flags)
END_DEFINE_SPEC(FInv_WidgetUtilsSpec)

void FInv_WidgetUtilsSpec::Define()
{
	Describe("GetIndexFromPosition", [this]()
	{
		It("maps the origin to index 0", [this]()
		{
			TestEqual(TEXT("Index"), UInv_WidgetUtils::GetIndexFromPosition(FIntPoint(0, 0), 8), 0);
		});
		It("maps a tile to row * columns + column", [this]()
		{
			TestEqual(TEXT("Index"), UInv_WidgetUtils::GetIndexFromPosition(FIntPoint(3, 2), 8), 19);
		});
	});

	Describe("GetPositionFromIndex", [this]()
	{
		It("maps an index to column and row", [this]()
		{
			TestEqual(TEXT("Position"), UInv_WidgetUtils::GetPositionFromIndex(19, 8), FIntPoint(3, 2));
		});
		It("wraps the last column to the next row", [this]()
		{
			TestEqual(TEXT("Position"), UInv_WidgetUtils::GetPositionFromIndex(8, 8), FIntPoint(0, 1));
		});
		It("is the inverse of GetIndexFromPosition", [this]()
		{
			const FIntPoint Position(5, 4);
			const int32 Index = UInv_WidgetUtils::GetIndexFromPosition(Position, 6);
			TestEqual(TEXT("Round trip"), UInv_WidgetUtils::GetPositionFromIndex(Index, 6), Position);
		});
	});

	Describe("IsWithinBounds", [this]()
	{
		const FVector2D Origin(100.f, 100.f);
		const FVector2D Size(50.f, 20.f);

		It("is true inside the box", [this, Origin, Size]()
		{
			TestTrue(TEXT("Inside"), UInv_WidgetUtils::IsWithinBounds(Origin, Size, FVector2D(120.f, 110.f)));
		});
		It("is true on the edge", [this, Origin, Size]()
		{
			TestTrue(TEXT("Edge"), UInv_WidgetUtils::IsWithinBounds(Origin, Size, FVector2D(150.f, 120.f)));
		});
		It("is false right of the box", [this, Origin, Size]()
		{
			TestFalse(TEXT("Right"), UInv_WidgetUtils::IsWithinBounds(Origin, Size, FVector2D(151.f, 110.f)));
		});
		It("is false above the box", [this, Origin, Size]()
		{
			TestFalse(TEXT("Above"), UInv_WidgetUtils::IsWithinBounds(Origin, Size, FVector2D(120.f, 99.f)));
		});
	});

	Describe("GetClampedWidgetPosition", [this]()
	{
		const FVector2D Boundary(800.f, 600.f);
		const FVector2D Size(200.f, 100.f);

		It("keeps a position that fits", [this, Boundary, Size]()
		{
			TestEqual(TEXT("Position"), UInv_WidgetUtils::GetClampedWidgetPosition(Boundary, Size, FVector2D(100.f, 100.f)), FVector2D(100.f, 100.f));
		});
		It("moves a widget off the right edge back inside", [this, Boundary, Size]()
		{
			TestEqual(TEXT("X"), UInv_WidgetUtils::GetClampedWidgetPosition(Boundary, Size, FVector2D(700.f, 100.f)).X, 600.0);
		});
		It("moves a widget off the bottom edge back inside", [this, Boundary, Size]()
		{
			TestEqual(TEXT("Y"), UInv_WidgetUtils::GetClampedWidgetPosition(Boundary, Size, FVector2D(100.f, 550.f)).Y, 500.0);
		});
		It("clamps a negative position to zero", [this, Boundary, Size]()
		{
			TestEqual(TEXT("Position"), UInv_WidgetUtils::GetClampedWidgetPosition(Boundary, Size, FVector2D(-10.f, -5.f)), FVector2D(0.f, 0.f));
		});
	});
}

BEGIN_DEFINE_SPEC(FInv_InventoryStaticsSpec, "Inventory.Statics", InvTests::Flags)
	TArray<int32> Grid;
	void ResetGrid() { Grid.Init(0, 16); } // 4 x 4
	void Mark(int32 Index, FIntPoint Range) { UInv_InventoryStatics::ForEach2D(Grid, Index, Range, 4, [](int32& Tile) { ++Tile; }); }
END_DEFINE_SPEC(FInv_InventoryStaticsSpec)

void FInv_InventoryStaticsSpec::Define()
{
	Describe("ForEach2D", [this]()
	{
		BeforeEach([this]() { ResetGrid(); });

		It("visits every tile of the range", [this]()
		{
			Mark(5, FIntPoint(2, 2));
			TestEqual(TEXT("Visited"), Grid, TArray<int32>{0,0,0,0, 0,1,1,0, 0,1,1,0, 0,0,0,0});
		});
		It("skips tiles past the end of the array", [this]()
		{
			Mark(13, FIntPoint(1, 3));
			TestEqual(TEXT("Visited"), Grid, TArray<int32>{0,0,0,0, 0,0,0,0, 0,0,0,0, 0,1,0,0});
		});
	});

	Describe("GetWeightTier", [this]()
	{
		It("is Light up to the light threshold", [this]()
		{
			TestEqual(TEXT("Tier"), UInv_InventoryStatics::GetWeightTier(InvTests::Light, InvTests::Light, InvTests::Medium, InvTests::Heavy), 0);
		});
		It("is Medium just above the light threshold", [this]()
		{
			TestEqual(TEXT("Tier"), UInv_InventoryStatics::GetWeightTier(25.5f, InvTests::Light, InvTests::Medium, InvTests::Heavy), 1);
		});
		It("is Heavy up to the heavy threshold", [this]()
		{
			TestEqual(TEXT("Tier"), UInv_InventoryStatics::GetWeightTier(InvTests::Heavy, InvTests::Light, InvTests::Medium, InvTests::Heavy), 2);
		});
		It("is Overburdened above the heavy threshold", [this]()
		{
			TestEqual(TEXT("Tier"), UInv_InventoryStatics::GetWeightTier(200.f, InvTests::Light, InvTests::Medium, InvTests::Heavy), 3);
		});
	});

	Describe("GetStackTransferAmount", [this]()
	{
		It("moves everything that fits", [this]()
		{
			TestEqual(TEXT("Moved"), UInv_InventoryStatics::GetStackTransferAmount(5, 10, 20), 5);
		});
		It("moves only up to the max stack size", [this]()
		{
			TestEqual(TEXT("Moved"), UInv_InventoryStatics::GetStackTransferAmount(5, 18, 20), 2);
		});
		It("moves nothing onto a full stack", [this]()
		{
			TestEqual(TEXT("Moved"), UInv_InventoryStatics::GetStackTransferAmount(5, 20, 20), 0);
		});
		It("never returns a negative amount", [this]()
		{
			TestEqual(TEXT("Moved"), UInv_InventoryStatics::GetStackTransferAmount(-3, 0, 20), 0);
		});
	});
}

BEGIN_DEFINE_SPEC(FInv_InventoryItemSpec, "Inventory.Item", InvTests::Flags)
END_DEFINE_SPEC(FInv_InventoryItemSpec)

void FInv_InventoryItemSpec::Define()
{
	Describe("GetItemWeight", [this]()
	{
		It("reads the weight fragment", [this]()
		{
			TestEqual(TEXT("Weight"), InvTests::MakeItem(7)->GetItemWeight(), 7);
		});
		It("is zero without a weight fragment", [this]()
		{
			TestEqual(TEXT("Weight"), InvTests::MakeItem(NullOpt)->GetItemWeight(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
