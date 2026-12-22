#pragma once

#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "esphome/core/optional.h"
#include "esphome/core/preferences.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/select/select.h"
#include "esphome/components/number/number.h"

#include <IRremoteESP8266.h>
#include <IRac.h>

namespace esphome {
namespace irremote_ac {

/// Every A/C protocol that IRac can drive, in the same order as
/// climate.py's PROTOCOL_OPTIONS (the Home Assistant select entity options).
struct AcProtocolEntry {
  const char *name;
  decode_type_t protocol;
};
extern const AcProtocolEntry AC_PROTOCOLS[];
extern const size_t AC_PROTOCOLS_COUNT;

class IrRemoteAcClimate : public Component, public climate::Climate {
 public:
  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_tx_pin(InternalGPIOPin *pin) { this->tx_pin_ = pin->get_pin(); }
  void set_protocol(decode_type_t protocol) { this->protocol_ = protocol; }
  decode_type_t get_protocol() const { return this->protocol_; }
  int16_t get_model() const { return this->model_; }
  void set_model(int16_t model) { this->model_ = model; }
  /// Re-transmit the current state (used after changing protocol/model from HA).
  void send_now() { this->send_(); }
  void set_celsius(bool celsius) { this->celsius_ = celsius; }
  void set_debounce(uint32_t debounce) { this->debounce_ = debounce; }
  void set_temperature_range(float minimum, float maximum) {
    this->minimum_temperature_ = minimum;
    this->maximum_temperature_ = maximum;
  }
  void set_sensor(sensor::Sensor *sensor) { this->sensor_ = sensor; }

 protected:
  void control(const climate::ClimateCall &call) override;
  climate::ClimateTraits traits() override;
  void send_();

  uint8_t tx_pin_{255};
  decode_type_t protocol_{decode_type_t::UNKNOWN};
  int16_t model_{-1};
  bool celsius_{true};
  uint32_t debounce_{0};
  uint32_t last_send_{0};
  float minimum_temperature_{16.0f};
  float maximum_temperature_{30.0f};
  sensor::Sensor *sensor_{nullptr};
  IRac *ac_{nullptr};
};

/// Home Assistant select entity: pick any of the 66 A/C protocols at runtime.
/// The choice survives a reboot (stored in ESPHome preferences / NVS).
class IrRemoteAcProtocolSelect : public select::Select, public Component {
 public:
  void setup() override;
  void dump_config() override;
  void set_parent(IrRemoteAcClimate *parent) { this->parent_ = parent; }

 protected:
  void control(size_t index) override;

  IrRemoteAcClimate *parent_{nullptr};
  ESPPreferenceObject pref_;
};

/// Home Assistant number entity: choose the protocol-specific model number.
class IrRemoteAcModelNumber : public number::Number, public Component {
 public:
  void setup() override;
  void set_parent(IrRemoteAcClimate *parent) { this->parent_ = parent; }

 protected:
  void control(float value) override;

  IrRemoteAcClimate *parent_{nullptr};
  ESPPreferenceObject pref_;
};

}  // namespace irremote_ac
}  // namespace esphome
