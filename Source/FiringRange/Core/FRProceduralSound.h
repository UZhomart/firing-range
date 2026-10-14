// Copyright zutemiss & dshadykh. Educational project.

#pragma once

#include "CoreMinimal.h"

class USoundBase;

/**
 * Every sound the project can make.
 *
 * There is no audio file anywhere in this repository. Each entry below is a
 * waveform written by hand in FRProceduralSound.cpp: noise shaped by an
 * envelope, a filter and a few sine partials. The sounds are built the first
 * time they are asked for and kept for the rest of the run.
 */
enum class EFRSoundKind : uint8
{
	PistolShot,     // short, dry crack
	ShotgunShot,    // deeper, longer, more body
	RifleShot,      // sharp crack with a tail
	Reload,         // magazine out, pause, magazine in
	EmptyClick,     // hammer on an empty chamber
	SurfaceImpact,  // bullet into concrete or dirt
	TargetHit,      // steel plate ring
	AmmoPickup      // two rising blips
};

namespace FRSound
{
	/**
	 * Returns the sound for this kind, generating it on the first call.
	 * Never returns nullptr on a healthy engine, but every call site still
	 * checks: a silent game is better than a broken one.
	 */
	USoundBase* Get(EFRSoundKind Kind);
}
