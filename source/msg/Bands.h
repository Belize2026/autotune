#pragma once
#include <array>

// The 10 octave bands the Auto EQ and Tone match listen to.
namespace msg
{
inline constexpr int kNumBands = 10;
inline constexpr std::array<float, kNumBands> kBandHz { 31.5f, 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f };
using Curve = std::array<float, kNumBands>;
} // namespace msg
