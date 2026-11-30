// Copyright zutemiss & dshadykh. Educational project.

#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"

#include "FRSoundWave.generated.h"

/**
 * One finished sound, as normalised float samples in the range [-1, 1].
 *
 * Float because that is what the audio mixer works in: handing it floats saves
 * a conversion on every callback. Shared, because one buffer serves every
 * playback of that sound for the rest of the run.
 */
using FFRPcmBuffer = TSharedPtr<TArray<float>, ESPMode::ThreadSafe>;

/**
 * A sound the game synthesised, in the only shape Unreal will actually play.
 *
 * A plain USoundWave carries its audio as cooked, compressed data produced by
 * the editor. A wave built while the game runs has none of that, so the audio
 * mixer has nothing to decode and the sound comes out silent - which is what
 * happened here until this class existed.
 *
 * USoundWaveProcedural is the supported way in: the mixer asks the wave for a
 * generator, and pulls samples from that generator while the sound plays. One
 * generator is built per playing source, which is what makes a single wave
 * safe to fire twice in a row, or twice at once: the read position lives on
 * the generator, not on the wave, so no two shots eat each other's samples.
 */
UCLASS()
class UFRSoundWave : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	/**
	 * Points the wave at a finished block of samples.
	 *
	 * The buffer is not copied. Every generator this wave hands out keeps a
	 * reference to it, so it outlives the sounds playing from it.
	 */
	void SetPcm(const FFRPcmBuffer& InPcm, int32 InSampleRate);

	//~ Begin USoundBase interface.
	virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;
	//~ End USoundBase interface.

private:
	/** The whole sound, shared with every generator reading from it. */
	FFRPcmBuffer Pcm;
};
