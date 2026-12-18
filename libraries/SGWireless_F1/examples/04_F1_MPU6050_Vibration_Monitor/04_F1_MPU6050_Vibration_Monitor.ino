/*
 * 04_F1_MPU6050_Vibration_Monitor.ino
 * Reads a 3-axis MPU6050 accelerometer over the F1 Starter Kit's User I2C1 bus
 * (SDA = GPIO 15, SCL = GPIO 16), computes vibration RMS, drives the onboard
 * WS2812B RGB LED, and outputs Serial Plotter–ready live data.
 *
 * Wiring (MPU6050 -> F1 Starter Kit):
 *   VCC -> 3V3 | GND -> GND | SDA -> GPIO 15 | SCL -> GPIO 16
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <math.h>

static constexpr uint8_t MPU6050_ADDR = 0x68;
static constexpr int WINDOW_SAMPLES   = 64;   // ~640 ms @ 100 Hz

// Thresholds (in g RMS dynamic vibration)
static constexpr float THRESH_NORMAL  = 0.03f;
static constexpr float THRESH_FAULT   = 0.15f;

bool mpuWrite(uint8_t reg, uint8_t val) {
  TwoWire &bus = F1.userI2C();
  bus.beginTransmission(MPU6050_ADDR);
  bus.write(reg);
  bus.write(val);
  return bus.endTransmission() == 0;
}

bool mpuReadAccelG(float &ax, float &ay, float &az) {
  TwoWire &bus = F1.userI2C();
  bus.beginTransmission(MPU6050_ADDR);
  bus.write(0x3B); // ACCEL_XOUT_H
  if (bus.endTransmission(false) != 0) return false;
  if (bus.requestFrom(MPU6050_ADDR, (uint8_t)6) != 6) return false;

  int16_t rx = (int16_t)((bus.read() << 8) | bus.read());
  int16_t ry = (int16_t)((bus.read() << 8) | bus.read());
  int16_t rz = (int16_t)((bus.read() << 8) | bus.read());

  // Default +/-2g range -> 16384 LSB/g
  ax = rx / 16384.0f;
  ay = ry / 16384.0f;
  az = rz / 16384.0f;
  return true;
}

bool mpuAvailable = false;

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  // Wake MPU6050 (PWR_MGMT_1 = 0x00) and set +/-2g range (ACCEL_CONFIG = 0x00)
  if (mpuWrite(0x6B, 0x00) && mpuWrite(0x1C, 0x00)) {
    mpuAvailable = true;
    Serial.println("MPU6050 detected on User I2C1 (SDA=15, SCL=16)!");
    Serial.println("Tip: Open Tools -> Serial Plotter to view live vibration.");
  } else {
    Serial.println("MPU6050 not found at 0x68 on GPIO 15/16 -> running Demo Simulation!");
  }
}

void loop() {
  float sum_x = 0, sum_y = 0, sum_z = 0;
  float xs[WINDOW_SAMPLES], ys[WINDOW_SAMPLES], zs[WINDOW_SAMPLES];

  static int simPhase = 0;
  for (int i = 0; i < WINDOW_SAMPLES; i++) {
    float ax = 0, ay = 0, az = 1.0f;
    if (mpuAvailable && mpuReadAccelG(ax, ay, az)) {
      // real sensor data
    } else {
      // Synthetic demo cycle: Idle -> Normal -> Fault
      int mode = (simPhase / 3) % 3;
      float amp = (mode == 0) ? 0.005f : ((mode == 1) ? 0.06f : 0.30f);
      float t = i * 0.25f;
      ax = amp * sinf(t);
      ay = amp * cosf(t * 1.7f);
      az = 1.0f + amp * sinf(t * 2.3f);
    }
    xs[i] = ax; ys[i] = ay; zs[i] = az;
    sum_x += ax; sum_y += ay; sum_z += az;
    delay(10); // ~100 Hz sampling
  }
  simPhase++;

  // Subtract DC gravity offset and compute 3-axis dynamic RMS
  float mx = sum_x / WINDOW_SAMPLES;
  float my = sum_y / WINDOW_SAMPLES;
  float mz = sum_z / WINDOW_SAMPLES;
  float acc_sq = 0.0f;
  for (int i = 0; i < WINDOW_SAMPLES; i++) {
    float dx = xs[i] - mx;
    float dy = ys[i] - my;
    float dz = zs[i] - mz;
    acc_sq += (dx * dx + dy * dy + dz * dz);
  }
  float vib_rms = sqrtf(acc_sq / WINDOW_SAMPLES);

  const char *state = "IDLE";
  if (vib_rms >= THRESH_FAULT) {
    state = "FAULT";
    F1.led.setColor(90, 0, 0);   // Bright Red
  } else if (vib_rms >= THRESH_NORMAL) {
    state = "NORMAL";
    F1.led.setColor(0, 0, 60);   // Solid Blue
  } else {
    state = "IDLE";
    F1.led.setColor(0, 50, 0);   // Solid Green
  }

  // Serial Plotter & Serial Monitor friendly format
  Serial.printf("vib_rms:%.4f,ax:%.3f,ay:%.3f,az:%.3f  # State=%s (%s)\n",
                vib_rms, xs[WINDOW_SAMPLES - 1], ys[WINDOW_SAMPLES - 1],
                zs[WINDOW_SAMPLES - 1], state, mpuAvailable ? "MPU6050" : "SIM");
}
