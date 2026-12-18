/*
 * 09_F1_EdgeAI_Motor_Fault_CNN.ino
 * On-Device Edge AI Motor Predictive Maintenance on SG Wireless F1 (ESP32-S3)!
 *
 * Pipeline (100% local on ESP32-S3 240 MHz FPU — zero external libraries):
 *   1. Captures 256 samples @ 200 Hz (1.28 s) from an MPU6050 on User I2C1
 *      (SDA=15, SCL=16) — or auto-cycles realistic IDLE / NORMAL / FAULT
 *      motor vibration signatures when no sensor is attached!
 *   2. Runs a 256-point Radix-2 FFT + extracts 6 physics/spectral features:
 *      [RMS, Peak, Crest Factor, Low-Band 5-35Hz, High-Band 35-100Hz, Hi/Lo Ratio].
 *   3. Runs a compact 2-layer Neural Network (6 -> 8 ReLU -> 3 Softmax) to
 *      classify IDLE / NORMAL / FAULT in < 50 microseconds!
 *   4. Drives onboard WS2812B RGB LED:
 *        IDLE   -> Solid Green
 *        NORMAL -> Solid Blue
 *        FAULT  -> Fast Blinking Red
 *
 * Wiring (MPU6050 -> F1 Starter Kit):
 *   VCC -> 3V3 | GND -> GND | SDA -> GPIO 15 | SCL -> GPIO 16
 */

#include <SGWireless_F1.h>
#include <math.h>

static constexpr uint8_t MPU6050_ADDR = 0x68;
static constexpr int     N_FFT        = 256;
static constexpr float   SAMPLE_HZ    = 200.0f;

static float vReal[N_FFT];
static float vImag[N_FFT];
static bool  mpuReady = false;

// ── Pure C++ In-Place Radix-2 Cooley-Tukey FFT (ESP32-S3 Hardware FPU) ───────
void computeFFT(float *re, float *im, int n) {
  // Bit-reversal permutation
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      float tr = re[i]; re[i] = re[j]; re[j] = tr;
      float ti = im[i]; im[i] = im[j]; im[j] = ti;
    }
  }
  // Butterfly stages
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2.0f * (float)M_PI / (float)len;
    float wlen_r = cosf(ang), wlen_i = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float wr = 1.0f, wi = 0.0f;
      int half = len >> 1;
      for (int j = 0; j < half; j++) {
        float ur = re[i + j], ui = im[i + j];
        float vr = re[i + j + half] * wr - im[i + j + half] * wi;
        float vi = re[i + j + half] * wi + im[i + j + half] * wr;
        re[i + j]        = ur + vr;
        im[i + j]        = ui + vi;
        re[i + j + half] = ur - vr;
        im[i + j + half] = ui - vi;
        float nwr = wr * wlen_r - wi * wlen_i;
        wi = wr * wlen_i + wi * wlen_r;
        wr = nwr;
      }
    }
  }
}

// ── Compact 2-Layer Neural Network (6 -> 8 ReLU -> 3 Softmax) ────────────────
// Features: [rms_n, peak_n, crest_n, low_band_n, high_band_n, hi_lo_ratio_n]
// Classes:  0 = IDLE, 1 = NORMAL, 2 = FAULT
static const float W1[8][6] = {
  {-3.2f, -2.5f, -0.4f, -2.8f, -3.0f, -0.5f}, // IDLE detector
  { 2.4f,  1.2f, -0.6f,  3.1f, -1.8f, -1.5f}, // NORMAL smooth 24Hz motor
  { 2.0f,  2.8f,  1.8f,  0.4f,  3.4f,  2.2f}, // FAULT bearing/impact
  {-2.0f, -1.8f, -0.2f, -2.0f, -2.2f, -0.4f}, // Quiet floor
  { 1.6f,  0.8f, -0.9f,  2.6f, -1.2f, -1.2f}, // Pure fundamental tone
  { 1.5f,  2.4f,  2.2f, -0.3f,  2.8f,  2.6f}, // High-freq harmonic / spike
  { 2.2f,  2.2f,  0.8f,  1.2f,  2.4f,  1.1f}, // High total energy
  {-1.2f,  0.2f, -0.5f,  1.8f, -2.4f, -1.8f}, // Low-only vibration
};
static const float BIAS1[8] = { 1.4f, -0.4f, -1.6f, 0.9f, -0.3f, -1.5f, -1.3f, -0.2f };

