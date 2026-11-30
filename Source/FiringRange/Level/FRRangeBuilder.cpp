// Copyright zutemiss & dshadykh. Educational project.

#include "Level/FRRangeBuilder.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"

#include "FiringRange.h"
#include "Pickups/FRAmmoPickup.h"
#include "Targets/FRMovingTarget.h"
#include "Targets/FRPatrolPath.h"
#include "Targets/FRStationaryTarget.h"

AFRRangeBuilder::AFRRangeBuilder()
{
	PrimaryActorTick.bCanEverTick = false;

	BuilderRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BuilderRoot"));
	SetRootComponent(BuilderRoot);

	// Three boards at increasing range, so the player has somewhere to warm up
	// and somewhere to be humbled.
	StationaryDistances = { 1600.0f, 2800.0f, 4000.0f };

	// Patrol lanes sit between and beyond the static boards.
	MovingDistances = { 2000.0f, 3200.0f, 4400.0f };
}

void AFRRangeBuilder::BeginPlay()
{
	Super::BeginPlay();

	// Normally the game mode has already built the range during InitGame. This
	// call covers the case of a builder dropped into a level by hand.
	BuildRange();
}

void AFRRangeBuilder::BuildRange()
{
	if (bRangeBuilt)
	{
		return;
	}

	bRangeBuilt = true;

	BuildGround();
	BuildPerimeterWalls();
	BuildRazorWire();
	BuildCellBlock();
	BuildWatchtowers();
	BuildFiringLine();
	BuildLaneDividers();
	BuildDistanceMarkers();
	BuildYardDetails();
	BuildStationarySection();
	BuildMovingSection();
	BuildAmmoCrates();
	BuildLighting();

	UE_LOG(LogFiringRange, Log, TEXT("Range built with %d targets."), SpawnedTargets.Num());
}

FTransform AFRRangeBuilder::GetPlayerSpawnTransform() const
{
	// Standing behind the firing line, looking down range. The height clears the
	// capsule half height so the character does not start inside the ground.
	return FTransform(FRotator::ZeroRotator, GetActorLocation() + FVector(-PlayerSetback, 0.0f, 100.0f));
}

UStaticMeshComponent* AFRRangeBuilder::AddBlock(
	const FVector& Location,
	const FVector& Size,
	const FLinearColor& Color,
	const FRotator& Rotation,
	bool bCollides,
	EFRBasicShape Shape)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	if (!Mesh)
	{
		return nullptr;
	}

	// Mobility has to be decided before registration. Anything created while the
	// game is running is movable by definition.
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetupAttachment(BuilderRoot);
	Mesh->RegisterComponent();

	Mesh->SetRelativeLocation(Location);
	Mesh->SetRelativeRotation(Rotation);

	FRVisual::BuildMesh(Mesh, Shape, Color, bCollides);
	Mesh->SetRelativeScale3D(FRVisual::SizeToScale(Size));

	return Mesh;
}

// -- The yard ----------------------------------------------------------------

void AFRRangeBuilder::BuildGround()
{
	const float GroundLength = RangeLength + 2000.0f;
	const float GroundCentreX = (RangeLength - 1000.0f) * 0.5f;

	// Poured concrete, not earth: the range was marked out inside a yard that
	// was already there. The slab sits below zero so its top face is the
	// walking plane exactly.
	AddBlock(
		FVector(GroundCentreX, 0.0f, -40.0f),
		FVector(GroundLength, RangeHalfWidth * 2.0f, 80.0f),
		GroundColor);

	// Apron under the firing line, a shade lighter than the rest of the yard.
	AddBlock(
		FVector(-200.0f, 0.0f, 1.0f),
		FVector(900.0f, RangeHalfWidth * 1.8f, 6.0f),
		ConcreteColor,
		FRotator::ZeroRotator,
		false);

	// Painted line nobody is allowed past, and the only bright thing down here.
	AddBlock(
		FVector(40.0f, 0.0f, 5.0f),
		FVector(16.0f, RangeHalfWidth * 1.8f, 4.0f),
		HazardColor,
		FRotator::ZeroRotator,
		false);

	UWorld* World = GetWorld();
	if (!World || GeneratedPlayerStart)
	{
		return;
	}

	// The player start is part of the range, not part of the map. Creating it
	// here is what lets the FiringRange map stay completely empty.
	const FTransform SpawnTransform = GetPlayerSpawnTransform();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	GeneratedPlayerStart = World->SpawnActor<APlayerStart>(
		APlayerStart::StaticClass(), SpawnTransform.GetLocation(), SpawnTransform.Rotator(), SpawnParams);
}

