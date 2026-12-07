#include "AtlantaCityLayout.h"

#define LOCTEXT_NAMESPACE "AtlantaCityLayout"

namespace
{
	/** Parcel from lot-local corners: (South, West) to (North, East). */
	FAtlantaParcel MakeParcel(float South, float West, float North, float East, EAtlantaBuildingKind Kind,
		float Height = 0.f, const TCHAR* Sign = TEXT(""))
	{
		FAtlantaParcel Parcel;
		Parcel.Rect = FBox2D(FVector2D(South, West), FVector2D(North, East));
		Parcel.Kind = Kind;
		Parcel.Height = Height;
		Parcel.SignText = Sign;
		return Parcel;
	}
}

FVector2D FAtlantaCityLayout::GetBlockCenter(int32 Row, int32 Col) const
{
	const float BlockPitch = GetPitch();
	return FVector2D(((Rows - 1) * 0.5f - Row) * BlockPitch, (Col - (Cols - 1) * 0.5f) * BlockPitch);
}

FBox2D FAtlantaCityLayout::GetPlatformRect(int32 Row, int32 Col) const
{
	const FVector2D Center = GetBlockCenter(Row, Col);
	const FVector2D HalfSize(PlatformSize * 0.5f, PlatformSize * 0.5f);
	return FBox2D(Center - HalfSize, Center + HalfSize);
}

FBox2D FAtlantaCityLayout::GetLotRect(int32 Row, int32 Col) const
{
	const FVector2D Center = GetBlockCenter(Row, Col);
	const FVector2D HalfSize(GetHalfLot(), GetHalfLot());
	return FBox2D(Center - HalfSize, Center + HalfSize);
}

float FAtlantaCityLayout::GetNorthSouthStreetY(int32 Index) const
{
	return (Index - Cols * 0.5f) * GetPitch();
}

float FAtlantaCityLayout::GetEastWestStreetX(int32 Index) const
{
	return (Rows * 0.5f - Index) * GetPitch();
}

FBox2D FAtlantaCityLayout::GetPlayableBounds() const
{
	const float HalfX = Rows * 0.5f * GetPitch() + RoadWidth * 0.5f;
	const float HalfY = Cols * 0.5f * GetPitch() + RoadWidth * 0.5f;
	return FBox2D(FVector2D(-HalfX, -HalfY), FVector2D(HalfX, HalfY));
}

const FAtlantaBlockPlan* FAtlantaCityLayout::FindBlock(int32 Row, int32 Col) const
{
	return Blocks.FindByPredicate([Row, Col](const FAtlantaBlockPlan& Plan)
	{
		return Plan.Row == Row && Plan.Col == Col;
	});
}

FAtlantaLocationInfo FAtlantaCityLayout::DescribeLocation(const FVector& WorldLocation) const
{
	FAtlantaLocationInfo Info;
	Info.District = FText::FromString(DistrictName);
	if (NorthSouthStreets.IsEmpty() || EastWestStreets.IsEmpty())
	{
		return Info;
	}

	int32 NearestNS = 0;
	double NearestNSDistance = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < NorthSouthStreets.Num(); ++Index)
	{
		const double Distance = FMath::Abs(WorldLocation.Y - GetNorthSouthStreetY(Index));
		if (Distance < NearestNSDistance)
		{
			NearestNSDistance = Distance;
			NearestNS = Index;
		}
	}

	int32 NearestEW = 0;
	double NearestEWDistance = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < EastWestStreets.Num(); ++Index)
	{
		const double Distance = FMath::Abs(WorldLocation.X - GetEastWestStreetX(Index));
		if (Distance < NearestEWDistance)
		{
			NearestEWDistance = Distance;
			NearestEW = Index;
		}
	}

	// Inside an intersection or on one of its four corners, name both streets.
	const double CornerReach = RoadWidth * 0.5 + SidewalkWidth;
	if (NearestNSDistance <= CornerReach && NearestEWDistance <= CornerReach)
	{
		Info.Street = FText::Format(LOCTEXT("Intersection", "{0} & {1}"),
			FText::FromString(NorthSouthStreets[NearestNS]), FText::FromString(EastWestStreets[NearestEW]));
	}
	else
	{
		Info.Street = FText::FromString(NearestNSDistance <= NearestEWDistance ? NorthSouthStreets[NearestNS] : EastWestStreets[NearestEW]);
	}

	return Info;
}

