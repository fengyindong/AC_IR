# ESP32-S3 空调红外遥控模块（IRremoteESP8266 + ESPHome）

面向 **ESP32-S3-WROOM-1-N16R8**（16 MB Flash + 8 MB Octal PSRAM）的红外空调控制方案：
把 [IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266) **v2.9.0 源码放在本地**（`vendor/`），
用 ESPHome 外部组件直接调用 `IRac` / `IRrecv` / `IRsend`，编译成一份可直接 OTA 的固件，
接入 Home Assistant 后即得到：

- 1 个标准 `climate` 实体（温度 / 模式 / 风速 / 摆风）
- 1 个 `select` 实体：**全部 66 种空调协议随时切换，无需重新编译**
- 1 个 `number` 实体：协议专用 model 号
- 2 个 `text_sensor`：解码结果、原始时序
- 2 个 `button`：开始学习、回放
- 1 个 HA 服务 `esphome.<设备名>_send_ir_raw`：直接下发任意 raw 码

> 已用本机 **ESPHome 2026.8.0 + Arduino-ESP32 3.3.11 + ESP-IDF 5.5.5** 实际编译验证，详见第 9 节。
> 源码来自用户提供的 `IRremoteESP8266-master.zip`，解压后 `library.json` 显示版本 2.9.0。

---

## 1. 调研 / 源码核对结论

| 检查项 | 结论 |
|---|---|
| 库版本 | `library.properties` / `library.json` = **2.9.0**，`frameworks: arduino`，`platforms: espressif8266/espressif32` |
| 协议规模 | `src/IRremoteESP8266.h` 的 `decode_type_t` 共 **131** 个枚举；`src/IRac.cpp` 的 `IRac::isProtocolSupported()` 中 **66 个**可由通用空调状态引擎 `sendAc()` 驱动 |
| ESP32-S3 发射 | `IRsend` 用软件延时做 38 kHz 调制（`IRsend::sendRaw` / `mark` / `space`），不依赖 RMT / LEDC，S3 可用 |
| ESP32-S3 接收 | `src/IRrecv.cpp` 有 `_ESP32_ARDUINO_CORE_V3PLUS` 分支，使用 `timerBegin(1000000)` / `timerAlarm(timer, ..., false, 0)`，已适配 Arduino-ESP32 3.x；`IRrecv` 构造函数在 ESP32 上带第 5 个 `timer_num` 参数 |
| 框架 | **必须 `framework: type: arduino`**。ESPHome 2026.1 起 ESP32 默认是 ESP-IDF；IRremoteESP8266 依赖 `Arduino.h` / `String` / `millis()` |
| 库引入 | **必须在 `esphome: libraries:` 显式声明**。2026.2 起 Arduino 库默认不编译；本项目用 `file://` **离线引用本地源码**，首次编译不联网拉库 |
| 工具链 | 2026.8 使用原生 ESP-IDF 工具链（CMake/Ninja），Arduino 作为 IDF 组件参与编译，无需 PlatformIO |
| 学码 | `IRrecv::decode()` 在主循环里轮询，支持全库解码；`rawbuf[i] * kRawTick` 换算为微秒后输出 |
| API / OTA | native API 强制加密；2026.8 中 `ota: - platform: esphome` 不再接受 `encryption:` 子项 |

### 「全部空调库都能适配」是怎么做到的

不是给每个品牌写一份组件，而是调用库里唯一的通用入口：

```cpp
IRac::sendAc(vendor, model, power, mode, degrees, celsius,
             fanspeed, swingv, swingh, quiet, turbo, econo, light, filter, clean, beep)
```

`vendor` 用 `decode_type_t` 枚举。组件把 66 个枚举做成一张静态表，与
`components/irremote_ac/climate.py` 的 `PROTOCOL_OPTIONS` 一一对应，
因此 YAML 里能填、HA 下拉框里能选、C++ 里能发，三者是同一份清单。

> 库中还有 8 个 A/C 相关枚举（CARRIER_AC / CARRIER_AC40 / CARRIER_AC84 /
> CARRIER_AC128 / HITACHI_AC2 / HITACHI_AC3 / SANYO_AC152 / TCL96AC）不在
> `IRac::isProtocolSupported()` 里 —— 库本身也不允许用通用状态引擎发它们。
> 这类协议的码可以用本项目的「学码 + raw 回放 / `send_ir_raw`」原样发送。

