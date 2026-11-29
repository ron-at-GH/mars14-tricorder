#pragma once
// M.A.R.S. 14 - Wi-Fi page helpers: scan for networks and join an OPEN network (not saved: after a restart
// M.A.R.S. is back on the configured home network). Included in main.cpp via esphome: includes.

#include <string>
#include <vector>

#include <cerrno>
#include <cstdio>

#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_netif.h"
#include "lwip/dns.h"
#include "lwip/netif.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace mars_wifi {

struct Net {
  std::string ssid;
  int rssi;
  bool open;
};

inline std::vector<Net> &netten() {
  static std::vector<Net> v;
  return v;
}

// Blocking active scan straight through ESP-IDF (about 2 s; the screen pauses briefly). Done this way so that
// ESPHome's own connection state machine is not disturbed. Keeps the 6 strongest unique network names.
inline int scan() {
  wifi_scan_config_t cfg = {};
  cfg.show_hidden = false;
  if (esp_wifi_scan_start(&cfg, true) != ESP_OK)
    return -1;
  uint16_t n = 0;
  esp_wifi_scan_get_ap_num(&n);
  if (n > 30)
    n = 30;
  std::vector<wifi_ap_record_t> rec(n);
  if (n > 0 && esp_wifi_scan_get_ap_records(&n, rec.data()) != ESP_OK)
    return -1;
  auto &v = netten();
  v.clear();
  for (uint16_t i = 0; i < n && v.size() < 6; i++) {
    std::string s(reinterpret_cast<const char *>(rec[i].ssid));
    if (s.empty())
      continue;
    bool dubbel = false;
    for (auto &x : v)
      if (x.ssid == s)
        dubbel = true;
    if (!dubbel)
      v.push_back({s, rec[i].rssi, rec[i].authmode == WIFI_AUTH_OPEN});
  }
  return (int) v.size();
}

// true after the user joined an open network (until the next restart)
inline bool &weg() {
  static bool w = false;
  return w;
}

// Join an open network now (in RAM only). Wi-Fi power save goes off: phone hotspots lost packets with it on.
inline void verbind_open(const std::string &ssid) {
  weg() = true;
  esphome::wifi::global_wifi_component->set_power_save_mode(esphome::wifi::WIFI_POWER_SAVE_NONE);
  esp_wifi_set_ps(WIFI_PS_NONE);
  esphome::wifi::WiFiAP ap;
  ap.set_ssid(ssid);
  ap.set_password("");
  esphome::wifi::global_wifi_component->set_sta(ap);
  esphome::wifi::global_wifi_component->start_connecting(ap);
}

// ---- INTERNET TEST: name lookup + TCP connect, in a background task so the screen keeps running ----
// 0 = not run, 1 = busy, 2 = done (result in test_txt()).
inline volatile int &test_st() {
  static volatile int s = 0;
  return s;
}
inline char *test_txt() {
  static char b[128];
  return b;
}

// TCP connect with timeout; 0 = OK, -1 = no answer (timeout), otherwise errno. *ms = time taken.
inline int tcp_probe(uint32_t ip_be, uint16_t port, int timeout_ms, int *ms) {
  uint32_t t0 = esphome::millis();
  int s = lwip_socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) {
    *ms = 0;
    return errno ? errno : 999;
  }
  lwip_fcntl(s, F_SETFL, O_NONBLOCK);
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = ip_be;
  int err = 0;
  int r = lwip_connect(s, (struct sockaddr *) &a, sizeof(a));
  if (r < 0 && errno != EINPROGRESS) {
    err = errno;
  } else if (r < 0) {
    fd_set w;
    FD_ZERO(&w);
    FD_SET(s, &w);
    struct timeval tv = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
    r = lwip_select(s + 1, nullptr, &w, nullptr, &tv);
    if (r == 0) {
      err = -1;
    } else if (r < 0) {
      err = errno;
    } else {
      socklen_t l = sizeof(err);
      lwip_getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &l);
    }
  }
  *ms = (int) (esphome::millis() - t0);
  lwip_close(s);
  return err;
}

inline void probe_tekst(char *b, size_t n, int err, int ms) {
  if (err == 0)
    snprintf(b, n, "OK %d MS", ms);
  else if (err == -1)
    snprintf(b, n, "GEEN ANTWOORD");
  else
    snprintf(b, n, "FOUT %d", err);
}

// After switching networks the default route could stay on a netif that is down (seen 22-11: every connect
// gave EHOSTUNREACH 118, DNS failed in 0 ms). Make the station netif the default when it is up and not already.
// Returns true when something was repaired.
inline bool herstel_route() {
  esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (sta == nullptr || !esp_netif_is_netif_up(sta))
    return false;
  if (esp_netif_get_default_netif() == sta && netif_default != nullptr && netif_is_up(netif_default))
    return false;
  esp_netif_set_default_netif(sta);
  ESP_LOGW("mars_wifi", "default route repaired: station interface is the default again");
  return true;
}