FAtlantaCityLayout FAtlantaCityLayout::MakeDowntown()
{
	using K = EAtlantaBuildingKind;

	FAtlantaCityLayout Downtown;
	Downtown.DistrictName = TEXT("Downtown");
	Downtown.Seed = 1837;
	Downtown.Rows = 3;
	Downtown.Cols = 3;
	Downtown.NorthSouthStreets = { TEXT("Spring St"), TEXT("Peachtree St"), TEXT("Courtland St"), TEXT("Piedmont Ave") };
	Downtown.EastWestStreets = { TEXT("Baker St"), TEXT("Ellis St"), TEXT("Auburn Ave"), TEXT("Edgewood Ave") };

	auto AddBlock = [&Downtown](int32 Row, int32 Col, TArray<FAtlantaParcel> BlockParcels)
	{
		FAtlantaBlockPlan& Plan = Downtown.Blocks.AddDefaulted_GetRef();
		Plan.Row = Row;
		Plan.Col = Col;
		Plan.Parcels = MoveTemp(BlockParcels);
	};

	const float L = Downtown.GetHalfLot(); // 4000: lot corners are +-L

	// North row: older brick fabric in the west, the skyline-defining towers in the middle and east.
	AddBlock(0, 0, {
		MakeParcel(1000, -L, L, -500, K::BrickBuilding, 2800),
		MakeParcel(1000, -500, L, L, K::StoneOffice, 4600),
		MakeParcel(-L, -L, -600, 800, K::BrickWithWaterTower, 1800),
		MakeParcel(-L, 800, -600, L, K::BrickBuilding, 3600) });
	AddBlock(0, 1, {
		MakeParcel(-L, -L, L, L, K::Plaza),
		MakeParcel(-2600, -2600, 2600, 2600, K::CrownTower, 23000) });
	AddBlock(0, 2, {
		MakeParcel(-L, -L, L, L, K::Plaza),
		MakeParcel(300, -3700, 3700, -300, K::CylinderTower, 21000),
		MakeParcel(-3800, 200, -200, 3800, K::GlassTower, 12500) });

	// Middle row: the spawn block with the enterable store on Peachtree St, the park, an office pair.
	AddBlock(1, 0, {
		MakeParcel(1400, 2400, L, L, K::ConvenienceStore, 450, TEXT("PEACH STATE MART")),
		MakeParcel(1400, -L, L, 1800, K::BrickBuilding, 1400),
		MakeParcel(-300, 2200, 1400, L, K::ShopRow, 800, TEXT("FIVE POINTS BARBERSHOP")),
		MakeParcel(-300, -L, 1400, 2200, K::BrickBuilding, 1800),
		MakeParcel(-L, -1600, -300, L, K::ParkingDeck, 915),
		MakeParcel(-L, -L, -300, -1900, K::BrickBuilding, 2200) });
	AddBlock(1, 1, {
		MakeParcel(-L, -L, L, L, K::Park) });
	AddBlock(1, 2, {
		MakeParcel(-3800, -3800, 3800, 200, K::SteppedTower, 15500),
		MakeParcel(-3800, 800, 3800, 3800, K::StoneOffice, 3200) });

	// South row: lower mid-rise blocks, surface parking, the civic dome.
	AddBlock(2, 0, {
		MakeParcel(1200, -L, L, 0, K::BrickBuilding, 2400),
		MakeParcel(1200, 400, L, L, K::BrickBuilding, 1600),
		MakeParcel(-L, -L, -1200, -400, K::BrickWithWaterTower, 3000),
		MakeParcel(-L, 0, -1200, L, K::StoneOffice, 2000) });
	AddBlock(2, 1, {
		MakeParcel(0, -L, L, L, K::SurfaceParking),
		MakeParcel(-L, -L, -600, -200, K::GlassTower, 6000),
		MakeParcel(-L, 200, -600, L, K::BrickBuilding, 2600) });
	AddBlock(2, 2, {
		MakeParcel(-L, -L, L, L, K::Plaza),
		MakeParcel(-2400, -2800, 2400, 2800, K::CivicDome, 2400) });

	// Spawn line on the Peachtree St sidewalk in front of the shops, facing north:
	// the store is ahead on the left. Z leaves room for the capsule (half height 90) above the curb.
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector SpawnLocation(-1500.f + 300.f * Index, -6250.f, Downtown.CurbHeight + 100.f);
		Downtown.SpawnPoints.Add(FTransform(FRotator::ZeroRotator, SpawnLocation));
	}

	return Downtown;
}

#undef LOCTEXT_NAMESPACE