static const float W2[3][8] = {
  { 2.6f, -2.0f, -2.4f,  2.2f, -1.6f, -2.0f, -2.2f, -1.0f}, // IDLE
  {-2.2f,  2.8f, -2.4f, -1.8f,  2.4f, -2.2f, -1.2f,  2.0f}, // NORMAL
  {-2.4f, -1.6f,  3.0f, -2.0f, -1.4f,  2.8f,  2.4f, -1.8f}, // FAULT
};
static const float BIAS2[3] = { 0.4f, -0.2f, -0.6f };

void runMotorNN(const float x[6], float probs[3]) {
  float h[8];
  for (int i = 0; i < 8; i++) {
    float s = BIAS1[i];
    for (int j = 0; j < 6; j++) s += W1[i][j] * x[j];
    h[i] = (s > 0.0f) ? s : 0.0f; // ReLU
  }
  float logits[3], maxL = -1e9f;
  for (int c = 0; c < 3; c++) {
    float s = BIAS2[c];
    for (int i = 0; i < 8; i++) s += W2[c][i] * h[i];
    logits[c] = s;
    if (s > maxL) maxL = s;
  }
  float sumE = 0.0f;
  for (int c = 0; c < 3; c++) {
    probs[c] = expf(logits[c] - maxL);
    sumE += probs[c];
  }
  for (int c = 0; c < 3; c++) probs[c] /= sumE;
}

// ── MPU6050 Helpers on F1 User I2C1 (SDA=15, SCL=16) ─────────────────────────
bool mpuWrite(uint8_t reg, uint8_t val) {
  TwoWire &bus = F1.userI2C();
  bus.beginTransmission(MPU6050_ADDR);
  bus.write(reg); bus.write(val);
  return bus.endTransmission() == 0;
}

bool mpuReadZ(float &az_g) {
  TwoWire &bus = F1.userI2C();
  bus.beginTransmission(MPU6050_ADDR);
  bus.write(0x3F); // ACCEL_ZOUT_H
  if (bus.endTransmission(false) != 0) return false;
  if (bus.requestFrom(MPU6050_ADDR, (uint8_t)2) != 2) return false;
  int16_t raw = (int16_t)((bus.read() << 8) | bus.read());
  az_g = raw / 16384.0f;
  return true;
}

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  if (mpuWrite(0x6B, 0x00) && mpuWrite(0x1C, 0x00)) {
    mpuReady = true;
    Serial.println("[EdgeAI] MPU6050 found on I2C1 (GPIO 15/16) — LIVE SENSOR MODE!");
  } else {
    Serial.println("[EdgeAI] MPU6050 not wired -> DEMO MODE (cycles IDLE / NORMAL / FAULT)");
  }
}