void AFRRangeBuilder::BuildPerimeterWalls()
{
	const float WallLength = RangeLength + 1400.0f;
	const float WallCentreX = (RangeLength - 700.0f) * 0.5f;
	const float WallY = RangeHalfWidth + WallThickness * 0.5f;
	const float FirstPillarX = -PlayerSetback - 400.0f;

	for (const float Side : { -1.0f, 1.0f })
	{
		// The wall itself. It also does the job the earth berms used to do,
		// which is to stop a stray round leaving the range entirely.
		AddBlock(
			FVector(WallCentreX, Side * WallY, WallHeight * 0.5f),
			FVector(WallLength, WallThickness, WallHeight),
			WallColor);

		// Buttresses every twelve metres. Without them a wall this long reads
		// as a flat grey backdrop rather than as a structure.
		for (float PillarX = FirstPillarX; PillarX < RangeLength + 700.0f; PillarX += 1200.0f)
		{
			AddBlock(
				FVector(PillarX, Side * (WallY - WallThickness * 0.5f - 40.0f), WallHeight * 0.46f),
				FVector(160.0f, 80.0f, WallHeight * 0.92f),
				WallColor,
				FRotator::ZeroRotator,
				false);
		}

		// Coping along the top, darker and a little wider than the wall.
		AddBlock(
			FVector(WallCentreX, Side * WallY, WallHeight + 24.0f),
			FVector(WallLength, WallThickness + 70.0f, 48.0f),
			ConcreteColor,
			FRotator::ZeroRotator,
			false);
	}

	// Far wall. Everything is fired towards it, so it is thicker and taller
	// than the sides.
	AddBlock(
		FVector(RangeLength + 220.0f, 0.0f, 640.0f),
		FVector(WallThickness * 1.6f, RangeHalfWidth * 2.0f + WallThickness * 2.0f, 1280.0f),
		WallColor);

	// Bullet catcher at its foot: a sloped steel plate, the one piece of this
	// place that was built for the range rather than inherited from the prison.
	AddBlock(
		FVector(RangeLength - 60.0f, 0.0f, 250.0f),
		FVector(460.0f, RangeHalfWidth * 2.0f, 34.0f),
		RustColor,
		FRotator(34.0f, 0.0f, 0.0f));

	// Wall behind the shooter, closing the yard.
	AddBlock(
		FVector(-PlayerSetback - 500.0f, 0.0f, WallHeight * 0.5f),
		FVector(WallThickness, RangeHalfWidth * 2.0f, WallHeight),
		WallColor);

	AddBlock(
		FVector(-PlayerSetback - 500.0f, 0.0f, WallHeight + 24.0f),
		FVector(WallThickness + 70.0f, RangeHalfWidth * 2.0f, 48.0f),
		ConcreteColor,
		FRotator::ZeroRotator,
		false);
}

void AFRRangeBuilder::BuildRazorWire()
{
	// Wire is carried on brackets that lean inwards over the yard, which is
	// what makes a wall read as a prison wall and not as a garden one.
	const float BracketHeight = 170.0f;
	const float WireBase = WallHeight + 70.0f;
	const float FirstX = -PlayerSetback - 500.0f;
	const float LastX = RangeLength + 700.0f;

	for (const float Side : { -1.0f, 1.0f })
	{
		const float WireY = Side * (RangeHalfWidth + WallThickness * 0.5f);

		for (float BracketX = FirstX; BracketX <= LastX; BracketX += 700.0f)
		{
			AddBlock(
				FVector(BracketX, WireY, WireBase + BracketHeight * 0.4f),
				FVector(12.0f, 12.0f, BracketHeight),
				SteelColor,
				FRotator(0.0f, 0.0f, Side * -30.0f),
				false,
				EFRBasicShape::Cylinder);
		}

		// Strands running the whole length, lying along X.
		const float RunLength = LastX - FirstX;
		const float RunCentreX = (FirstX + LastX) * 0.5f;

		for (int32 Strand = 0; Strand < 3; ++Strand)
		{
			const float Lift = 60.0f + Strand * 55.0f;

			AddBlock(
				FVector(RunCentreX, WireY - Side * (Lift * 0.5f), WireBase + Lift),
				FVector(7.0f, 7.0f, RunLength),
				SteelColor,
				FRotator(90.0f, 0.0f, 0.0f),
				false,
				EFRBasicShape::Cylinder);
		}

		// Flat discs threaded along the strands. At any real distance a row of
		// them reads as the coil of razor wire it stands in for.
		for (float CoilX = FirstX; CoilX <= LastX; CoilX += 190.0f)
		{
			AddBlock(
				FVector(CoilX, WireY - Side * 55.0f, WireBase + 115.0f),
				FVector(150.0f, 8.0f, 150.0f),
				SteelColor,
				FRotator(90.0f, 0.0f, 0.0f),
				false,
				EFRBasicShape::Cylinder);
		}
	}
}

