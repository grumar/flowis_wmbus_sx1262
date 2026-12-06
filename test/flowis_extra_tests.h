// FLOWIS+ decoder tests shared by test.cpp (SX1262) and test_sx1276.cpp.
// Included after check(), hex(), Bytes and feed() are defined.
// Covers rtl_433 PR #3785 (type 2 monthly consumption) plus type 1 backflow,
// meter clock and the minimum-length rules from rtl_433 flowis.c.
#pragma once

// L | payload | CRC-16 (0x8005, init 0xFFFF, big endian), as on air.
static Bytes flowisFrame(Bytes body) {
  Bytes f;
  f.push_back((uint8_t)body.size());
  f.insert(f.end(), body.begin(), body.end());
  uint16_t crc = crc16(f.data(), (int)f.size(), 0x8005, 0xFFFF);
  f.push_back(crc >> 8);
  f.push_back(crc & 0xFF);
  return f;
}

template <typename Feed>
static void flowisExtraTests(Feed feed) {
  const uint8_t *key = (const uint8_t *)"0123456789abcdef";

  {  // type 2: seven LE uint16 litres at b[6..19], newest first
    uint16_t litres[7] = {1234, 5678, 4321, 0, 65535, 1, 3000};
    Bytes body = {0x02, 0x44, 0x53, 0x57, 0x0E};   // type 2, id 240603972
    for (uint16_t l : litres) { body.push_back(l & 0xFF); body.push_back(l >> 8); }
    Bytes f = flowisFrame(body);                    // L = 19 (minimum)
    WmbusPacket pkt;
    WmbusPollResult r = feed(f, 64, pkt, -1);
    WmbusValues v;
    bool d = wmbusDecode(pkt, key, false, v);
    bool all = d && v.hasMonthly;
    for (int m = 0; m < 7 && all; m++) all = fabs(v.monthlyM3[m] - litres[m] / 1000.0) < 1e-9;
    check(r == WMBUS_OK && pkt.serial == 240603972u && all,
          "FLOWIS type 2: 7 monthly values (litres -> m3, incl. 0 and 65535)",
          d ? std::to_string(v.monthlyM3[0]) + " .. " + std::to_string(v.monthlyM3[6]) : "not decoded");
    check(!v.hasVolume && !v.hasStatus && !v.hasBackflow && !v.hasDeviceTime,
          "FLOWIS type 2: no total / alarm / backflow / clock (status kept from type 1)");
  }

  {  // real type 2 capture from rtl_433 #2317 (all months zero)
    WmbusPacket pkt;
    feed(hex("1302b64f510e0000000000000000000000000000fcb2"), 64, pkt, -1);
    WmbusValues v;
    bool d = wmbusDecode(pkt, key, false, v);
    check(d && v.hasMonthly && v.monthlyM3[0] == 0 && v.monthlyM3[6] == 0,
          "FLOWIS type 2 real capture (L=0x13): decoded, all zero");
  }

  {  // type 2 shorter than 19 payload bytes: rejected (rtl_433 rule)
    Bytes body = {0x02, 0x44, 0x53, 0x57, 0x0E, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
    Bytes f = flowisFrame(body);                    // L = 18
    WmbusPacket pkt;
    WmbusPollResult r = feed(f, 64, pkt, -1);
    WmbusValues v;
    check(r == WMBUS_OK && !wmbusDecode(pkt, key, false, v), "FLOWIS type 2 with L=18: not decoded");
  }

  {  // type 1 with L=14: b[15] would be CRC -> rejected (was accepted before)
    Bytes body = hex("01a6b1510e81f996625cf1000000");  // 14 bytes
    Bytes f = flowisFrame(body);
    WmbusPacket pkt;
    WmbusPollResult r = feed(f, 64, pkt, -1);
    WmbusValues v;
    check(r == WMBUS_OK && !wmbusDecode(pkt, key, false, v), "FLOWIS type 1 with L=14: not decoded (alarm would be CRC)");
  }

  {  // backflow non-zero + clock built from fields
    // 2026-12-06 13:45:30 -> year 26, mon 12, day 6, hour 13, min 45, sec 30
    int year = 26, mon = 12, day = 6, hour = 13, min = 45, sec = 30;
    uint8_t b7 = (uint8_t)(((min & 3) << 6) | sec);
    uint8_t b8 = (uint8_t)(((hour & 0x0F) << 4) | (min >> 2));
    uint8_t b9 = (uint8_t)(((mon & 3) << 6) | (day << 1) | (hour >> 4));
    uint8_t b10 = (uint8_t)((year << 2) | (mon >> 2));
    Bytes body = {0x01, 0x44, 0x53, 0x57, 0x0E, 0x81, b7, b8, b9, b10,
                  0x39, 0x30, 0x00,   // 12345 L
                  0x03,               // backflow
                  0x00,               // alarm
                  0x00, 0x00, 0xA5};
    Bytes f = flowisFrame(body);
    WmbusPacket pkt;
    feed(f, 64, pkt, -1);
    WmbusValues v;
    bool d = wmbusDecode(pkt, key, false, v);
    check(d && fabs(v.totalM3 - 12.345) < 1e-9 && v.backflow == 3 && v.status == 0,
          "FLOWIS type 1: total 12.345 m3, backflow 3, alarm 0");
    check(v.hasDeviceTime && strcmp(v.deviceTime, "2026-12-06T13:45:30") == 0,
          "FLOWIS type 1: clock 2026-12-06T13:45:30 round-trips", v.deviceTime);
  }

  {  // impossible clock fields (month 0) -> no device_time, rest still decoded
    Bytes body = {0x01, 0x44, 0x53, 0x57, 0x0E, 0x81, 0, 0, 0, 0,
                  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA5};
    WmbusPacket pkt;
    feed(flowisFrame(body), 64, pkt, -1);
    WmbusValues v;
    bool d = wmbusDecode(pkt, key, false, v);
    check(d && v.hasVolume && !v.hasDeviceTime, "FLOWIS type 1: invalid clock suppressed, volume kept");
  }

  {  // unknown message type with a valid CRC: received, not decoded
    Bytes body = {0x07, 0x44, 0x53, 0x57, 0x0E, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
    WmbusPacket pkt;
    WmbusPollResult r = feed(flowisFrame(body), 64, pkt, -1);
    WmbusValues v;
    check(r == WMBUS_OK && !wmbusDecode(pkt, key, false, v), "FLOWIS unknown type 7: not decoded");
  }
}