inline void route_log() {
  esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_t *def = esp_netif_get_default_netif();
  esp_netif_ip_info_t ii = {};
  if (sta != nullptr)
    esp_netif_get_ip_info(sta, &ii);
  ESP_LOGI("mars_wifi", "route: esp default=%s, sta up=%d ip=" IPSTR " gw=" IPSTR ", lwip default=%c%c%d up=%d",
           def != nullptr ? esp_netif_get_ifkey(def) : "NONE", sta != nullptr && esp_netif_is_netif_up(sta),
           IP2STR(&ii.ip), IP2STR(&ii.gw), netif_default ? netif_default->name[0] : '-',
           netif_default ? netif_default->name[1] : '-', netif_default ? netif_default->num : -1,
           netif_default ? (int) netif_is_up(netif_default) : -1);
}

inline void test_task(void *) {
  static const char *HOST = "audio-streaming.qmusic.nl";
  route_log();
  // phone hotspots and Wi-Fi modem sleep get along badly (slow / lost packets): full power from here on
  wifi_ps_type_t ps = WIFI_PS_NONE;
  esp_wifi_get_ps(&ps);
  if (ps != WIFI_PS_NONE) {
    esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGW("mars_wifi", "wifi power save was %d, now off", (int) ps);
  }
  bool hersteld = herstel_route();
  if (hersteld)
    route_log();
  struct addrinfo hints = {};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  struct addrinfo *res = nullptr;
  uint32_t t0 = esphome::millis();
  int g = lwip_getaddrinfo(HOST, "443", &hints, &res);
  int tdns = (int) (esphome::millis() - t0);
  uint32_t qip = 0;
  char dns[32], c1[24], c2[24];
  if (g == 0 && res != nullptr) {
    qip = ((struct sockaddr_in *) res->ai_addr)->sin_addr.s_addr;
    snprintf(dns, sizeof(dns), "DNS OK %d MS", tdns);
  } else {
    snprintf(dns, sizeof(dns), "DNS FOUT %d (%d MS)", g, tdns);
  }
  if (res != nullptr)
    lwip_freeaddrinfo(res);
  int ms = 0;
  probe_tekst(c1, sizeof(c1), tcp_probe(ipaddr_addr("1.1.1.1"), 80, 4000, &ms), ms);
  if (qip != 0)
    probe_tekst(c2, sizeof(c2), tcp_probe(qip, 443, 4000, &ms), ms);
  else
    snprintf(c2, sizeof(c2), "-");
  snprintf(test_txt(), 128, "%s%s · 1.1.1.1 %s · QMUSIC %s", hersteld ? "ROUTE HERSTELD · " : "", dns, c1, c2);
  const ip_addr_t *d0 = dns_getserver(0);
  char ds[48];
  ipaddr_ntoa_r(d0, ds, sizeof(ds));
  uint8_t *q = (uint8_t *) &qip;
  ESP_LOGI("mars_wifi", "internettest: %s (dns-server %s, qmusic %u.%u.%u.%u)", test_txt(), ds, q[0], q[1], q[2],
           q[3]);
  test_st() = 2;
  vTaskDelete(nullptr);
}

inline void test_start() {
  if (test_st() == 1)
    return;
  test_st() = 1;
  if (xTaskCreate(test_task, "mars_net", 6144, nullptr, 5, nullptr) != pdPASS) {
    snprintf(test_txt(), 128, "TEST KON NIET STARTEN (GEHEUGEN)");
    test_st() = 2;
  }
}

// Every 2 s: on a network the user picked, keep power save off and the default route on the station.
// Lost the open network for 30 s (hotspot off, walked away): restart, so M.A.R.S. is back on the home network
// (joining an open network replaced the list of known networks in RAM).
inline void bewaak() {
  static uint32_t laatst_ok = 0;
  if (!weg())
    return;
  uint32_t nu = esphome::millis();
  if (!esphome::wifi::global_wifi_component->is_connected()) {
    if (laatst_ok == 0)
      laatst_ok = nu;
    if (nu - laatst_ok > 30000) {
      ESP_LOGW("mars_wifi", "open network gone for 30 s: restarting to the home network");
      esphome::App.safe_reboot();
    }
    return;
  }
  laatst_ok = nu;
  wifi_ps_type_t ps = WIFI_PS_NONE;
  if (esp_wifi_get_ps(&ps) == ESP_OK && ps != WIFI_PS_NONE) {
    esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGW("mars_wifi", "power save switched off again (open network)");
  }
  herstel_route();
}

// Name of the network M.A.R.S. is on now ("" when not connected).
inline std::string huidig() {
  if (!esphome::wifi::global_wifi_component->is_connected())
    return "";
  char b[esphome::wifi::SSID_BUFFER_SIZE];
  return esphome::wifi::global_wifi_component->wifi_ssid_to(b);
}

}  // namespace mars_wifi
