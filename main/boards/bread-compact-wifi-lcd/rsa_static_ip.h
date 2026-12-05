// rsa: optional static IPv4 for the Wi-Fi station (NVS "rsa_net": en, ip, mask, gw, dns)
#pragma once

#include "settings.h"

#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <lwip/ip4_addr.h>

#include <string>

class RsaStaticIp {
public:
    static bool Valid(const std::string& s) {
        ip4_addr_t a;
        return !s.empty() && ip4addr_aton(s.c_str(), &a);
    }

    // Call from the board constructor (before Wi-Fi starts).
    static void Install() {
        Settings s("rsa_net", false);
        if (!s.GetBool("en", false)) {
            return;
        }
        ip_ = s.GetString("ip");
        mask_ = s.GetString("mask", "255.255.255.0");
        gw_ = s.GetString("gw");
        dns_ = s.GetString("dns");
        if (!Valid(ip_) || !Valid(mask_) || !Valid(gw_)) {
            ESP_LOGW("RsaStaticIp", "invalid static IP settings, using DHCP");
            return;
        }
        esp_event_loop_create_default();  // WifiManager tolerates an existing loop
        esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, OnConnected, nullptr, nullptr);
        ESP_LOGI("RsaStaticIp", "static IP %s gw %s", ip_.c_str(), gw_.c_str());
    }

private:
    static void OnConnected(void*, esp_event_base_t, int32_t, void*) {
        esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (!netif) {
            return;
        }
        esp_netif_dhcpc_stop(netif);
        esp_netif_ip_info_t info = {};
        info.ip.addr = esp_ip4addr_aton(ip_.c_str());
        info.netmask.addr = esp_ip4addr_aton(mask_.c_str());
        info.gw.addr = esp_ip4addr_aton(gw_.c_str());
        esp_netif_set_ip_info(netif, &info);  // posts IP_EVENT_STA_GOT_IP
        esp_netif_dns_info_t dns = {};
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr = esp_ip4addr_aton((Valid(dns_) ? dns_ : gw_).c_str());
        esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns);
    }

    static inline std::string ip_, mask_, gw_, dns_;
};