---

## 2. 目录结构

```
.
├── README.md                        # 本文档
├── ac_ir_remote.yaml                # 主配置（已实测编译）
├── ac_ir_remote_native.yaml         # 备选：纯 ESPHome / ESP-IDF，不用 Arduino
├── secrets.yaml.example             # 密钥模板
├── secrets.yaml                     # 本地密钥（当前是占位值，烧录前请填自己的）
├── components/                      # ESPHome 外部组件（local source）
│   ├── irremote_ac/
│   │   ├── __init__.py              # AUTO_LOAD: climate/sensor/select/number/preferences
│   │   ├── climate.py               # 66 个协议表 + climate 平台
│   │   ├── select.py                # HA 协议下拉框（NVS 持久化）
│   │   ├── number.py                # HA model 输入框
│   │   ├── irremote_ac.h / .cpp     # IRac 状态引擎 + select/number 实体
│   └── ir_learn/
│       ├── __init__.py / text_sensor.py / button.py
│       ├── ir_learn.h / .cpp        # IRrecv 学码、解码、IRsend 回放、raw 服务
└── vendor/IRremoteESP8266-master/  # 你提供的 ZIP 解压出的 v2.9.0 源码
    └── src/                        # 141 个库源文件，被 file:// 就地引用
```

`vendor/` 目录**不要改名、不要移动**；如果移动了，改 YAML 顶部的 `ir_library_path` 即可。

---

## 3. 硬件与接线

### 3.1 N16R8 注意事项

- `N16R8` = 16 MB Flash + **8 MB Octal PSRAM**，YAML 必须显式配置，否则启动异常：

  ```yaml
  psram:
    mode: octal
    speed: 80MHz
  ```

- 板型用 `esp32-s3-devkitc-1`（8 MB Octal PSRAM / 16 MB Flash 的标准配置）。
- **不要用作红外引脚的 GPIO**：26–37（Flash/PSRAM 占用）、19/20（USB/JTAG）、
  43/44（USB-串口）、0/3/46（strapping）。

本配置选用：

| 用途 | GPIO | 说明 |
|---|---|---|
| 空调发码 | GPIO4 | `climate` 的 `tx_pin` |
| 学码回放 | GPIO5 | `ir_learn` 的 `tx_pin` |
| 接收头 OUT | GPIO8 | `ir_learn` 的 `pin` |

两者可共用同一个发射引脚，分开配置便于调试。

### 3.2 发射电路

GPIO 驱动能力有限，需要三极管驱动 IR LED：

```
GPIO4 ── 100Ω ── NPN 基极(2N2222 / S8050)
3.3V  ── IR LED(940nm) ── 10Ω ── 三极管集电极
                                 三极管发射极 ── GND
```

若用成品「低电平点亮」的发射板，把引脚写成 `inverted: true` 的形式：

```yaml
    tx_pin:
      number: GPIO4
      inverted: true
      mode: OUTPUT
```

### 3.3 接收头

VS1838B / TSOP38238 等一体化解调头：`VCC→3.3V`、`GND→GND`、`OUT→GPIO8`。
多数模块输出低电平有效，如果学码收不到，先给接收引脚加 `inverted: true`。

---

## 4. 快速开始（离线编译）

1. 本机安装 ESPHome（本次验证用 **2026.8.0**）：

   ```bash
   pip install -U esphome==2026.8.0
   ```

2. 填写 `secrets.yaml`（Wi-Fi 与 API 加密 key）：

   ```bash
   esphome gen-key     # 生成 44 字符 base64 key
   ```

3. 如移动过项目目录，改 `ac_ir_remote.yaml` 顶部的绝对路径：

   ```yaml
   substitutions:
     ir_library_path: "file:///C:/你的/绝对路径/vendor/IRremoteESP8266-master"
   ```

   必须是 `file://` + **绝对路径**（Windows 用正斜杠）。这是 ESPHome 2026.8 支持的本地库写法，
   不会复制源码、不会联网拉库；改了 vendor 里的源码，下次编译直接生效。