void AFRRangeBuilder::BuildCellBlock()
{
	// Two storeys of cells down the left hand wall, looking out over the yard.
	// It is set back far enough that it never crowds the stationary lanes.
	const float BlockY = -(RangeHalfWidth - 150.0f);
	const float BlockDepth = 300.0f;
	const float CellWidth = 640.0f;
	const int32 CellCount = 6;
	const float StoreyHeight = 330.0f;
	const float BlockStartX = 500.0f;
	const float BlockLength = CellWidth * CellCount;
	const float BlockCentreX = BlockStartX + BlockLength * 0.5f;

	AddBlock(
		FVector(BlockCentreX, BlockY - BlockDepth * 0.5f, StoreyHeight),
		FVector(BlockLength, BlockDepth, StoreyHeight * 2.0f),
		CellBlockColor);

	// Flat roof with a lip, so the block is not just a box ending in nothing.
	AddBlock(
		FVector(BlockCentreX, BlockY - BlockDepth * 0.5f, StoreyHeight * 2.0f + 18.0f),
		FVector(BlockLength + 40.0f, BlockDepth + 40.0f, 36.0f),
		ConcreteColor,
		FRotator::ZeroRotator,
		false);

	// Walkway along the upper tier, with a rail the length of the run.
	AddBlock(
		FVector(BlockCentreX, BlockY + 75.0f, StoreyHeight - 12.0f),
		FVector(BlockLength, 170.0f, 24.0f),
		SteelColor);

	for (const float RailZ : { StoreyHeight + 100.0f, StoreyHeight + 50.0f })
	{
		AddBlock(
			FVector(BlockCentreX, BlockY + 155.0f, RailZ),
			FVector(9.0f, 9.0f, BlockLength),
			SteelColor,
			FRotator(90.0f, 0.0f, 0.0f),
			false,
			EFRBasicShape::Cylinder);
	}

	// Stair up to the walkway at the near end of the block.
	for (int32 Step = 0; Step < 9; ++Step)
	{
		AddBlock(
			FVector(BlockStartX - 120.0f, BlockY + 170.0f - Step * 34.0f, 18.0f + Step * 36.0f),
			FVector(240.0f, 36.0f, 18.0f),
			SteelColor,
			FRotator::ZeroRotator,
			false);
	}

	for (int32 Index = 0; Index < CellCount; ++Index)
	{
		const float CellX = BlockStartX + CellWidth * (Index + 0.5f);

		for (int32 Storey = 0; Storey < 2; ++Storey)
		{
			const float Base = Storey * StoreyHeight;

			// The dark of the cell behind the bars. Nothing is modelled inside:
			// what sells it is that the opening is black and the bars are not.
			AddBlock(
				FVector(CellX, BlockY - 20.0f, Base + 155.0f),
				FVector(380.0f, 40.0f, 250.0f),
				FLinearColor(0.02f, 0.02f, 0.025f),
				FRotator::ZeroRotator,
				false);

			// Five bars across each opening, with a rail top and bottom.
			for (int32 Bar = 0; Bar < 5; ++Bar)
			{
				AddBlock(
					FVector(CellX - 150.0f + Bar * 75.0f, BlockY + 2.0f, Base + 155.0f),
					FVector(12.0f, 12.0f, 260.0f),
					BarColor,
					FRotator::ZeroRotator,
					false,
					EFRBasicShape::Cylinder);
			}

			for (const float RailOffset : { -125.0f, 125.0f })
			{
				AddBlock(
					FVector(CellX, BlockY + 2.0f, Base + 155.0f + RailOffset),
					FVector(12.0f, 12.0f, 390.0f),
					BarColor,
					FRotator(90.0f, 0.0f, 0.0f),
					false,
					EFRBasicShape::Cylinder);
			}
		}
	}
}

