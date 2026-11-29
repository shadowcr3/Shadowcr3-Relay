#pragma once
#include <math.h>
#include <stdint.h>

#include "relay_config.h"

namespace relay {

class DcBlocker {
 public:
  void seed(int raw12) { dc_ = raw12 << 16; }  
  int process(int raw12) {
    dc_ += ((raw12 << 16) - dc_) >> 9;  
    return (raw12 << 4) - (dc_ >> 12);
  }

 private:
  int32_t dc_ = 2048 << 16;
};

class HighPass {
 public:
  void init(float cutoffHz, float sampleRateHz) {
    const float w0 = 2.0f * 3.14159265f * cutoffHz / sampleRateHz;
    const float cw = cosf(w0);
    const float alpha = sinf(w0) / (2.0f * 0.70710678f);
    const float a0 = 1.0f + alpha;
    b0_ = (1.0f + cw) * 0.5f / a0;
    b1_ = -(1.0f + cw) / a0;
    b2_ = b0_;
    a1_ = -2.0f * cw / a0;
    a2_ = (1.0f - alpha) / a0;
    reset();
  }
  void reset() { z1_ = z2_ = 0.0f; }
  float process(float x) {
    const float y = b0_ * x + z1_;
    z1_ = b1_ * x - a1_ * y + z2_;
    z2_ = b2_ * x - a2_ * y;
    return y;
  }

 private:
  float b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, z1_ = 0, z2_ = 0;
};

class ToneGen {
 public:
  static constexpr int kAmplitude = 8000;

  void start(uint16_t freq1, uint16_t ms1, uint16_t freq2 = 0, uint16_t ms2 = 0) {
    freq_[0] = freq1;
    len_[0] = static_cast<uint32_t>(ms1) * SAMPLE_RATE_HZ / 1000;
    freq_[1] = freq2;
    len_[1] = static_cast<uint32_t>(ms2) * SAMPLE_RATE_HZ / 1000;
    seg_ = 0;
    total_ = left_ = len_[0];
    phase_ = 0.0f;
    active_ = left_ > 0;
  }

  bool active() const { return active_; }

  int16_t next() {
    if (!active_) return 0;
    const uint32_t pos = total_ - left_;
    float env = 1.0f;
    if (pos < kRamp) env = static_cast<float>(pos) / kRamp;
    if (left_ < kRamp) {
      const float e = static_cast<float>(left_) / kRamp;
      if (e < env) env = e;
    }
    phase_ += 2.0f * 3.14159265f * freq_[seg_] / SAMPLE_RATE_HZ;
    if (phase_ > 6.2831853f) phase_ -= 6.2831853f;
    const int16_t out = static_cast<int16_t>(kAmplitude * env * sinf(phase_));
    if (--left_ == 0) {
      if (seg_ == 0 && len_[1] > 0) {
        seg_ = 1;
        total_ = left_ = len_[1];
      } else {
        active_ = false;
      }
    }
    return out;
  }

 private:
  static constexpr uint32_t kRamp = 16;  
  uint16_t freq_[2] = {0, 0};
  uint32_t len_[2] = {0, 0};
  uint8_t seg_ = 0;
  uint32_t total_ = 0;
  uint32_t left_ = 0;
  float phase_ = 0.0f;
  bool active_ = false;
};

}  