4. 校验与编译：

   ```powershell
   esphome config ac_ir_remote.yaml
   esphome compile ac_ir_remote.yaml
   esphome run ac_ir_remote.yaml      # 首次 USB 烧录并看日志
   esphome upload ac_ir_remote.yaml   # 之后走 OTA
   ```

   ⚠️ **在 Windows 上请用 PowerShell 或 CMD 执行编译**，不要在 Git Bash / MSYS 里执行：
   后者带 `MSYSTEM=MINGW64` 环境变量，ESP-IDF 工具链会直接报
   `MSys/Mingw is not supported`（本次实测踩过）。

5. Home Assistant：设置 → 设备与服务 → 添加集成 → ESPHome，填 `secrets.yaml` 中的 key。
   设备被自动发现，所有实体直接可用。

---

## 5. Home Assistant 里能做什么

| 实体 / 服务 | 用途 |
|---|---|
| `climate.空调` | 开关、温度（16–30 ℃）、模式（制冷/制热/除湿/送风/自动）、风速（自动/静音/低/中/高）、摆风（关/垂直/水平/双向） |
| `select.空调协议 Protocol` | **66 个协议任选**，切换后立即用当前状态重新发一帧；选择写入 NVS，重启不丢 |
| `number.空调型号 Model` | -1~20 的 model 号（Panasonic / Fujitsu / Daikin / Gree 等品牌区分型号时用），同样持久化 |
| `text_sensor.红外解码结果 Code` | 库解码结果，含 `Protocol: XXX` 与码值 |
| `text_sensor.红外原始时序 Raw` | 逗号分隔的有符号微秒时序，`+mark / -space` |
| `button.红外学习 Learn` | 清空缓存、重新开始监听 |
| `button.红外回放 Replay` | 用 `IRsend::sendRaw()` 回放最近一次学到的码 |
| 服务 `esphome.ac_ir_esp32s3_send_ir_raw` | 参数 `code`：任意 raw 时序字符串，直接在 HA 自动化 / 开发者工具里下发 |

服务调用示例（开发者工具 → 动作）：

```yaml
action: esphome.ac_ir_esp32s3_send_ir_raw
data:
  code: "9000,-4500,560,-560,560,-1690,560,-560"
```

### 确定自己空调的协议

1. 点「红外学习 Learn」，用原遥控器对准接收头按开/关。
2. 看「红外解码结果 Code」里的 `Protocol: XXX`。
3. 在 HA 的「空调协议 Protocol」下拉框里选 `XXX`（不必重新编译）。
   也可以把该值填成 YAML 的 `protocol: XXX` 作为出厂默认。

若解码为 `UNKNOWN`，说明库不支持该协议 → 直接用 raw 时序 / `send_ir_raw` 服务回放，
一样能在 HA 里做自动化。

---

## 6. 学码与回放细节

`ir_learn` 组件把 `IRrecv` 跑在 ESPHome `loop()`：

- `setup()`：`new IRrecv(rx_pin, buffer_size, timeout, false, timer_num)` → `enableIRIn()`；
  若配了 `tx_pin` 则 `new IRsend(tx_pin)` → `begin()`。
- `loop()`：`decode(&results_)` 成功 → 发布结果 → `resume()`。
- 原始时序换算：`rawbuf[0]` 是首 mark 前的间隔，从 `rawbuf[1]` 开始；
  `us = rawbuf[i] * kRawTick`（`kRawTick = 2`，单位 0.5 µs），奇数索引为 mark(正)、偶数为 space(负)。
- 回放：`IRsend::sendRaw(uint16_t[], len, frequency)`，默认载波 38 kHz。
- `send_raw_string()` 会解析 HA 传来的字符串（允许空格、正负号、逗号），
  并把它更新为「最近学到的码」，随后可以直接按「回放」。

可调项（`ir_learn:` 块）：`pin` / `tx_pin` / `buffer_size`(64–8192，默认 1024) /
`timeout`(10–255 ms) / `timer`(ESP32 硬件定时器号，Arduino core 3.x 下被库忽略) /
`frequency`(20–50 kHz)。

---

## 7. climate 组件配置与内部调用链