void AFRRangeBuilder::BuildWatchtowers()
{
	UWorld* World = GetWorld();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const float TowerHeight = 1150.0f;
	const float TowerY = RangeHalfWidth + WallThickness + 320.0f;

	// One tower at each corner: two behind the firing line and two past the far
	// wall, so the yard is covered from both ends.
	const FVector2D Towers[] =
	{
		FVector2D(-PlayerSetback - 700.0f, -TowerY),
		FVector2D(-PlayerSetback - 700.0f,  TowerY),
		FVector2D(RangeLength + 450.0f,    -TowerY),
		FVector2D(RangeLength + 450.0f,     TowerY)
	};

	for (const FVector2D& Tower : Towers)
	{
		const FVector Base(Tower.X, Tower.Y, 0.0f);

		for (const float LegX : { -95.0f, 95.0f })
		{
			for (const float LegY : { -95.0f, 95.0f })
			{
				AddBlock(
					Base + FVector(LegX, LegY, TowerHeight * 0.5f),
					FVector(28.0f, 28.0f, TowerHeight),
					SteelColor,
					FRotator::ZeroRotator,
					true,
					EFRBasicShape::Cylinder);
			}
		}

		// Platform, cabin, glazing band, roof.
		AddBlock(Base + FVector(0.0f, 0.0f, TowerHeight + 16.0f), FVector(350.0f, 350.0f, 32.0f), ConcreteColor);
		AddBlock(Base + FVector(0.0f, 0.0f, TowerHeight + 155.0f), FVector(260.0f, 260.0f, 250.0f), CellBlockColor);

		AddBlock(
			Base + FVector(0.0f, 0.0f, TowerHeight + 200.0f),
			FVector(268.0f, 268.0f, 95.0f),
			FLinearColor(0.04f, 0.05f, 0.06f),
			FRotator::ZeroRotator,
			false);

		AddBlock(Base + FVector(0.0f, 0.0f, TowerHeight + 295.0f), FVector(340.0f, 340.0f, 26.0f), RustColor);

		// The floodlight housing, hung off the side facing the yard.
		const float Inward = Tower.Y > 0.0f ? -1.0f : 1.0f;
		const FVector HousingOffset(0.0f, Inward * 165.0f, TowerHeight + 140.0f);

		AddBlock(
			Base + HousingOffset,
			FVector(90.0f, 110.0f, 90.0f),
			FLinearColor(0.85f, 0.80f, 0.62f),
			FRotator::ZeroRotator,
			false,
			EFRBasicShape::Cylinder);

		if (!World)
		{
			continue;
		}

		// A real light in the housing, aimed at the part of the yard that tower
		// is supposed to be watching.
		const FVector LightWorld = GetActorLocation() + Base + HousingOffset;
		const FVector AimWorld = GetActorLocation() + FVector(
			Tower.X > 0.0f ? RangeLength * 0.55f : 1100.0f,
			Tower.Y * 0.1f,
			0.0f);

		if (ASpotLight* Floodlight = World->SpawnActor<ASpotLight>(
			ASpotLight::StaticClass(), LightWorld, (AimWorld - LightWorld).Rotation(), SpawnParams))
		{
			Floodlight->SetMobility(EComponentMobility::Movable);

			if (USpotLightComponent* FloodComponent = Cast<USpotLightComponent>(Floodlight->GetLightComponent()))
			{
				FloodComponent->SetIntensity(90000.0f);
				FloodComponent->SetAttenuationRadius(9000.0f);
				FloodComponent->SetInnerConeAngle(14.0f);
				FloodComponent->SetOuterConeAngle(30.0f);
				FloodComponent->SetLightColor(FLinearColor(1.0f, 0.93f, 0.76f));

				// Four shadow casting spots over a yard this size costs more
				// than it adds: the sun already draws every shadow that matters.
				FloodComponent->SetCastShadows(false);
				FloodComponent->MarkRenderStateDirty();
			}
		}
	}
}

