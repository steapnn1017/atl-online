#include "Builders/AtlantaCityBuilder.h"

#include "AtlantaRobberySite.h"
#include "AtlantaWorldLog.h"
#include "Engine/World.h"

/*
 * The enterable corner store (PEACH STATE MART in the default layout).
 *
 * The plan is drawn for a 26 x 16 m parcel whose north (+X) and east (+Y) sides face streets:
 *   - entrance: a glass door in the east wall between two storefront windows
 *   - sales floor: three gondolas, an open multideck cooler along the west wall, the counter
 *     towards the north-east corner with a back shelf behind it
 *   - stockroom in the north-west corner behind a metal door, with a rack, cartons and a safe
 * Interior positions are offsets in cm from the parcel's south-west corner: U runs north (+X),
 * V runs east (+Y).
 *
 * Everything here is drawn the same way on every machine. Only the doors are gameplay actors:
 * the server spawns them and they replicate.
 */

void FAtlantaCityBuilder::BuildConvenienceStore(const FBox2D& Rect, const FString& SignText)
{
	// Own stream, so dressing the store never shifts the random choices of the rest of its block.
	FRandomStream StoreRng(Layout.Seed + 101);

	constexpr double PlanLength = 2600.0;
	constexpr double PlanWidth = 1600.0;
	if (!Rect.GetSize().Equals(FVector2D(PlanLength, PlanWidth), 1.0))
	{
		UE_LOG(LogAtlantaWorld, Warning, TEXT("Convenience store parcel is %s cm but the interior is drawn for %.0f x %.0f cm; building a closed shop instead."),
			*Rect.GetSize().ToString(), PlanLength, PlanWidth);
		BuildShopRow(Rect, 450.f, SignText, StoreRng);
		return;
	}

	const FVector2D Origin = Rect.Min;
	const auto Area = [&Origin](double UMin, double VMin, double UMax, double VMax)
	{
		return FBox2D(Origin + FVector2D(UMin, VMin), Origin + FVector2D(UMax, VMax));
	};
	const auto Spot = [&Origin](double PointU, double PointV)
	{
		return Origin + FVector2D(PointU, PointV);
	};

	const double FloorZ = GroundZ();
	const double CeilingZ = FloorZ + 420.0;
	const double RoofZ = FloorZ + 450.0;
	constexpr double WallDepth = 25.0;
	const double NorthU = PlanLength - WallDepth;
	const double EastV = PlanWidth - WallDepth;

	const EAtlantaSurface ProductSurfaces[] = {
		EAtlantaSurface::ProductRed, EAtlantaSurface::ProductYellow, EAtlantaSurface::ProductBlue,
		EAtlantaSurface::ProductGreen, EAtlantaSurface::ProductWhite };
	const int32 ProductCount = static_cast<int32>(UE_ARRAY_COUNT(ProductSurfaces));

	const auto AddStoreWindow = [this, FloorZ, CeilingZ](const FBox2D& Opening, bool bAlongX)
	{
		AddShopWindow(Opening, bAlongX, EAtlantaSurface::BrickCream, FloorZ, FloorZ + 75.0, FloorZ + 345.0, CeilingZ);
	};

	// Shell: brick walls, flat roof slab, painted ceiling and a vinyl floor.
	AddFootprintBox(EAtlantaSurface::BrickCream, Area(0.0, 0.0, PlanLength, WallDepth), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::BrickCream, Area(0.0, WallDepth, WallDepth, EastV), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::Roof, Rect, CeilingZ, RoofZ);
	AddFootprintBox(EAtlantaSurface::StoreWall, Area(WallDepth, WallDepth, NorthU, EastV), CeilingZ - 1.0, CeilingZ, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::StoreFloor, Area(WallDepth, WallDepth, NorthU, EastV), FloorZ, FloorZ + 1.0, EAtlantaCollision::None);

	// North wall, facing Ellis St: one window looking onto the sales floor.
	AddFootprintBox(EAtlantaSurface::BrickCream, Area(NorthU, WallDepth, PlanLength, 700.0), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::BrickCream, Area(NorthU, 1100.0, PlanLength, EastV), FloorZ, CeilingZ);
	AddStoreWindow(Area(NorthU, 700.0, PlanLength, 1100.0), false);

	// East wall, facing Peachtree St: piers, two storefront windows and the entrance.
	const double EastPiers[][2] = { { 0.0, 150.0 }, { 1145.0, 1245.0 }, { 1355.0, 1455.0 }, { 2450.0, PlanLength } };
	for (const auto& Pier : EastPiers)
	{
		AddFootprintBox(EAtlantaSurface::BrickCream, Area(Pier[0], EastV, Pier[1], PlanWidth), FloorZ, CeilingZ);
	}
	AddStoreWindow(Area(150.0, EastV, 1145.0, PlanWidth), true);
	AddStoreWindow(Area(1455.0, EastV, 2450.0, PlanWidth), true);

	AddFootprintBox(EAtlantaSurface::BrickCream, Area(1245.0, EastV, 1355.0, PlanWidth), FloorZ + 230.0, CeilingZ);
	AddFootprintBox(EAtlantaSurface::Aluminum, Area(1245.0, EastV - 1.0, 1250.0, PlanWidth + 1.0), FloorZ, FloorZ + 230.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Aluminum, Area(1350.0, EastV - 1.0, 1355.0, PlanWidth + 1.0), FloorZ, FloorZ + 230.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Aluminum, Area(1245.0, EastV - 1.0, 1355.0, PlanWidth + 1.0), FloorZ + 215.0, FloorZ + 230.0, EAtlantaCollision::None);
	// Hinge on the south jamb, yaw -90: the panel spans +X and its front faces into the store.
	SpawnDoor(FVector(Spot(1250.0, PlanWidth - WallDepth * 0.5), FloorZ), -90.f, EAtlantaDoorStyle::Glass);
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(1240.0, 1420.0, 1360.0, EastV), FloorZ + 1.0, FloorZ + 2.0, EAtlantaCollision::None);

	// Ceiling lights over the sales floor and the counter, on a switch on the stockroom partition.
	const FLinearColor ShopLight(1.f, 0.95f, 0.88f);
	TArray<FAtlantaRoomLight> SalesFloorLights;
	for (const FVector2D& LightAt : { Spot(650.0, 450.0), Spot(650.0, 1150.0), Spot(1500.0, 450.0), Spot(1500.0, 1150.0), Spot(2350.0, 1100.0) })
	{
		FAtlantaRoomLight& RoomLight = SalesFloorLights.AddDefaulted_GetRef();
		RoomLight.Location = FVector(LightAt, CeilingZ - 2.0);
		RoomLight.PanelSize = FVector2D(120.0, 60.0);
		RoomLight.Lumens = 3500.f;
		RoomLight.AttenuationRadius = 900.f;
	}
	SpawnLightSwitch(FVector(Spot(1880.0, 608.0), FloorZ + 120.0), 90.f, SalesFloorLights);

	// Gondolas: three double-sided runs across the middle of the sales floor.
	for (const double GondolaU : { 350.0, 850.0, 1350.0 })
	{
		BuildGondola(Spot(GondolaU, 725.0), 750.f, StoreRng);
	}

	// Open multideck cooler along the west wall: plinth, back, end panels, canopy with a light strip.
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(200.0, WallDepth, 1700.0, 105.0), FloorZ, FloorZ + 25.0);
	AddFootprintBox(EAtlantaSurface::MetalLight, Area(200.0, WallDepth, 1700.0, 35.0), FloorZ + 25.0, FloorZ + 210.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::MetalLight, Area(200.0, WallDepth, 210.0, 105.0), FloorZ, FloorZ + 225.0, EAtlantaCollision::Prop);
	AddFootprintBox(EAtlantaSurface::MetalLight, Area(1690.0, WallDepth, 1700.0, 105.0), FloorZ, FloorZ + 225.0, EAtlantaCollision::Prop);
	AddFootprintBox(EAtlantaSurface::MetalLight, Area(200.0, WallDepth, 1700.0, 110.0), FloorZ + 210.0, FloorZ + 225.0, EAtlantaCollision::Prop);
	AddFootprintBox(EAtlantaSurface::LightPanel, Area(210.0, 100.0, 1690.0, 106.0), FloorZ + 198.0, FloorZ + 210.0, EAtlantaCollision::None);
	for (const double DeckZ : { 25.0, 70.0, 115.0, 160.0 })
	{
		if (DeckZ > 25.0)
		{
			AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(210.0, 35.0, 1690.0, 98.0), FloorZ + DeckZ - 2.0, FloorZ + DeckZ, EAtlantaCollision::Prop);
		}
		for (const double BottleV : { 52.0, 80.0 })
		{
			for (double BottleU = 218.0; BottleU < 1685.0; BottleU += 15.0)
			{
				const int32 BottleLook = StoreRng.RandRange(0, ProductCount - 1);
				const bool bSoldOut = StoreRng.FRand() < 0.08f;
				if (!bSoldOut)
				{
					City.AddCylinder(ProductSurfaces[BottleLook], FVector(Spot(BottleU, BottleV), FloorZ + DeckZ), 5.5f, 25.f, EAtlantaCollision::None);
				}
			}
		}
	}

	// Counter with the register, an impulse rack on the customer side and a back shelf.
	AddFootprintBox(EAtlantaSurface::CounterWood, Area(2100.0, 700.0, 2180.0, 1450.0), FloorZ, FloorZ + 100.0);
	AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(2090.0, 690.0, 2190.0, 1460.0), FloorZ + 100.0, FloorZ + 104.0, EAtlantaCollision::Prop);
	City.AddBox(EAtlantaSurface::MetalDark, FVector(Spot(2150.0, 1250.0), FloorZ + 111.5), FVector(40.0, 45.0, 15.0), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::MetalDark, FVector(Spot(2165.0, 1250.0), FloorZ + 140.0), FVector(4.0, 34.0, 26.0), EAtlantaCollision::None);

	// This replicated interaction site is spawned only by the authority. Its reward and cooldown
	// are resolved on the server, while the generated counter remains deterministic city geometry.
	if (bSpawnGameplayActors)
	{
		const FTransform RobberyTransform(FRotator::ZeroRotator, FVector(Spot(2150.0, 1260.0), FloorZ + 110.0));
		World.SpawnActor<AAtlantaRobberySite>(AAtlantaRobberySite::StaticClass(), RobberyTransform);
	}

	AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(2055.0, 760.0, 2100.0, 1000.0), FloorZ, FloorZ + 95.0, EAtlantaCollision::Prop);
	for (double CandyV = 770.0; CandyV < 995.0; CandyV += 18.0)
	{
		const int32 CandyLook = StoreRng.RandRange(0, ProductCount - 1);
		City.AddBox(ProductSurfaces[CandyLook], FVector(Spot(2077.0, CandyV), FloorZ + 101.0), FVector(35.0, 15.0, 12.0), EAtlantaCollision::None);
	}

	AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(2505.0, 1150.0, NorthU, 1500.0), FloorZ, FloorZ + 90.0);
	AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(2565.0, 1150.0, NorthU, 1500.0), FloorZ + 90.0, FloorZ + 230.0, EAtlantaCollision::Prop);
	for (const double PackShelfZ : { 130.0, 170.0, 210.0 })
	{
		AddFootprintBox(EAtlantaSurface::ShelfWhite, Area(2530.0, 1150.0, 2565.0, 1500.0), FloorZ + PackShelfZ - 2.0, FloorZ + PackShelfZ, EAtlantaCollision::None);
		for (double PackV = 1157.0; PackV < 1495.0; PackV += 14.0)
		{
			const int32 PackLook = StoreRng.RandRange(0, ProductCount - 1);
			City.AddBox(ProductSurfaces[PackLook], FVector(Spot(2547.0, PackV), FloorZ + PackShelfZ + 8.0), FVector(25.0, 12.0, 16.0), EAtlantaCollision::None);
		}
	}

	// Stockroom partitions, with a doorway into the sales floor.
	AddFootprintBox(EAtlantaSurface::StoreWall, Area(1792.5, WallDepth, 1807.5, 607.5), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::StoreWall, Area(1807.5, 592.5, 1950.0, 607.5), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::StoreWall, Area(2060.0, 592.5, NorthU, 607.5), FloorZ, CeilingZ);
	AddFootprintBox(EAtlantaSurface::StoreWall, Area(1950.0, 592.5, 2060.0, 607.5), FloorZ + 225.0, CeilingZ);
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(1950.0, 591.5, 1955.0, 608.5), FloorZ, FloorZ + 225.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(2055.0, 591.5, 2060.0, 608.5), FloorZ, FloorZ + 225.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(1950.0, 591.5, 2060.0, 608.5), FloorZ + 215.0, FloorZ + 225.0, EAtlantaCollision::None);
	SpawnDoor(FVector(Spot(1955.0, 600.0), FloorZ), -90.f, EAtlantaDoorStyle::Metal);
	City.AddSign(TEXT("EMPLOYEES ONLY"), FVector(Spot(2005.0, 609.0), FloorZ + 262.0), 90.f, 14.f, FColor(45, 45, 48));

	TArray<FAtlantaRoomLight> StockroomLights;
	FAtlantaRoomLight& StockroomLight = StockroomLights.AddDefaulted_GetRef();
	StockroomLight.Location = FVector(Spot(2190.0, 310.0), CeilingZ - 2.0);
	StockroomLight.PanelSize = FVector2D(120.0, 30.0);
	StockroomLight.Lumens = 1500.f;
	StockroomLight.AttenuationRadius = 600.f;
	SpawnLightSwitch(FVector(Spot(2100.0, 592.0), FloorZ + 120.0), -90.f, StockroomLights);

	// Metal rack along the west wall, cartons on every shelf.
	const FBox2D RackArea = Area(1850.0, WallDepth, 2450.0, 85.0);
	for (const double RackPostX : { RackArea.Min.X + 2.0, RackArea.Max.X - 2.0 })
	{
		for (const double RackPostY : { RackArea.Min.Y + 2.0, RackArea.Max.Y - 2.0 })
		{
			City.AddBox(EAtlantaSurface::MetalDark, FVector(RackPostX, RackPostY, FloorZ + 100.0), FVector(4.0, 4.0, 200.0), EAtlantaCollision::Prop);
		}
	}
	for (const double RackShelfZ : { 15.0, 75.0, 135.0, 195.0 })
	{
		AddFootprintBox(EAtlantaSurface::MetalLight, RackArea, FloorZ + RackShelfZ - 3.0, FloorZ + RackShelfZ, EAtlantaCollision::Prop);

		double CartonX = RackArea.Min.X + 5.0;
		while (true)
		{
			const float CartonWidth = StoreRng.FRandRange(40.f, 70.f);
			const float CartonHeight = StoreRng.FRandRange(25.f, 50.f);
			const bool bCartonGap = StoreRng.FRand() < 0.2f;
			if (CartonX + CartonWidth > RackArea.Max.X - 5.0)
			{
				break;
			}
			if (!bCartonGap)
			{
				City.AddBox(EAtlantaSurface::CounterWood, FVector(CartonX + CartonWidth * 0.5, RackArea.GetCenter().Y, FloorZ + RackShelfZ + CartonHeight * 0.5),
					FVector(CartonWidth - 4.0, 50.0, CartonHeight), EAtlantaCollision::None);
			}
			CartonX += CartonWidth;
		}
	}

	// Two loose carton stacks on the floor.
	const FVector2D CartonStacks[] = { Spot(2250.0, 450.0), Spot(2390.0, 330.0) };
	for (const FVector2D& StackAt : CartonStacks)
	{
		double StackZ = FloorZ;
		for (int32 CartonLevel = 0; CartonLevel < 3; ++CartonLevel)
		{
			const float StackYaw = StoreRng.FRandRange(-12.f, 12.f);
			const float StackSide = StoreRng.FRandRange(45.f, 65.f);
			const float StackHeight = StoreRng.FRandRange(35.f, 50.f);
			City.AddRotatedBox(EAtlantaSurface::CounterWood, FVector(StackAt, StackZ + StackHeight * 0.5), FVector(StackSide, StackSide, StackHeight),
				FRotator(0.f, StackYaw, 0.f).Quaternion(), EAtlantaCollision::Prop);
			StackZ += StackHeight;
		}
	}

	// Floor safe against the north wall, door facing into the room.
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(2505.0, 60.0, NorthU, 140.0), FloorZ, FloorZ + 110.0);
	AddFootprintBox(EAtlantaSurface::MetalLight, Area(2501.0, 66.0, 2505.0, 134.0), FloorZ + 6.0, FloorZ + 104.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::MetalDark, Area(2497.0, 110.0, 2501.0, 125.0), FloorZ + 52.0, FloorZ + 58.0, EAtlantaCollision::None);
	City.AddSphere(EAtlantaSurface::MetalDark, FVector(Spot(2500.0, 88.0), FloorZ + 75.0), 6.f);

	// Exterior: entrance canopy and light, sign bands on both street faces, roof coping, trash can.
	AddFootprintBox(EAtlantaSurface::Aluminum, Area(1150.0, PlanWidth, 1450.0, PlanWidth + 140.0), FloorZ + 290.0, FloorZ + 305.0, EAtlantaCollision::None);
	City.AddLight(FVector(Spot(1300.0, PlanWidth + 70.0), FloorZ + 275.0), 1200.f, ShopLight, 500.f);

	if (!SignText.IsEmpty())
	{
		const FColor SignColor(245, 240, 230);
		const double SignMidZ = FloorZ + 397.5;
		AddFootprintBox(EAtlantaSurface::AwningRed, Area(100.0, PlanWidth, 2500.0, PlanWidth + 12.0), FloorZ + 355.0, FloorZ + 440.0, EAtlantaCollision::None);
		City.AddSign(SignText, FVector(Spot(1300.0, PlanWidth + 14.0), SignMidZ), 90.f, 60.f, SignColor);
		AddFootprintBox(EAtlantaSurface::AwningRed, Area(PlanLength, 100.0, PlanLength + 12.0, 1500.0), FloorZ + 355.0, FloorZ + 440.0, EAtlantaCollision::None);
		City.AddSign(SignText, FVector(Spot(PlanLength + 14.0, 800.0), SignMidZ), 0.f, 60.f, SignColor);
	}

	const double CopingTop = RoofZ + 30.0;
	AddFootprintBox(EAtlantaSurface::ConcreteDark, Area(-5.0, -5.0, PlanLength + 5.0, 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::ConcreteDark, Area(-5.0, PlanWidth - 30.0, PlanLength + 5.0, PlanWidth + 5.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::ConcreteDark, Area(-5.0, 30.0, 30.0, PlanWidth - 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::ConcreteDark, Area(PlanLength - 30.0, 30.0, PlanLength + 5.0, PlanWidth - 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	BuildRooftop(Area(400.0, 300.0, 2200.0, 1300.0), static_cast<float>(RoofZ), StoreRng);

	City.AddCylinder(EAtlantaSurface::MetalDark, FVector(Spot(1520.0, PlanWidth + 60.0), FloorZ), 28.f, 95.f, EAtlantaCollision::Prop);
	City.AddCylinder(EAtlantaSurface::MetalDark, FVector(Spot(1520.0, PlanWidth + 60.0), FloorZ + 95.0), 31.f, 6.f, EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildGondola(const FVector2D& Center, float Length, FRandomStream& Rng)
{
	// A double-sided shelf run along Y: kick base, centre spine, three shelves a side, end panels,
	// price strips, and rows of product facings with the odd gap.
	const double BaseZ = GroundZ();
	constexpr double GondolaDepth = 90.0;
	constexpr double SpineHeight = 160.0;
	const double HalfLength = Length * 0.5;

	City.AddBox(EAtlantaSurface::MetalDark, FVector(Center, BaseZ + 7.5), FVector(GondolaDepth, Length, 15.0), EAtlantaCollision::Solid);
	City.AddBox(EAtlantaSurface::ShelfWhite, FVector(Center, BaseZ + SpineHeight * 0.5), FVector(6.0, Length, SpineHeight), EAtlantaCollision::Solid);
	City.AddBox(EAtlantaSurface::ShelfWhite, FVector(Center, BaseZ + SpineHeight + 2.0), FVector(12.0, Length, 4.0), EAtlantaCollision::None);
	for (const double EndSign : { -1.0, 1.0 })
	{
		City.AddBox(EAtlantaSurface::ShelfWhite, FVector(Center + FVector2D(0.0, EndSign * (HalfLength - 1.5)), BaseZ + SpineHeight * 0.5),
			FVector(GondolaDepth, 3.0, SpineHeight), EAtlantaCollision::Prop);
	}

	const EAtlantaSurface ProductSurfaces[] = {
		EAtlantaSurface::ProductRed, EAtlantaSurface::ProductYellow, EAtlantaSurface::ProductBlue,
		EAtlantaSurface::ProductGreen, EAtlantaSurface::ProductWhite };
	const int32 ProductCount = static_cast<int32>(UE_ARRAY_COUNT(ProductSurfaces));

	for (const double Side : { -1.0, 1.0 })
	{
		for (const double ShelfZ : { 15.0, 40.0, 85.0, 130.0 })
		{
			if (ShelfZ > 15.0)
			{
				City.AddBox(EAtlantaSurface::ShelfWhite, FVector(Center.X + Side * 24.0, Center.Y, BaseZ + ShelfZ - 1.5), FVector(42.0, Length - 6.0, 3.0), EAtlantaCollision::Prop);
			}
			City.AddBox(EAtlantaSurface::ProductWhite, FVector(Center.X + Side * 45.5, Center.Y, BaseZ + ShelfZ - 2.0), FVector(1.0, Length - 6.0, 4.0), EAtlantaCollision::None);

			double SlotY = -HalfLength + 6.0;
			while (true)
			{
				const float FacingWidth = Rng.FRandRange(12.f, 24.f);
				const float FacingHeight = Rng.FRandRange(14.f, 32.f);
				const int32 FacingLook = Rng.RandRange(0, ProductCount - 1);
				const bool bGap = Rng.FRand() < 0.08f;
				if (SlotY + FacingWidth > HalfLength - 6.0)
				{
					break;
				}
				if (!bGap)
				{
					City.AddBox(ProductSurfaces[FacingLook], FVector(Center.X + Side * 24.0, Center.Y + SlotY + FacingWidth * 0.5, BaseZ + ShelfZ + FacingHeight * 0.5),
						FVector(30.0, FacingWidth - 1.5, FacingHeight), EAtlantaCollision::None);
				}
				SlotY += FacingWidth;
			}
		}
	}
}

void FAtlantaCityBuilder::SpawnDoor(const FVector& HingeLocation, float Yaw, EAtlantaDoorStyle Style)
{
	// Doors are replicated gameplay actors: only the authority spawns them.
	if (!bSpawnGameplayActors)
	{
		return;
	}

	const FTransform DoorTransform(FRotator(0.f, Yaw, 0.f), HingeLocation);
	AAtlantaDoor* Door = World.SpawnActorDeferred<AAtlantaDoor>(AAtlantaDoor::StaticClass(), DoorTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Door)
	{
		UE_LOG(LogAtlantaWorld, Error, TEXT("Could not spawn a door at %s."), *HingeLocation.ToString());
		return;
	}

	Door->SetDoorStyle(Style);
	Door->FinishSpawning(DoorTransform);
}

void FAtlantaCityBuilder::SpawnLightSwitch(const FVector& Location, float Yaw, const TArray<FAtlantaRoomLight>& RoomLights)
{
	// Replicated gameplay actor like the doors: only the authority spawns it.
	if (!bSpawnGameplayActors)
	{
		return;
	}

	const FTransform SwitchTransform(FRotator(0.f, Yaw, 0.f), Location);
	AAtlantaLightSwitch* LightSwitch = World.SpawnActorDeferred<AAtlantaLightSwitch>(AAtlantaLightSwitch::StaticClass(), SwitchTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!LightSwitch)
	{
		UE_LOG(LogAtlantaWorld, Error, TEXT("Could not spawn a light switch at %s."), *Location.ToString());
		return;
	}

	LightSwitch->SetRoomLights(RoomLights);
	LightSwitch->FinishSpawning(SwitchTransform);
}

void FAtlantaCityBuilder::AddShopWindow(const FBox2D& Opening, bool bAlongX, EAtlantaSurface WallSurface, double FloorZ, double SillZ, double HeadZ, double TopZ)
{
	AddFootprintBox(WallSurface, Opening, FloorZ, SillZ);
	AddFootprintBox(WallSurface, Opening, HeadZ, TopZ);

	const FVector2D OpeningCenter = Opening.GetCenter();
	const FVector2D OpeningSize = Opening.GetSize();
	const double Span = bAlongX ? OpeningSize.X : OpeningSize.Y;
	const double FrameDepth = (bAlongX ? OpeningSize.Y : OpeningSize.X) + 4.0;
	const auto Oriented = [bAlongX](double AlongSize, double AcrossSize, double HeightSize)
	{
		return bAlongX ? FVector(AlongSize, AcrossSize, HeightSize) : FVector(AcrossSize, AlongSize, HeightSize);
	};
	const auto Shifted = [bAlongX, &OpeningCenter](double Offset)
	{
		return OpeningCenter + (bAlongX ? FVector2D(Offset, 0.0) : FVector2D(0.0, Offset));
	};

	const double PaneMidZ = (SillZ + HeadZ) * 0.5;
	City.AddBox(EAtlantaSurface::GlassDark, FVector(OpeningCenter, PaneMidZ), Oriented(Span, 5.0, HeadZ - SillZ), EAtlantaCollision::Solid);
	City.AddBox(EAtlantaSurface::Aluminum, FVector(OpeningCenter, SillZ + 4.0), Oriented(Span, FrameDepth, 8.0), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::Aluminum, FVector(OpeningCenter, HeadZ - 4.0), Oriented(Span, FrameDepth, 8.0), EAtlantaCollision::None);

	const int32 Panes = FMath::Max(1, FMath::RoundToInt(Span / 250.0));
	for (int32 PostIndex = 0; PostIndex <= Panes; ++PostIndex)
	{
		const double PostOffset = FMath::Clamp(-Span * 0.5 + PostIndex * Span / Panes, -Span * 0.5 + 4.0, Span * 0.5 - 4.0);
		City.AddBox(EAtlantaSurface::Aluminum, FVector(Shifted(PostOffset), PaneMidZ), Oriented(8.0, FrameDepth, HeadZ - SillZ), EAtlantaCollision::None);
	}
}