```yaml
climate:
  - platform: irremote_ac
    id: living_room_ac
    name: "空调"
    tx_pin: GPIO4
    protocol: DAIKIN   # 出厂默认；大小写均可，66 个可选值见下
    model: -1
    celsius: true
    debounce: 200ms    # 合并连续状态变更
    min_temperature: 16
    max_temperature: 30
    # sensor: room_temperature   # 可选：HA 里显示当前室温
```

```
HA 改温度/模式/风速/摆风，或在 select 里切换协议
  → IrRemoteAcClimate::control() / IrRemoteAcProtocolSelect::control(index)
  → publish_state() → send_() → IRac::sendAc(...)
  → IRsend 软件调制 → GPIO4
```

| ESPHome | IRremoteESP8266 |
|---|---|
| OFF / COOL / HEAT / DRY / FAN_ONLY / HEAT_COOL | `kOff / kCool / kHeat / kDry / kFan / kAuto` |
| AUTO / QUIET / LOW / MEDIUM / HIGH | `kAuto / kMin / kLow / kMedium / kHigh` |
| SWING_OFF / VERTICAL / HORIZONTAL / BOTH | `swingv/swingh = kOff,kOff / kAuto,kOff / kOff,kAuto / kAuto,kAuto` |

`quiet / turbo / econo / light / filter / clean / beep` 目前固定 `false`；
`IRac::sendAc()` 原生支持，需要的话在 `send_()` 里接入即可。

### 66 个协议清单（与 `IRac::isProtocolSupported()` 完全一致）

```
AIRTON AIRWELL AMCOR ARGO BOSCH144 CARRIER_AC64 COOLIX CORONA_AC
DAIKIN DAIKIN2 DAIKIN64 DAIKIN128 DAIKIN152 DAIKIN160 DAIKIN176 DAIKIN216 DAIKIN312
DELONGHI_AC ECOCLIM ELECTRA_AC EUROM FUJITSU_AC GOODWEATHER GREE
HAIER_AC HAIER_AC160 HAIER_AC176 HAIER_AC_YRW02
HITACHI_AC HITACHI_AC1 HITACHI_AC264 HITACHI_AC296 HITACHI_AC344 HITACHI_AC424
KELON KELVINATOR LG LG2 MIDEA MIRAGE
MITSUBISHI_AC MITSUBISHI112 MITSUBISHI136 MITSUBISHI_HEAVY_88 MITSUBISHI_HEAVY_152
NEOCLIMA PANASONIC_AC PANASONIC_AC32 RHOSS SAMSUNG_AC SANYO_AC SANYO_AC88 SHARP_AC
TCL112AC TECHNIBEL_AC TECO TEKNOPOINT TOSHIBA_AC TRANSCOLD TROTEC TROTEC_3550 TRUMA
VESTEL_AC VOLTAS WHIRLPOOL_AC YORK
```

品牌 → 协议 → model 的精确对应查 `vendor/IRremoteESP8266-master/SupportedProtocols.md`
与 `src/IRac.cpp` 里的 `IRac::sendAc` 分支。

---

## 8. 备选：纯 ESPHome / ESP-IDF

`ac_ir_remote_native.yaml` 不依赖 Arduino：用 `remote_receiver: dump: raw` +
`remote_transmitter.transmit_raw` 学码回放，用 ESPHome 内置 `climate_ir` 平台控制空调。
优点是 RMT 硬件发码、固件更小；缺点是只覆盖 ESPHome 内置的十几种空调协议，
没有 IRremoteESP8266 的 66 协议解码能力。

两套配置**不能同时烧录**，选一套用。

---

## 9. 编译验证记录与踩过的坑

本机环境：Windows / Python 3.14.6 / ESPHome 2026.8.0 / Arduino-ESP32 3.3.11 / ESP-IDF 5.5.5。
执行 `esphome config ac_ir_remote.yaml` → `INFO Configuration is valid!`；
`esphome compile ac_ir_remote.yaml` → `INFO Successfully compiled program.`，产物：

```
.esphome/build/ac-ir-esp32s3/build/firmware.factory.bin   (1.2 MB, 首次 USB 烧录用)
.esphome/build/ac-ir-esp32s3/build/firmware.ota.bin        (1.1 MB, OTA 用)
RAM 33.9% (115707 / 341760 B)，Flash 60.5% (1110015 / 1835008 B)
```