void AFRRangeBuilder::BuildFiringLine()
{
	// Shooting bench. Low enough to see over while standing, high enough to read
	// as the line the shooter stays behind.
	AddBlock(
		FVector(90.0f, 0.0f, 50.0f),
		FVector(70.0f, RangeHalfWidth * 1.7f, 100.0f),
		ConcreteColor);

	// Canopy over the firing line, put up out of scaffold tube and sheet steel.
	const float PostHeight = 340.0f;
	const float CanopyHalfWidth = RangeHalfWidth * 0.85f;

	for (const float PostX : { 140.0f, -560.0f })
	{
		for (const float Side : { -1.0f, 1.0f })
		{
			AddBlock(
				FVector(PostX, Side * CanopyHalfWidth, PostHeight * 0.5f),
				FVector(24.0f, 24.0f, PostHeight),
				SteelColor,
				FRotator::ZeroRotator,
				true,
				EFRBasicShape::Cylinder);
		}
	}

	AddBlock(
		FVector(-210.0f, 0.0f, PostHeight + 12.0f),
		FVector(860.0f, CanopyHalfWidth * 2.0f + 60.0f, 24.0f),
		RustColor);

	// Purlins under the sheet, which is what stops the roof reading as a slab
	// floating on four poles.
	for (const float BeamX : { 100.0f, -210.0f, -520.0f })
	{
		AddBlock(
			FVector(BeamX, 0.0f, PostHeight - 16.0f),
			FVector(20.0f, CanopyHalfWidth * 2.0f, 20.0f),
			SteelColor,
			FRotator::ZeroRotator,
			false);
	}

	// Section signs hanging from the canopy, coloured to match the two halves of
	// the range so the player knows which way to look before walking up.
	AddBlock(
		FVector(150.0f, -RangeHalfWidth * 0.45f, 300.0f),
		FVector(12.0f, 520.0f, 90.0f),
		StaticSectionColor,
		FRotator::ZeroRotator,
		false);

	AddBlock(
		FVector(150.0f, RangeHalfWidth * 0.45f, 300.0f),
		FVector(12.0f, 520.0f, 90.0f),
		MovingSectionColor,
		FRotator::ZeroRotator,
		false);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Two caged bulbs under the canopy. The yard lighting is cold, so these are
	// warm on purpose: the firing point should feel like the one lit spot.
	for (const float LampY : { -RangeHalfWidth * 0.5f, RangeHalfWidth * 0.5f })
	{
		AddBlock(
			FVector(-210.0f, LampY, PostHeight - 40.0f),
			FVector(50.0f, 50.0f, 34.0f),
			FLinearColor(0.90f, 0.82f, 0.58f),
			FRotator::ZeroRotator,
			false,
			EFRBasicShape::Cylinder);

		if (APointLight* Lamp = World->SpawnActor<APointLight>(
			APointLight::StaticClass(),
			GetActorLocation() + FVector(-210.0f, LampY, PostHeight - 60.0f),
			FRotator::ZeroRotator,
			SpawnParams))
		{
			Lamp->SetMobility(EComponentMobility::Movable);

			if (UPointLightComponent* LampComponent = Cast<UPointLightComponent>(Lamp->GetLightComponent()))
			{
				LampComponent->SetIntensity(14000.0f);
				LampComponent->SetAttenuationRadius(1400.0f);
				LampComponent->SetLightColor(FLinearColor(1.0f, 0.86f, 0.64f));
				LampComponent->SetCastShadows(false);
				LampComponent->MarkRenderStateDirty();
			}
		}
	}
}

void AFRRangeBuilder::BuildLaneDividers()
{
	const float FenceLength = RangeLength - 1200.0f;
	const float FenceStartX = 600.0f;
	const float FenceCentreX = FenceStartX + FenceLength * 0.5f;
	const float FenceHeight = 200.0f;

	// Chain link between the lanes instead of concrete walls: it divides the
	// yard up without hiding what is moving in the next lane.
	const float FencePositions[] = { 0.0f, -RangeHalfWidth * 0.45f, -RangeHalfWidth * 0.9f };

	for (const float PositionY : FencePositions)
	{
		for (float PostX = FenceStartX; PostX <= FenceStartX + FenceLength; PostX += 800.0f)
		{
			AddBlock(
				FVector(PostX, PositionY, FenceHeight * 0.5f),
				FVector(16.0f, 16.0f, FenceHeight),
				SteelColor,
				FRotator::ZeroRotator,
				true,
				EFRBasicShape::Cylinder);
		}

		for (const float RailZ : { FenceHeight, FenceHeight * 0.55f })
		{
			AddBlock(
				FVector(FenceCentreX, PositionY, RailZ),
				FVector(11.0f, 11.0f, FenceLength),
				SteelColor,
				FRotator(90.0f, 0.0f, 0.0f),
				false,
				EFRBasicShape::Cylinder);
		}

		// Concrete kerb at the foot of the fence. Low enough to step over, which
		// is what the lane dividers were before and should stay.
		AddBlock(
			FVector(FenceCentreX, PositionY, 20.0f),
			FVector(FenceLength, 28.0f, 40.0f),
			ConcreteColor);
	}
}