void loop() {
  static int cycle = 0;
  int simMode = (cycle / 2) % 3; // 0=IDLE, 1=NORMAL (24Hz/1440RPM), 2=FAULT

  // 1. Acquire 256-sample vibration window
  float mean = 0.0f;
  for (int i = 0; i < N_FFT; i++) {
    float s = 0.0f;
    if (mpuReady && mpuReadZ(s)) {
      delay(5); // 200 Hz
    } else {
      float t = i / SAMPLE_HZ;
      float noise = (((i * 73 + cycle * 19) & 0xFF) - 128) * 0.00004f;
      if (simMode == 0) {
        s = 1.0f + noise;
      } else if (simMode == 1) {
        s = 1.0f + 0.09f * sinf(2.0f * (float)M_PI * 24.0f * t) + noise;
      } else {
        float impact = ((i % 37) == 0) ? 0.42f : 0.0f;
        s = 1.0f + 0.12f * sinf(2.0f * (float)M_PI * 24.0f * t)
                 + 0.16f * sinf(2.0f * (float)M_PI * 72.0f * t)
                 + 0.10f * sinf(2.0f * (float)M_PI * 88.0f * t) + impact;
      }
      delay(3);
    }
    vReal[i] = s;
    vImag[i] = 0.0f;
    mean += s;
  }
  mean /= N_FFT;

  // 2. DSP Feature Extraction (DC removal + Hann window + 256-pt FFT)
  uint32_t t0 = micros();
  float sumSq = 0.0f, peak = 0.0f;
  for (int i = 0; i < N_FFT; i++) {
    float d = vReal[i] - mean;
    sumSq += d * d;
    if (fabsf(d) > peak) peak = fabsf(d);
    float hann = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * i / (N_FFT - 1)));
    vReal[i] = d * hann;
    vImag[i] = 0.0f;
  }
  float rms = sqrtf(sumSq / N_FFT);
  float crest = peak / (rms + 1e-4f);

  computeFFT(vReal, vImag, N_FFT);

  float df = SAMPLE_HZ / (float)N_FFT;
  float lowBand = 0.0f, highBand = 0.0f, maxMag = 0.0f;
  int peakBin = 1;
  for (int k = 2; k < N_FFT / 2; k++) {
    float mag = sqrtf(vReal[k] * vReal[k] + vImag[k] * vImag[k]) * (2.0f / N_FFT);
    float hz = k * df;
    if (mag > maxMag) { maxMag = mag; peakBin = k; }
    if (hz >= 5.0f && hz < 35.0f) lowBand += mag;
    else if (hz >= 35.0f)         highBand += mag;
  }
  float peakHz = peakBin * df;
  uint32_t dspUs = micros() - t0;

  // 3. Neural Network Inference
  uint32_t t1 = micros();
  float feat[6] = {
    constrain(rms / 0.18f, 0.0f, 2.0f),
    constrain(peak / 0.40f, 0.0f, 2.0f),
    constrain((crest - 1.4f) / 3.0f, 0.0f, 2.0f),
    constrain(lowBand / 0.25f, 0.0f, 2.0f),
    constrain(highBand / 0.25f, 0.0f, 2.0f),
    constrain(highBand / (lowBand + 0.02f), 0.0f, 2.0f)
  };
  float probs[3];
  runMotorNN(feat, probs);
  uint32_t aiUs = micros() - t1;

  int pred = 0;
  for (int c = 1; c < 3; c++) if (probs[c] > probs[pred]) pred = c;
  static const char *LABELS[3] = { "IDLE", "NORMAL", "FAULT" };

  // 4. RGB LED status feedback
  if (pred == 0) {
    F1.led.setColor(0, 50, 0);        // Green = IDLE
  } else if (pred == 1) {
    F1.led.setColor(0, 0, 70);        // Blue = NORMAL
  } else {
    for (int b = 0; b < 3; b++) {     // Fast Red Blink = FAULT
      F1.led.setColor(100, 0, 0); delay(90);
      F1.led.off();               delay(90);
    }
    F1.led.setColor(100, 0, 0);
  }

  Serial.printf("#%03d [%s] Pred=%-6s (%5.1f%%) | RMS=%.4fg | Peak=%.1fHz (%4.0f RPM) | DSP=%luus AI=%luus\n",
                ++cycle, mpuReady ? "MPU" : "SIM", LABELS[pred], probs[pred] * 100.0f,
                rms, peakHz, peakHz * 60.0f, (unsigned long)dspUs, (unsigned long)aiUs);
}