`ac_ir_remote_native.yaml` 也已通过 `esphome config` 校验（未编译固件）。
三方协议表已交叉核对：`climate.py` = `irremote_ac.cpp` = `IRac.cpp` = **66 个、顺序完全一致**。

编译过程中逐一修掉的真实问题（供后续改代码时参考）：

1. **`ota.esphome` 不接受 `encryption:`** — 2026.8 里 OTA 加密沿用 API 的 key，删掉该子项。
2. **中文实体名重名报错** — ESPHome 会把中文名转成 ASCII ID，两个纯中文名都变成 `______`。
   实体名里加 ASCII 字符区分，如「红外解码结果 Code」/「红外原始时序 Raw」。
3. **`GPIOPin` 没有 `get_pin()`** — 引脚号 getter 在 `InternalGPIOPin` 上。
   组件的 setter 参数改为 `InternalGPIOPin *`（与 ESPHome 内部组件写法一致）。
4. **`button::Button` 是抽象类** — 有纯虚 `press_action()`。
   组件里定义 `IrLearnButton` 空实现，动作全部走 `add_on_press_callback`。
5. **`typeToString()` 返回 Arduino `String`** — 传给 `ESP_LOGx("%s")` 要 `.c_str()`。
6. **Git Bash 下 ESP-IDF 安装失败** — `MSYSTEM=MINGW64` 触发
   `MSys/Mingw is not supported`，改用 PowerShell 编译即可。
7. **本地库必须绝对路径** — `IRremoteESP8266=file:///C:/.../vendor/IRremoteESP8266-master`，
   相对路径会被 ESPHome 拒绝。

---

## 10. 故障排查

| 现象 | 处理 |
|---|---|
| `IRsend.h: No such file` / 找不到库 | 检查 `esphome: libraries:` 和 `ir_library_path` 绝对路径；确认 `vendor/IRremoteESP8266-master/library.json` 存在 |
| `IRrecv.cpp` 报 timer API 不兼容 | 确认是 v2.9.0（含 `_ESP32_ARDUINO_CORE_V3PLUS` 分支），且 `framework: type: arduino` |
| 学码收不到 | 接收头 OUT 加 `inverted: true`；`buffer_size` 调到 1024 以上；日志开 `DEBUG` 看「原始时序」是否正负交替 |
| 发码距离短 | 检查三极管驱动、940 nm LED、38 kHz 载波；必要时改 `frequency` |
| 启动反复重启 | `psram: mode: octal` 是否与模组一致；GPIO 是否误用 26–37 |
| HA 里状态与空调不一致 | 红外单向，ESPHome 只记「最后一次下发」；用原遥控器后重新在 HA 下发一次 |
| 编译报「Component select.irremote_ac requires component irremote_ac」 | 平台文件的 `DEPENDENCIES` 不要写组件自身（`irremote_ac` 没有顶层配置块） |
| `file://` 库路径报错 | 必须是 `file:///绝对路径`，Windows 也用正斜杠 |

---

## 11. 扩展建议

- 把 `quiet / turbo / econo / light / filter / clean / beep` 做成 `switch` / `select`，透传给 `IRac::sendAc()`。
- 用 HA 自动化把「红外原始时序」存进 input_text，配合 `send_ir_raw` 做一个码库。
- 多空调：复制 `climate:` 块改 `id` / `name` / `tx_pin`，接收头可共用；每个空调各自配 select/number。
- 接 DHT / 其它室温传感器并配 `sensor:`，HA 里会出现当前温度。

---

## 12. 参考

- IRremoteESP8266 v2.9.0：<https://github.com/crankyoldgit/IRremoteESP8266>（LGPL-2.1）
- 本地源码：`vendor/IRremoteESP8266-master/src/`，协议表 `SupportedProtocols.md`
- ESPHome 框架迁移：<https://esphome.io/guides/esp32_arduino_to_idf/>
- ESPHome Arduino 库默认关闭：<https://developers.esphome.io/blog/2026/02/12/esp32-arduino-selective-compilation-libraries-disabled-by-default/>
- ESPHome PSRAM：<https://esphome.io/components/psram/>
- ESPHome remote_receiver / transmitter：<https://esphome.io/components/remote_receiver/> · <https://esphome.io/components/remote_transmitter/>
#
