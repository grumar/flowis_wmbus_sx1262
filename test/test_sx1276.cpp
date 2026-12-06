// Host test for the SX1276 (LilyGO LoRa32 V2.1) build of ../wmbus_sx1262.cpp,
// compiled unmodified against stubs/ with FLOWIS_RADIO_SX1276 defined.
// Run from this folder:
//   clang++ -std=c++17 -I stubs -Wall test_sx1276.cpp -o /tmp/sx1276_test && /tmp/sx1276_test
// FLOWIS+ frames are the same real captures from merbanan/rtl_433#2317 that
// test.cpp uses for the SX1262 build.
#define FLOWIS_RADIO_SX1276 1
#include <stdio.h>
#include <vector>
#include <string>

#include "../wmbus_sx1262.cpp"

typedef std::vector<uint8_t> Bytes;
static int fails = 0, passes = 0;

static void check(bool cond, const std::string &name, const std::string &detail = "") {
  printf("%s  %s%s%s\n", cond ? "PASS" : "FAIL", name.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
  (cond ? passes : fails)++;
}

static Bytes hex(std::string h) {
  Bytes b;
  std::string c;
  for (char ch : h) if (isxdigit((unsigned char)ch)) c += ch;
  for (size_t i = 0; i + 1 < c.size(); i += 2) b.push_back((uint8_t)strtoul(c.substr(i, 2).c_str(), 0, 16));
  return b;
}

static uint32_t lcg = 777;
static uint8_t noise() { lcg = lcg * 1103515245u + 12345u; return (uint8_t)(lcg >> 16); }

static WmbusPollResult feed(const Bytes &capture, size_t total, WmbusPacket &pkt, int tail = -1) {
  for (size_t i = 0; i < sizeof(radiostub::rxBuf); i++)
    radiostub::rxBuf[i] = i < capture.size() ? capture[i] : (tail < 0 ? noise() : (uint8_t)tail);
  radiostub::pktLen = total;
  rxFlag = true;
  return wmbusPoll(pkt);
}

#include "flowis_extra_tests.h"

static int idx(const char *name, bool last = false) {
  int r = -1;
  for (int i = 0; i < (int)radiostub::calls.size(); i++)
    if (radiostub::calls[i] == name) { r = i; if (!last) break; }
  return r;
}

int main() {
  // ---- build selection ---------------------------------------------------
  check(WMBUS_RADIO_SX1276 == 1 && WMBUS_HAS_WMBUS == 0, "FLOWIS_RADIO_SX1276 selects the SX1276 layer, no wM-Bus");
  check(strcmp(WMBUS_RADIO_NAME, "SX1276") == 0, "radio name SX1276");

  // ---- radio setup -------------------------------------------------------
  bool ok = wmbusBegin(RADIO_FLOWIS);
  check(ok && wmbusChipPresent(), "wmbusBegin succeeds");
  check(radiostub::bitRate == 100.0f && radiostub::freqDev == 50.0f, "beginFSK: 100 kbps, 50 kHz deviation");
  check(radiostub::freq == 868.00f, "frequency 868.00 MHz");
  check(radiostub::rxBw == 166.7f && radiostub::afcBw == 166.7f, "RxBw 166.7 kHz SSB (~333 kHz DSB), AFC BW same");
  check(radiostub::syncLen == 4 && memcmp(radiostub::sync, "\xD3\x91\xD3\x91", 4) == 0, "sync D391D391");
  check(radiostub::pktLen == 64, "fixed length 64 (= SX127x FSK FIFO)");
  check(!radiostub::crcOn, "hardware CRC off (checked in software)");
  check(radiostub::imageCalStarts >= 1 && idx("setFrequency") < idx("imageCal"), "image calibration after setFrequency");
  check(idx("setPacketReceivedAction") >= 0 && radiostub::isr == onRxIsr, "DIO0 PayloadReady -> onRxIsr");
  uint32_t want = (1UL << RADIOLIB_IRQ_RX_DONE) | (1UL << RADIOLIB_IRQ_SYNC_WORD_VALID);
  check(radiostub::irqFlags == want && radiostub::irqMask == want, "startReceive maps RX_DONE + SYNC_WORD_VALID (DIO2)");
  check(radiostub::calls.back() == "startReceive", "ends in startReceive");
  check(stubPinIsr[32] == onSyncIsr && stubPinIsrMode[32] == RISING && stubPinMode[32] == INPUT,
        "GPIO32 (DIO2) rising -> onSyncIsr");
  check(stubTaskCreated == 1 && stubTaskPrio > 1, "RSSI task created once, high priority");
  wmbusBegin(RADIO_FLOWIS);
  check(stubTaskCreated == 1, "re-init does not create a second RSSI task");

  radiostub::calls.clear();
  check(wmbusSetProfile(RADIO_WMBUS) && wmbusProfile() == RADIO_FLOWIS && radiostub::freq == 868.00f,
        "RADIO_WMBUS request mapped to FLOWIS+ on SX1276");
  check(radiostub::calls.front() == "standby" && radiostub::calls.back() == "startReceive",
        "profile switch: standby ... startReceive");

  // ---- sync ISR -> RSSI task --------------------------------------------
  int n0 = stubNotifies;
  onSyncIsr();
  check(stubNotifies == n0 + 1, "sync ISR notifies the RSSI task");

  // ---- FLOWIS+ : real captures from merbanan/rtl_433#2317 ---------------
  struct { const char *name, *frame; bool good; uint32_t id; double m3; } fl[] = {
      {"FLOWIS g010 type 1", "1201b64f510e81c374605cef000000450000a55ff7", true, 240209846, 0.239},
      {"FLOWIS g012 type 1", "1201b64f510e81da74605cef000000450000a51b8d", true, 240209846, 0.239},
      {"FLOWIS meter 240234918 type 1", "1201a6b1510e81f996625cf1000000110000a57168", true, 240234918, 0.241},
      {"FLOWIS meter 240234918 type 1 #2", "1201a6b1510e811e97625cf1000000110000a50a87", true, 240234918, 0.241},
      {"FLOWIS g011 type 2", "1302b64f510e0000000000000000000000000000fcb2", true, 240209846, -1},
      {"FLOWIS flipped volume bit (bad CRC)", "1201b64f510e81c374605cee000000450000a55ff7", false, 240209846, -1},
  };
  for (auto &c : fl) {
    WmbusPacket pkt;
    Bytes f = hex(c.frame);
    WmbusPollResult r = feed(f, 64, pkt);
    bool okShape = pkt.mode == WMBUS_MODE_FLOWIS && pkt.len == (int)f.size() && pkt.serial == c.id;
    check(okShape && (r == WMBUS_OK) == c.good, c.name,
          "result=" + std::to_string(r) + " serial=" + std::to_string(pkt.serial));
    if (c.good && c.m3 < 0) {
      WmbusValues v;
      check(wmbusDecode(pkt, (const uint8_t *)"0123456789abcdef", false, v) && v.hasMonthly,
            std::string(c.name) + ": monthly decoded");
    }
    if (c.good && c.m3 >= 0) {
      WmbusValues v;
      bool d = wmbusDecode(pkt, (const uint8_t *)"0123456789abcdef", false, v);
      check(d && v.hasVolume && fabs(v.totalM3 - c.m3) < 1e-9, std::string(c.name) + ": decode without key");
    }
  }

  {  // the user's meter id round-trips (240603972 = 0x0E575344, little endian on air)
    Bytes f = hex("120144535 70e81f996625cf1000000110000a5");
    f[0] = 0x12;
    uint16_t crc = crc16(f.data(), (int)f.size(), 0x8005, 0xFFFF);
    f.push_back(crc >> 8);
    f.push_back(crc & 0xFF);
    WmbusPacket pkt;
    WmbusPollResult r = feed(f, 64, pkt);
    check(r == WMBUS_OK && pkt.serial == 240603972u, "meter id 240603972 decoded from LE bytes 44 53 57 0E",
          std::to_string(pkt.serial));
  }

  {  // type 1 extras on a real capture
    WmbusPacket pkt;
    feed(hex("1201b64f510e81c374605cef000000450000a55ff7"), 64, pkt, 0x00);
    WmbusValues v;
    wmbusDecode(pkt, (const uint8_t *)"0123456789abcdef", false, v);
    check(v.status == 0x45 && v.hasBackflow && v.backflow == 0, "FLOWIS type 1 real: alarm 0x45, backflow 0");
    check(v.hasDeviceTime && strcmp(v.deviceTime, "2023-01-16T07:19:03") == 0, "FLOWIS type 1 real: meter clock", v.deviceTime);
  }
  flowisExtraTests(feed);

  // ---- RSSI ---------------------------------------------------------------
  {
    WmbusPacket pkt;
    Bytes f = hex("1201a6b1510e81f996625cf1000000110000a57168");
    syncRssi = -57.5f;
    syncRssiValid = true;
    radiostub::currentRssi = -112.0f;
    feed(f, 64, pkt);
    check(pkt.rssiDbm == -58 || pkt.rssiDbm == -57, "RSSI = value sampled at sync, not post-frame noise",
          std::to_string(pkt.rssiDbm));
    check(!syncRssiValid, "re-arm clears the sync RSSI sample");
    feed(f, 64, pkt);
    check(pkt.rssiDbm == -112, "no sync sample -> falls back to current RSSI", std::to_string(pkt.rssiDbm));
  }

  {  // capture length is clamped to the FIFO even if the chip reports more
    WmbusPacket pkt;
    WmbusPollResult r = feed(hex("1201a6b1510e81f996625cf1000000110000a57168"), 200, pkt);
    check(r == WMBUS_OK, "reported length > 64 clamped to FLOWIS_RX_LEN");
  }

  int noiseOk = 0;
  for (int i = 0; i < 5000; i++) {
    Bytes n;
    for (int k = 0; k < 64; k++) n.push_back(noise());
    WmbusPacket pkt;
    if (feed(n, 64, pkt) == WMBUS_OK) noiseOk++;
  }
  check(noiseOk == 0, "5000 pure-noise 64-byte captures: none accepted", std::to_string(noiseOk) + " accepted");

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
