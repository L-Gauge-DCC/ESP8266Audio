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

#ifndef _AUDIOOUTPUTPITCHSHIFT_H
#define _AUDIOOUTPUTPITCHSHIFT_H

#include "AudioOutput.h"

class AudioOutputPitchShift : public AudioOutput
{
  public:
    // Constructor: wrap any AudioOutput with pitch shifting
    // pitchFactor: 0.5 = half speed/octave down, 2.0 = double speed/octave up
    AudioOutputPitchShift(AudioOutput *output, float pitchFactor = 1.0);
    virtual ~AudioOutputPitchShift() override;
    
    // Dynamic pitch control
    void setPitch(float factor);
    float getPitch() { return pitchFactor; }
    
    // Smoothly transition to new pitch over specified milliseconds
    void setPitchSmooth(float targetFactor, uint32_t transitionMs = 100);
    
    // Engine RPM simulation helpers
    // baseRPM: RPM at which audio was recorded
    // currentRPM: desired engine RPM to simulate
    void setRPM(float currentRPM, float baseRPM) { 
      setPitch(currentRPM / baseRPM); 
    }
    void setRPMSmooth(float currentRPM, float baseRPM, uint32_t transitionMs = 100) {
      setPitchSmooth(currentRPM / baseRPM, transitionMs);
    }
    
    // AudioOutput interface - forward to sink
    virtual bool SetRate(int hz) override;
    virtual bool SetBitsPerSample(int bits) override;
    virtual bool SetChannels(int chan) override;
    virtual bool SetGain(float f) override;
    virtual bool begin() override;
    virtual bool ConsumeSample(int16_t sample[2]) override;
    virtual bool stop() override;
    virtual void flush() override;
    virtual bool loop() override;
    
  protected:
    AudioOutput *sink;           // Underlying output device
    float pitchFactor;           // Current pitch multiplier
    float targetPitchFactor;     // Target for smooth transitions
    float pitchStep;             // Step size per sample for smooth transitions
    uint32_t transitionSamples;  // Samples remaining in transition
    
    float phase;                 // Fractional sample position
    int16_t lastSample[2];       // Previous sample for interpolation
    int16_t currentSample[2];    // Current sample for interpolation
    bool havePreviousSample;     // Track if we have a previous sample
    
    // Linear interpolation between two samples
    inline int16_t interpolate(int16_t a, int16_t b, float frac) {
      return a + (int16_t)((b - a) * frac);
    }
};

#endif