void AFRRangeBuilder::BuildDistanceMarkers()
{
	// A post every ten metres along both walls. Height steps up with distance,
	// which turns the row into a ruler the player can read at a glance.
	for (int32 Metres = 10; Metres * 100 < RangeLength; Metres += 10)
	{
		const float MarkerX = static_cast<float>(Metres * 100);
		const float MarkerHeight = 90.0f + Metres * 2.0f;

		for (const float Side : { -1.0f, 1.0f })
		{
			AddBlock(
				FVector(MarkerX, Side * (RangeHalfWidth - 40.0f), MarkerHeight * 0.5f),
				FVector(18.0f, 18.0f, MarkerHeight),
				ConcreteColor,
				FRotator::ZeroRotator,
				false);

			// Painted cap, so the marker is visible against the wall behind it.
			AddBlock(
				FVector(MarkerX, Side * (RangeHalfWidth - 40.0f), MarkerHeight + 10.0f),
				FVector(26.0f, 26.0f, 20.0f),
				HazardColor,
				FRotator::ZeroRotator,
				false);
		}
	}
}

void AFRRangeBuilder::BuildYardDetails()
{
	const float BackWallX = -PlayerSetback - 500.0f;

	// Barred gate in the back wall, the way the guards come out to the range.
	AddBlock(
		FVector(BackWallX + 50.0f, -700.0f, 175.0f),
		FVector(50.0f, 340.0f, 350.0f),
		RustColor,
		FRotator::ZeroRotator,
		false);

	for (int32 Bar = 0; Bar < 6; ++Bar)
	{
		AddBlock(
			FVector(BackWallX + 82.0f, -700.0f - 140.0f + Bar * 56.0f, 175.0f),
			FVector(13.0f, 13.0f, 340.0f),
			BarColor,
			FRotator::ZeroRotator,
			false,
			EFRBasicShape::Cylinder);
	}

	// Concrete barriers stacked beside the firing point, the sort that end up
	// anywhere a range is improvised inside somewhere else.
	const float BarrierY[] = { -RangeHalfWidth * 0.78f, RangeHalfWidth * 0.78f };

	for (const float Side : BarrierY)
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			AddBlock(
				FVector(-120.0f + Index * 190.0f, Side, 55.0f),
				FVector(170.0f, 60.0f, 110.0f),
				ConcreteColor,
				FRotator(0.0f, Index * 4.0f, 0.0f));
		}
	}

	// Oil drums against the right hand wall, where nothing is ever shot at.
	for (int32 Drum = 0; Drum < 5; ++Drum)
	{
		AddBlock(
			FVector(900.0f + Drum * 460.0f, RangeHalfWidth - 150.0f, 44.0f),
			FVector(58.0f, 58.0f, 88.0f),
			Drum % 2 == 0 ? RustColor : CellBlockColor,
			FRotator(0.0f, Drum * 11.0f, 0.0f),
			true,
			EFRBasicShape::Cylinder);
	}

	// Bench against the back wall, facing down range.
	AddBlock(FVector(BackWallX + 160.0f, 760.0f, 44.0f), FVector(70.0f, 420.0f, 16.0f), SteelColor);

	for (const float LegY : { 600.0f, 920.0f })
	{
		AddBlock(
			FVector(BackWallX + 160.0f, LegY, 20.0f),
			FVector(50.0f, 14.0f, 40.0f),
			SteelColor,
			FRotator::ZeroRotator,
			false);
	}
}

// -- Targets -----------------------------------------------------------------

void AFRRangeBuilder::BuildStationarySection()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Two lanes on the left half of the range, one board per distance in each.
	const float LaneOffsets[] = { -RangeHalfWidth * 0.22f, -RangeHalfWidth * 0.67f };

	for (const float Distance : StationaryDistances)
	{
		for (const float LaneY : LaneOffsets)
		{
			const FVector Location = GetActorLocation() + FVector(Distance, LaneY, 0.0f);

			// Yaw of 180 turns the board around to face back down the range at
			// the shooter, because a target is built facing its own forward axis.
			AFRStationaryTarget* Target = World->SpawnActor<AFRStationaryTarget>(
				AFRStationaryTarget::StaticClass(), Location, FRotator(0.0f, 180.0f, 0.0f), SpawnParams);

			if (Target)
			{
				SpawnedTargets.Add(Target);
			}
		}
	}
}

