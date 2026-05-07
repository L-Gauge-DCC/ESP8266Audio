/*
  SimplePitchShift
  Basic example of real-time pitch shifting
  
  Plays a WAV file with adjustable pitch in real-time.
  Great for:
  - Sound effects (siren, cartoon voices, etc.)
  - Musical pitch adjustment
  - Speed variation

  Instructions:
  1. Upload a WAV file to SPIFFS as "/sound.wav"
  2. Upload and run this sketch
  3. Use Serial Monitor to change pitch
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

AudioGeneratorWAV *wav;
AudioFileSourceSPIFFS *file;
AudioOutputI2SNoDAC *i2s;
AudioOutputPitchShift *pitchShifter;

float currentPitch = 1.0;

void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.println("Simple Pitch Shift Example");
  Serial.println("==========================");
  
  SPIFFS.begin();
  audioLogger = &Serial;
  
  // Load audio file
  file = new AudioFileSourceSPIFFS("/sound.wav");
  
  // Create output chain: WAV -> PitchShift -> I2S
  i2s = new AudioOutputI2SNoDAC();
  pitchShifter = new AudioOutputPitchShift(i2s, 1.0);
  
  wav = new AudioGeneratorWAV();
  wav->SetLoop(true);  // Loop for testing
  wav->begin(file, pitchShifter);
  
  Serial.println("\nCommands:");
  Serial.println("  1-9: Set pitch (1=0.5x, 5=1.0x normal, 9=2.0x)");
  Serial.println("  +/-: Increase/decrease pitch by 0.1");
  Serial.println("  u/d: Pitch up/down with smooth transition");
  Serial.println("\nCurrent pitch: 1.0x (normal)");
}

void loop()
{
  // Keep audio playing
  if (wav->isRunning()) {
    wav->loop();
  }
  
  // Check for serial commands
  if (Serial.available()) {
    char cmd = Serial.read();
    
    switch (cmd) {
      case '1': currentPitch = 0.5; break;
      case '2': currentPitch = 0.625; break;
      case '3': currentPitch = 0.75; break;
      case '4': currentPitch = 0.875; break;
      case '5': currentPitch = 1.0; break;
      case '6': currentPitch = 1.25; break;
      case '7': currentPitch = 1.5; break;
      case '8': currentPitch = 1.75; break;
      case '9': currentPitch = 2.0; break;
      
      case '+': currentPitch += 0.1; break;
      case '-': currentPitch -= 0.1; break;
      
      case 'u': // Smooth pitch up
        currentPitch += 0.5;
        if (currentPitch > 2.0) currentPitch = 2.0;
        pitchShifter->setPitchSmooth(currentPitch, 500);
        Serial.printf("Smoothly transitioning to pitch: %.2fx\n", currentPitch);
        continue; // Skip the instant set below
        
      case 'd': // Smooth pitch down
        currentPitch -= 0.5;
        if (currentPitch < 0.5) currentPitch = 0.5;
        pitchShifter->setPitchSmooth(currentPitch, 500);
        Serial.printf("Smoothly transitioning to pitch: %.2fx\n", currentPitch);
        continue;
        
      default:
        continue; // Unknown command, ignore
    }
    
    // Constrain pitch
    if (currentPitch < 0.1) currentPitch = 0.1;
    if (currentPitch > 4.0) currentPitch = 4.0;
    
    // Set pitch instantly
    pitchShifter->setPitch(currentPitch);
    Serial.printf("Pitch set to: %.2fx\n", currentPitch);
  }
}
