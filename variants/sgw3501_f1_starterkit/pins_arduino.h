#ifndef Pins_Arduino_h
#define Pins_Arduino_h

#include <stdint.h>
#include "soc/soc_caps.h"

// SG Wireless F1 Starter Kit (SGW3501 / ESP32-S3, 16MB DIO Flash, 8MB QSPI PSRAM)

#define USB_VID 0x10C4
#define USB_PID 0xEA60

// Onboard WS2812B RGB LED (GPIO 21)
// Note: Arduino-ESP32 v3.x expects RGB_BUILTIN = SOC_GPIO_PIN_COUNT + gpio
#define PIN_RGB_LED        21
#define F1_RGB_LED_PIN     21
#define RGB_BUILTIN        (SOC_GPIO_PIN_COUNT + 21)
#define RGB_BRIGHTNESS     48
#define LED_BUILTIN        RGB_BUILTIN

// UART0 (CP2102N USB-to-Serial bridge)
static const uint8_t TX = 43;
static const uint8_t RX = 44;

// Default User I2C (External Sensor Bus on GPIO 15/16)
static const uint8_t SDA = 15;
static const uint8_t SCL = 16;
#define F1_USER_SDA        15
#define F1_USER_SCL        16

// Internal F1 Board I2C0 (PCAL6408A IO Expander @ 0x21 + BQ27421 Fuel Gauge @ 0x55)
#define F1_I2C0_SCL        7
#define F1_I2C0_SDA        8
#define F1_IOEXP_INT       9
#define F1_IOEXP_ADDR      0x21
#define F1_FUELGAUGE_ADDR  0x55

// Default SPI (wired to onboard LoRa SX1262)
static const uint8_t SS   = 34;
static const uint8_t MOSI = 35;
static const uint8_t SCK  = 36;
static const uint8_t MISO = 37;

#define F1_LORA_NSS        34
#define F1_LORA_MOSI       35
#define F1_LORA_SCK        36
#define F1_LORA_MISO       37

// Onboard LTE-M Modem UART1
#define F1_LTE_TX          47
#define F1_LTE_RX          48
#define F1_LTE_RTS         33
#define F1_LTE_CTS         6

// Safe user I2S / general GPIOs
#define F1_I2S_SCK         4
#define F1_I2S_WS          5

// Analog pins (ESP32-S3 ADC1)
static const uint8_t A0  = 1;
static const uint8_t A1  = 2;
static const uint8_t A2  = 3;
static const uint8_t A3  = 4;
static const uint8_t A4  = 5;
static const uint8_t A5  = 6;
static const uint8_t A6  = 7;
static const uint8_t A7  = 8;
static const uint8_t A8  = 9;
static const uint8_t A9  = 10;

#endif /* Pins_Arduino_h */
