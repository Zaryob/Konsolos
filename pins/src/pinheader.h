// The Raspberry Pi 40-pin header and helpers that do not touch hardware:
// the pin table, parsing `pinctrl get`, and guessing I2C device names.
#pragma once

#include <QHash>
#include <QList>
#include <QString>

namespace pins {

enum class Kind { Gpio, Power3v3, Power5v, Ground };

struct HeaderPin {
    int physical;      // 1..40
    Kind kind;
    int gpio;          // -1 when not a GPIO
    const char *alt;   // usual alternate role ("SDA", "PWM0"), may be empty
};

// All 40 pins in physical order.
const QList<HeaderPin> &header();
// Physical pin of a GPIO, or -1.
int physicalFor(int gpio);

// GPIOs the panel never drives: HAT EEPROM (0, 1) and the ones the device
// itself uses (2, 3 for I2C1; 4 is assumed used by the case hardware).
bool reservedByDevice(int gpio);

// `pinctrl get` lines like " 2: a3    pu | hi // GPIO2 = SDA1".
struct PinctrlLine {
    int gpio = -1;
    QString func;      // "ip", "op", "no", "a3", …
    QString pull;      // "pu", "pd", "pn"
    bool high = false;
    QString name;      // "SDA1", "input", "none"
};
QHash<int, PinctrlLine> parsePinctrl(const QString &output);
// True when the pin is set to an alternate function (not plain in/out/none).
bool isAltFunction(const QString &func);

// Common I2C devices at an address; a guess, never certain.
QString guessI2cDevice(int address);
// i2cdetect's rule: these ranges are probed with a read, the rest with a quick write.
bool probeWithRead(int address);

} // namespace pins
