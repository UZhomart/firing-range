// Copyright zutemiss & dshadykh. Educational project.

#include "Core/FRProceduralSound.h"

#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"

#include "FiringRange.h"

// A gunshot is not a musical note. It is a burst of noise that starts loud and
// dies fast, with a low thump underneath from the air the barrel moved. That is
// the whole recipe, and it is why these sounds need no files: noise, an
// envelope, a filter, and a couple of sine partials where metal rings.

namespace
{
	/** CD quality. Mono: these are point effects in a 3D world, not music. */
	constexpr int32 SampleRate = 44100;

	/**
	 * Deterministic noise.
	 *
	 * FMath::FRand would do, but then the pistol would sound slightly different
	 * in every session, and a bug in the envelope would be hard to hear twice.
	 * A fixed sequence makes the result reproducible.
	 */
	struct FNoise
	{
		uint32 State;

		explicit FNoise(uint32 Seed)
			: State(Seed)
		{
		}

		/** Next sample in [-1, 1]. */
		float Next()
		{
			State = State * 1664525u + 1013904223u;
			return static_cast<float>(static_cast<int32>(State >> 9) - 4194304) / 4194304.0f;
		}
	};

	/**
	 * One-pole low pass. Coefficient from the cutoff, the usual exponential
	 * form: a sample moves towards the input by a fraction each step.
	 */
	struct FLowPass
	{
		float Value = 0.0f;
		float Alpha = 1.0f;

		explicit FLowPass(float CutoffHz)
		{
			Alpha = 1.0f - FMath::Exp(-2.0f * PI * CutoffHz / SampleRate);
		}

		float Process(float In)
		{
			Value += (In - Value) * Alpha;
			return Value;
		}
	};

	/** High pass built from the low pass: what the low pass throws away. */
	struct FHighPass
	{
		FLowPass Low;

		explicit FHighPass(float CutoffHz)
			: Low(CutoffHz)
		{
		}

		float Process(float In)
		{
			return In - Low.Process(In);
		}
	};

	/** Attack then exponential decay, both in seconds of elapsed time. */
	float Envelope(float Time, float Attack, float Decay)
	{
		if (Time < 0.0f)
		{
			return 0.0f;
		}
		if (Time < Attack)
		{
			return Time / Attack;
		}
		return FMath::Exp(-(Time - Attack) / Decay);
	}

	float Frames(float Seconds)
	{
		return Seconds * SampleRate;
	}

	// -- The sounds themselves ------------------------------------------------

