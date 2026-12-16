#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace aworld {

enum class AudioCue : uint8_t {
	LaserBolt = 0,
	ShieldHum,
	MegaCharge,
	MegaBlast,
	Footstep,
	Splash,
	Lightning,
	HitImpact,
	DoorShatter,
	PortalRift
};

class IAudioBackend {
public:
	virtual ~IAudioBackend() = default;
	virtual void playCue(AudioCue cue, float volume = 1.0f) = 0;
};

class NullAudioBackend final : public IAudioBackend {
public:
	void playCue(AudioCue, float = 1.0f) override {}
};

inline std::vector<float> synthesizeCuePCM(AudioCue cue, uint32_t sampleRate = 22050) {
	const float durationSec = (cue == AudioCue::Lightning || cue == AudioCue::PortalRift) ? 0.35f : 0.14f;
	const size_t count = static_cast<size_t>(durationSec * static_cast<float>(sampleRate));
	std::vector<float> samples(count, 0.0f);
	constexpr float kTwoPi = 6.28318530718f;

	for (size_t i = 0; i < count; ++i) {
		const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
		const float env = 1.0f - (static_cast<float>(i) / static_cast<float>(count));
		float freq = 440.0f;
		switch (cue) {
		case AudioCue::LaserBolt:   freq = 920.0f - 620.0f * (t / durationSec); break;
		case AudioCue::ShieldHum:   freq = 160.0f + 40.0f * std::sin(t * 22.0f); break;
		case AudioCue::MegaCharge:  freq = 220.0f + 560.0f * (t / durationSec); break;
		case AudioCue::MegaBlast:   freq = 140.0f - 85.0f * (t / durationSec); break;
		case AudioCue::DoorShatter: freq = 110.0f; break;
		case AudioCue::PortalRift:  freq = 180.0f + 90.0f * std::sin(t * 14.0f); break;
		default:                    freq = 260.0f; break;
		}
		samples[i] = std::sin(kTwoPi * freq * t) * env * 0.4f;
	}
	return samples;
}

} // namespace aworld
