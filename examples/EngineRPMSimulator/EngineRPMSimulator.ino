/*
  EngineRPMSimulator
  Demonstrates real-time pitch shifting for engine RPM simulation
  
  This example shows how to:
  - Load an engine sound recorded at a specific RPM
  - Vary pitch in real-time to simulate different RPM loads
  - Use smooth transitions for realistic engine behavior
  
  Hardware:
  - ESP8266 or ESP32
  - I2S DAC or use I2SNoDAC with single transistor amp
  - Engine sound WAV file stored in SPIFFS (e.g., recorded at 2000 RPM)
  
  Usage:
  - Engine will idle, rev up, hold, then rev down in a loop
  - Modify the RPM values in loop() to match your needs
*/

#include <Arduino.h>
#ifdef ESP32
  #include <SPIFFS.h>
#else
  #include <FS.h>
#endif

#include "AudioFileSourceSPIFFS.h"
#include "AudioGeneratorWAV.h"
#include "AudioOutputI2SNoDAC.h"
#include "AudioOutputPitchShift.h"

// Audio components
AudioGeneratorWAV *wav;
AudioFileSourceSPIFFS *file;
AudioOutputI2SNoDAC *i2s;
AudioOutputPitchShift *pitchShifter;

// Engine parameters
const float BASE_RPM = 2000.0;      // RPM at which engine.wav was recorded
const float IDLE_RPM = 800.0;       // Idle speed
const float MAX_RPM = 6000.0;       // Redline
const float TRANSITION_TIME = 200;  // Smooth transition time in ms

// Simulation state
float currentRPM = IDLE_RPM;
unsigned long lastUpdate = 0;
int engineState = 0; // 0=idle, 1=revving up, 2=hold, 3=revving down

void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.println("Engine RPM Simulator");
  Serial.println("====================");
  
  // Initialize SPIFFS
  SPIFFS.begin();
  audioLogger = &Serial;
  
  // Load engine sound (loop it for continuous playback)
  file = new AudioFileSourceSPIFFS("/engine.wav");
  
  // Create I2S output
  i2s = new AudioOutputI2SNoDAC();
  
  // Wrap output with pitch shifter
  pitchShifter = new AudioOutputPitchShift(i2s, IDLE_RPM / BASE_RPM);
  
  // Start WAV playback through pitch shifter
  wav = new AudioGeneratorWAV();
  wav->SetLoop(true);  // Loop the engine sound continuously
  wav->begin(file, pitchShifter);
  
  Serial.printf("Base RPM: %.0f (recorded engine sound)\n", BASE_RPM);
  Serial.printf("Starting at idle: %.0f RPM\n", IDLE_RPM);
  Serial.printf("Max RPM: %.0f\n", MAX_RPM);
  Serial.println("\nStarting engine simulation...\n");
}

void loop()
{
  // Keep audio playing
  if (wav->isRunning()) {
    wav->loop();
  }
  
  // Update RPM every 50ms for smooth simulation
  unsigned long now = millis();
  if (now - lastUpdate >= 50) {
    lastUpdate = now;
    
    // Simple state machine for demo
    switch (engineState) {
      case 0: // Idle for 3 seconds
        if (now > 3000) {
          Serial.println("Revving up...");
          engineState = 1;
        }
        break;
        
      case 1: // Rev up
        currentRPM += 100; // Increase by 100 RPM per update
        if (currentRPM >= MAX_RPM) {
          currentRPM = MAX_RPM;
          Serial.println("At redline!");
          engineState = 2;
        }
        pitchShifter->setRPMSmooth(currentRPM, BASE_RPM, TRANSITION_TIME);
        Serial.printf("RPM: %.0f (pitch: %.2fx)\n", currentRPM, pitchShifter->getPitch());
        break;
        
      case 2: // Hold at max for 2 seconds
        if (now > 10000) {
          Serial.println("Revving down...");
          engineState = 3;
        }
        break;
        
      case 3: // Rev down
        currentRPM -= 150; // Decrease faster than rev up
        if (currentRPM <= IDLE_RPM) {
          currentRPM = IDLE_RPM;
          Serial.println("Back to idle");
          engineState = 4; // Hold at idle before restarting
        }
        pitchShifter->setRPMSmooth(currentRPM, BASE_RPM, TRANSITION_TIME);
        Serial.printf("RPM: %.0f (pitch: %.2fx)\n", currentRPM, pitchShifter->getPitch());
        break;
        
      case 4: // Hold at idle for 3 seconds before restart
        if (now > 16000) {
          Serial.println("\n--- Restarting simulation ---\n");
          lastUpdate = 0; // Reset timing
          engineState = 0;
        }
        break;
    }
  }
}

/*
 * ADVANCED USAGE EXAMPLES:
 * 
 * // Manual RPM control:
 * float rpm = analogRead(A0) * 6.0; // Map 0-1023 to 0-6000 RPM
 * pitchShifter->setRPMSmooth(rpm, BASE_RPM, 50);
 * 
 * // Direct pitch control:
 * pitchShifter->setPitch(1.5); // 1.5x speed (instant change)
 * pitchShifter->setPitchSmooth(2.0, 500); // Transition to 2x over 500ms
 * 
 * // Multiple engine sounds (gear shifts):
 * // Load different WAV files for different gears
 * // Each recorded at their optimal RPM
 * 
 * // Load-based simulation:
 * // Higher load = lower RPM for same throttle
 * float effectiveRPM = currentRPM * (1.0 - loadFactor * 0.3);
 * pitchShifter->setRPMSmooth(effectiveRPM, BASE_RPM, 100);
 */
