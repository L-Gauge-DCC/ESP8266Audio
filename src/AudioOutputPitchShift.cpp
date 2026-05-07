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
    
    // Snap to target on last sample to avoid floating point drift
    if (transitionSamples == 0) {
      pitchFactor = targetPitchFactor;
    }
  }
  
  // Store current sample
  currentSample[0] = sample[0];
  currentSample[1] = sample[1];
  
  // Advance phase by pitch factor
  phase += pitchFactor;
  
  // Handle different cases based on pitch
  if (pitchFactor >= 1.0) {
    // Pitching up: may need to skip this sample or just pass it through
    if (phase >= 1.0) {
      // Time to output a sample
      if (havePreviousSample && phase < 2.0) {
        // Interpolate between previous and current
        float frac = phase - 1.0;
        int16_t outSample[2];
        outSample[0] = interpolate(lastSample[0], currentSample[0], frac);
        outSample[1] = interpolate(lastSample[1], currentSample[1], frac);
        
        if (!sink->ConsumeSample(outSample)) {
          return false;
        }
      } else {
        // Just use current sample
        if (!sink->ConsumeSample(currentSample)) {
          return false;
        }
      }
      phase -= 1.0;
    }
    // else: skip this sample (pitch is high enough that we don't need it)
    
  } else {
    // Pitching down: need to output multiple interpolated samples
    while (phase < 1.0 && havePreviousSample) {
      // Output interpolated sample between last and current
      int16_t outSample[2];
      outSample[0] = interpolate(lastSample[0], currentSample[0], phase);
      outSample[1] = interpolate(lastSample[1], currentSample[1], phase);
      
      if (!sink->ConsumeSample(outSample)) {
        return false;
      }
      
      // Move forward by inverse of pitch (slower playback)
      phase += pitchFactor;
    }
    
    // Reset phase for next sample
    if (phase >= 1.0) {
      phase -= 1.0;
    }
  }
  
  // Store for next interpolation
  lastSample[0] = currentSample[0];
  lastSample[1] = currentSample[1];
  havePreviousSample = true;
  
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
