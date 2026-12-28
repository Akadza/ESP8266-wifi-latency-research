#include <user_interface.h>
#include <ESP8266WiFi.h>
#include <cstring>

#if !defined(NONOSDK305) || defined(NONOSDK306) || defined(NONOSDK22x_190703)
#error "Select experimental NONOS SDK 3.0.5"
#endif
#include "M62Probe.h"
#include "M75Report.h"
static constexpr char BUILD_SDK[] = "305-m79-r1-wpa2";
static constexpr WiFiPhyMode_t TEST50_PHY = WIFI_PHY_MODE_11G;
static constexpr char WIFI_SSID[] = "ESP8266-RESEARCH-PRIVATE";
// Temporary isolated test network only; never use as a production password.
static constexpr char WIFI_PASSWORD[] = "REPLACE_WITH_PRIVATE_TEST_PASSWORD";
static constexpr size_t RESPONSE_BYTES = 1072;
static constexpr char HEADER[] = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: 973\r\nConnection: close\r\n\r\n";
static_assert(sizeof(HEADER) - 1 + 973 == RESPONSE_BYTES, "Wrong response length");
static uint8_t response[RESPONSE_BYTES];
static WiFiServer server(80);
static uint32_t requests = 0, errors = 0, lastReport = 0;
static M75Report::Queue periodicReport;

