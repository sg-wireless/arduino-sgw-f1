/*
 * 10_F1_EdgeAI_Voice_Fall_Detector.ino
 * Elder-Care Local Audio & Fall-Impact Edge AI on SG Wireless F1 (ESP32-S3)!
 *
 * Privacy-First Pipeline (raw audio NEVER leaves the device):
 *   1. Captures 16 kHz mono audio from an INMP441 I2S MEMS Microphone
 *      (SCK=GPIO 4, WS=GPIO 5, SD=GPIO 6) — or runs Demo Audio Mode cycling
 *      SILENCE -> SPEECH -> DISTRESS_ALERT -> FALL_IMPACT when USE_I2S_MIC=false.
 *   2. Runs a fast Wake-on-DSP RMS VAD gate (skips AI during quiet silence!).
 *   3. Computes 256-pt Radix-2 FFT spectral energy across 6 Mel-like bands +
 *      RMS & Peak-to-RMS Crest Factor (8 features total).
 *   4. Runs an on-device 4-class Neural Network (8 -> 8 ReLU -> 4 Softmax)
 *      classifying: SILENCE, SPEECH, DISTRESS_ALERT, FALL_IMPACT.
 *   5. Onboard WS2812B RGB LED:
 *        SILENCE        -> Dim Blue
 *        SPEECH         -> Solid Green
 *        DISTRESS_ALERT -> Fast Blinking Red
 *        FALL_IMPACT    -> Fast Blinking Orange
 *
 * Wiring (INMP441 -> F1 Starter Kit):
 *   VDD -> 3V3 | GND -> GND | L/R -> GND | SCK -> GPIO 4 | WS -> GPIO 5 | SD -> GPIO 6
 *
 * Zero external libraries required!
 */

#include <SGWireless_F1.h>
#include <ESP_I2S.h>
#include <math.h>

// Set to true once an INMP441 I2S MEMS microphone is wired to GPIO 4/5/6
static constexpr bool USE_I2S_MIC   = false;
static constexpr int  I2S_SCK_PIN   = 4;
static constexpr int  I2S_WS_PIN    = 5;
static constexpr int  I2S_SD_PIN    = 6;

static constexpr uint32_t SAMPLE_RATE = 16000;
static constexpr int      N_FFT       = 256;
static constexpr int      NUM_FRAMES  = 16;    // 16 x 256 = 4,096 samples (~256 ms window)
static constexpr float    VAD_THRESH  = 0.012f;

I2SClass i2s;
static int16_t pcmFrame[N_FFT];
static float   vReal[N_FFT];
static float   vImag[N_FFT];

void computeFFT(float *re, float *im, int n) {
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      float tr = re[i]; re[i] = re[j]; re[j] = tr;
      float ti = im[i]; im[i] = im[j]; im[j] = ti;
    }
  }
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

// ── Compact 4-Class Audio Neural Network (8 -> 8 ReLU -> 4 Softmax) ──────────
// Features: [rms_n, crest_n, b0(125-400Hz), b1(400-800Hz), b2(800-1.6kHz),
//            b3(1.6-3.2kHz), b4(3.2-5.5kHz), b5(5.5-8kHz)]
// Classes:  0=SILENCE, 1=SPEECH, 2=DISTRESS_ALERT, 3=FALL_IMPACT
static const float W1[8][8] = {
  {-3.4f, -0.5f, -2.0f, -2.0f, -2.0f, -2.0f, -2.0f, -2.0f}, // Quiet detector
  { 1.2f, -1.2f,  2.8f,  2.2f,  1.2f, -1.4f, -1.8f, -1.8f}, // Low conversational speech
  { 1.8f, -0.8f, -0.4f,  1.6f,  2.4f,  3.0f,  1.2f, -1.0f}, // Urgent vocal formants / help
  { 2.4f,  3.2f,  0.6f,  0.6f,  1.0f,  1.4f,  2.4f,  2.8f}, // Sharp broadband fall impact
  {-2.2f, -0.2f, -1.6f, -1.6f, -1.6f, -1.6f, -1.6f, -1.6f}, // Silence support
  { 1.0f, -1.0f,  2.2f,  1.8f,  0.6f, -1.2f, -1.4f, -1.4f}, // Calm voice support
  { 1.6f, -0.6f, -0.6f,  1.4f,  2.2f,  2.8f,  0.8f, -1.2f}, // High-energy formant support
  { 2.0f,  2.8f,  0.4f,  0.4f,  0.8f,  1.4f,  2.2f,  2.6f}, // Broadband transient support
};
static const float BIAS1[8] = { 1.4f, -0.4f, -1.1f, -1.6f, 0.9f, -0.3f, -1.0f, -1.5f };