void AFRRangeBuilder::BuildMovingSection()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// One pattern per lane, so a single walk down the range shows all three.
	const EFRTargetMotion Patterns[] =
	{
		EFRTargetMotion::PathPingPong,
		EFRTargetMotion::PathLoop,
		EFRTargetMotion::RandomStrafe
	};

	const float LaneCentreY = RangeHalfWidth * 0.5f;
	const float LaneHalfSpan = RangeHalfWidth * 0.38f;

	for (int32 Index = 0; Index < MovingDistances.Num(); ++Index)
	{
		const float Distance = MovingDistances[Index];
		const FVector PathOrigin = GetActorLocation() + FVector(Distance, LaneCentreY, 0.0f);

		AFRPatrolPath* Path = World->SpawnActor<AFRPatrolPath>(
			AFRPatrolPath::StaticClass(), PathOrigin, FRotator::ZeroRotator, SpawnParams);

		if (!Path)
		{
			continue;
		}

		// A route that crosses the lane from side to side, bowed slightly down
		// range in the middle so the target also changes distance as it travels.
		const TArray<FVector> Points =
		{
			FVector(0.0f, -LaneHalfSpan, 0.0f),
			FVector(160.0f, 0.0f, 0.0f),
			FVector(0.0f, LaneHalfSpan, 0.0f)
		};

		Path->SetPathPoints(Points, false);

		// Deferred spawning: the AI controller possesses the pawn while it is
		// being created and reads the route straight away, so the route has to be
		// set before the pawn finishes spawning.
		const FTransform TargetTransform(FRotator(0.0f, 180.0f, 0.0f), Path->GetLocationAtDistance(0.0f));

		AFRMovingTarget* Target = World->SpawnActorDeferred<AFRMovingTarget>(
			AFRMovingTarget::StaticClass(),
			TargetTransform,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

		if (!Target)
		{
			continue;
		}

		Target->SetPatrolPath(Path);
		Target->SetMotionType(Patterns[Index % UE_ARRAY_COUNT(Patterns)]);
		Target->FinishSpawning(TargetTransform);

		SpawnedTargets.Add(Target);
	}
}

void AFRRangeBuilder::BuildAmmoCrates()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// One crate per ammunition family, lined up behind the firing line where the
	// player walks past them on the way to the bench.
	struct FCrateLayout
	{
		EFRAmmoType AmmoType;
		int32 Amount;
		float OffsetY;
	};

	const FCrateLayout Crates[] =
	{
		{ EFRAmmoType::Pistol, 45, -520.0f },
		{ EFRAmmoType::Shell,  18,    0.0f },
		{ EFRAmmoType::Rifle,  15,  520.0f }
	};

	for (const FCrateLayout& Layout : Crates)
	{
		// 260 rather than 120: at 120 the crate was 120 cm from the spawn point,
		// inside the 95 cm pickup radius plus the 38 cm capsule, so the player
		// collected it on spawn and after every restart.
		const FVector Location = GetActorLocation() + FVector(-PlayerSetback + 260.0f, Layout.OffsetY, 0.0f);

		AFRAmmoPickup* Pickup = World->SpawnActor<AFRAmmoPickup>(
			AFRAmmoPickup::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams);

		if (Pickup)
		{
			Pickup->Configure(Layout.AmmoType, Layout.Amount);
		}
	}
}

// -- Lighting ----------------------------------------------------------------

