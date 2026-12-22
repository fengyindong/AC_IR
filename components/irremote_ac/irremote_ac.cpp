#include "irremote_ac.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"

#include <algorithm>
#include <cmath>

namespace esphome {
namespace irremote_ac {

static const char *const TAG = "irremote_ac";

// Generated from vendor/IRremoteESP8266-master/src/IRac.cpp
// (IRac::isProtocolSupported). Order MUST match climate.py's PROTOCOL_OPTIONS.
#define AC_ENTRY(name) {#name, ::name}
const AcProtocolEntry AC_PROTOCOLS[] = {
  AC_ENTRY(AIRTON), AC_ENTRY(AIRWELL), AC_ENTRY(AMCOR), AC_ENTRY(ARGO),
  AC_ENTRY(BOSCH144), AC_ENTRY(CARRIER_AC64), AC_ENTRY(COOLIX), AC_ENTRY(CORONA_AC),
  AC_ENTRY(DAIKIN), AC_ENTRY(DAIKIN2), AC_ENTRY(DAIKIN64), AC_ENTRY(DAIKIN128),
  AC_ENTRY(DAIKIN152), AC_ENTRY(DAIKIN160), AC_ENTRY(DAIKIN176), AC_ENTRY(DAIKIN216),
  AC_ENTRY(DAIKIN312), AC_ENTRY(DELONGHI_AC), AC_ENTRY(ECOCLIM), AC_ENTRY(ELECTRA_AC),
  AC_ENTRY(EUROM), AC_ENTRY(FUJITSU_AC), AC_ENTRY(GOODWEATHER), AC_ENTRY(GREE),
  AC_ENTRY(HAIER_AC), AC_ENTRY(HAIER_AC160), AC_ENTRY(HAIER_AC176), AC_ENTRY(HAIER_AC_YRW02),
  AC_ENTRY(HITACHI_AC), AC_ENTRY(HITACHI_AC1), AC_ENTRY(HITACHI_AC264), AC_ENTRY(HITACHI_AC296),
  AC_ENTRY(HITACHI_AC344), AC_ENTRY(HITACHI_AC424), AC_ENTRY(KELON), AC_ENTRY(KELVINATOR),
  AC_ENTRY(LG), AC_ENTRY(LG2), AC_ENTRY(MIDEA), AC_ENTRY(MIRAGE),
  AC_ENTRY(MITSUBISHI_AC), AC_ENTRY(MITSUBISHI112), AC_ENTRY(MITSUBISHI136),
  AC_ENTRY(MITSUBISHI_HEAVY_88), AC_ENTRY(MITSUBISHI_HEAVY_152),
  AC_ENTRY(NEOCLIMA), AC_ENTRY(PANASONIC_AC), AC_ENTRY(PANASONIC_AC32), AC_ENTRY(RHOSS),
  AC_ENTRY(SAMSUNG_AC), AC_ENTRY(SANYO_AC), AC_ENTRY(SANYO_AC88), AC_ENTRY(SHARP_AC),
  AC_ENTRY(TCL112AC), AC_ENTRY(TECHNIBEL_AC), AC_ENTRY(TECO), AC_ENTRY(TEKNOPOINT),
  AC_ENTRY(TOSHIBA_AC), AC_ENTRY(TRANSCOLD), AC_ENTRY(TROTEC), AC_ENTRY(TROTEC_3550),
  AC_ENTRY(TRUMA), AC_ENTRY(VESTEL_AC), AC_ENTRY(VOLTAS), AC_ENTRY(WHIRLPOOL_AC),
  AC_ENTRY(YORK),
};
#undef AC_ENTRY
const size_t AC_PROTOCOLS_COUNT = sizeof(AC_PROTOCOLS) / sizeof(AC_PROTOCOLS[0]);

static const uint32_t PROTOCOL_PREF_HASH = 0x49524143UL;  // "IRAC" protocol slot
static const uint32_t MODEL_PREF_HASH = 0x494D4F44UL;     // "IMOD" model slot

static stdAc::opmode_t to_ac_mode(climate::ClimateMode mode) {
  switch (mode) {
    case climate::CLIMATE_MODE_COOL:
      return stdAc::opmode_t::kCool;
    case climate::CLIMATE_MODE_HEAT:
      return stdAc::opmode_t::kHeat;
    case climate::CLIMATE_MODE_DRY:
      return stdAc::opmode_t::kDry;
    case climate::CLIMATE_MODE_FAN_ONLY:
      return stdAc::opmode_t::kFan;
    case climate::CLIMATE_MODE_HEAT_COOL:
    case climate::CLIMATE_MODE_AUTO:
      return stdAc::opmode_t::kAuto;
    default:
      return stdAc::opmode_t::kOff;
  }
}

static stdAc::fanspeed_t to_ac_fan(climate::ClimateFanMode mode) {
  switch (mode) {
    case climate::CLIMATE_FAN_QUIET:
      return stdAc::fanspeed_t::kMin;
    case climate::CLIMATE_FAN_LOW:
      return stdAc::fanspeed_t::kLow;
    case climate::CLIMATE_FAN_MEDIUM:
      return stdAc::fanspeed_t::kMedium;
    case climate::CLIMATE_FAN_HIGH:
      return stdAc::fanspeed_t::kHigh;
    default:
      return stdAc::fanspeed_t::kAuto;
  }
}

static stdAc::swingv_t to_ac_swing_v(climate::ClimateSwingMode mode) {
  switch (mode) {
    case climate::CLIMATE_SWING_VERTICAL:
    case climate::CLIMATE_SWING_BOTH:
      return stdAc::swingv_t::kAuto;
    default:
      return stdAc::swingv_t::kOff;
  }
}

static stdAc::swingh_t to_ac_swing_h(climate::ClimateSwingMode mode) {
  switch (mode) {
    case climate::CLIMATE_SWING_HORIZONTAL:
    case climate::CLIMATE_SWING_BOTH:
      return stdAc::swingh_t::kAuto;
    default:
      return stdAc::swingh_t::kOff;
  }
}

void IrRemoteAcClimate::setup() {
  this->ac_ = new IRac(this->tx_pin_);

  if (!IRac::isProtocolSupported(this->protocol_)) {
    ESP_LOGW(TAG, "Protocol %s is not supported by IRac; no frame will be sent.",
             typeToString(this->protocol_).c_str());
  }

  if (this->sensor_ != nullptr) {
    this->sensor_->add_on_state_callback([this](float state) {
      this->current_temperature = state;
      this->publish_state();
    });
    if (!std::isnan(this->sensor_->state)) {
      this->current_temperature = this->sensor_->state;
    }
  }

#ifdef USE_CLIMATE_PREFERENCES
  auto restore = this->restore_state_();
  if (restore.has_value()) {
    restore->apply(this);
  } else
#endif
  {
    this->mode = climate::CLIMATE_MODE_OFF;
    this->fan_mode = climate::CLIMATE_FAN_AUTO;
    this->swing_mode = climate::CLIMATE_SWING_OFF;
    this->target_temperature = this->minimum_temperature_ + 9.0f;
    if (this->target_temperature > this->maximum_temperature_) {
      this->target_temperature = this->maximum_temperature_;
    }
  }
  if (std::isnan(this->target_temperature)) {
    this->target_temperature = 25.0f;
  }
  this->target_temperature = std::clamp(this->target_temperature,
                                        this->minimum_temperature_,
                                        this->maximum_temperature_);
  this->publish_state();
}

void IrRemoteAcClimate::dump_config() {
  LOG_CLIMATE("", "IRremoteESP8266 A/C", this);
  ESP_LOGCONFIG(TAG, "  Protocol: %s", typeToString(this->protocol_).c_str());
  ESP_LOGCONFIG(TAG, "  Model: %d", this->model_);
  ESP_LOGCONFIG(TAG, "  TX pin: GPIO%d", this->tx_pin_);
  ESP_LOGCONFIG(TAG, "  Celsius: %s", YESNO(this->celsius_));
  ESP_LOGCONFIG(TAG, "  Debounce: %lu ms", (unsigned long) this->debounce_);
}

climate::ClimateTraits IrRemoteAcClimate::traits() {
  climate::ClimateTraits traits;
  traits.set_supported_modes(
      {climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_COOL, climate::CLIMATE_MODE_HEAT,
       climate::CLIMATE_MODE_DRY, climate::CLIMATE_MODE_FAN_ONLY,
       climate::CLIMATE_MODE_HEAT_COOL});
  traits.set_supported_fan_modes(
      {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_QUIET, climate::CLIMATE_FAN_LOW,
       climate::CLIMATE_FAN_MEDIUM, climate::CLIMATE_FAN_HIGH});
  traits.set_supported_swing_modes(
      {climate::CLIMATE_SWING_OFF, climate::CLIMATE_SWING_VERTICAL,
       climate::CLIMATE_SWING_HORIZONTAL, climate::CLIMATE_SWING_BOTH});
  traits.set_visual_min_temperature(this->minimum_temperature_);
  traits.set_visual_max_temperature(this->maximum_temperature_);
  traits.set_visual_temperature_step(1.0f);
  if (this->sensor_ != nullptr) {
    traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  }
  return traits;
}

void IrRemoteAcClimate::control(const climate::ClimateCall &call) {
  if (call.get_mode().has_value()) {
    this->mode = *call.get_mode();
  }
  if (call.get_target_temperature().has_value()) {
    this->target_temperature = std::clamp(*call.get_target_temperature(),
                                          this->minimum_temperature_,
                                          this->maximum_temperature_);
  }
  if (call.get_fan_mode().has_value()) {
    this->fan_mode = *call.get_fan_mode();
  }
  if (call.get_swing_mode().has_value()) {
    this->swing_mode = *call.get_swing_mode();
  }

  this->publish_state();

  if (this->debounce_ == 0) {
    this->send_();
  } else {
    this->set_timeout("ir_send", this->debounce_, [this]() { this->send_(); });
  }
}

void IrRemoteAcClimate::send_() {
  if (this->ac_ == nullptr || !IRac::isProtocolSupported(this->protocol_)) {
    return;
  }

  const bool power = this->mode != climate::CLIMATE_MODE_OFF;
  const float degrees = std::isnan(this->target_temperature) ? 25.0f : this->target_temperature;
  const stdAc::fanspeed_t fan = to_ac_fan(this->fan_mode.value_or(climate::CLIMATE_FAN_AUTO));
  const stdAc::swingv_t swing_v = to_ac_swing_v(this->swing_mode);
  const stdAc::swingh_t swing_h = to_ac_swing_h(this->swing_mode);

  const bool ok = this->ac_->sendAc(
      this->protocol_, this->model_, power, to_ac_mode(this->mode), degrees,
      this->celsius_, fan, swing_v, swing_h,
      /*quiet=*/false, /*turbo=*/false, /*econo=*/false, /*light=*/false,
      /*filter=*/false, /*clean=*/false, /*beep=*/false);

  this->last_send_ = millis();
  if (!ok) {
    ESP_LOGW(TAG, "IRac::sendAc() failed for protocol %s", typeToString(this->protocol_).c_str());
  }
}

void IrRemoteAcProtocolSelect::setup() {
  this->pref_ = global_preferences->make_preference<int16_t>(PROTOCOL_PREF_HASH, true);

  size_t index = AC_PROTOCOLS_COUNT;
  int16_t saved = 0;
  if (this->pref_.load(&saved)) {
    for (size_t i = 0; i < AC_PROTOCOLS_COUNT; i++) {
      if (static_cast<int16_t>(AC_PROTOCOLS[i].protocol) == saved) {
        index = i;
        break;
      }
    }
  }
  if (index == AC_PROTOCOLS_COUNT && this->parent_ != nullptr) {
    const decode_type_t current = this->parent_->get_protocol();
    for (size_t i = 0; i < AC_PROTOCOLS_COUNT; i++) {
      if (AC_PROTOCOLS[i].protocol == current) {
        index = i;
        break;
      }
    }
  }
  if (index >= AC_PROTOCOLS_COUNT) {
    index = 0;
  }
  if (this->parent_ != nullptr) {
    this->parent_->set_protocol(AC_PROTOCOLS[index].protocol);
  }
  this->publish_state(index);
}

void IrRemoteAcProtocolSelect::control(size_t index) {
  if (index >= AC_PROTOCOLS_COUNT || this->parent_ == nullptr) {
    return;
  }
  const auto &entry = AC_PROTOCOLS[index];
  this->parent_->set_protocol(entry.protocol);
  this->publish_state(index);

  int16_t saved = static_cast<int16_t>(entry.protocol);
  this->pref_.save(&saved);
  ESP_LOGI(TAG, "A/C protocol set to %s", entry.name);
  this->parent_->send_now();
}

void IrRemoteAcProtocolSelect::dump_config() {
  ESP_LOGCONFIG(TAG, "  Runtime protocol select: %zu protocols", AC_PROTOCOLS_COUNT);
}

void IrRemoteAcModelNumber::setup() {
  this->pref_ = global_preferences->make_preference<int16_t>(MODEL_PREF_HASH, true);
  float value = this->parent_ != nullptr ? this->parent_->get_model() : -1.0f;
  int16_t saved = -1;
  if (this->pref_.load(&saved)) {
    value = saved;
  }
  if (this->parent_ != nullptr) {
    this->parent_->set_model(static_cast<int16_t>(value));
  }
  this->publish_state(value);
}

void IrRemoteAcModelNumber::control(float value) {
  const int16_t model = static_cast<int16_t>(value);
  if (this->parent_ != nullptr) {
    this->parent_->set_model(model);
  }
  this->publish_state(value);
  this->pref_.save(&model);
  ESP_LOGI(TAG, "A/C model set to %d", model);
}

}  // namespace irremote_ac
}  // namespace esphome
