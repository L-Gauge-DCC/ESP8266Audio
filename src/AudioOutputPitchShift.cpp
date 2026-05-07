/*
  AudioOutputPitchShift
  Real-time pitch shifting filter for audio output
  Perfect for simulating engine RPM, sirens, or other variable-speed sounds
  
  Copyright (C) 2026

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "AudioOutputPitchShift.h"

AudioOutputPitchShift::AudioOutputPitchShift(AudioOutput *output, float pitchFactor)
{
  sink = output;
  this->pitchFactor = pitchFactor;
  targetPitchFactor = pitchFactor;
  pitchStep = 0.0;
  transitionSamples = 0;
  phase = 0.0;
  lastSample[0] = 0;
  lastSample[1] = 0;
  currentSample[0] = 0;
  currentSample[1] = 0;
  havePreviousSample = false;
}

AudioOutputPitchShift::~AudioOutputPitchShift()
{
  // Note: We don't own 'sink', so don't delete it
}

void AudioOutputPitchShift::setPitch(float factor)
{
  if (factor < 0.1) factor = 0.1;   // Minimum 10% speed (very low)
  if (factor > 4.0) factor = 4.0;   // Maximum 4x speed (two octaves up)
  
  pitchFactor = factor;
  targetPitchFactor = factor;
  transitionSamples = 0;
  pitchStep = 0.0;
}

void AudioOutputPitchShift::setPitchSmooth(float targetFactor, uint32_t transitionMs)
{
  if (targetFactor < 0.1) targetFactor = 0.1;
  if (targetFactor > 4.0) targetFactor = 4.0;
  
  targetPitchFactor = targetFactor;
  
  // Calculate how many samples this transition will take
  // Assumes we know the sample rate (use the one set via SetRate)
  if (transitionMs > 0 && hertz > 0) {
    transitionSamples = (hertz * transitionMs) / 1000;
    if (transitionSamples > 0) {
      pitchStep = (targetPitchFactor - pitchFactor) / transitionSamples;
    } else {
      pitchFactor = targetPitchFactor;
      pitchStep = 0.0;
    }
  } else {
    // Instant transition
    pitchFactor = targetPitchFactor;
    transitionSamples = 0;
    pitchStep = 0.0;
  }
}

bool AudioOutputPitchShift::ConsumeSample(int16_t sample[2])
{
  if (!sink) return false;
  
  // Update pitch if we're in a transition
  if (transitionSamples > 0) {
    pitchFactor += pitchStep;
    transitionSamples--;
    if (transitionSamples == 0) {
      pitchFactor = targetPitchFactor;
    }
  }
  
  // Store current sample
  currentSample[0] = sample[0];
  currentSample[1] = sample[1];

  if (!havePreviousSample) {
    lastSample[0] = currentSample[0];
    lastSample[1] = currentSample[1];
    havePreviousSample = true;
    phase = 0.0f;
    return true;
  }

  if (pitchFactor >= 1.0f) {
    // Speed up (pitch up): produce FEWER output samples than input samples.
    // phase advances by 1/pitchFactor per input sample and we emit one
    // output sample each time it crosses 1.0.  For pitchFactor=1.35 we emit
    // ~74% as many samples as we receive, so the WAV drains faster → higher pitch.
    phase += 1.0f / pitchFactor;
    if (phase >= 1.0f) {
      // Interpolation fraction within [lastSample, currentSample].
      // At threshold (phase just reached 1.0) we are near currentSample (frac≈1).
      // Deep past threshold (phase >> 1.0) we are near lastSample (frac≈0).
      float frac = 1.0f - (phase - 1.0f) * pitchFactor;
      if (frac < 0.0f) frac = 0.0f;
      if (frac > 1.0f) frac = 1.0f;
      int16_t out[2];
      out[0] = interpolate(lastSample[0], currentSample[0], frac);
      out[1] = interpolate(lastSample[1], currentSample[1], frac);
      phase -= 1.0f;
      if (!sink->ConsumeSample(out)) {
        phase += 1.0f; // undo phase advance on back-pressure
        return false;
      }
    }
    // else: skip this input sample — no output produced

  } else {
    // Slow down (pitch down): produce MORE output samples than input samples.
    // phase tracks where in [lastSample, currentSample] the next output falls.
    // It is carried over from the previous call.
    while (phase < 1.0f) {
      int16_t out[2];
      out[0] = interpolate(lastSample[0], currentSample[0], phase);
      out[1] = interpolate(lastSample[1], currentSample[1], phase);
      if (!sink->ConsumeSample(out)) return false;
      phase += pitchFactor;
    }
    phase -= 1.0f; // carry remainder into next input interval
  }

  lastSample[0] = currentSample[0];
  lastSample[1] = currentSample[1];
  return true;
}

// Forward all other methods to the sink

bool AudioOutputPitchShift::SetRate(int hz)
{
  hertz = hz;  // Store for our own use
  return sink ? sink->SetRate(hz) : false;
}

bool AudioOutputPitchShift::SetBitsPerSample(int bits)
{
  bps = bits;
  return sink ? sink->SetBitsPerSample(bits) : false;
}

bool AudioOutputPitchShift::SetChannels(int chan)
{
  channels = chan;
  return sink ? sink->SetChannels(chan) : false;
}

bool AudioOutputPitchShift::SetGain(float f)
{
  gainF2P6 = (uint8_t)(f * (1 << 6));
  return sink ? sink->SetGain(f) : false;
}

bool AudioOutputPitchShift::begin()
{
  phase = 0.0;
  havePreviousSample = false;
  return sink ? sink->begin() : false;
}

bool AudioOutputPitchShift::stop()
{
  return sink ? sink->stop() : false;
}

void AudioOutputPitchShift::flush()
{
  if (sink) sink->flush();
}

bool AudioOutputPitchShift::loop()
{
  return sink ? sink->loop() : true;
}
