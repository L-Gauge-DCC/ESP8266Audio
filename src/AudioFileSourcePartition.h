/*
  AudioFileSourcePartition
  Read audio from a named custom ESP32 flash partition using esp_partition_read().
  The partition binary is produced by scripts/extract_sounds.py (pu_dcc project).

  Binary format
  ─────────────
    [Header]  magic(4) 'SWAV' + version(4) + count(4)
    [Index]   count × { name[64] + offset(4) + size(4) }  (72 bytes/entry)
    [Data]    raw WAV bytes; offsets relative to partition start

  Typical usage
  ─────────────
    // Once at boot:
    AudioFileSourcePartition::init();

    // Each time a sound is needed:
    AudioFileSourcePartition* src = AudioFileSourcePartition::find("engineIdle");
    if (src) { wav->begin(src, output); }

  Copyright (C) 2024  L-Gauge-DCC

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

#ifndef _AUDIOFILESOURCEPARTITION_H
#define _AUDIOFILESOURCEPARTITION_H

#ifdef ESP32

#include "AudioFileSource.h"
#include "esp_partition.h"

class AudioFileSourcePartition : public AudioFileSource
{
public:
  /**
   * Locate the named partition and load its index into heap.
   * Returns false if the partition is missing or the magic is invalid.
   * Safe to call multiple times; subsequent calls are no-ops.
   */
  static bool init(const char *label = "sounds");

  /**
   * Return a new AudioFileSourcePartition positioned at the start of the
   * named sound.  Returns nullptr if the name is absent from the index.
   * The caller owns the returned object and must delete it when done.
   */
  static AudioFileSourcePartition *find(const char *soundName);

  virtual uint32_t read(void *data, uint32_t len) override;
  virtual bool     seek(int32_t pos, int dir)     override;
  virtual bool     close()                        override;
  virtual bool     isOpen()                       override;
  virtual uint32_t getSize()                      override;
  virtual uint32_t getPos()                       override;
  // Each sound has a unique partition offset; use it as identity for setNextFile dedup.
  virtual const void* getFilePointer()            override { return (const void*)(uintptr_t)_offset; }

private:
  AudioFileSourcePartition(uint32_t partitionOffset, uint32_t size);

  static const esp_partition_t *_partition;

  struct SoundEntry {
    char     name[64];
    uint32_t offset;
    uint32_t size;
  };

  static SoundEntry *_index;
  static uint32_t    _count;

  uint32_t _offset;
  uint32_t _size;
  uint32_t _pos;
  bool     _isOpen;
};

#endif // ESP32
#endif // _AUDIOFILESOURCEPARTITION_H
