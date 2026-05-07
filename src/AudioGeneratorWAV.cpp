/*
  AudioGeneratorWAV
  Audio output generator that reads 8 and 16-bit WAV files
  
  Copyright (C) 2017  Earle F. Philhower, III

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


#include "AudioGeneratorWAV.h"

AudioGeneratorWAV::AudioGeneratorWAV()
{
  running = false;
  looping = false;
  nextLooping[0] = false;
  nextLooping[1] = false;
  file = NULL;
  nextFile[0] = NULL;
  nextFile[1] = NULL;
  output = NULL;
  buffSize = 256; // Needs to be able to store the whole sound file??
  buff = NULL;
  buffPtr = 0;
  buffLen = 0;
}

AudioGeneratorWAV::~AudioGeneratorWAV()
{
  if (buff){
    free(buff);
    buff = NULL;
  }

  // Clean up queued files (safe: they're different from current file)
  for (int i=0;i<2;i++){
    if (nextFile[i]){
      nextFile[i]->close();
      delete nextFile[i];
      nextFile[i] = NULL;
    }
  }
  
  // Clean up current file
  if (file != NULL){
    file->close();
    delete file;
    file = NULL;
  }
}

void AudioGeneratorWAV::SetLoop(bool loopSet)
{
  looping = loopSet;
}

void AudioGeneratorWAV::SetLoop(bool loopSet, int index)
{
  nextLooping[index - 1] = loopSet;
}

bool AudioGeneratorWAV::isLooping()
{
  return looping;
}

bool AudioGeneratorWAV::setNextFile(AudioFileSource *source, bool looping)
{
  if (!source) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::setNextFile: invalid source\n"));
    return false;
  }
  
  // Fill first available slot to avoid gaps
  if (!nextFile[0]){
    return setNextFile(source, 0, looping);
  } else if (!nextFile[1]) {
    return setNextFile(source, 1, looping);
  } else {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::setNextFile: queue full (max 2 files)\n"));
    return false;
  }
}

bool AudioGeneratorWAV::setNextFile(AudioFileSource *source, int index, bool looping)
{
  if (!source) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::setNextFile: failed: invalid source\n"));
    return false;
  }
  
  if (index < 0 || index > 1) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::setNextFile: invalid index %d (must be 0 or 1)\n"), index);
    return false;
  }
  
  // Prevent double-delete: don't allow setting current file as next
  if (source == file) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::setNextFile: cannot queue currently playing file\n"));
    return false;
  }
  
  // Clean up existing file in this slot
  if (nextFile[index] != NULL){
    nextFile[index]->close();
    delete nextFile[index];
  }
  
  nextFile[index] = source;
  nextLooping[index] = looping;

  return true;
}

bool AudioGeneratorWAV::NextFile()
{
  if (nextFile[0] == NULL){
    return false;
  } else {
    return true;
  }
}

bool AudioGeneratorWAV::NextFile(int index)
{
  if (nextFile[index] == NULL){
    return false;
  } else {
    return true;
  }
}

bool AudioGeneratorWAV::stop()
{
  if (!running) return true;
  
  if (looping){
    // Restart file 
    if (!file->seek(file->getSize() - fileBytes, SEEK_SET)){
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: seek failed on loop, stopping\n"));
      running = false;
      return true;
    }
    availBytes = fileBytes;
    buffPtr = 0;
    buffLen = 0;
    return false; // Keep running
    
  } else if (NextFile()){
    // Transition to next file
    AudioFileSource *oldFile = file;
    
    // Save current audio format for validation
    uint16_t oldChannels = channels;
    uint32_t oldSampleRate = sampleRate;
    uint16_t oldBitsPerSample = bitsPerSample;
    
    // Set up next file
    file = nextFile[0];
    looping = nextLooping[0];
    
    // Shift queue
    nextFile[0] = nextFile[1];
    nextLooping[0] = nextLooping[1];
    nextFile[1] = NULL;
    nextLooping[1] = false;

    if (!file->isOpen()) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: next file not open\n"));
      file = oldFile; // Restore old file
      running = false;
      return true;
    } 

    // Read new WAV header
    if (!ReadWAVInfo()) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: failed reading next WAV info\n"));
      file = oldFile;
      running = false;
      return true;
    }
    
    // Validate format compatibility and reconfigure output if needed
    if (oldChannels != channels || oldSampleRate != sampleRate || oldBitsPerSample != bitsPerSample) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV: Format change detected - Ch:%d->%d Rate:%d->%d Bits:%d->%d\n"),
                           oldChannels, channels, oldSampleRate, sampleRate, oldBitsPerSample, bitsPerSample);
      
      if (!output->SetRate(sampleRate)) {
        audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: failed to SetRate on transition\n"));
      }
      if (!output->SetBitsPerSample(bitsPerSample)) {
        audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: failed to SetBitsPerSample on transition\n"));
      }
      if (!output->SetChannels(channels)) {
        audioLogger->printf_P(PSTR("AudioGeneratorWAV::stop: failed to SetChannels on transition\n"));
      }
    }
    
    // Clean up old file (safe: we've already switched to new file)
    oldFile->close();
    delete oldFile;
    
    return false; // Keep running with new file
    
  } else {
    // Actually stop playback
    output->flush();
    running = false;
    looping = false;
    nextLooping[0] = false;
    nextLooping[1] = false;
    
    if (buff){
      free(buff);
      buff = NULL;
    }
    
    // output->stop();
    if (file) {
      file->close();
      delete file;
      file = NULL;
    }

    return true;
  }
}

bool AudioGeneratorWAV::isRunning()
{
  return running;
}


// Handle buffered reading, reload each time we run out of data
bool AudioGeneratorWAV::GetBufferedData(int bytes, void *dest)
{
  if (!running) return false; // Nothing to do here!
  uint8_t *p = reinterpret_cast<uint8_t*>(dest);
  while (bytes--) {
    // Potentially load next batch of data...
    if (buffPtr >= buffLen) {
      buffPtr = 0;
      uint32_t toRead = availBytes > buffSize ? buffSize : availBytes;
      buffLen = file->read( buff, toRead );
      availBytes -= buffLen;
    }
    if (buffPtr >= buffLen){
      return false; // No data left!
    }
    if (buff){
      *(p++) = buff[buffPtr++];
    }
  }
  return true;
}

bool AudioGeneratorWAV::loop()
{
  if (!running) goto done; // Nothing to do here!

  // Try and stuff the buffer one sample at a time
  do
  {
    if (bitsPerSample == 8) {
      uint8_t l, r;
      if (!GetBufferedData(1, &l)) {
        if (stop()) goto done; // Actually stopped
        // File transitioned, reset buffer and continue
        continue;
      }
      if (channels == 2) {
        if (!GetBufferedData(1, &r)) {
          if (stop()) goto done;
          continue;
        }
      } else {
        r = 0;
      }
      lastSample[AudioOutput::LEFTCHANNEL] = l;
      lastSample[AudioOutput::RIGHTCHANNEL] = r;
    } else if (bitsPerSample == 16) {
      if (!GetBufferedData(2, &lastSample[AudioOutput::LEFTCHANNEL])) {
        if (stop()) goto done;
        continue;
      }
      if (channels == 2) {
        if (!GetBufferedData(2, &lastSample[AudioOutput::RIGHTCHANNEL])) {
          if (stop()) goto done;
          continue;
        }
      } else {
        lastSample[AudioOutput::RIGHTCHANNEL] = 0;
      }
    }
  } while (running && output->ConsumeSample(lastSample));

done:
  if (file != NULL){
    file->loop();
  }
  output->loop();

  return running;
}


bool AudioGeneratorWAV::ReadWAVInfo()
{
  uint32_t u32;
  uint16_t u16;
  int toSkip;

  // WAV specification document:
  // https://www.aelius.com/njh/wavemetatools/doc/riffmci.pdf

  // Header == "RIFF"
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (u32 != 0x46464952) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, invalid RIFF header, got: %08X \n"), (uint32_t) u32);
    return false;
  }

  // Skip ChunkSize
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };

  // Format == "WAVE"
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (u32 != 0x45564157) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, invalid WAVE header, got: %08X \n"), (uint32_t) u32);
    return false;
  }

  // there might be JUNK or PAD - ignore it by continuing reading until we get to "fmt "
  while (1) {
    if (!ReadU32(&u32)) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
      return false;
    };
    if (u32 == 0x20746d66) break; // 'fmt '
  };

  // subchunk size
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (u32 == 16) { toSkip = 0; }
  else if (u32 == 18) { toSkip = 18 - 16; }
  else if (u32 == 40) { toSkip = 40 - 16; }
  else {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, appears not to be standard PCM \n"));
    return false;
  } // we only do standard PCM

  // AudioFormat
  if (!ReadU16(&u16)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (u16 != 1) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, AudioFormat appears not to be standard PCM \n"));
    return false;
  } // we only do standard PCM

  // NumChannels
  if (!ReadU16(&channels)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if ((channels<1) || (channels>2)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, only mono and stereo are supported \n"));
    return false;
  } // Mono or stereo support only

  // SampleRate
  if (!ReadU32(&sampleRate)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (sampleRate < 1) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, unknown sample rate \n"));
    return false;
  }  // Weird rate, punt.  Will need to check w/DAC to see if supported

  // Ignore byterate and blockalign
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if (!ReadU16(&u16)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };

  // Bits per sample
  if (!ReadU16(&bitsPerSample)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  if ((bitsPerSample!=8) && (bitsPerSample != 16)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, only 8 or 16 bits is supported \n"));
    return false;
  }  // Only 8 or 16 bits

  // Skip any extra header
  while (toSkip) {
    uint8_t ign;
    if (!ReadU8(&ign)) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
      return false;
    };
    toSkip--;
  }

  // look for data subchunk
  do {
    // id == "data"
    if (!ReadU32(&u32)) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
      return false;
    };
    if (u32 == 0x61746164) break; // "data"
    // Skip size, read until end of chunk
    if (!ReadU32(&u32)) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
      return false;
    };
    if(!file->seek(u32, SEEK_CUR)) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data, seek failed\n"));
      return false;
    }
  } while (1);
  if (!file->isOpen()) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, file is not open\n"));
    return false;
  };

  // Skip size, read until end of file...
  if (!ReadU32(&u32)) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: failed to read WAV data\n"));
    return false;
  };
  availBytes = u32;
  fileBytes = u32;

  // Set up buffer - only reallocate if needed
  if (!buff) {
    buff = reinterpret_cast<uint8_t *>(malloc(buffSize));
    if (!buff) {
      audioLogger->printf_P(PSTR("AudioGeneratorWAV::ReadWAVInfo: cannot read WAV, failed to allocate buffer \n"));
      return false;
    }
  }
  // Reset buffer pointers for new file
  buffPtr = 0;
  buffLen = 0;

  return true;
}

bool AudioGeneratorWAV::begin(AudioFileSource *source, AudioOutput *output)
{
  if (!source) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: failed: invalid source\n"));
    return false;
  }
  file = source;
  if (!output) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: invalid output\n"));
    return false;
  }
  this->output = output;
  if (!file->isOpen()) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: file not open\n"));
    return false;
  } // Error

  if (!ReadWAVInfo()) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: failed during ReadWAVInfo\n"));
    return false;
  }

  if (!output->SetRate( sampleRate )) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: failed to SetRate in output\n"));
    return false;
  }
  if (!output->SetBitsPerSample( bitsPerSample )) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: failed to SetBitsPerSample in output\n"));
    return false;
  }
  if (!output->SetChannels( channels )) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: failed to SetChannels in output\n"));
    return false;
  }
  if (!output->begin()) {
    audioLogger->printf_P(PSTR("AudioGeneratorWAV::begin: output's begin did not return true\n"));
    return false;
  }

  running = true;

  return true;
}
