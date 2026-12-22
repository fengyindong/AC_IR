#include "ir_learn.h"
#include "esphome/core/log.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>

namespace esphome {
namespace ir_learn {

static const char *const TAG = "ir_learn";

void IrLearn::setup() {
  this->recv_ = new IRrecv(this->rx_pin_, this->buffer_size_, this->timeout_ms_,
                           /*save_buffer=*/false, this->timer_num_);
  this->recv_->enableIRIn();

  if (this->tx_pin_ != 255) {
    this->send_ = new IRsend(this->tx_pin_);
    this->send_->begin();
  }

  if (this->code_sensor_ != nullptr) {
    this->code_sensor_->publish_state(std::string("等待学习 - 按遥控器按键"));
  }
}

void IrLearn::loop() {
  if (this->recv_ == nullptr) {
    return;
  }
  if (this->recv_->decode(&this->results_)) {
    this->handle_results_();
    this->recv_->resume();
  }
}

void IrLearn::handle_results_() {
  String code = resultToHumanReadableBasic(&this->results_);
  if (code.length() == 0) {
    code = typeToString(this->results_.decode_type);
  }

  this->raw_us_.clear();
  String raw;

  // rawbuf[0] is the gap before the first mark. rawbuf[1] is a mark,
  // rawbuf[2] a space, and so on. IRrecv captures in kRawTick (0.5 us) ticks.
  for (uint16_t i = 1; i < this->results_.rawlen; i++) {
    const uint16_t ticks = this->results_.rawbuf[i];
    if (ticks == 0) {
      continue;
    }
    const int us = static_cast<int>(ticks) * kRawTick;
    const int signed_us = (i % 2 == 1) ? us : -us;
    this->raw_us_.push_back(signed_us);
    if (raw.length() > 0) {
      raw += ",";
    }
    raw += String(signed_us);
  }

  if (this->code_sensor_ != nullptr) {
    this->code_sensor_->publish_state(std::string(code.c_str()));
  }
  if (this->raw_sensor_ != nullptr) {
    this->raw_sensor_->publish_state(std::string(raw.c_str()));
  }

  ESP_LOGD(TAG, "Decoded %s, %d timings", code.c_str(), static_cast<int>(this->raw_us_.size()));
}

void IrLearn::start_learning() {
  this->raw_us_.clear();
  if (this->recv_ != nullptr) {
    this->recv_->resume();
  }
  if (this->code_sensor_ != nullptr) {
    this->code_sensor_->publish_state(std::string("等待学习 - 按遥控器按键"));
  }
  if (this->raw_sensor_ != nullptr) {
    this->raw_sensor_->publish_state(std::string(""));
  }
}

void IrLearn::replay() {
  if (this->send_ == nullptr) {
    ESP_LOGW(TAG, "No tx_pin configured, replay unavailable");
    return;
  }
  if (this->raw_us_.empty()) {
    ESP_LOGW(TAG, "Nothing learned yet");
    return;
  }

  std::vector<uint16_t> buf;
  buf.reserve(this->raw_us_.size());
  for (int value : this->raw_us_) {
    buf.push_back(static_cast<uint16_t>(value < 0 ? -value : value));
  }

  this->send_buffer_(buf);
}

void IrLearn::send_raw_string(const std::string &raw) {
  if (this->send_ == nullptr) {
    ESP_LOGW(TAG, "No tx_pin configured, sending unavailable");
    return;
  }
  std::vector<uint16_t> buf;
  size_t start = 0;
  while (start < raw.size()) {
    const size_t end = raw.find(',', start);
    const size_t len = end == std::string::npos ? std::string::npos : end - start;
    std::string token = raw.substr(start, len);
    // Trim whitespace so HA automations can pass pretty-printed lists.
    token.erase(token.begin(), std::find_if(token.begin(), token.end(), [](unsigned char c) {
      return !std::isspace(c);
    }));
    token.erase(std::find_if(token.rbegin(), token.rend(), [](unsigned char c) {
      return !std::isspace(c);
    }).base(), token.end());
    if (!token.empty()) {
      const long value = strtol(token.c_str(), nullptr, 10);
      long us = value < 0 ? -value : value;
      if (us > 65535) {
        us = 65535;
      }
      buf.push_back(static_cast<uint16_t>(us));
    }
    if (end == std::string::npos) {
      break;
    }
    start = end + 1;
  }
  if (buf.empty()) {
    ESP_LOGW(TAG, "Empty raw code");
    return;
  }
  this->raw_us_.clear();
  for (uint16_t us : buf) {
    this->raw_us_.push_back(us);
  }
  this->send_buffer_(buf);
}

void IrLearn::send_buffer_(const std::vector<uint16_t> &buf) {
  this->send_->sendRaw(buf.data(), static_cast<uint16_t>(buf.size()), this->frequency_hz_);
  ESP_LOGD(TAG, "Sent %d timings @ %d Hz", static_cast<int>(buf.size()),
           static_cast<int>(this->frequency_hz_));
}

void IrLearn::dump_config() {
  ESP_LOGCONFIG(TAG, "IRremoteESP8266 IR learner:");
  ESP_LOGCONFIG(TAG, "  RX pin: GPIO%d", this->rx_pin_);
  ESP_LOGCONFIG(TAG, "  TX pin: GPIO%d", this->tx_pin_);
  ESP_LOGCONFIG(TAG, "  Buffer: %d entries, timeout: %u ms", this->buffer_size_, this->timeout_ms_);
}

}  // namespace ir_learn
}  // namespace esphome
