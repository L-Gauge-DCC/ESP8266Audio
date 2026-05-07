/*
  PlayWAVSeamless
  Demonstrates seamless multi-file WAV playback with automatic transitions
  
  Example showing the improved AudioGeneratorWAV with queue support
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

AudioGeneratorWAV *wav;
AudioFileSourceSPIFFS *file1;
AudioFileSourceSPIFFS *file2;
AudioFileSourceSPIFFS *file3;
AudioOutputI2SNoDAC *out;

void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.println("Starting seamless WAV playback example");
  
  SPIFFS.begin();
  audioLogger = &Serial;
  
  // Create first audio source
  file1 = new AudioFileSourceSPIFFS("/sound1.wav");
  
  // Set up audio output
  out = new AudioOutputI2SNoDAC();
  
  // Initialize WAV generator
  wav = new AudioGeneratorWAV();
  wav->begin(file1, out);
  
  // Queue up more files for seamless playback
  file2 = new AudioFileSourceSPIFFS("/sound2.wav");
  if (wav->setNextFile(file2, false)) {
    Serial.println("Queued sound2.wav");
  }
  
  file3 = new AudioFileSourceSPIFFS("/sound3.wav");
  if (wav->setNextFile(file3, false)) {
    Serial.println("Queued sound3.wav");
  } else {
    Serial.println("Queue full - will add sound3.wav after sound2");
  }
  
  Serial.printf("Queue size: %d, Queue full: %s\n", 
                wav->getQueueSize(), 
                wav->isQueueFull() ? "yes" : "no");
}

void loop()
{
  if (wav->isRunning()) {
    if (!wav->loop()) {
      Serial.println("Playback finished");
      
      // If we couldn't queue file3 earlier, add it now
      if (file3 && wav->getQueueSize() == 0) {
        file3 = new AudioFileSourceSPIFFS("/sound3.wav");
        wav->setNextFile(file3, true);  // Loop the last file
        Serial.println("Added sound3.wav with looping");
      }
    }
  } else {
    Serial.println("WAV stopped");
    delay(1000);
  }
}