void AFRRangeBuilder::BuildLighting()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Afternoon sun, low enough to model the yard.
	//
	// An earlier version kept this light weak and nearly overhead so the walls
	// would not throw half the range into shadow. The cost was the whole
	// picture: with the sky light doing all the work and sky light casting no
	// shadows, every surface was lit identically and the yard read as a flat
	// grey cut-out. A real sun with real shadows is what gives it depth, and
	// 48 degrees still leaves the boards down range readable.
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
		ADirectionalLight::StaticClass(), FVector(0.0f, 0.0f, 1200.0f), FRotator(-48.0f, 135.0f, 0.0f), SpawnParams))
	{
		// ALight exposes mobility directly. It has to be movable because the actor
		// is created after the level has already been loaded.
		Sun->SetMobility(EComponentMobility::Movable);

		if (UDirectionalLightComponent* SunComponent = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			SunComponent->SetIntensity(6.5f);
			SunComponent->SetLightColor(FLinearColor(0.99f, 0.96f, 0.89f));

			// Shadows are the point of this light. Four cascades spread over the
			// length of the range keep them sharp at the firing line and still
			// present against the far wall, where one cascade would have smeared
			// them into nothing.
			SunComponent->SetCastShadows(true);
			SunComponent->DynamicShadowDistanceMovableLight = 22000.0f;
			SunComponent->DynamicShadowCascades = 4;
			SunComponent->CascadeDistributionExponent = 2.4f;

			// Marks this light as the one the atmosphere scatters, which is what
			// produces the sky colour and the horizon.
			SunComponent->bAtmosphereSunLight = true;
			SunComponent->MarkRenderStateDirty();
		}
	}

	// Atmosphere. Without it the sky is a flat void and the sky light below has
	// nothing to capture.
	World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);

	// Sky light in real time capture mode: it samples the atmosphere every frame
	// and turns it into ambient light. It fills the shadows the sun leaves so
	// they read as shade rather than as holes, and nothing more than that: turn
	// it up and it flattens everything the sun just modelled.
	if (ASkyLight* SkyLight = World->SpawnActor<ASkyLight>(
		ASkyLight::StaticClass(), FVector(0.0f, 0.0f, 900.0f), FRotator::ZeroRotator, SpawnParams))
	{
		// ASkyLight is an AInfo and has no mobility of its own, so the mobility is
		// set on its component instead.
		if (USkyLightComponent* SkyComponent = SkyLight->GetLightComponent())
		{
			SkyComponent->SetMobility(EComponentMobility::Movable);
			SkyComponent->bRealTimeCapture = true;
			SkyComponent->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			SkyComponent->SetIntensity(0.95f);
			SkyComponent->MarkRenderStateDirty();
		}
	}

	// Fog, thin. It is here to push the far wall behind the targets rather than
	// on top of them, and for nothing else: at the density this started with it
	// drained the colour out of everything past the firing line.
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
		AExponentialHeightFog::StaticClass(), FVector(0.0f, 0.0f, -200.0f), FRotator::ZeroRotator, SpawnParams))
	{
		if (UExponentialHeightFogComponent* FogComponent = Fog->GetComponent())
		{
			FogComponent->SetMobility(EComponentMobility::Movable);
			FogComponent->SetFogDensity(0.007f);
			FogComponent->SetFogHeightFalloff(0.22f);
			FogComponent->SetFogInscatteringColor(FLinearColor(0.42f, 0.47f, 0.56f));
			FogComponent->MarkRenderStateDirty();
		}
	}

	// Post processing.
	//
	// Without a volume the scene renders with the engine defaults, which are
	// neutral by design. Neutral is the wrong choice here: there is not one
	// texture in this project, so contact shadows and contrast are the only
	// cues left that tell a crate from the ground it stands on.
	if (APostProcessVolume* PostProcess = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams))
	{
		// Unbound: the volume has no brush of its own, so it applies to the
		// whole level instead of to a shape the player can walk out of.
		PostProcess->bUnbound = true;
		PostProcess->BlendWeight = 1.0f;

		FPostProcessSettings& Settings = PostProcess->Settings;

		// Ambient occlusion does the job textures would otherwise do: it darkens
		// the crease where two surfaces meet, which is what makes a crate sit on
		// the ground rather than float above it.
		Settings.bOverride_AmbientOcclusionIntensity = true;
		Settings.AmbientOcclusionIntensity = 0.75f;
		Settings.bOverride_AmbientOcclusionRadius = true;
		Settings.AmbientOcclusionRadius = 130.0f;
		Settings.bOverride_AmbientOcclusionPower = true;
		Settings.AmbientOcclusionPower = 2.2f;

		// A little more contrast and colour than neutral, so that the grey of
		// the walls separates from the grey of the yard.
		Settings.bOverride_ColorContrast = true;
		Settings.ColorContrast = FVector4(1.10f, 1.10f, 1.12f, 1.0f);
		Settings.bOverride_ColorSaturation = true;
		Settings.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.0f);

		Settings.bOverride_BloomIntensity = true;
		Settings.BloomIntensity = 0.45f;
	}
}
