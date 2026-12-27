#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "DroubAudio.h"
#include "DroubEngineAudio.generated.h"

UCLASS()
class DROUB_API UDroubEngineAudio : public USynthComponent
{
	GENERATED_BODY()
public:
	droub::CarSynth Synth;

protected:
	virtual bool Init(int32& SampleRate) override
	{
		NumChannels = 1;
		Rate = SampleRate;
		return true;
	}
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
	{
		Synth.render(OutAudio, NumSamples, Rate);
		return NumSamples;
	}

private:
	int32 Rate = 48000;
};
