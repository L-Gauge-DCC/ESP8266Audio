/*
  AudioFileSourcePartition - see AudioFileSourcePartition.h
*/

#include "AudioFileSourcePartition.h"

#ifdef ESP32

#include <string.h>
#include <stdlib.h>
#include "esp_log.h"

static const char *TAG = "SoundPartition";

// ── Static members ─────────────────────────────────────────────────────────────
const esp_partition_t              *AudioFileSourcePartition::_partition = nullptr;
AudioFileSourcePartition::SoundEntry *AudioFileSourcePartition::_index   = nullptr;
uint32_t                            AudioFileSourcePartition::_count     = 0;

static constexpr uint32_t ENTRY_SIZE  = 72;  // 64 (name) + 4 (offset) + 4 (size)
static constexpr uint32_t HEADER_SIZE = 12;  // magic(4) + version(4) + count(4)

// ── init() ─────────────────────────────────────────────────────────────────────
bool AudioFileSourcePartition::init(const char *label)
{
  if (_partition) return true; // already initialised

  _partition = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label);

  if (!_partition) {
    ESP_LOGE(TAG, "Partition '%s' not found", label);
    return false;
  }

  // Read 12-byte header
  struct {
    uint8_t  magic[4];
    uint32_t version;
    uint32_t count;
  } hdr;

  esp_err_t err = esp_partition_read(_partition, 0, &hdr, sizeof(hdr));
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Header read failed: %d", err);
    _partition = nullptr;
    return false;
  }

  if (hdr.magic[0] != 'S' || hdr.magic[1] != 'W' ||
      hdr.magic[2] != 'A' || hdr.magic[3] != 'V') {
    ESP_LOGE(TAG, "Bad magic — partition not flashed yet?");
    _partition = nullptr;
    return false;
  }

  if (hdr.version != 1) {
    ESP_LOGE(TAG, "Unsupported partition version: %u", hdr.version);
    _partition = nullptr;
    return false;
  }

  if (hdr.count == 0 || hdr.count > 512) {
    ESP_LOGE(TAG, "Unexpected entry count: %u", hdr.count);
    _partition = nullptr;
    return false;
  }

  // Read index
  free(_index);
  _index = static_cast<SoundEntry *>(malloc(hdr.count * ENTRY_SIZE));
  if (!_index) {
    ESP_LOGE(TAG, "OOM allocating sound index (%u entries)", hdr.count);
    _partition = nullptr;
    return false;
  }

  err = esp_partition_read(_partition, HEADER_SIZE, _index, hdr.count * ENTRY_SIZE);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Index read failed: %d", err);
    free(_index); _index = nullptr;
    _partition = nullptr;
    return false;
  }

  _count = hdr.count;
  ESP_LOGI(TAG, "Sound partition ready: %u sounds", _count);
  return true;
}

// ── find() ─────────────────────────────────────────────────────────────────────
AudioFileSourcePartition *AudioFileSourcePartition::find(const char *soundName)
{
  if (!_partition || !_index || _count == 0) {
    ESP_LOGE(TAG, "find('%s') called before init()", soundName);
    return nullptr;
  }

  for (uint32_t i = 0; i < _count; i++) {
    if (strncmp(_index[i].name, soundName, 63) == 0) {
      return new AudioFileSourcePartition(_index[i].offset, _index[i].size);
    }
  }

  ESP_LOGW(TAG, "Sound '%s' not found in partition", soundName);
  return nullptr;
}

// ── Constructor ────────────────────────────────────────────────────────────────
AudioFileSourcePartition::AudioFileSourcePartition(uint32_t offset, uint32_t size)
  : _offset(offset), _size(size), _pos(0), _isOpen(true)
{
}

// ── AudioFileSource interface ──────────────────────────────────────────────────
uint32_t AudioFileSourcePartition::read(void *data, uint32_t len)
{
  if (!_isOpen || !_partition) return 0;

  uint32_t remaining = _size - _pos;
  if (len > remaining) len = remaining;
  if (len == 0) return 0;

  esp_err_t err = esp_partition_read(_partition, _offset + _pos, data, len);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_partition_read failed at 0x%08X: %d", _offset + _pos, err);
    return 0;
  }

  _pos += len;
  return len;
}

bool AudioFileSourcePartition::seek(int32_t pos, int dir)
{
  int32_t newPos;
  if      (dir == SEEK_SET) newPos = pos;
  else if (dir == SEEK_CUR) newPos = static_cast<int32_t>(_pos) + pos;
  else                      newPos = static_cast<int32_t>(_size) + pos;

  if (newPos < 0 || static_cast<uint32_t>(newPos) > _size) return false;
  _pos = static_cast<uint32_t>(newPos);
  return true;
}

bool AudioFileSourcePartition::close()
{
  _isOpen = false;
  return true;
}

bool AudioFileSourcePartition::isOpen()
{
  return _isOpen;
}

uint32_t AudioFileSourcePartition::getSize()
{
  return _size;
}

uint32_t AudioFileSourcePartition::getPos()
{
  return _pos;
}

#endif // ESP32
