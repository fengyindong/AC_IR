#pragma once

#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/components/button/button.h"
#include "esphome/components/text_sensor/text_sensor.h"

#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>

namespace esphome {
namespace ir_learn {

/// Concrete button: all actions are wired through add_on_press_callback.
class IrLearnButton : public button::Button {
 protected:
  void press_action() override {}
};

class IrLearn : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::BUS; }

  void set_rx_pin(InternalGPIOPin *pin) { this->rx_pin_ = pin->get_pin(); }
  void set_tx_pin(InternalGPIOPin *pin) { this->tx_pin_ = pin->get_pin(); }
  void set_buffer_size(uint16_t size) { this->buffer_size_ = size; }
  void set_timeout_ms(uint8_t timeout) { this->timeout_ms_ = timeout; }
  void set_timer_num(uint8_t timer) { this->timer_num_ = timer; }
  void set_frequency_hz(uint16_t frequency) { this->frequency_hz_ = frequency; }

  void set_code_text_sensor(text_sensor::TextSensor *sensor) { this->code_sensor_ = sensor; }
  void set_raw_text_sensor(text_sensor::TextSensor *sensor) { this->raw_sensor_ = sensor; }

  void set_learn_button(button::Button *button) {
    button->add_on_press_callback([this]() { this->start_learning(); });
  }
  void set_replay_button(button::Button *button) {
    button->add_on_press_callback([this]() { this->replay(); });
  }

  /// Raw capture in signed microseconds (+mark / -space), usable in YAML lambdas.
  std::vector<int> get_raw_us() const { return this->raw_us_; }

  void start_learning();
  void replay();
  /// Send a comma-separated list of signed microseconds coming from Home Assistant
  /// (e.g. the value of the "raw timings" text sensor).
  void send_raw_string(const std::string &raw);

 protected:
  void handle_results_();
  void send_buffer_(const std::vector<uint16_t> &buf);

  uint8_t rx_pin_{255};
  uint8_t tx_pin_{255};
  uint16_t buffer_size_{1024};
  uint8_t timeout_ms_{50};
  uint8_t timer_num_{1};

  IRrecv *recv_{nullptr};
  IRsend *send_{nullptr};
  decode_results results_{};
  std::vector<int> raw_us_;
  uint16_t frequency_hz_{38000};

  text_sensor::TextSensor *code_sensor_{nullptr};
  text_sensor::TextSensor *raw_sensor_{nullptr};
};

}  // namespace ir_learn
}  // namespace esphome