static const float W2[4][8] = {
  { 2.6f, -1.8f, -2.2f, -2.4f,  2.2f, -1.4f, -1.8f, -2.0f}, // SILENCE
  {-2.0f,  2.8f, -1.8f, -2.2f, -1.6f,  2.4f, -1.6f, -2.0f}, // SPEECH
  {-2.2f, -1.6f,  3.0f, -1.8f, -1.8f, -1.4f,  2.6f, -1.6f}, // DISTRESS_ALERT
  {-2.4f, -2.0f, -1.6f,  3.2f, -2.0f, -1.8f, -1.4f,  2.8f}, // FALL_IMPACT
};
static const float BIAS2[4] = { 0.3f, -0.1f, -0.4f, -0.6f };

void runAudioNN(const float x[8], float probs[4]) {
  float h[8];
  for (int i = 0; i < 8; i++) {
    float s = BIAS1[i];
    for (int j = 0; j < 8; j++) s += W1[i][j] * x[j];
    h[i] = (s > 0.0f) ? s : 0.0f;
  }
  float logits[4], maxL = -1e9f;
  for (int c = 0; c < 4; c++) {
    float s = BIAS2[c];
    for (int i = 0; i < 8; i++) s += W2[c][i] * h[i];
    logits[c] = s;
    if (s > maxL) maxL = s;
  }
  float sumE = 0.0f;
  for (int c = 0; c < 4; c++) {
    probs[c] = expf(logits[c] - maxL);
    sumE += probs[c];
  }
  for (int c = 0; c < 4; c++) probs[c] /= sumE;
}

void generateDemoFrame(int16_t *dst, int mode, int frameIdx) {
  static uint32_t rng = 0x12345678;
  for (int i = 0; i < N_FFT; i++) {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    float white = ((int32_t)(rng & 0xFFFF) - 32768) / 32768.0f;
    float t = (frameIdx * N_FFT + i) / (float)SAMPLE_RATE;
    float s = white * 0.003f;

    if (mode == 1) { // Calm conversational speech (250Hz + 550Hz formants)
      s += 0.14f * sinf(2.0f * (float)M_PI * 260.0f * t)
         + 0.10f * sinf(2.0f * (float)M_PI * 560.0f * t);
    } else if (mode == 2) { // Urgent "HELP!" vocal energy (600Hz + 1850Hz + 2600Hz)
      s += 0.16f * sinf(2.0f * (float)M_PI * 620.0f * t)
         + 0.24f * sinf(2.0f * (float)M_PI * 1850.0f * t)
         + 0.18f * sinf(2.0f * (float)M_PI * 2600.0f * t);
    } else if (mode == 3) { // Sharp broadband fall impact on frames 4..5
      if (frameIdx == 4 || frameIdx == 5) {
        float decay = (frameIdx == 4) ? 0.90f : 0.35f;
        s += decay * white;
      }
    }
    dst[i] = (int16_t)constrain((int)(s * 32767.0f), -32768, 32767);
  }
}

void setup() {
  F1.begin(115200);
  F1.printSystemInfo();

  if (USE_I2S_MIC) {
    i2s.setPins(I2S_SCK_PIN, I2S_WS_PIN, -1, I2S_SD_PIN);
    if (i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT,
                  I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
      Serial.println("[VoiceAI] INMP441 I2S Mic initialized on GPIO 4/5/6!");
    } else {
      Serial.println("[VoiceAI] I2S init failed — check wiring!");
    }
  } else {
    Serial.println("[VoiceAI] DEMO AUDIO MODE (cycles SILENCE -> SPEECH -> DISTRESS_ALERT -> FALL_IMPACT)");
    Serial.println("          Set USE_I2S_MIC = true once an INMP441 mic is wired to GPIO 4/5/6.\n");
  }
}

