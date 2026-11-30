// Copyright zutemiss & dshadykh. Educational project.

#include "Core/FRSoundWave.h"

#include "Sound/SoundGenerator.h"

namespace
{
	/**
	 * Reads one playback of a finished sound out to the mixer.
	 *
	 * The mixer builds one of these per playing source and throws it away when
	 * the source ends, so everything that changes while a sound plays - the
	 * read position, whether it has run out - lives here rather than on the
	 * wave. That is what lets one wave be fired again before the last shot has
	 * finished without the two of them fighting over the same cursor.
	 *
	 * Every method below runs on the audio generator thread, never on the game
	 * thread.
	 */
	class FFRPcmGenerator : public ISoundGenerator
	{
	public:
		explicit FFRPcmGenerator(const FFRPcmBuffer& InPcm)
			: Pcm(InPcm)
		{
		}

		//~ Begin ISoundGenerator interface.
		virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
		{
			const int32 Available = Pcm.IsValid() ? Pcm->Num() : 0;
			const int32 Remaining = Available - Cursor;

			if (Remaining <= 0)
			{
				bFinished = true;
				return 0;
			}

			const int32 Count = FMath::Min(NumSamples, Remaining);
			FMemory::Memcpy(OutAudio, Pcm->GetData() + Cursor, Count * sizeof(float));
			Cursor += Count;

			// Saying so now rather than waiting to be asked for more costs the
			// sound nothing: the mixer plays out everything already queued
			// before it retires the source.
			bFinished = (Cursor >= Available);

			return Count;
		}

		/**
		 * How much one callback may produce.
		 *
		 * This matters more than it looks. The default is 1024 samples, and
		 * anything the mixer asked for beyond that is filled with silence - so
		 * a sound whose samples are all sitting ready in memory would still be
		 * handed over in slivers, with gaps punched through it, arriving late
		 * and stretched out. There is no reason to hold back here, so the
		 * answer is whatever was asked for.
		 */
		virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override
		{
			return TNumericLimits<int32>::Max();
		}

		virtual bool IsFinished() const override
		{
			return bFinished;
		}
		//~ End ISoundGenerator interface.

	private:
		/** The whole sound, shared with the wave and every other playback. */
		FFRPcmBuffer Pcm;

		/** How far into Pcm this playback has read. */
		int32 Cursor = 0;

		/** Set once the last sample has been handed over. */
		bool bFinished = false;
	};
}

void UFRSoundWave::SetPcm(const FFRPcmBuffer& InPcm, int32 InSampleRate)
{
	Pcm = InPcm;

	const int32 SampleCount = Pcm.IsValid() ? Pcm->Num() : 0;

	SetSampleRate(InSampleRate);
	NumChannels = 1;
	TotalSamples = SampleCount;
	SoundGroup = SOUNDGROUP_Effects;
	bLooping = false;

	// Without a duration the mixer treats a procedural wave as endless and the
	// active sound never retires, so every shot would leak a voice.
	Duration = (InSampleRate > 0) ? (SampleCount / static_cast<float>(InSampleRate)) : 0.0f;
}

ISoundGeneratorPtr UFRSoundWave::CreateSoundGenerator(const FSoundGeneratorInitParams& InParams)
{
	return MakeShared<FFRPcmGenerator, ESPMode::ThreadSafe>(Pcm);
}