	/**
	 * Gunshot. Three layers:
	 *   crack - bright noise, gone in a blink, this is the "snap"
	 *   body  - the same noise filtered down, this is the "boom"
	 *   thump - a falling sine, the pressure wave you feel more than hear
	 */
	void BuildShot(TArray<float>& Out, float Seconds, float BodyCutoff, float ThumpHz, float BodyDecay, uint32 Seed)
	{
		const int32 Count = FMath::RoundToInt(Frames(Seconds));
		Out.SetNumUninitialized(Count);

		FNoise Noise(Seed);
		FLowPass Body(BodyCutoff);
		FHighPass Crack(2200.0f);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Time = Index / static_cast<float>(SampleRate);
			const float Raw = Noise.Next();

			const float CrackPart = Crack.Process(Raw) * Envelope(Time, 0.0005f, 0.018f) * 0.9f;
			const float BodyPart = Body.Process(Raw) * Envelope(Time, 0.001f, BodyDecay) * 1.0f;
			const float ThumpPart = FMath::Sin(2.0f * PI * ThumpHz * Time) * Envelope(Time, 0.002f, BodyDecay * 1.6f) * 0.55f;

			Out[Index] = CrackPart + BodyPart + ThumpPart;
		}
	}

	/** A single mechanical click: a very short noise burst, filtered bright. */
	void AddClick(TArray<float>& Out, float AtSeconds, float Decay, float Cutoff, float Gain, uint32 Seed)
	{
		const int32 Start = FMath::RoundToInt(Frames(AtSeconds));
		FNoise Noise(Seed);
		FHighPass Shape(Cutoff);

		for (int32 Index = Start; Index < Out.Num(); ++Index)
		{
			const float Time = (Index - Start) / static_cast<float>(SampleRate);
			const float Value = Shape.Process(Noise.Next()) * Envelope(Time, 0.0003f, Decay) * Gain;
			Out[Index] += Value;

			if (Time > Decay * 8.0f)
			{
				break;
			}
		}
	}

	/** Magazine out, a beat of nothing, magazine in, bolt home. */
	void BuildReload(TArray<float>& Out)
	{
		Out.Init(0.0f, FMath::RoundToInt(Frames(0.75f)));

		AddClick(Out, 0.00f, 0.030f, 1500.0f, 0.70f, 11u);  // catch releases
		AddClick(Out, 0.09f, 0.045f, 900.0f, 0.55f, 23u);   // magazine clears
		AddClick(Out, 0.42f, 0.035f, 1200.0f, 0.80f, 37u);  // magazine seats
		AddClick(Out, 0.55f, 0.025f, 2000.0f, 0.75f, 53u);  // bolt home
	}

	/** Firing pin on nothing. One dry click, no body at all. */
	void BuildEmptyClick(TArray<float>& Out)
	{
		Out.Init(0.0f, FMath::RoundToInt(Frames(0.12f)));
		AddClick(Out, 0.0f, 0.012f, 2600.0f, 0.85f, 71u);
	}

	/** Bullet into concrete: a spit of grit, over almost before it starts. */
	void BuildSurfaceImpact(TArray<float>& Out)
	{
		const int32 Count = FMath::RoundToInt(Frames(0.16f));
		Out.SetNumUninitialized(Count);

		FNoise Noise(97u);
		FLowPass Body(2600.0f);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Time = Index / static_cast<float>(SampleRate);
			Out[Index] = Body.Process(Noise.Next()) * Envelope(Time, 0.0008f, 0.035f) * 0.85f;
		}
	}

	/**
	 * Steel plate. Metal rings at frequencies that are not musical multiples of
	 * each other, which is exactly why it sounds like metal and not like a note.
	 */
	void BuildTargetHit(TArray<float>& Out)
	{
		const int32 Count = FMath::RoundToInt(Frames(0.60f));
		Out.SetNumUninitialized(Count);

		const float Partials[] = { 735.0f, 1183.0f, 1897.0f, 2971.0f };
		const float Decays[] = { 0.34f, 0.22f, 0.15f, 0.08f };
		const float Gains[] = { 0.50f, 0.34f, 0.22f, 0.14f };

		FNoise Noise(131u);
		FHighPass Strike(1800.0f);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Time = Index / static_cast<float>(SampleRate);

			// The hit itself: the hammer touching the plate.
			float Value = Strike.Process(Noise.Next()) * Envelope(Time, 0.0004f, 0.010f) * 0.55f;

			// The ring that follows.
			for (int32 P = 0; P < UE_ARRAY_COUNT(Partials); ++P)
			{
				Value += FMath::Sin(2.0f * PI * Partials[P] * Time) * Envelope(Time, 0.001f, Decays[P]) * Gains[P];
			}

			Out[Index] = Value;
		}
	}

	/** Two rising blips: the universal "you picked something up". */
	void BuildAmmoPickup(TArray<float>& Out)
	{
		const int32 Count = FMath::RoundToInt(Frames(0.26f));
		Out.SetNumUninitialized(Count);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Time = Index / static_cast<float>(SampleRate);

			const float First = FMath::Sin(2.0f * PI * 660.0f * Time) * Envelope(Time, 0.004f, 0.045f);
			const float Second = FMath::Sin(2.0f * PI * 990.0f * (Time - 0.09f)) * Envelope(Time - 0.09f, 0.004f, 0.060f);

			Out[Index] = (First + Second) * 0.45f;
		}
	}

	/** Dispatch: build the float waveform for one kind. */
	void BuildWaveform(EFRSoundKind Kind, TArray<float>& Out)
	{
		switch (Kind)
		{
		case EFRSoundKind::PistolShot:
			BuildShot(Out, 0.26f, 1500.0f, 92.0f, 0.055f, 7u);
			break;
		case EFRSoundKind::ShotgunShot:
			BuildShot(Out, 0.42f, 900.0f, 64.0f, 0.110f, 13u);
			break;
		case EFRSoundKind::RifleShot:
			BuildShot(Out, 0.50f, 1900.0f, 78.0f, 0.085f, 17u);
			break;
		case EFRSoundKind::Reload:
			BuildReload(Out);
			break;
		case EFRSoundKind::EmptyClick:
			BuildEmptyClick(Out);
			break;
		case EFRSoundKind::SurfaceImpact:
			BuildSurfaceImpact(Out);
			break;
		case EFRSoundKind::TargetHit:
			BuildTargetHit(Out);
			break;
		case EFRSoundKind::AmmoPickup:
			BuildAmmoPickup(Out);
			break;
		}
	}

	/**
	 * Float waveform to a playable asset.
	 *
	 * The tail is faded and the whole thing is normalised: synthesised layers
	 * add up to more than 1.0 easily, and a sample that clips sounds like a
	 * broken speaker rather than a gun.
	 */
	USoundWave* MakeWave(EFRSoundKind Kind)
	{
		TArray<float> Samples;
		BuildWaveform(Kind, Samples);

		if (Samples.Num() == 0)
		{
			return nullptr;
		}

		float Peak = 0.0f;
		for (const float Value : Samples)
		{
			Peak = FMath::Max(Peak, FMath::Abs(Value));
		}

		const float Scale = (Peak > SMALL_NUMBER) ? (0.88f / Peak) : 0.0f;

		// Five milliseconds of fade so the buffer never ends on a step, which
		// would be heard as a click of its own.
		const int32 FadeCount = FMath::Min(Samples.Num(), FMath::RoundToInt(Frames(0.005f)));

		TArray<int16> Pcm;
		Pcm.SetNumUninitialized(Samples.Num());

		for (int32 Index = 0; Index < Samples.Num(); ++Index)
		{
			float Value = Samples[Index] * Scale;

			const int32 FromEnd = Samples.Num() - 1 - Index;
			if (FromEnd < FadeCount)
			{
				Value *= FromEnd / static_cast<float>(FadeCount);
			}

			Pcm[Index] = static_cast<int16>(FMath::Clamp(Value, -1.0f, 1.0f) * 32767.0f);
		}

		USoundWave* Wave = NewObject<USoundWave>();
		if (!Wave)
		{
			return nullptr;
		}

		const int32 ByteCount = Pcm.Num() * sizeof(int16);

		Wave->SetSampleRate(SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = Pcm.Num() / static_cast<float>(SampleRate);
		Wave->TotalSamples = Pcm.Num();
		Wave->SoundGroup = SOUNDGROUP_Effects;
		Wave->bLooping = false;

		// The engine owns this block from here on and frees it with the asset.
		Wave->RawPCMDataSize = ByteCount;
		Wave->RawPCMData = static_cast<uint8*>(FMemory::Malloc(ByteCount));
		FMemory::Memcpy(Wave->RawPCMData, Pcm.GetData(), ByteCount);

		return Wave;
	}

	/**
	 * One instance of each kind, kept alive for the session.
	 *
	 * TStrongObjectPtr rather than a bare pointer: these objects have no owner
	 * in the world, so without a strong reference the garbage collector would
	 * take them away between shots.
	 */
	TMap<EFRSoundKind, TStrongObjectPtr<USoundWave>>& GetCache()
	{
		static TMap<EFRSoundKind, TStrongObjectPtr<USoundWave>> Cache;
		return Cache;
	}
}

USoundBase* FRSound::Get(EFRSoundKind Kind)
{
	TMap<EFRSoundKind, TStrongObjectPtr<USoundWave>>& Cache = GetCache();

	if (const TStrongObjectPtr<USoundWave>* Existing = Cache.Find(Kind))
	{
		return Existing->Get();
	}

	USoundWave* Wave = MakeWave(Kind);
	if (!Wave)
	{
		UE_LOG(LogFiringRange, Warning, TEXT("Could not generate sound %d."), static_cast<int32>(Kind));
		return nullptr;
	}

	Cache.Add(Kind, TStrongObjectPtr<USoundWave>(Wave));
	return Wave;
}
