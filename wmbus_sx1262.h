// wmbus_sx1262.h
// Meter receiver for XIAO ESP32-S3 + Wio-SX1262 (RadioLib, FSK mode).
//
// Two radio profiles (one SX1262 cannot listen on both frequencies at once):
//   RADIO_FLOWIS — Apator FLOWIS+ overlays (serials 2401..2405, fw v24.x):
//                  proprietary, NOT wM-Bus, 868.0 MHz, sync 0xD391D391,
//                  unencrypted (rtl_433 decoder 237).
//   RADIO_WMBUS  — wM-Bus T1 + C1 (format A/B) at 868.95 MHz, e.g. the newer
//                  "Flow Meters PRO" OMS modules (encrypted, AES mode 5).
// All framing, CRC, 3-of-6, AES and DIF/VIF parsing is done in software.

#ifndef WMBUS_SX1262_H
#define WMBUS_SX1262_H

#include <Arduino.h>

// ---------------------------------------------------------------------------
//  Board / radio selection
//
//  Default: Seeed XIAO ESP32-S3 + Wio-SX1262 (both profiles).
//  LilyGO TTGO LoRa32 V2.1 (T3 v1.6 / v1.6.1, SX1276): picked automatically
//  for the Arduino board "TTGO LoRa32-OLED", Revision "TTGO LoRa32 V2.1
//  (1.6.1)" (ARDUINO_TTGO_LoRa32_v21new), or force it with
//  -DFLOWIS_RADIO_SX1276. The SX1276 FSK FIFO is 64 bytes, so only the
//  FLOWIS+ profile is available there (a wM-Bus T1 capture needs 255 bytes).
//  Building for "ESP32 Dev Module" instead (to get the "Minimal SPIFFS"
//  partition menu in Arduino IDE)? Uncomment the next line.
// ---------------------------------------------------------------------------
// #define FLOWIS_RADIO_SX1276
#if defined(FLOWIS_RADIO_SX1276) || defined(ARDUINO_TTGO_LoRa32_v21new)
#define WMBUS_RADIO_SX1276 1
#define WMBUS_HAS_WMBUS    0
#define WMBUS_RADIO_NAME   "SX1276"
#define WMBUS_BOARD_NAME   "LilyGO LoRa32 V2.1"
#else
#define WMBUS_RADIO_SX1276 0
#define WMBUS_HAS_WMBUS    1
#define WMBUS_RADIO_NAME   "SX1262"
#define WMBUS_BOARD_NAME   "XIAO ESP32-S3 + Wio-SX1262"
#endif

#define WMBUS_MAX_FRAME 256

enum WmbusPollResult {
  WMBUS_NONE = 0,   // nothing received
  WMBUS_OK   = 1,   // a CRC-valid telegram was captured
  WMBUS_ERR  = 2    // bytes received but decode / CRC failed (partial copy in telegram)
};

// Link mode / frame format of a capture.
enum WmbusMode {
  WMBUS_MODE_UNKNOWN = 0,  // noise, or not a frame we recognise
  WMBUS_MODE_T1      = 1,  // T1, 3-out-of-6 coded, frame format A
  WMBUS_MODE_C1A     = 2,  // C1, uncoded, frame format A
  WMBUS_MODE_C1B     = 3,  // C1, uncoded, frame format B
  WMBUS_MODE_FLOWIS  = 4   // Apator FLOWIS+ proprietary frame
};

// Radio profile = frequency + sync word the SX1262 is listening for.
enum RadioProfile {
  RADIO_FLOWIS = 0,
  RADIO_WMBUS  = 1
};

struct WmbusPacket {
  uint8_t  telegram[WMBUS_MAX_FRAME];  // wM-Bus: L,C,M,M,A(6),CI,... (CRCs stripped)
                                       // FLOWIS: L, payload, CRC (as rtl_433 shows it)
  int      len;
  uint32_t serial;     // number printed on the meter (wM-Bus: BCD A-field, FLOWIS: LE id)
  uint8_t  mfct[2];
  uint8_t  version;
  uint8_t  devType;
  int      rssiDbm;
  uint8_t  mode;                       // WmbusMode of this capture
};

// Human-readable name of a WmbusMode value.
const char *wmbusModeName(uint8_t mode);

struct WmbusValues {
  bool    decrypted;
  uint8_t ci;
  uint8_t securityMode;
  uint8_t status;
  uint8_t accessNo;

  bool    hasVolume;  double totalM3;
  bool    hasTarget;  double targetM3;
  bool    hasTemp;    double flowTempC;
  bool    hasFlow;    double flowM3h;

  // FLOWIS+ only (rtl_433 flowis.c, incl. PR #3785):
  //  type 1: status (= alarm b[15]) is valid, plus backflow b[14] and the
  //          meter's own clock (bit-packed b[7..10], local time, no zone);
  //  type 2: seven monthly consumptions, [0] = current calendar month,
  //          [1..6] = previous months, newest first. No total, no alarm.
  bool    hasStatus;                          // false for FLOWIS+ type 2
  bool    hasBackflow; uint8_t backflow;
  bool    hasDeviceTime; char deviceTime[20]; // "YYYY-MM-DDTHH:MM:SS"
  bool    hasMonthly; double monthlyM3[7];
};

#define FLOWIS_MONTHS 7

// Initialise the SX1262 and start RX on the given RadioProfile.
bool wmbusBegin(uint8_t profile);

// Switch the running receiver to another RadioProfile. On boards without the
// wM-Bus profile (WMBUS_HAS_WMBUS == 0) RADIO_WMBUS is mapped to RADIO_FLOWIS.
bool wmbusSetProfile(uint8_t profile);
uint8_t wmbusProfile();
const char *wmbusProfileName(uint8_t profile);

// True if the SX1262 last initialised successfully (used for retry/recovery).
bool wmbusChipPresent();

// How many mode-C1 frames were seen so far (diagnostics).
uint32_t wmbusC1Detected();

// Poll for a received packet (interrupt-driven; this just checks a flag).
WmbusPollResult wmbusPoll(WmbusPacket &pkt);

// Decode a clean telegram (decrypts if keySet and mode == AES-CBC mode 5).
bool wmbusDecode(const WmbusPacket &pkt, const uint8_t key[16], bool keySet,
                 WmbusValues &out);

#endif  // WMBUS_SX1262_H