void setup() {
  Serial.begin(115200);
  Serial.println("\nM79Wpa-SoftAP v1");

  Serial.printf("M68Wpa build=%s\n", BUILD_SDK);
  Serial.printf("SDK version: %s\n", ESP.getSdkVersion());
  Serial.printf("Core version: %s\n", ESP.getCoreVersion().c_str());
  Serial.printf("CPU frequency: %u MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("TCP MSS: %u\n", (unsigned)TCP_MSS);
  Serial.printf("Reset reason: %s\n", ESP.getResetReason().c_str());

  if(!M73::begin()){Serial.println("M73 R2 patch missing or invalid; stop test");while(true)delay(1000);}
  WiFi.persistent(false);
  const bool modeOk = WiFi.mode(WIFI_AP);
  const bool phyOk = WiFi.setPhyMode(TEST50_PHY);
  WiFi.setOutputPower(10.0f);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  const IPAddress apIP(192,168,4,1);
  const bool ipOk = modeOk && WiFi.softAPConfig(apIP, apIP, IPAddress(255,255,255,0));
  const bool apOk = ipOk && phyOk && WiFi.softAP(WIFI_SSID, WIFI_PASSWORD, 1, false, 1);
  Serial.printf("SoftAP mode=%d phy=%d ip=%d start=%d\n", (int)modeOk, (int)phyOk, (int)ipOk, (int)apOk);
  if (!apOk) {
    Serial.println("SoftAP startup failed; no server started");
    while (true) delay(1000);
  }
  struct softap_config actual{};
  const bool configOk = wifi_softap_get_config(&actual);
  Serial.printf("M64CFG read=%u auth=%u max=%u\n", unsigned(configOk), configOk ? unsigned(actual.authmode) : 255U, configOk ? unsigned(actual.max_connection) : 0U);
  if (!configOk || actual.authmode != AUTH_WPA2_PSK || actual.max_connection != 1) {
    Serial.println("Expected WPA2-PSK single-client SoftAP; stop test");
    while (true) delay(1000);
  }
  Serial.println("TX power limit: 10.0 dBm");
  Serial.printf("PHY requested: %d\n", (int)TEST50_PHY);
  Serial.printf("PHY set result: %d\n", (int)phyOk);

  memset(response, 'A', sizeof(response));
  memcpy(response, HEADER, sizeof(HEADER) - 1);


  Serial.print("IP: ");
  Serial.println(WiFi.softAPIP());
  Serial.print("MAC: ");
  Serial.println(WiFi.softAPmacAddress());
  Serial.printf("WiFi BSSID: %s\n", WiFi.softAPmacAddress().c_str());
  Serial.println("WiFi RSSI: not available in SoftAP");
  Serial.printf("WiFi PHY mode: %d\n", (int)WiFi.getPhyMode());
  int rateSet = wifi_set_user_fixed_rate(FIXED_RATE_MASK_AP, PHY_RATE_6);
  uint8_t rateMask = 0, rateCode = 0;
  int rateGet = wifi_get_user_fixed_rate(&rateMask, &rateCode);
  Serial.printf("Fixed rate: 6 Mbps set=%d get=%d mask=%u code=%u\n", rateSet, rateGet, (unsigned)rateMask, (unsigned)rateCode);
  if (rateSet != 0 || rateGet != 0 || rateMask != FIXED_RATE_MASK_AP || rateCode != PHY_RATE_6 ||
      WiFi.getPhyMode() != TEST50_PHY || WiFi.channel() != 1 || WiFi.getMode() != WIFI_AP ||
      WiFi.getSleepMode() != WIFI_NONE_SLEEP) {
    Serial.println("SoftAP configuration mismatch; stop test");
    while (true) delay(1000);
  }
  Serial.printf("WiFi channel: %d\n", WiFi.channel());
  Serial.printf("WiFi sleep mode: %d\n", (int)WiFi.getSleepMode());
  Serial.printf("Response bytes: %u\n", (unsigned)sizeof(response));
  if (!M62::begin()) { Serial.println("M62 pool layout failed; stop test"); while (true) delay(1000); }
  if (!M63::begin(configOk && actual.authmode == AUTH_WPA2_PSK && actual.max_connection == 1 && WiFi.getMode() == WIFI_AP)) { Serial.println("M63 clone gate failed; stop test"); while (true) delay(1000); }
  if (!Tx60::taskContext() || !M65::begin()) { Serial.println("M65 queue gate failed; stop test"); while (true) delay(1000); }
  if (!M67::begin()) { Serial.println("M67 state gate failed; stop test"); while (true) delay(1000); }
  if (!M72::begin()) { Serial.println("M72 callback gate failed; stop test"); while (true) delay(1000); }
  if (!M76::begin()) { Serial.println("M76 TX gate failed; stop test"); while (true) delay(1000); }
  M77::begin();
  if (!M78::begin()) { Serial.println("M78 boundary gate failed; stop test"); while (true) delay(1000); }
  if (!M79::begin()) { Serial.println("M79 full diagnostic gate failed; stop test"); while (true) delay(1000); }
  Tx60::rec.allDetails=true;
  server.begin(); server.setNoDelay(true);
  Serial.println("[M75READY] v=2");
  Serial.println("[M76READY] v=1");
  Serial.println("[M67READY] v=1");
}

static void handleClient(WiFiClient &client) {
  const uint32_t started = millis();
  const uint16_t port = client.remotePort();
  uint32_t tail = 0;
  size_t count = 0;
  bool complete = false;
  while (millis() - started < 3000 && count < 4096 && (client.connected() || client.available())) {
    if (!client.available()) { delay(1); continue; }
    const int c = client.read();
    if (c < 0) continue;
    ++count;
    tail = (tail << 8) | (uint8_t)c;
    if (tail == 0x0d0a0d0aUL) { complete = true; break; }
    if ((count & 63U) == 0) yield();
  }
  if (!complete) { ++errors; client.stop(1000); return; }
  ++requests;
  client.setTimeout(5000);
  const uint32_t writeStart=micros();
  const size_t sent = client.write(response, sizeof(response));
  const uint32_t writeEnd=micros();
  if(Tx60::taskContext())M76::sample(true);
  const uint32_t stopStart=micros();
  const bool closed = client.stop(6000);
  const uint32_t stopEnd=micros();
  M77::app(port,writeStart,writeEnd,stopStart,stopEnd,sent,closed);
  if(Tx60::taskContext())M76::sample(true);
  const uint32_t elapsed = millis() - started;
  if (sent != sizeof(response) || !closed) ++errors;
  if (elapsed >= 250 || sent != sizeof(response) || !closed) {
    Serial.printf("SLOW port=%u ms=%lu sent=%u close=%d\n", (unsigned)port, (unsigned long)elapsed, (unsigned)sent, (int)closed);
  }
}

void loop() {
  if(Tx60::taskContext()){M65::sample();M67::sample();M76::sample();M79::sample();M65::drain();M66::drain();M67::drain();M68::drain();M76::drain();M77::drain();M78::drain();M79::drain();M72::drain();M73::drain();M72::drainSegments();}
  M62::drain();
  WiFiClient client = server.accept();
  if (client) handleClient(client);

  if (millis() - lastReport >= 5000) {
    lastReport = millis();
    if(!M72::callbackStillInstalled()){
      M72::enabled=false;
      Serial.println("[M72FAIL] callback changed; stop test");
      while(true)delay(1000);
    }

    if(periodicReport.begin()){
      const auto& j=M72::tcpJournal;
      periodicReport.add("[M75STAT] ack=%lu data=%lu matched=%lu missing=%lu macMissing=%lu lost=%lu sent=%lu err=%lu pending=%lu peak=%lu\n",
        (unsigned long)j.ack,(unsigned long)j.data,(unsigned long)j.matched,(unsigned long)j.missing,(unsigned long)j.macMissing,(unsigned long)j.lost,
        (unsigned long)j.sent,(unsigned long)j.errors,(unsigned long)(j.head-j.tail),(unsigned long)j.peak);
      periodicReport.add("[M73R2STAT] wrapRetry=%lu sameRetry=%lu oldRetry=%lu\n",(unsigned long)M73::wrapRetry,(unsigned long)M73::sameRetry,(unsigned long)M73::oldRetry);
      periodicReport.add("[M73STAT] entry=%lu sdk=%lu unknown=%lu lost=%lu err=%lu\n",(unsigned long)M73::entries,(unsigned long)M73::delivered,(unsigned long)M73::unknown,(unsigned long)M73::lost,(unsigned long)M73::errors);
      periodicReport.add("[M72STAT] host=%lu sdk=%lu matched=%lu missing=%lu invalid=%lu lost=%lu err=%lu\n",(unsigned long)M72::book.entered,(unsigned long)M72::sdkCalls,(unsigned long)M72::matched,(unsigned long)M72::missing,(unsigned long)M72::invalid,(unsigned long)M72::lost,(unsigned long)M72::errors);
      periodicReport.add("[M72BOOK] found=%lu absent=%lu stale=%lu replaced=%lu evicted=%lu\n",(unsigned long)M72::book.found,(unsigned long)M72::book.absent,(unsigned long)M72::book.stale,(unsigned long)M72::book.replaced,(unsigned long)M72::book.evicted);
      periodicReport.add("[M70STAT] eth=%lu rxBusy=%lu invalid=%lu\n",(unsigned long)M67::rxSamples,(unsigned long)M67::rxBusy,(unsigned long)M67::rxInvalid);
      periodicReport.add(
        "uptime_ms=%lu ap_clients=%d rssi=NA heap=%u requests=%lu errors=%lu\n",
        (unsigned long)lastReport,
        (int)WiFi.softAPgetStationNum(),
        (unsigned)ESP.getFreeHeap(),
        (unsigned long)requests,
        (unsigned long)errors
      );
      periodicReport.add("[M75R2STAT] reports=%lu formatErr=%lu writeErr=%lu skipped=%lu\n",
        (unsigned long)periodicReport.reports,(unsigned long)periodicReport.formatErrors,(unsigned long)periodicReport.writeErrors,(unsigned long)periodicReport.skipped);
    }
  }
  M62::drain();
  M63::drain();
  periodicReport.drain([](const char* line,int n,size_t cap){
    const auto rc=Pool61::send(line,n,cap);
    return rc==Pool61::WAIT ? M75Report::WAIT : rc==Pool61::SENT ? M75Report::SENT : M75Report::WRITE_ERROR;
  });
  delay(1);
}
