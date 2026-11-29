#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "relay_adpcm.h"
#include "relay_config.h"

namespace relay {

class TxFramer {
 public:
  void reset() {
    enc_.reset();
    have_ = false;
  }

  bool push(const int16_t *pcm, uint8_t *plain) {
    const AdpcmState before = enc_.state();
    uint8_t data[FRAME_DATA_BYTES];
    enc_.encodeData(pcm, data);
    const bool ready = have_;
    if (have_) {
      adpcmPackState(prevState_, plain);
      memcpy(plain + ADPCM_STATE_BYTES, prevData_, FRAME_DATA_BYTES);
      memcpy(plain + ADPCM_STATE_BYTES + FRAME_DATA_BYTES, data, FRAME_DATA_BYTES);
    }
    prevState_ = before;
    memcpy(prevData_, data, FRAME_DATA_BYTES);
    have_ = true;
    return ready;
  }

 private:
  AdpcmEncoder enc_;
  AdpcmState prevState_;
  uint8_t prevData_[FRAME_DATA_BYTES] = {0};
  bool have_ = false;
};

template <typename Ring>
class RxDepacketizer {
 public:
  struct Stats {
    uint32_t packets = 0;
    uint32_t bursts = 0;
    uint32_t recovered = 0;        
    uint32_t concealedFrames = 0;  
    uint32_t resyncs = 0;
    uint32_t droppedHighWater = 0;
  };
  Stats stats;

  void reset() { synced_ = false; }

  bool burstActive(uint32_t nowMs) const { return synced_ && (nowMs - lastMs_) <= BURST_GAP_MS; }

  void onFrames(uint64_t ctr, const uint8_t *plain, Ring &ring, uint32_t nowMs) {
    if (synced_ && (nowMs - lastMs_) > BURST_GAP_MS) synced_ = false;
    lastMs_ = nowMs;

    bool pushPrev = false;
    bool realRecovery = false;
    uint8_t lost = 0;
    if (!synced_) {
      synced_ = true;
      lastSample_ = 0;
      pushPrev = true;
      ++stats.bursts;
    } else if (ctr < next_) {
      ++stats.resyncs; 
    } else {
      const uint64_t gap = ctr - next_;
      if (gap >= 1 && gap <= MAX_CONCEAL_FRAMES) {
        pushPrev = true;
        realRecovery = true;
        lost = static_cast<uint8_t>(gap - 1);
      } else if (gap > MAX_CONCEAL_FRAMES) {
        ++stats.resyncs;
      }
    }
    next_ = ctr + 1;

    const size_t need = static_cast<size_t>(FRAME_SAMPLES) * (1u + (pushPrev ? 1u : 0u) + lost);
    if (ring.size() + need > HIGH_WATER_SAMPLES) {
      ++stats.droppedHighWater;
      return;
    }

    AdpcmState st = adpcmUnpackState(plain);
    int16_t prevPcm[FRAME_SAMPLES];
    int16_t curPcm[FRAME_SAMPLES];
    adpcmDecodeData(st, plain + ADPCM_STATE_BYTES, prevPcm);                       
    adpcmDecodeData(st, plain + ADPCM_STATE_BYTES + FRAME_DATA_BYTES, curPcm);     
    for (uint8_t i = 0; i < lost; ++i) pushConcealment(ring);
    stats.concealedFrames += lost;
    if (pushPrev) {
      pushFrame(prevPcm, ring);
      if (realRecovery) ++stats.recovered;
    }
    pushFrame(curPcm, ring);
    ++stats.packets;
  }

 private:
  void pushFrame(const int16_t *pcm, Ring &ring) {
    for (uint8_t i = 0; i < FRAME_SAMPLES; ++i) ring.push(pcm[i]);
    lastSample_ = pcm[FRAME_SAMPLES - 1];
  }

  void pushConcealment(Ring &ring) {
    for (int i = 0; i < FRAME_SAMPLES; ++i)
      ring.push(static_cast<int16_t>(static_cast<int32_t>(lastSample_) * (FRAME_SAMPLES - i) / FRAME_SAMPLES));
    lastSample_ = 0;
  }

  bool synced_ = false;
  uint64_t next_ = 0;
  uint32_t lastMs_ = 0;
  int16_t lastSample_ = 0;
};

template <typename Ring>
class Playout {
 public:
  uint32_t stops = 0;  

  bool playing() const { return playing_; }

  void reset() {
    playing_ = false;
    idle_ = 0;
  }

  int16_t next(Ring &ring, size_t prebuffer) {
    if (!playing_) {
      const size_t n = ring.size();
      if (n >= prebuffer) {
        playing_ = true;
        idle_ = 0;
      } else {
        if (n > 0 && ++idle_ > FLUSH_TICKS) {
          int16_t discard;
          while (ring.pop(discard)) {
          }
          idle_ = 0;
        }
        return 0;
      }
    }
    int16_t s;
    if (!ring.pop(s)) {
      playing_ = false;
      ++stops;
      return 0;
    }
    return s;
  }

 private:
  bool playing_ = false;
  uint32_t idle_ = 0;
};

}  
