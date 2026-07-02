/*
 * SPDX-FileCopyrightText: 2022-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include <stdio.h>
#include <string.h>
#include "esp_netif.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"
#include "ethernet_init.h"
#include "sdkconfig.h"

static const char *TAG = "ethernet_init";

// Add these at the top of ethernet_init.c if not already defined
#ifndef CONFIG_EXAMPLE_USE_INTERNAL_ETHERNET
#define CONFIG_EXAMPLE_USE_INTERNAL_ETHERNET 1
#endif

#ifndef CONFIG_EXAMPLE_ETH_PHY_IP101
#define CONFIG_EXAMPLE_ETH_PHY_IP101 1
#endif

#ifndef CONFIG_EXAMPLE_ETH_MDC_GPIO
#define CONFIG_EXAMPLE_ETH_MDC_GPIO 31
#endif

#ifndef CONFIG_EXAMPLE_ETH_MDIO_GPIO
#define CONFIG_EXAMPLE_ETH_MDIO_GPIO 52
#endif

#ifndef CONFIG_EXAMPLE_ETH_PHY_RST_GPIO
#define CONFIG_EXAMPLE_ETH_PHY_RST_GPIO 51
#endif

#ifndef CONFIG_EXAMPLE_ETH_PHY_ADDR
#define CONFIG_EXAMPLE_ETH_PHY_ADDR 1
#endif

esp_err_t example_eth_init(esp_eth_handle_t *eth_handles_out[], uint8_t *eth_cnt_out)
{
    esp_err_t ret = ESP_OK;
    esp_eth_handle_t *eth_handles = NULL;
    uint8_t eth_cnt = 0;

#ifdef CONFIG_EXAMPLE_USE_INTERNAL_ETHERNET
    eth_cnt = 1;
    eth_handles = calloc(eth_cnt, sizeof(esp_eth_handle_t));
    if (!eth_handles) {
        ESP_LOGE(TAG, "Failed to allocate memory for ethernet handles");
        ret = ESP_ERR_NO_MEM;
        goto err;
    }

    // ESP32-P4 specific configuration
    // Init PHY config first
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = CONFIG_EXAMPLE_ETH_PHY_ADDR;
    phy_config.reset_gpio_num = CONFIG_EXAMPLE_ETH_PHY_RST_GPIO;

#ifdef CONFIG_EXAMPLE_ETH_PHY_IP101
    esp_eth_phy_t *phy = esp_eth_phy_new_ip101(&phy_config);
#elif CONFIG_EXAMPLE_ETH_PHY_RTL8201
    esp_eth_phy_t *phy = esp_eth_phy_new_rtl8201(&phy_config);
#elif CONFIG_EXAMPLE_ETH_PHY_LAN87XX
    esp_eth_phy_t *phy = esp_eth_phy_new_lan87xx(&phy_config);
#elif CONFIG_EXAMPLE_ETH_PHY_DP83848
    esp_eth_phy_t *phy = esp_eth_phy_new_dp83848(&phy_config);
#elif CONFIG_EXAMPLE_ETH_PHY_KSZ80XX
    esp_eth_phy_t *phy = esp_eth_phy_new_ksz80xx(&phy_config);
#endif

    // ESP32-P4 MAC configuration structure
    eth_esp32_emac_config_t esp32_emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    esp32_emac_config.smi_gpio.mdc_num = CONFIG_EXAMPLE_ETH_MDC_GPIO;
    esp32_emac_config.smi_gpio.mdio_num = CONFIG_EXAMPLE_ETH_MDIO_GPIO;
    
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&esp32_emac_config, &mac_config);

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    ESP_ERROR_CHECK(esp_eth_driver_install(&eth_config, &eth_handles[0]));
#endif // CONFIG_EXAMPLE_USE_INTERNAL_ETHERNET

    *eth_handles_out = eth_handles;
    *eth_cnt_out = eth_cnt;
    return ret;

err:
    if (eth_handles) {
        free(eth_handles);
    }
    return ret;
}

esp_err_t example_eth_deinit(esp_eth_handle_t *eth_handles, uint8_t eth_cnt)
{
    for (int i = 0; i < eth_cnt; i++) {
        ESP_ERROR_CHECK(esp_eth_driver_uninstall(eth_handles[i]));
    }
    free(eth_handles);
    return ESP_OK;
}