#include "pinheader.h"

#include <QRegularExpression>
#include <QStringList>

namespace pins {

const QList<HeaderPin> &header()
{
    static const QList<HeaderPin> pins = {
        {1, Kind::Power3v3, -1, ""},   {2, Kind::Power5v, -1, ""},
        {3, Kind::Gpio, 2, "SDA"},      {4, Kind::Power5v, -1, ""},
        {5, Kind::Gpio, 3, "SCL"},      {6, Kind::Ground, -1, ""},
        {7, Kind::Gpio, 4, "GPCLK0"},   {8, Kind::Gpio, 14, "TXD"},
        {9, Kind::Ground, -1, ""},      {10, Kind::Gpio, 15, "RXD"},
        {11, Kind::Gpio, 17, ""},       {12, Kind::Gpio, 18, "PWM0"},
        {13, Kind::Gpio, 27, ""},       {14, Kind::Ground, -1, ""},
        {15, Kind::Gpio, 22, ""},       {16, Kind::Gpio, 23, ""},
        {17, Kind::Power3v3, -1, ""},  {18, Kind::Gpio, 24, ""},
        {19, Kind::Gpio, 10, "MOSI"},   {20, Kind::Ground, -1, ""},
        {21, Kind::Gpio, 9, "MISO"},    {22, Kind::Gpio, 25, ""},
        {23, Kind::Gpio, 11, "SCLK"},   {24, Kind::Gpio, 8, "CE0"},
        {25, Kind::Ground, -1, ""},     {26, Kind::Gpio, 7, "CE1"},
        {27, Kind::Gpio, 0, "ID_SD"},   {28, Kind::Gpio, 1, "ID_SC"},
        {29, Kind::Gpio, 5, ""},        {30, Kind::Ground, -1, ""},
        {31, Kind::Gpio, 6, ""},        {32, Kind::Gpio, 12, "PWM0"},
        {33, Kind::Gpio, 13, "PWM1"},   {34, Kind::Ground, -1, ""},
        {35, Kind::Gpio, 19, ""},       {36, Kind::Gpio, 16, ""},
        {37, Kind::Gpio, 26, ""},       {38, Kind::Gpio, 20, ""},
        {39, Kind::Ground, -1, ""},     {40, Kind::Gpio, 21, ""},
    };
    return pins;
}

int physicalFor(int gpio)
{
    for (const HeaderPin &p : header()) {
        if (p.gpio == gpio)
            return p.physical;
    }
    return -1;
}

bool reservedByDevice(int gpio)
{
    // GPIO4 was found claimed as "irq" on the device (touch interrupt line).
    return gpio == 0 || gpio == 1 || gpio == 2 || gpio == 3 || gpio == 4;
}

QHash<int, PinctrlLine> parsePinctrl(const QString &output)
{
    // " 2: a3    pu | hi // GPIO2 = SDA1"
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(\d+):\s+(\w+)\s+(?:(\w\w)\s+)?(\w\w)\s*\|\s*(hi|lo|--)\s*//\s*\S+\s*=\s*(\S+))"));
    QHash<int, PinctrlLine> out;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const auto m = re.match(line);
        if (!m.hasMatch())
            continue;
        PinctrlLine p;
        p.gpio = m.captured(1).toInt();
        p.func = m.captured(2);
        p.pull = m.captured(4);
        p.high = m.captured(5) == QLatin1String("hi");
        p.name = m.captured(6);
        // Only the header bank; the second bank (100+) is the SoC's own.
        if (p.gpio < 54)
            out.insert(p.gpio, p);
    }
    return out;
}

bool isAltFunction(const QString &func)
{
    return func.size() == 2 && func.at(0) == QLatin1Char('a') && func.at(1).isDigit();
}

QString guessI2cDevice(int a)
{
    static const QHash<int, const char *> names = {
        {0x1D, "ADXL345"}, {0x20, "MCP23017"}, {0x23, "BH1750"}, {0x27, "PCF8574 LCD"},
        {0x29, "VL53L0X"}, {0x38, "AHT20"}, {0x39, "TSL2561"}, {0x3C, "SSD1306"}, {0x3D, "SSD1306"},
        {0x40, "INA219 / PCA9685"}, {0x44, "SHT31"}, {0x48, "ADS1115 / TMP102"}, {0x49, "ADS1115"},
        {0x50, "EEPROM"}, {0x51, "PCF8563"}, {0x53, "ADXL345"}, {0x57, "EEPROM"}, {0x5A, "MLX90614"},
        {0x60, "MCP4725"}, {0x68, "DS3231 / MPU6050"}, {0x69, "MPU6050"}, {0x70, "TCA9548A"},
        {0x76, "BME280 / BMP280"}, {0x77, "BME280 / BMP180"},
    };
    const auto it = names.constFind(a);
    return it == names.constEnd() ? QString() : QString::fromLatin1(it.value());
}

bool probeWithRead(int a)
{
    return (a >= 0x30 && a <= 0x37) || (a >= 0x50 && a <= 0x5F);
}

} // namespace pins