void loop() {
  static int win = 0;
  int demoMode = win % 4;

  uint32_t t0 = micros();
  float sumSq = 0.0f, peak = 0.0f;
  float bands[6] = {0};
  // Bin edges for 6 Mel-like bands @ 62.5 Hz/bin (16 kHz / 256)
  static const int BIN_LO[6] = {  2,  6, 13, 26, 51,  88 };
  static const int BIN_HI[6] = {  6, 13, 26, 51, 88, 127 };

  for (int f = 0; f < NUM_FRAMES; f++) {
    if (USE_I2S_MIC) {
      i2s.readBytes((char *)pcmFrame, sizeof(pcmFrame));
    } else {
      generateDemoFrame(pcmFrame, demoMode, f);
    }

    for (int i = 0; i < N_FFT; i++) {
      float x = pcmFrame[i] * (1.0f / 32768.0f);
      sumSq += x * x;
      if (fabsf(x) > peak) peak = fabsf(x);
      vReal[i] = x;
      vImag[i] = 0.0f;
    }

    computeFFT(vReal, vImag, N_FFT);
    for (int b = 0; b < 6; b++) {
      float e = 0.0f;
      for (int k = BIN_LO[b]; k < BIN_HI[b]; k++) {
        e += sqrtf(vReal[k] * vReal[k] + vImag[k] * vImag[k]) * (2.0f / N_FFT);
      }
      bands[b] += e / (BIN_HI[b] - BIN_LO[b]);
    }
  }

  float rms = sqrtf(sumSq / (float)(NUM_FRAMES * N_FFT));
  float crest = peak / (rms + 1e-4f);
  float dbfs = 20.0f * log10f(rms + 1e-6f);
  bool vadOn = (rms >= VAD_THRESH);
  uint32_t dspUs = micros() - t0;

  float probs[4] = { 0.99f, 0.004f, 0.003f, 0.003f };
  uint32_t aiUs = 0;
  int pred = 0;

  if (vadOn) {
    uint32_t t1 = micros();
    float feat[8];
    feat[0] = constrain(rms / 0.20f, 0.0f, 2.0f);
    feat[1] = constrain((crest - 1.5f) / 4.0f, 0.0f, 2.0f);
    for (int b = 0; b < 6; b++) {
      feat[2 + b] = constrain((bands[b] / NUM_FRAMES) * 12.0f, 0.0f, 2.0f);
    }
    runAudioNN(feat, probs);
    aiUs = micros() - t1;
    for (int c = 1; c < 4; c++) if (probs[c] > probs[pred]) pred = c;
  }

  static const char *LABELS[4] = { "SILENCE", "SPEECH", "DISTRESS_ALERT", "FALL_IMPACT" };
  bool isAlert = (pred == 2 || pred == 3);

  if (pred == 0) {
    F1.led.setColor(0, 0, 18);        // Dim Blue = SILENCE
  } else if (pred == 1) {
    F1.led.setColor(0, 50, 0);        // Solid Green = SPEECH
  } else if (pred == 2) {
    for (int k = 0; k < 3; k++) {     // Fast Blink Red = DISTRESS_ALERT
      F1.led.setColor(100, 0, 0); delay(90);
      F1.led.off();               delay(90);
    }
    F1.led.setColor(100, 0, 0);
  } else {
    for (int k = 0; k < 3; k++) {     // Fast Blink Orange = FALL_IMPACT
      F1.led.setColor(100, 40, 0); delay(90);
      F1.led.off();                delay(90);
    }
    F1.led.setColor(100, 40, 0);
  }

  Serial.printf("#%03d | Pred=%-14s (%5.1f%%) | RMS=%.4f (%5.1f dBFS) | VAD=%-3s | DSP=%5luus AI=%3luus%s\n",
                ++win, LABELS[pred], probs[pred] * 100.0f, rms, dbfs,
                vadOn ? "ON" : "OFF", (unsigned long)dspUs, (unsigned long)aiUs,
                isAlert ? "  <<< EMERGENCY ALERT! >>>" : "");

  if (!USE_I2S_MIC) delay(1500);
}
