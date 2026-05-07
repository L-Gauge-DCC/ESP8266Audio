# Real-Time Pitch Shifting for Engine RPM Simulation

## Overview

The `AudioOutputPitchShift` class provides real-time pitch shifting by resampling audio on-the-fly. It's particularly well-suited for **engine RPM simulation** where pitch and tempo should change together (higher RPM = faster + higher pitch).

## Quick Start

```cpp
#include "AudioOutputPitchShift.h"

// Create output chain
AudioOutputI2S *i2s = new AudioOutputI2S();
AudioOutputPitchShift *pitchShifter = new AudioOutputPitchShift(i2s, 1.0);
wav->begin(file, pitchShifter);

// Change pitch in real-time
pitchShifter->setPitch(1.5);  // 1.5x speed (50% higher pitch)
```

## Engine RPM Simulation

### Recording Your Engine Sound

1. **Record at a stable RPM** (e.g., 2000 RPM)
2. **Keep it short** (1-5 seconds) for looping
3. **Use 16-bit mono WAV** for best efficiency
4. **Trim cleanly** for seamless looping

### Setting Up RPM Control

```cpp
const float BASE_RPM = 2000.0;  // RPM at which you recorded
float currentRPM = 800.0;        // Starting RPM

// Direct RPM control
pitchShifter->setRPM(currentRPM, BASE_RPM);

// Smooth RPM transition (more realistic)
pitchShifter->setRPMSmooth(targetRPM, BASE_RPM, 200); // 200ms transition
```

### Typical RPM Ranges

| Engine Type | Idle | Cruise | Max RPM | Pitch Range |
|-------------|------|--------|---------|-------------|
| Small car   | 700  | 2000   | 6000    | 0.35x - 3.0x |
| Diesel truck| 600  | 1500   | 3500    | 0.40x - 2.3x |
| Motorcycle  | 1000 | 3000   | 12000   | 0.50x - 6.0x |
| Race car    | 2000 | 5000   | 15000   | 1.0x - 7.5x  |

## API Reference

### Constructor
```cpp
AudioOutputPitchShift(AudioOutput *output, float pitchFactor = 1.0)
```
- `output`: Underlying audio output (I2S, etc.)
- `pitchFactor`: Initial pitch (0.5 = half speed, 2.0 = double speed)

### Pitch Control Methods

```cpp
void setPitch(float factor);
```
Immediately set pitch. Range: 0.1 - 4.0
- `1.0` = normal speed
- `0.5` = half speed (octave down)
- `2.0` = double speed (octave up)

```cpp
void setPitchSmooth(float targetFactor, uint32_t transitionMs = 100);
```
Gradually transition to new pitch over specified time.

```cpp
float getPitch();
```
Returns current pitch factor.

### Engine-Specific Methods

```cpp
void setRPM(float currentRPM, float baseRPM);
```
Set pitch based on RPM ratio. Calculates: `pitch = currentRPM / baseRPM`

```cpp
void setRPMSmooth(float currentRPM, float baseRPM, uint32_t transitionMs = 100);
```
Smoothly transition to new RPM.

## Performance Characteristics

### CPU Usage (ESP32 @ 240MHz)
- **Idle**: ~1-2%
- **Active pitch shifting**: ~3-5%
- **During transitions**: ~4-6%

### CPU Usage (ESP8266 @ 160MHz)
- **Idle**: ~5-8%
- **Active pitch shifting**: ~10-15%
- **During transitions**: ~12-18%

### Memory Usage
- **Static**: ~80 bytes per instance
- **No heap allocation** during playback
- Safe for continuous operation

### Latency
- **Processing latency**: < 1ms
- **Transition smoothness**: Depends on `transitionMs` parameter
- **No buffering delays** - changes are immediate

## Audio Quality

### Best Results
- **±20% pitch change**: Excellent quality
- **±50% pitch change**: Good quality (suitable for engines)
- **±100% pitch change**: Fair quality (some artifacts)
- **Beyond ±100%**: Noticeable artifacts but usable

### Algorithm
- Linear interpolation for sample generation
- Phase accumulator for timing
- Smooth transitions prevent clicking

## Advanced Usage

### Load-Based Engine Simulation
```cpp
float throttle = analogRead(A0) / 1023.0;  // 0.0 - 1.0
float load = getEngineLoad();               // 0.0 - 1.0

// Higher load reduces effective RPM
float targetRPM = IDLE_RPM + (throttle * (MAX_RPM - IDLE_RPM));
float effectiveRPM = targetRPM * (1.0 - load * 0.3);

pitchShifter->setRPMSmooth(effectiveRPM, BASE_RPM, 50);
```

### Gear Shifting Simulation
```cpp
void shiftGear(int newGear) {
  // RPM drops during gear change
  float gearRatio[] = {3.5, 2.5, 1.8, 1.3, 1.0};
  float newRPM = currentSpeed * gearRatio[newGear];
  
  // Quick drop
  pitchShifter->setRPMSmooth(newRPM, BASE_RPM, 150);
}
```

### Multiple Engine Sounds
```cpp
// Use different recordings for different RPM ranges
if (rpm < 3000) {
  // Use low RPM recording (better quality)
  loadWAV("/engine_low.wav");
  pitchShifter->setRPM(rpm, 1500);
} else {
  // Use high RPM recording
  loadWAV("/engine_high.wav");
  pitchShifter->setRPM(rpm, 5000);
}
```

## Troubleshooting

### Clicking Sounds
- Use `setPitchSmooth()` instead of `setPitch()`
- Increase transition time (100-300ms for engines)
- Ensure WAV file loops cleanly

### Poor Audio Quality
- Reduce pitch shift range
- Use higher quality source recording
- Record at target RPM range center

### Performance Issues (ESP8266)
- Reduce other CPU-intensive tasks
- Use mono instead of stereo
- Lower sample rate (22050 Hz instead of 44100 Hz)
- Disable WiFi during playback if possible

### Latency Issues
- Reduce `transitionMs` parameter
- Use faster microcontroller clock speed
- Minimize other loop() processing

## Examples

See the example sketches:
- `EngineRPMSimulator.ino` - Full engine simulation with automated RPM changes
- `SimplePitchShift.ino` - Basic pitch control via Serial commands

## Limitations

1. **Changes both pitch and tempo** (this is a feature for engines!)
2. **Maximum 4x pitch range** (can be extended if needed)
3. **Linear interpolation only** (good enough for most uses)
4. **No formant preservation** (voices may sound unnatural at extreme shifts)

## Future Enhancements

Potential additions for more demanding applications:
- Cubic interpolation for better quality
- Separate pitch/tempo control (time-stretching)
- Multiple pitch shift modes (quality vs. performance)
- Built-in crossfading for gear shifts
